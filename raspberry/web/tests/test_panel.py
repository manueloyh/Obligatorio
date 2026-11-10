import importlib.util
import json
import pathlib
import queue
import sys
import tempfile
import threading
import time
import types
import unittest
import urllib.request
import urllib.error

path = pathlib.Path(__file__).resolve().parents[1] / 'server.py'
spec = importlib.util.spec_from_file_location('panel', path)
panel = importlib.util.module_from_spec(spec)
spec.loader.exec_module(panel)


class PanelTest(unittest.TestCase):
    def test_protocol(self):
        self.assertEqual(panel.parse_line('MEAS,12,350,P')[1]['mm'], 350)
        self.assertEqual(panel.parse_line('ERR,SENSOR,13,4,B')[1]['mm'], None)
        kind, s = panel.parse_line('STATUS,1,12,350,P,1800,13,4,B,200,600,250')
        self.assertEqual((kind, s['last_error'], s['age_ms']), ('status', 4, 1800))
        for line in ['MEAS,1,0,P', 'MEAS,1,4001,P', 'MEAS,1,100,X', 'MEAS,-1,100,P', 'MEAS,4294967296,100,P', 'ERR,SENSOR,1,0,P', 'ACK,SET_THRESH,800,200', 'STATUS,1,1,10,P,0,1,0,P,200,600,100', '[ESP] LISTO']:
            with self.subTest(line=line), self.assertRaises(ValueError):
                panel.parse_line(line)

    def test_database_persistence_mode_and_id_restart(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = pathlib.Path(tmp) / 'db.sqlite'
            store = panel.Store(path)
            store.add(1, 100, 'P', None, 'serial', panel.stamp(1000))
            store.add(1, None, 'B', 4, 'serial', panel.stamp(2000))
            store.add(2, 200, 'P', None, 'demo', panel.stamp(1500))
            reopened = panel.Store(path)
            h = reopened.history(panel.stamp(1000), panel.stamp(2000), 'serial')
            self.assertEqual((h['count'], h['total']), (2, 2))
            self.assertIsNone(h['rows'][0]['mm'])
            self.assertEqual(len({r['row_id'] for r in h['rows']}), 2)
            self.assertEqual(reopened.history(panel.stamp(1001), panel.stamp(1999), 'serial')['count'], 0)

    def test_http_demo(self):
        with tempfile.TemporaryDirectory() as tmp:
            store = panel.Store(pathlib.Path(tmp) / 'db.sqlite')
            device = panel.Device(store)
            http = panel.ThreadingHTTPServer(('127.0.0.1', 0), panel.make_handler(device, store))
            device.thread.start()
            thread = threading.Thread(target=http.serve_forever, daemon=True)
            thread.start()
            base = 'http://127.0.0.1:' + str(http.server_port)
            def req(route, data=None, origin=None):
                headers={'Content-Type':'application/json'}
                if origin: headers['Origin']=origin
                r=urllib.request.Request(base+route, headers=headers, data=None if data is None else json.dumps(data).encode())
                try:
                    with urllib.request.urlopen(r, timeout=6) as response:
                        return response.status, response.read()
                except urllib.error.HTTPError as e:
                    return e.code, e.read()
            try:
                for _ in range(50):
                    if device.snapshot()['valid']: break
                    time.sleep(.05)
                status, body = req('/api/status/refresh', {})
                self.assertEqual(status, 200)
                self.assertEqual(json.loads(body)['mode'], 'demo')
                self.assertEqual(req('/')[0], 200)
                self.assertEqual(req('/../server.py')[0], 404)
                for data in [{'u1':600,'u2':200}, {'u1':True,'u2':600}, {'u1':20.5,'u2':600}, {'u1':20,'u2':4001}]:
                    self.assertEqual(req('/api/config',data)[0], 400)
                status, body = req('/api/config', {'u1':400,'u2':800})
                self.assertEqual(status, 200)
                self.assertEqual(json.loads(body)['u1'],400)
                self.assertEqual(req('/api/config', {'u1':400,'u2':800}, 'http://evil.example')[0],403)
                self.assertEqual(req('/api/history?desde=2026-01-01')[0],400)
                self.assertEqual(req('/api/history?desde=2030-01-01T00:00:00Z&hasta=2020-01-01T00:00:00Z')[0],400)
                # Reproduce la laptop adelantada: la consulta anterior falla.
                self.assertEqual(req('/api/history?desde=2099-01-01T00:00:00Z')[0],400)
                # La ventana nueva depende solo del reloj del servidor.
                status, body = req('/api/history?seconds=120')
                self.assertEqual(status,200)
                self.assertGreater(json.loads(body)['count'],0)
                self.assertIn('server_time',json.loads(body))
                self.assertEqual(req('/api/history?seconds=0')[0],400)
                self.assertEqual(req('/api/history?seconds=120&desde=2099-01-01T00:00:00Z')[0],400)
                h=json.loads(req('/api/history')[1])
                self.assertGreaterEqual(h['total'],61)
                self.assertIn(b'fecha_utc',req('/api/export')[1])
                device.stop.set(); device.thread.join(2)
                self.assertGreaterEqual(panel.Store(store.path).history('1970','9999','demo')['total'],61)
            finally:
                device.stop.set();device.thread.join(2)
                http.shutdown();http.server_close();thread.join(2)

    def test_serial_interleaved_frames_and_ack(self):
        class FakeSerial:
            def __init__(self,*args,**kwargs): self.buffer=queue.Queue()
            def __enter__(self): return self
            def __exit__(self,*args): pass
            def write(self, data):
                if data == b'GET_STATUS\n':
                    self.buffer.put(b'MEAS,1,350,P\nSTATUS,1,1,350,P,1,1,0,P,200,600,250\n')
                elif data == b'SET_THRESH,400,800\n':
                    self.buffer.put(b'ERR,SENSOR,2,4,B\nACK,SET_THRESH,400,800\n')
            def read(self,n):
                try: return self.buffer.get(timeout=.05)
                except queue.Empty: return b''
        old=sys.modules.get('serial')
        sys.modules['serial']=types.SimpleNamespace(Serial=FakeSerial)
        try:
            with tempfile.TemporaryDirectory() as tmp:
                store=panel.Store(pathlib.Path(tmp)/'db.sqlite')
                device=panel.Device(store,'fake')
                device.thread.start()
                try:
                    s=device.request('status')
                    self.assertEqual(s['mm'],350)
                    device.request('config',400,800)
                    h=store.history('1970','9999','serial')
                    self.assertTrue(any(r['error']==4 for r in h['rows']))
                    self.assertTrue(any(r['mm']==350 for r in h['rows']))
                    with store.connect() as db:
                        self.assertEqual(db.execute('select u1,u2 from configurations').fetchone(),(400,800))
                finally:
                    device.stop.set();device.thread.join(2)
        finally:
            if old is None: del sys.modules['serial']
            else: sys.modules['serial']=old

    def test_serial_without_response_does_not_confirm_or_switch_mode(self):
        class SilentSerial:
            def __init__(self,*args,**kwargs): pass
            def __enter__(self): return self
            def __exit__(self,*args): pass
            def write(self,data): pass
            def read(self,n):
                time.sleep(.02)
                return b''
        old=sys.modules.get('serial')
        sys.modules['serial']=types.SimpleNamespace(Serial=SilentSerial)
        try:
            with tempfile.TemporaryDirectory() as tmp:
                store=panel.Store(pathlib.Path(tmp)/'db.sqlite')
                device=panel.Device(store,'silent')
                device.thread.start()
                try:
                    with self.assertRaises(RuntimeError):
                        device.request('config',400,800)
                    snapshot=device.snapshot()
                    self.assertEqual(snapshot['mode'],'serial')
                    self.assertFalse(snapshot['confirmed'])
                    self.assertFalse(snapshot['connected'])
                    with store.connect() as db:
                        self.assertEqual(db.execute('select count(*) from configurations').fetchone()[0],0)
                finally:
                    device.stop.set();device.thread.join(2)
        finally:
            if old is None: del sys.modules['serial']
            else: sys.modules['serial']=old


if __name__ == '__main__': unittest.main(verbosity=2)
