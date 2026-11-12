"""Pruebas de la web nueva; la demo y el socket doble no validan hardware."""
import io
import json
import pathlib
import tempfile
import threading
import unittest
import urllib.error
import urllib.request
from unittest.mock import patch

from web_demo import DemoService, ServiceError
from web_gateway import ManagerClient, ThreadingHTTPServer, history_args, make_handler


class WebTest(unittest.TestCase):
    def setUp(self):
        self.tmp=tempfile.TemporaryDirectory()
        self.path=pathlib.Path(self.tmp.name)/'demo.sqlite3'
        self.demo=DemoService(self.path)
        self.http=ThreadingHTTPServer(('127.0.0.1',0),make_handler(self.demo))
        self.thread=threading.Thread(target=self.http.serve_forever,daemon=True)
        self.thread.start()
        self.base='http://127.0.0.1:'+str(self.http.server_port)

    def tearDown(self):
        self.http.shutdown(); self.http.server_close(); self.thread.join(2)
        self.tmp.cleanup()

    def request(self,path,body=None,method='GET',headers=None):
        h={'Content-Type':'application/json'}
        h.update(headers or {})
        req=urllib.request.Request(self.base+path,data=None if body is None else json.dumps(body).encode(),method=method,headers=h)
        try:
            with urllib.request.urlopen(req,timeout=4) as r: return r.status,r.headers,r.read()
        except urllib.error.HTTPError as e: return e.code,e.headers,e.read()

    def test_static_and_no_path_traversal(self):
        for path in ['/','/app.js','/model.mjs','/style.css','/tokens.css','/base.css']:
            self.assertEqual(self.request(path)[0],200,path)
        self.assertEqual(self.request('/../server.py')[0],404)

    def test_status_is_not_a_measurement(self):
        before=self.demo.sequence
        data=json.loads(self.request('/api/v1/status')[2])
        self.assertEqual(data['mode'],'demo')
        self.assertEqual(self.demo.sequence,before)
        self.assertTrue(data['data']['configuracion']['sincronizada'])

    def test_new_measurement_and_sensor_error_preserve_valid(self):
        first=json.loads(self.request('/api/v1/measure',{},'POST')[2])['data']
        self.assertEqual(first['adquisicion']['origen'],'W')
        self.assertTrue(first['persisted'])
        self.demo.scenario='sensor'
        second=json.loads(self.request('/api/v1/measure',{},'POST')[2])['data']
        self.assertIsNone(second['adquisicion']['distancia_mm'])
        self.assertEqual(second['adquisicion']['resultado'],4)
        s=self.demo.status()
        self.assertEqual(s['ultima_valida']['id_stm32'],first['adquisicion']['id_stm32'])
        self.assertNotEqual(s['ultimo_intento']['id_stm32'],first['adquisicion']['id_stm32'])

    def test_config_pending_is_persisted_and_survives_demo_restart(self):
        self.demo.scenario='offline'
        code,_,body=self.request('/api/v1/config',{'u1_mm':400,'u2_mm':800},'PUT')
        self.assertEqual(code,409)
        self.assertTrue(json.loads(body)['error']['persisted'])
        self.assertFalse(self.demo.config()['sincronizada'])
        self.assertEqual(self.demo.config()['aplicada'],{'u1_mm':200,'u2_mm':600})
        restarted=DemoService(self.path)
        self.assertEqual(restarted.desired(),{'u1_mm':400,'u2_mm':800})

    def test_threshold_validation(self):
        for a,b in [(True,600),(20.5,600),(600,200),(19,600),(200,4001)]:
            self.assertEqual(self.request('/api/v1/config',{'u1_mm':a,'u2_mm':b},'PUT')[0],400)
        self.assertEqual(self.demo.desired(),{'u1_mm':200,'u2_mm':600})

    def test_offline_and_database_are_separate(self):
        self.demo.scenario='offline'
        self.assertEqual(self.request('/api/v1/measure',{},'POST')[0],503)
        s=json.loads(self.request('/api/v1/status')[2])['data']
        self.assertFalse(s['conectado']); self.assertTrue(s['almacenamiento_ok'])
        self.demo.scenario='database'
        result=json.loads(self.request('/api/v1/measure',{},'POST')[2])['data']
        self.assertFalse(result['persisted']); self.assertIsNone(result['adquisicion']['id'])

    def test_seconds_pagination_and_csv_not_limited_to_10000(self):
        # Un segundo final incluye milisegundos; los IDs se entregan como texto.
        with self.demo.connect() as db:
            db.execute('DELETE FROM muestras')
            db.executemany('INSERT INTO muestras(recibido_en,id_stm32,origen,resultado,distancia_mm) VALUES (?,?,?,?,?)', [('2026-11-05T18:00:00.999Z',n,'P',0,350) for n in range(10005)])
        query='desde=2026-11-05T18:00:00Z&hasta=2026-11-05T18:00:00Z'
        data=json.loads(self.request('/api/v1/history?'+query+'&limit=100&offset=100')[2])['data']
        self.assertEqual(len(data['items']),100); self.assertTrue(data['hay_mas'])
        self.assertIsInstance(data['items'][0]['id'],str)
        ids = []
        for offset in (0, 100):
            path = f'/api/v1/history?{query}&limit=100&offset={offset}&orden=desc'
            page = json.loads(self.request(path)[2])['data']
            ids.extend(int(row['id']) for row in page['items'])
        self.assertEqual(ids, list(range(10005, 9805, -1)))
        self.assertEqual(self.request('/api/v1/history?' + query + '&orden=desc&orden=asc')[0], 400)
        code,headers,csv=self.request('/api/v1/history.csv?'+query)
        self.assertEqual(code,200); self.assertIn('attachment',headers['Content-Disposition'])
        self.assertEqual(len(csv.splitlines()),10006)
        self.assertTrue(csv.splitlines()[1].startswith(b'1,'))

    def test_invalid_ranges_and_origin(self):
        self.assertEqual(self.request('/api/v1/history?desde=2026-02-30T00:00:00Z&hasta=2026-03-01T00:00:00Z')[0],400)
        self.assertEqual(self.request('/api/v1/history?desde=2027-01-01T00:00:00Z&hasta=2026-01-01T00:00:00Z')[0],400)
        self.assertEqual(self.request('/api/v1/measure',{},'POST',{'Origin':'http://otro-sitio.invalid'})[0],403)

    def test_manager_no_fallback_when_socket_unavailable(self):
        client=ManagerClient('/definitivamente-no-existe/gestor.sock')
        with self.assertRaises(ServiceError): client.call('status',{})
        self.assertEqual(client.mode,'gestor')

    def test_socket_request_id_and_stream_export(self):
        class FakeSocket:
            def __init__(self,*args): pass
            def settimeout(self,value): self.timeout=value
            def connect(self,path): self.path=path
            def sendall(self,payload): self.request=json.loads(payload)
            def makefile(self,mode):
                data={'format':'csv','snapshot_max_id':'1'} if self.request['op']=='export_history' else {'conectado':True}
                return io.BytesIO(json.dumps({'v':1,'request_id':self.request['request_id'],'ok':True,'data':data}).encode()+b'\n'+(b'id,distancia_mm\n1,350\n' if self.request['op']=='export_history' else b''))
            def close(self): pass
        with patch('web_gateway.socket.socket',FakeSocket), patch('web_gateway.socket.AF_UNIX',1,create=True):
            client=ManagerClient('/run/obligatorio2/gestor.sock')
            self.assertTrue(client.call('status',{})['conectado'])
            self.assertEqual(b''.join(client.export({'desde':'x','hasta':'y'})),b'id,distancia_mm\n1,350\n')

    def test_history_parameters_do_not_accept_duplicate_or_huge_limits(self):
        for params in [{'desde':['2026-11-05T00:00:00Z']*2,'hasta':['2026-11-05T00:00:00Z']}, {'desde':['2026-11-05T00:00:00Z'],'hasta':['2026-11-05T00:00:00Z'],'limit':['501']}]:
            with self.assertRaises(ServiceError): history_args(params)


if __name__=='__main__': unittest.main()
