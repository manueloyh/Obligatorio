"""Un hilo posee el puerto. Otro confirma las adquisiciones en MariaDB."""

from concurrent.futures import Future, ThreadPoolExecutor, TimeoutError as EsperaAgotada
from contextlib import suppress
from datetime import datetime, timezone
import logging
from queue import Empty, Full, Queue
from secrets import randbelow
from threading import Condition, Event, Thread
from time import monotonic

if __package__:
    from . import protocolo
    from .configuracion import ErrorConfiguracion
else:
    import protocolo
    from configuracion import ErrorConfiguracion


LOG = logging.getLogger(__name__)


class ErrorUART(Exception):
    def __init__(self, code, message):
        super().__init__(message)
        self.code = code


class EnlaceUART:
    def __init__(self, abrir, conectar, guardar, leer_configuracion):
        self.abrir = abrir
        self.conectar = conectar
        self.guardar = guardar
        self.leer_configuracion = leer_configuracion
        # Web -> hilo UART: operación, vencimiento en cola y Future de respuesta.
        self.ordenes = Queue(maxsize=8)
        # UART -> hilo MariaDB: fecha, campos de la medida y Future opcional (W).
        self.adquisiciones = Queue(maxsize=256)
        self.detener = Event()
        self.fin_rx = Event()
        # Protege la transición de puerto abierto a placa sincronizada y sus umbrales.
        self.estado = Condition()
        self.abierto = False
        self.listo = False
        self.aplicada = None
        self.revision = 0
        self.lector_config = ThreadPoolExecutor(max_workers=1, thread_name_prefix='configuracion')
        self.lectura_config = None
        self.almacenamiento_ok = False
        # Evitar empezar en el mismo ID de un gestor anterior recién detenido.
        self.proximo_id = 1 + randbelow(protocolo.UINT32_MAX // 2)
        self.rx = Thread(target=self._recibir, name='uart')
        self.db = Thread(target=self._almacenar, name='mariadb')

    def __enter__(self):
        self.db.start()
        self.rx.start()
        return self

    def __exit__(self, *_):
        self.detener.set()
        self.rx.join()
        self.db.join()
        self.lector_config.shutdown(cancel_futures=True)

    def configuracion_observada(self):
        with self.estado:
            return self.aplicada, self.listo

    def aplicar_guardada(self, umbrales, espera):
        """Despertar la reconciliación después del commit y esperar confirmación."""
        with self.estado:
            # Una lectura de configuración iniciada antes de este commit ya no sirve.
            self.revision += 1
            revision = self.revision
            self.listo = False

            def confirmada():
                return self.revision == revision and self.listo and self.aplicada == umbrales

            self.estado.wait_for(
                lambda: not self.abierto or self.revision != revision or confirmada(),
                timeout=espera,
            )
            return confirmada()

    def solicitar(self, operacion):
        respuesta = Future()
        with self.estado:
            if not self.abierto:
                raise ErrorUART('SERIAL_OFFLINE', 'Puerto UART no disponible')
            if not self.listo:
                raise ErrorUART('CONFIG_PENDING', 'Esperando la sincronización con la STM32')
            try:
                self.ordenes.put_nowait((operacion, monotonic() + 3, respuesta))
            except Full as error:
                raise ErrorUART('BUSY', 'Cola de comandos UART llena') from error
        try:
            return respuesta.result(timeout=7)
        except EsperaAgotada as error:
            # El comando pudo llegar a ejecutarse. No reenviar.
            raise ErrorUART('TIMEOUT', 'La operación no se confirmó a tiempo') from error

    def _invalidar(self, error, abierto):
        with self.estado:
            self.abierto = abierto
            self.listo = False
            self.aplicada = None
            while True:
                try:
                    _, _, respuesta = self.ordenes.get_nowait()
                except Empty:
                    break
                respuesta.set_exception(error)
            self.estado.notify_all()

    def _leer(self, puerto, encuadre):
        dato = puerto.read(1)
        lineas = encuadre.alimentar(dato)
        if not lineas:
            return None, None
        recibido = datetime.now(timezone.utc).replace(tzinfo=None)
        try:
            mensaje = protocolo.interpretar(lineas[0])
        except ValueError:
            LOG.warning('Trama UART rechazada')
            return None, None
        # P/B son telemetría espontánea, incluso durante la espera de una respuesta.
        if (
            isinstance(mensaje.contenido, protocolo.Adquisicion)
            and mensaje.request_id is None
        ):
            self._encolar_adquisicion(recibido, mensaje.contenido)
        return mensaje, recibido

    def _intercambiar(self, puerto, encuadre, operacion, esperado, *args, sincronizando=False):
        rid = self.proximo_id
        if rid > protocolo.UINT32_MAX:
            raise ErrorUART('INTERNAL', 'Se agotaron los IDs UART de este proceso')
        self.proximo_id += 1
        trama = protocolo.crear_solicitud(rid, operacion, *args)
        if puerto.write(trama) != len(trama):
            raise OSError('Escritura UART incompleta')
        vence = monotonic() + 2
        while not self.detener.is_set() and monotonic() < vence:
            mensaje, recibido = self._leer(puerto, encuadre)
            if mensaje is None:
                continue
            contenido = mensaje.contenido
            if isinstance(contenido, protocolo.Arranque) and not sincronizando:
                raise ErrorUART('DEVICE_RESTARTED', 'La STM32 anunció un reinicio')
            # Una respuesta tardía o de otro comando no completa esta solicitud.
            if mensaje.request_id != rid or monotonic() >= vence:
                continue
            if isinstance(contenido, protocolo.ErrorRemoto):
                code = 'BUSY' if contenido.codigo in ('BUSY', 'EVENT_QUEUE') else 'INTERNAL'
                raise ErrorUART(code, f'La STM32 respondió {contenido.codigo}')
            if isinstance(contenido, esperado):
                return contenido, recibido
        if self.detener.is_set():
            raise ErrorUART('SERIAL_OFFLINE', 'El gestor está cerrando la UART')
        raise ErrorUART('TIMEOUT', 'La STM32 no respondió dentro del plazo')

    def _sincronizar(self, puerto, encuadre):
        with self.estado:
            revision = self.revision
        if self.lectura_config is None:
            self.lectura_config = (revision, self.lector_config.submit(self.leer_configuracion))
        revision_leida, consulta = self.lectura_config
        # Mantener RX activo mientras MariaDB entrega el valor durable.
        while not consulta.done():
            if self.detener.is_set():
                return
            self._leer(puerto, encuadre)
        self.lectura_config = None
        umbrales = consulta.result()
        with self.estado:
            if revision_leida != self.revision:
                return

        # El ACK indica que se aplicó; GET_STATUS verifica el valor observado.
        aplicado, _ = self._intercambiar(
            puerto, encuadre, 'SET_THRESH', protocolo.Umbrales,
            umbrales.u1_mm, umbrales.u2_mm, sincronizando=True,
        )
        if aplicado != umbrales:
            raise ErrorUART('INTERNAL', 'La STM32 confirmó otros umbrales')
        estado, _ = self._intercambiar(
            puerto, encuadre, 'GET_STATUS', protocolo.Estado, sincronizando=True,
        )
        with self.estado:
            self.aplicada = estado.umbrales
            if revision_leida != self.revision:
                return
            if self.aplicada != umbrales:
                raise ErrorUART('INTERNAL', 'GET_STATUS no confirmó los umbrales guardados')
            self.listo = True
            self.estado.notify_all()
        LOG.info('STM32 sincronizada a 4800/8N1; umbrales aplicados %s/%s mm',
                 umbrales.u1_mm, umbrales.u2_mm)

    def _atender(self, puerto, encuadre, orden):
        operacion, vence, respuesta = orden
        if monotonic() >= vence:
            respuesta.set_exception(ErrorUART('BUSY', 'Venció la espera en cola UART'))
            return
        esperado = protocolo.Adquisicion if operacion == 'MEASURE' else protocolo.Estado
        try:
            contenido, recibido = self._intercambiar(puerto, encuadre, operacion, esperado)
        except ErrorUART as error:
            if error.code in ('DEVICE_RESTARTED', 'TIMEOUT'):
                self._invalidar(error, abierto=True)
            respuesta.set_exception(error)
        except OSError:
            respuesta.set_exception(ErrorUART('SERIAL_OFFLINE', 'Se perdió el puerto UART'))
            raise
        else:
            if operacion == 'MEASURE':
                # La web obtiene resultado e ID después de que MariaDB intente guardarlo.
                self._encolar_adquisicion(recibido, contenido, respuesta)
            else:
                with self.estado:
                    if self.listo:
                        self.aplicada = contenido.umbrales
                respuesta.set_result((contenido, recibido))

    def _sesion(self, puerto):
        # La apertura puede caer a mitad de una trama espontánea.
        while not self.detener.is_set() and puerto.read(1) != b'\n':
            pass
        encuadre = protocolo.Encuadrador()
        while not self.detener.is_set():
            with self.estado:
                listo = self.listo
                try:
                    orden = self.ordenes.get_nowait() if listo else None
                except Empty:
                    orden = None
            if not listo:
                try:
                    self._sincronizar(puerto, encuadre)
                except (ErrorUART, ErrorConfiguracion) as error:
                    LOG.warning('UART sin sincronizar: %s', error)
                    reintento = monotonic() + 1
                    while not self.detener.is_set() and monotonic() < reintento:
                        self._leer(puerto, encuadre)
                continue
            if orden is None:
                mensaje, _ = self._leer(puerto, encuadre)
                if mensaje and isinstance(mensaje.contenido, protocolo.Arranque):
                    self._invalidar(ErrorUART('DEVICE_RESTARTED', 'La STM32 anunció un reinicio'),
                                   abierto=True)
            else:
                self._atender(puerto, encuadre, orden)

    def _recibir(self):
        try:
            while not self.detener.is_set():
                try:
                    with self.abrir() as puerto:
                        with self.estado:
                            self.abierto = True
                        self._sesion(puerto)
                except OSError as error:
                    LOG.warning('Puerto UART no disponible: %s', error)
                finally:
                    self._invalidar(ErrorUART('SERIAL_OFFLINE', 'Puerto UART no disponible'),
                                   abierto=False)
                self.detener.wait(2)
        finally:
            self.fin_rx.set()

    def _encolar_adquisicion(self, recibido, adquisicion, respuesta=None):
        datos = (adquisicion.id_stm32, adquisicion.origen, adquisicion.resultado,
                 adquisicion.distancia_mm)
        try:
            self.adquisiciones.put_nowait((recibido, datos, respuesta))
        except Full:
            self.almacenamiento_ok = False
            LOG.error('Cola MariaDB llena; se perdió una adquisición')
            if respuesta is not None:
                respuesta.set_result((None, recibido, *datos))

    def _almacenar(self):
        conexion = None
        try:
            # Al cerrar, RX deja de producir antes de que MariaDB termine de vaciar la cola.
            while not self.fin_rx.is_set() or not self.adquisiciones.empty():
                try:
                    recibido, datos, respuesta = self.adquisiciones.get(timeout=0.2)
                except Empty:
                    continue
                identificador = None
                try:
                    if conexion is None:
                        conexion = self.conectar()
                    identificador = self.guardar(conexion, recibido, datos)
                except Exception:
                    LOG.error('MariaDB no confirmó la adquisición; no se reintenta')
                    if conexion is not None:
                        with suppress(Exception):
                            conexion.close()
                        conexion = None
                else:
                    LOG.info('Guardado id=%s STM32=%s origen=%s resultado=%s mm=%s UTC=%s',
                             identificador, *datos, recibido.isoformat())
                self.almacenamiento_ok = identificador is not None
                if respuesta is not None:
                    respuesta.set_result((identificador, recibido, *datos))
        finally:
            if conexion is not None:
                with suppress(Exception):
                    conexion.close()
