"""Pruebas del protocolo con sockets conectados y MariaDB simulada."""
from datetime import datetime
import json
from pathlib import Path
import socket
import sys
from threading import Thread
from types import SimpleNamespace
import unittest
from unittest.mock import MagicMock

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'raspberry/servicio'))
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
