"""Pruebas del protocolo con sockets conectados y MariaDB simulada."""
from datetime import datetime
import json
from pathlib import Path
import socket
import sys
from tempfile import TemporaryDirectory
from threading import Thread
from types import SimpleNamespace
import unittest
from unittest.mock import MagicMock, patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'raspberry/servicio'))
from configuracion import AlmacenConfiguracion
import gestor as gestor_module
from gestor import Gestor, Peticion


class DBError(Exception):
    pass


class GestorTest(unittest.TestCase):
    def setUp(self):
        self.db = MagicMock()
        self.c = self.db.cursor.return_value.__enter__.return_value
        self.conectar = MagicMock(return_value=self.db)
        self.gestor = Gestor(self.conectar, DBError)
        self.args = dict(desde='2026-11-04T18:00:00Z', hasta='2026-11-04T18:00:00Z')
        self.row = (9007199254740993, datetime(2026, 11, 4, 18, 0, 0, 999000), 13, 'B', 4, None)

    def pedir(self, op='history', args=None, raw=None):
        cliente, servidor = socket.socketpair()
        with cliente, servidor:
            hilo = Thread(target=Peticion,
                          args=(servidor, None, SimpleNamespace(gestor=self.gestor)))
            hilo.start()
            req = dict(v=1, request_id='web-1', op=op, args=self.args if args is None else args)
            cliente.sendall(raw if raw is not None else (json.dumps(req) + '\n').encode())
            cliente.shutdown(socket.SHUT_WR)
            with cliente.makefile('rb') as lector:
                respuesta = json.loads(lector.readline())
            hilo.join(5)
            self.assertFalse(hilo.is_alive())
        return respuesta

    def test_historial_socket_y_limite_inclusivo(self):
        self.c.fetchall.return_value = [self.row, self.row]
        res = self.pedir(args={**self.args, 'limit': 1, 'offset': 5})
        self.assertEqual(res['request_id'], 'web-1')
        self.assertEqual(res['data']['items'][0]['id'], '9007199254740993')
        self.assertEqual(res['data']['items'][0]['recibido_en'], '2026-11-04T18:00:00.999Z')
        self.assertIsNone(res['data']['items'][0]['distancia_mm'])
        self.assertTrue(res['data']['hay_mas'])
        sql, params = self.c.execute.call_args.args
        self.assertIn('recibido_en < %s', sql)
        self.assertEqual(params, (datetime(2026, 11, 4, 18), datetime(2026, 11, 4, 18, 0, 1), 2, 5))
        self.db.close.assert_called_once()

    def test_orden_descendente_se_aplica_antes_del_offset(self):
        self.c.fetchall.return_value = [self.row]
        res = self.pedir(args={**self.args, 'limit': 1, 'offset': 100, 'orden': 'desc'})
        self.assertTrue(res['ok'])
        sql, params = self.c.execute.call_args.args
        self.assertIn('ORDER BY recibido_en DESC, id DESC LIMIT %s OFFSET %s', sql)
        self.assertEqual(params[-2:], (2, 100))
        self.assertEqual(self.pedir(args={**self.args, 'orden': 'otro'})['error']['code'],
                         'INVALID_ARGUMENT')

    def test_configuracion_persistida_sin_uart_se_informa_pendiente(self):
        self.gestor.configuracion = AlmacenConfiguracion(self.conectar, DBError)
        res = self.pedir(op='set_config', args={'u1_mm': 400, 'u2_mm': 800})
        self.assertEqual(res['error']['code'], 'CONFIG_PENDING')
        self.assertTrue(res['error']['persisted'])
        sql, params = self.c.execute.call_args.args
        self.assertIn('INSERT INTO configuracion', sql)
        self.assertEqual(params, (400, 800))
        self.db.commit.assert_called_once()
        self.c.fetchone.return_value = (400, 800)
        res = self.pedir(op='get_config', args={})
        self.assertEqual(res['data'], dict(deseada={'u1_mm': 400, 'u2_mm': 800},
                                          aplicada=None, sincronizada=False))

    def test_commit_de_configuracion_fallido_no_se_informa_como_guardado(self):
        self.gestor.configuracion = AlmacenConfiguracion(self.conectar, DBError)
        self.db.commit.side_effect = DBError('detalle privado')
        res = self.pedir(op='set_config', args={'u1_mm': 400, 'u2_mm': 800})
        self.assertEqual(res['error']['code'], 'DB_UNAVAILABLE')
        self.assertNotIn('persisted', res['error'])
        self.assertNotIn('detalle privado', str(res))

    def test_clave_por_archivo_no_abre_prompt_interactivo(self):
        conectar = MagicMock()
        pymysql = SimpleNamespace(MySQLError=DBError, connect=conectar)
        with TemporaryDirectory() as temp:
            credencial = Path(temp) / 'mariadb-password'
            credencial.write_bytes(' clave de prueba ñ \n'.encode('utf-8'))
            with patch.dict(sys.modules, pymysql=pymysql), \
                    patch.object(sys, 'argv', ['gestor', '--clave-archivo', str(credencial)]), \
                    patch.object(gestor_module, 'getpass', side_effect=AssertionError), \
                    patch.object(gestor_module, 'servir',
                                 side_effect=lambda ruta, gestor: gestor.conectar()):
                gestor_module.main()
            self.assertEqual(conectar.call_args.kwargs['password'], ' clave de prueba ñ ')

    def test_archivo_de_clave_invalido_se_rechaza(self):
        with TemporaryDirectory() as temp:
            credencial = Path(temp) / 'mariadb-password'
            for datos in (b'', b'\n', b'dos\nlineas\n', b'clave\0'):
                credencial.write_bytes(datos)
                with self.assertRaises(ValueError):
                    gestor_module.leer_clave(credencial)

    def test_rechazos_sin_acceder_a_base(self):
        for raw in (b'[]\n', b'{', b'X'*65536 + b'\n'):
            self.assertEqual(self.pedir(raw=raw)['error']['code'], 'INVALID_ARGUMENT')
        for args in ({**self.args, 'limit': True}, {**self.args, 'offset': -1},
                     {**self.args, 'hasta': '2026-11-04T17:00:00Z'}):
            self.assertEqual(self.pedir(args=args)['error']['code'], 'INVALID_ARGUMENT')
        self.conectar.assert_not_called()

    def test_estado_offline_y_error_db_sin_detalles(self):
        self.conectar.side_effect = DBError('detalle privado')
        res = self.pedir(op='status', args={})
        self.assertFalse(res['data']['conectado'])
        self.assertFalse(res['data']['almacenamiento_ok'])
        res = self.pedir()
        self.assertEqual(res['error']['code'], 'DB_UNAVAILABLE')
        self.assertNotIn('detalle privado', str(res))
        self.assertEqual(self.pedir(op='measure', args={})['error']['code'], 'SERIAL_OFFLINE')

    def test_exportacion_usa_snapshot_y_clave_compuesta(self):
        self.c.fetchone.return_value = (self.row[0],)
        self.c.fetchall.side_effect = [[self.row], []]
        cabecera, columnas, datos = list(self.gestor.operar('export_history', self.args))
        self.assertEqual(cabecera['snapshot_max_id'], str(self.row[0]))
        self.assertIn(b'distancia_mm', columnas)
        self.assertTrue(datos.endswith(b',B,4,\r\n'))
        sql, params = self.c.execute.call_args.args
        self.assertIn('id <= %s', sql)
        self.assertIn('recibido_en = %s AND id > %s', sql)
        self.assertEqual(params[-3:], (self.row[1], self.row[1], self.row[0]))
        self.db.close.assert_called_once()
