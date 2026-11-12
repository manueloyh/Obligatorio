"""Gestor local v1: historial, medición UART y configuración persistente."""
import argparse
import csv
from contextlib import ExitStack, closing
from dataclasses import asdict
from datetime import datetime, timedelta
from getpass import getpass
import io
import json
import logging
import os
from pathlib import Path
import re
import socketserver
import stat
from threading import Lock
from time import monotonic

if __package__:
    from .configuracion import AlmacenConfiguracion, ErrorConfiguracion, Umbrales
    from .uart_vivo import EnlaceUART, ErrorUART
else:
    from configuracion import AlmacenConfiguracion, ErrorConfiguracion, Umbrales
    from uart_vivo import EnlaceUART, ErrorUART

MAX = 65536
CAMPOS = ('id', 'recibido_en', 'id_stm32', 'origen', 'resultado', 'distancia_mm')
SELECT = 'SELECT ' + ','.join(CAMPOS) + ' FROM adquisiciones'
RANGO = ' recibido_en >= %s AND recibido_en < %s'


class ErrorOperacion(Exception):
    def __init__(self, code, message, *, persisted=False):
        super().__init__(message)
        self.code = code
        self.persisted = persisted


def fecha(valor):
    if not isinstance(valor, str) or not re.fullmatch(
        r'[0-9]{4}-[0-9]{2}-[0-9]{2}T[0-9]{2}:[0-9]{2}:[0-9]{2}Z', valor
    ):
        raise ValueError('Se requiere fecha UTC con segundos y sufijo Z')
    d = datetime.fromisoformat(valor[:-1])
    if d.year < 1000:
        raise ValueError('Fecha fuera de rango')
    return d


def rango(args):
    desde, hasta = fecha(args.get('desde')), fecha(args.get('hasta'))
    if desde > hasta:
        raise ValueError('desde debe ser anterior o igual a hasta')
    try:
        return desde, hasta + timedelta(seconds=1)
    except OverflowError as e:
        raise ValueError('Fecha final fuera de rango') from e


def fecha_utc(recibido):
    return recibido.isoformat(timespec='milliseconds') + 'Z'


def fila(row):
    i, recibido, stm, origen, resultado, mm = row
    return dict(zip(CAMPOS, (str(i) if i is not None else None, fecha_utc(recibido),
                             stm, origen, resultado, mm)))


class Gestor:
    def __init__(self, conectar, error_db, uart=None, configuracion=None):
        self.conectar = conectar
        self.error_db = error_db
        self.uart = uart
        self.configuracion = configuracion
        # Serializa el recorrido guardar -> confirmar; las consultas siguen disponibles.
        self.cambios_configuracion = Lock()

    def _estado_configuracion(self, deseada):
        aplicada, lista = self.uart.configuracion_observada() if self.uart else (None, False)
        return dict(deseada=asdict(deseada),
                    aplicada=asdict(aplicada) if aplicada is not None else None,
                    sincronizada=lista and aplicada == deseada)

    def _cambiar_configuracion(self, umbrales):
        vence = monotonic() + 7.5
        if not self.cambios_configuracion.acquire(blocking=False):
            raise ErrorOperacion('BUSY', 'Hay otro cambio de configuración en curso')
        try:
            # Primero queda durable en MariaDB. Si la placa no confirma, el cliente
            # recibe CONFIG_PENDING con persisted=True y se puede restaurar más tarde.
            self.configuracion.guardar(umbrales)
            espera = max(0, min(5, vence - monotonic()))
            if self.uart is not None and self.uart.aplicar_guardada(umbrales, espera):
                datos = self._estado_configuracion(umbrales)
                if datos['sincronizada']:
                    return dict(datos, persisted=True)
            raise ErrorOperacion(
                'CONFIG_PENDING', 'Umbrales guardados; falta confirmación de la STM32',
                persisted=True,
            )
        finally:
            self.cambios_configuracion.release()

    def estado(self):
        datos = dict(conectado=False, observado_en=None, almacenamiento_ok=False,
                     ultima_valida=None, ultimo_intento=None, semiperiodo_ms=None,
                     configuracion=None)
        deseada = None
        if self.configuracion is not None:
            try:
                deseada = self.configuracion.leer()
                datos['configuracion'] = self._estado_configuracion(deseada)
            except ErrorConfiguracion:
                pass
        if self.uart is not None:
            datos['almacenamiento_ok'] = self.uart.almacenamiento_ok
            try:
                estado, recibido = self.uart.solicitar('GET_STATUS')
            except ErrorUART:
                return datos
            datos.update(
                conectado=True, observado_en=fecha_utc(recibido),
                ultima_valida=asdict(estado.ultima_valida) if estado.ultima_valida else None,
                ultimo_intento=asdict(estado.ultimo_intento) if estado.ultimo_intento else None,
                semiperiodo_ms=estado.semiperiodo_ms,
            )
            if deseada is not None:
                datos['configuracion'] = self._estado_configuracion(deseada)
            return datos
        try:
            with closing(self.conectar()) as db, db.cursor() as c:
                c.execute('SELECT id FROM adquisiciones LIMIT 1')
            datos['almacenamiento_ok'] = True
        except self.error_db:
            pass
        return datos

    def operar(self, op, args):
        if op in ('history', 'export_history'):
            permitidos = {'desde', 'hasta'}
            if op == 'history':
                permitidos |= {'limit', 'offset', 'orden'}
            if args.keys() - permitidos:
                raise ValueError('Argumentos desconocidos')
            limites = rango(args)
            if op == 'export_history':
                return self.exportar(limites)
            limit, offset = args.get('limit', 100), args.get('offset', 0)
            if (type(limit) is not int or not 1 <= limit <= 500
                    or type(offset) is not int or not 0 <= offset <= 2**64 - 1):
                raise ValueError('limit u offset invalido')
            orden = args.get('orden', 'asc')
            if orden not in ('asc', 'desc'):
                raise ValueError('orden invalido')
            columnas = 'recibido_en DESC, id DESC' if orden == 'desc' else 'recibido_en,id'
            with closing(self.conectar()) as db, db.cursor() as c:
                c.execute(SELECT + ' WHERE' + RANGO +
                          f' ORDER BY {columnas} LIMIT %s OFFSET %s',
                          (*limites, limit + 1, offset))
                rows = c.fetchall()
            return {'items': [fila(r) for r in rows[:limit]], 'hay_mas': len(rows) > limit}

        if op == 'set_config':
            u1, u2 = args.get('u1_mm'), args.get('u2_mm')
            if (args.keys() != {'u1_mm', 'u2_mm'} or type(u1) is not int
                    or type(u2) is not int or not 20 <= u1 < u2 <= 4000):
                raise ValueError('Umbrales invalidos')
        elif op not in ('status', 'measure', 'get_config') or args:
            raise ValueError('Operacion o argumentos invalidos')
        if op == 'status':
            return self.estado()
        if op == 'measure':
            if self.uart is None:
                raise ErrorOperacion('SERIAL_OFFLINE', 'Gestor iniciado sin UART')
            try:
                registro = self.uart.solicitar('MEASURE')
            except ErrorUART as error:
                raise ErrorOperacion(error.code, str(error)) from error
            return dict(adquisicion=fila(registro), persisted=registro[0] is not None)
        if self.configuracion is None:
            raise ErrorOperacion('CONFIG_PENDING', 'Gestor iniciado sin configuración persistente')
        try:
            if op == 'set_config':
                return self._cambiar_configuracion(Umbrales(u1, u2))
            return self._estado_configuracion(self.configuracion.leer())
        except ErrorConfiguracion as error:
            raise ErrorOperacion('DB_UNAVAILABLE', str(error)) from error

    def exportar(self, limites):
        # El generador mantiene la misma transaccion hasta EOF o cierre del cliente.
        with closing(self.conectar()) as db, db.cursor() as c:
            c.execute('SET TRANSACTION ISOLATION LEVEL REPEATABLE READ')
            c.execute('START TRANSACTION WITH CONSISTENT SNAPSHOT')
            c.execute('SELECT COALESCE(MAX(id), 0) FROM adquisiciones')
            tope = c.fetchone()[0]
            yield {'format': 'csv', 'snapshot_max_id': str(tope)}
            buffer = io.StringIO(newline='')
            escritor = csv.writer(buffer)
            escritor.writerow(CAMPOS)
            yield buffer.getvalue().encode('utf-8')
            ultima = None
            while True:
                filtro = '' if ultima is None else ' AND (recibido_en > %s OR (recibido_en = %s AND id > %s))'
                params = () if ultima is None else (ultima[1], ultima[1], ultima[0])
                c.execute(SELECT + ' WHERE' + RANGO + ' AND id <= %s' + filtro +
                          ' ORDER BY recibido_en,id LIMIT 500', (*limites, tope, *params))
                rows = c.fetchall()
                if not rows:
                    break
                buffer.seek(0)
                buffer.truncate(0)
                escritor.writerows(fila(row).values() for row in rows)
                yield buffer.getvalue().encode('utf-8')
                ultima = rows[-1]


class Peticion(socketserver.StreamRequestHandler):
    timeout = 3

    def enviar(self, payload):
        dato = (json.dumps(payload, ensure_ascii=False, separators=(',', ':')) + '\n').encode()
        if len(dato) > MAX:
            raise ErrorOperacion('INTERNAL', 'Respuesta excede el limite')
        self.wfile.write(dato)

    def handle(self):
        respuesta = {'v': 1, 'request_id': None}
        iniciada = False
        try:
            dato = self.rfile.readline(MAX + 1)
            if not dato:
                return
            if len(dato) > MAX or not dato.endswith(b'\n'):
                raise ValueError('Linea incompleta o demasiado larga')
            req = json.loads(dato.decode('utf-8'))
            if not isinstance(req, dict):
                raise ValueError('Se requiere un objeto JSON')
            rid = req.get('request_id')
            if not isinstance(rid, str) or not 1 <= len(rid) <= 64:
                raise ValueError('request_id invalido')
            rid.encode('utf-8')
            respuesta['request_id'] = rid
            op, args = req.get('op'), req.get('args')
            if type(req.get('v')) is not int or req['v'] != 1 or not isinstance(op, str) or not isinstance(args, dict):
                raise ValueError('Version, operacion o args invalidos')
            gestor = self.server.gestor
            data = gestor.operar(op, args)
            if op == 'export_history':
                with closing(data):
                    cabecera = next(data)
                    self.connection.settimeout(30)
                    self.enviar(dict(respuesta, ok=True, data=cabecera))
                    iniciada = True
                    for bloque in data:
                        self.wfile.write(bloque)
            else:
                self.enviar(dict(respuesta, ok=True, data=data))
            return
        except (BrokenPipeError, ConnectionResetError, TimeoutError):
            return
        except ValueError:
            error = ErrorOperacion('INVALID_ARGUMENT', 'Solicitud o argumentos invalidos')
        except ErrorOperacion as e:
            error = e
        except self.server.gestor.error_db:
            error = ErrorOperacion('DB_UNAVAILABLE', 'MariaDB no disponible')
        except Exception:
            error = ErrorOperacion('INTERNAL', 'Error interno del gestor')
        if iniciada:
            logging.warning('Exportacion interrumpida: %s', error.code)
            return
        try:
            detalle = {'code': error.code, 'message': str(error)}
            if error.persisted:
                detalle['persisted'] = True
            self.enviar(dict(respuesta, ok=False, error=detalle))
        except OSError:
            pass


def servir(ruta, gestor):
    # El directorio debe ser privado del servicio; no reemplazar un socket existente.
    class Servidor(socketserver.ThreadingMixIn, socketserver.UnixStreamServer):
        daemon_threads = True

    modo_anterior = os.umask(0o117)
    try:
        servidor = Servidor(str(ruta), Peticion, bind_and_activate=False)
        try:
            servidor.server_bind()
        except BaseException:
            servidor.server_close()
            raise
    finally:
        os.umask(modo_anterior)
    identidad = ruta.lstat()
    with servidor:
        try:
            os.chmod(ruta, 0o660)
            servidor.gestor = gestor
            servidor.server_activate()
            logging.info('Escuchando en %s', ruta)
            servidor.serve_forever()
        finally:
            actual = ruta.lstat() if ruta.exists() else None
            if actual and stat.S_ISSOCK(actual.st_mode) and os.path.samestat(actual, identidad):
                ruta.unlink()


def leer_clave(ruta):
    clave = ruta.read_bytes().decode('utf-8').removesuffix('\n')
    if not clave or '\n' in clave or '\0' in clave:
        raise ValueError('Se requiere una clave de MariaDB en una sola línea')
    return clave


def conectar_mariadb(clave):
    import pymysql

    return pymysql.connect(
        unix_socket='/run/mysqld/mysqld.sock', user='embebidos', password=clave,
        database='obligatorio2', charset='utf8mb4', autocommit=False,
        connect_timeout=3, read_timeout=4, write_timeout=4)


def main():
    import pymysql

    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--socket', type=Path, default=Path('/run/obligatorio2/gestor.sock'))
    parser.add_argument('--puerto', help='Habilitar UART 4800/8N1, por ejemplo /dev/serial0')
    parser.add_argument('--clave-archivo', type=Path, help='Archivo de credencial de MariaDB')
    args = parser.parse_args()
    logging.basicConfig(level=logging.INFO)
    try:
        clave = (leer_clave(args.clave_archivo) if args.clave_archivo is not None
                 else getpass('Clave MariaDB de embebidos: '))
    except (OSError, ValueError):
        parser.error('No se pudo leer la credencial de MariaDB')

    def conectar():
        return conectar_mariadb(clave)

    try:
        with ExitStack() as recursos:
            uart = None
            configuracion = None
            if args.puerto:
                import serial
                if __package__:
                    from ..guardar_tramas import guardar
                else:
                    import sys
                    sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
                    from guardar_tramas import guardar

                def abrir():
                    return serial.Serial(args.puerto, baudrate=4800, bytesize=serial.EIGHTBITS,
                                         parity=serial.PARITY_NONE, stopbits=serial.STOPBITS_ONE,
                                         timeout=0.1, write_timeout=0.5, exclusive=True,
                                         xonxoff=False, rtscts=False, dsrdtr=False)

                configuracion = AlmacenConfiguracion(conectar, pymysql.MySQLError)
                uart = recursos.enter_context(
                    EnlaceUART(abrir, conectar, guardar, configuracion.leer))
            servir(args.socket, Gestor(conectar, pymysql.MySQLError, uart, configuracion))
    except KeyboardInterrupt:
        pass


if __name__ == '__main__':
    main()
