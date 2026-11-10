"""HTTP → socket → gestor con MariaDB simulada; AF_UNIX en Linux."""
from contextlib import ExitStack
from datetime import datetime
import json
from pathlib import Path
import socket
import sys
from tempfile import TemporaryDirectory
from threading import Thread
from urllib.error import HTTPError
from urllib.request import Request, urlopen
import unittest
from types import SimpleNamespace
from unittest.mock import MagicMock, patch

import socketserver
from http.server import ThreadingHTTPServer

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / 'raspberry/servicio'), str(ROOT / 'raspberry/web')]
from gestor import Gestor, Peticion
import web_gateway
from web_gateway import ManagerClient, make_handler


class DBError(Exception):
    pass


class IntegracionTest(unittest.TestCase):
    def test_estado_historial_csv_y_medicion_desconectada(self):
        db = MagicMock()
        cursor = db.cursor.return_value.__enter__.return_value
        row = (25, datetime(2026, 11, 4, 18), 14, 'P', 0, 360)
        cursor.fetchone.return_value = (25,)
        cursor.fetchall.side_effect = [[row], [row], []]

        with TemporaryDirectory(prefix='ob2-') as temp, ExitStack() as stack:
            ruta = str(Path(temp) / 'g.sock')
            if hasattr(socketserver, 'UnixStreamServer'):
                gestor = stack.enter_context(socketserver.UnixStreamServer(ruta, Peticion))
            else:
                # Windows con Python sin AF_UNIX: adaptar solamente el transporte.
                gestor = stack.enter_context(socketserver.TCPServer(('127.0.0.1', 0), Peticion))

                class Adaptador:
                    def __init__(self, *_):
                        self.sock = socket.socket()

                    def connect(self, ruta):
                        self.sock.connect(gestor.server_address)

                    def __getattr__(self, nombre):
                        return getattr(self.sock, nombre)

                stack.enter_context(patch.object(web_gateway, 'socket', SimpleNamespace(
                    AF_UNIX=0, SOCK_STREAM=socket.SOCK_STREAM, timeout=socket.timeout,
                    socket=Adaptador)))
            gestor.gestor = Gestor(lambda: db, DBError)
            web = stack.enter_context(ThreadingHTTPServer(
                ('127.0.0.1', 0), make_handler(ManagerClient(ruta))))
            for server in (gestor, web):
                thread = Thread(target=server.serve_forever, daemon=True)
                thread.start()
                stack.callback(thread.join, 5)
                stack.callback(server.shutdown)
            base = f'http://127.0.0.1:{web.server_port}/api/v1'
            query = '?desde=2026-11-04T18:00:00Z&hasta=2026-11-04T18:00:00Z'
            with urlopen(base + '/status', timeout=5) as respuesta:
                estado = json.load(respuesta)
            self.assertEqual(estado['mode'], 'gestor')
            self.assertFalse(estado['data']['conectado'])
            self.assertTrue(estado['data']['almacenamiento_ok'])
            with urlopen(base + '/history' + query, timeout=5) as respuesta:
                items = json.load(respuesta)['data']['items']
            self.assertEqual([(i['id'], i['distancia_mm']) for i in items], [('25', 360)])
            with urlopen(base + '/history.csv' + query, timeout=5) as respuesta:
                self.assertEqual(respuesta.headers.get_content_type(), 'text/csv')
                self.assertIn(b'25,2026-11-04T18:00:00.000Z,14,P,0,360', respuesta.read())
            req = Request(base + '/measure', data=b'{}',
                          headers={'Content-Type': 'application/json'}, method='POST')
            with self.assertRaises(HTTPError) as fallo:
                urlopen(req, timeout=5)
            with fallo.exception as respuesta:
                self.assertEqual(respuesta.code, 503)
                self.assertEqual(json.load(respuesta)['error']['code'], 'SERIAL_OFFLINE')
