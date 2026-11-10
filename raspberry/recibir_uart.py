"""Receptor de telemetria P/B: UART en principal, MariaDB en un trabajador.

No envia comandos ni implementa el servicio/socket del contrato futuro.
"""
import argparse
from datetime import datetime, timezone
from getpass import getpass
import logging
from queue import Queue, Empty, Full
from threading import Event, Thread
from time import monotonic

from guardar_tramas import guardar, interpretar

LOG = logging.getLogger(__name__)


class Encuadre:
    """LF, hasta 95 caracteres; descarta hasta LF tras dano o pausa parcial.

    Al abrir comienza descartando hasta el primer LF, pues puede empezar a
    recibir a mitad de una trama. No se pierde la sincronizacion por silencio
    entre tramas completas. El timeout es de recepcion, no el timeout RX STM32.
    """
    def __init__(self):
        self.buffer = bytearray()
        self.descartando = True
        self.ultimo_byte = None
        self.errores = 0

    def descartar(self):
        self.buffer.clear()
        self.descartando = True
        self.ultimo_byte = None
        self.errores += 1

    def alimentar(self, dato, ahora):
        if self.buffer and ahora - self.ultimo_byte >= 1.0:
            self.descartar()
        if not dato:  # timeout de read; nunca entrega una linea parcial
            return None
        byte = dato[0]
        if byte == 10:
            texto = None if self.descartando or not self.buffer else self.buffer.decode('ascii')
            self.buffer.clear()
            self.descartando = False
            self.ultimo_byte = None
            return texto
        if self.descartando:
            return None
        if not 32 <= byte <= 126 or len(self.buffer) >= 95:
            self.descartar()
            return None
        self.buffer.append(byte)
        self.ultimo_byte = ahora
        return None


def almacenar(cola, detener, fallos, conectar):
    """Solo este hilo crea, utiliza y cierra su conexion MariaDB.

    Al parar normalmente drena la cola. Error SQL: detiene sin reintentar,
    porque un commit de resultado incierto podria duplicar una adquisicion.
    """
    conexion = None
    try:
        conexion = conectar()
        while not detener.is_set() or not cola.empty():
            try:
                fecha, datos = cola.get(timeout=0.2)
            except Empty:
                continue
            try:
                registro = guardar(conexion, fecha, datos)
                LOG.info('Guardado id=%s STM32=%s origen=%s resultado=%s mm=%s UTC=%s',
                         registro, *datos, fecha.isoformat())
            finally:
                cola.task_done()
    except Exception as error:
        fallos.put(error)
        detener.set()
    finally:
        if conexion is not None:
            conexion.close()


def recibir(puerto, cola, detener):
    encuadre = Encuadre()
    perdidas = 0
    ultimo_dato = monotonic()
    aviso_silencio = False
    LOG.info('Esperando LF inicial para sincronizar; luego adquisiciones P/B')
    while not detener.is_set():
        dato = puerto.read(1)
        ahora = monotonic()
        if dato:
            ultimo_dato = ahora
            aviso_silencio = False
        elif ahora - ultimo_dato >= 10 and not aviso_silencio:
            LOG.warning('Sin bytes UART por 10 s: revisar STM32/cableado; no prueba causa')
            aviso_silencio = True
        anteriores = encuadre.errores
        linea = encuadre.alimentar(dato, ahora)
        if encuadre.errores != anteriores:
            LOG.warning('Linea danada/incompleta; descartando hasta LF. Total=%s', encuadre.errores)
        if linea is None:
            continue
        fecha = datetime.now(timezone.utc).replace(tzinfo=None)
        try:
            datos = interpretar(linea)
        except ValueError as error:
            LOG.warning('Linea no guardada %r: %s', linea, error)
            continue
        try:
            cola.put_nowait((fecha, datos))
        except Full:
            perdidas += 1
            LOG.error('Cola de base llena: adquisicion descartada. Total perdidas=%s', perdidas)


def main():
    import pymysql
    import serial

    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--puerto', default='/dev/serial0')
    args = parser.parse_args()
    logging.basicConfig(level=logging.INFO, format='%(levelname)s %(message)s')
    clave = getpass('Clave MariaDB de embebidos: ')
    cola = Queue(maxsize=256)
    fallos = Queue()
    detener = Event()

    def conectar():
        return pymysql.connect(
            unix_socket='/run/mysqld/mysqld.sock', user='embebidos', password=clave,
            database='obligatorio2', charset='utf8mb4', autocommit=False,
            connect_timeout=5, read_timeout=10, write_timeout=10)

    # exclusive evita otro receptor cooperativo; no sustituye desactivar getty.
    with serial.Serial(args.puerto, baudrate=9600, bytesize=serial.EIGHTBITS,
                       parity=serial.PARITY_NONE, stopbits=serial.STOPBITS_ONE,
                       timeout=0.2, xonxoff=False, rtscts=False, dsrdtr=False,
                       exclusive=True) as puerto:
        trabajador = Thread(target=almacenar,
                             args=(cola, detener, fallos, conectar), name='mariadb')
        trabajador.start()
        try:
            LOG.info('UART %s 9600/8N1; Ctrl+C para detener y drenar cola', args.puerto)
            recibir(puerto, cola, detener)
        except KeyboardInterrupt:
            LOG.info('Deteniendo recepcion; esperando guardados pendientes')
        finally:
            detener.set()
            trabajador.join()
    if not fallos.empty():
        error = fallos.get()
        raise RuntimeError(f'Fallo MariaDB; quedan {cola.qsize()} registros sin guardar. '
                           'La ultima insercion puede tener resultado incierto; no se reintenta.') from error
    LOG.info('Receptor detenido; cola drenada')


if __name__ == '__main__':
    try:
        main()
    except Exception:
        logging.exception('Receptor detenido por error')
        raise SystemExit(1)
