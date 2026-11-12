"""HTTP local para el contrato v1. En modo gestor no posee UART ni base.

La Raspberry ejecuta este proceso y un gestor separado por socket Unix.
La demo usa un archivo separado y nunca sustituye un gestor inaccesible.
"""
import argparse
import json
import logging
import re
import socket
import uuid
from datetime import datetime, timezone
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import parse_qs, urlsplit

from web_demo import DemoService, ServiceError, utc_now

ROOT = Path(__file__).resolve().parent
HTTP_CODES = {"INVALID_ARGUMENT":400,"CONFIG_PENDING":409,"DEVICE_RESTARTED":409,
              "BUSY":503,"SERIAL_OFFLINE":503,"DB_UNAVAILABLE":503,"TIMEOUT":504,"INTERNAL":500}
MAX_JSON = 65536


class ManagerClient:
    mode = "gestor"

    def __init__(self, path):
        self.path = str(path)

    def request(self, op, args, timeout=8):
        if not hasattr(socket,"AF_UNIX"):
            raise ServiceError("INTERNAL","El modo gestor requiere sockets Unix en la Raspberry.")
        client = socket.socket(socket.AF_UNIX,socket.SOCK_STREAM)
        client.settimeout(timeout)
        request_id = uuid.uuid4().hex
        stream = None
        # En éxito, call/export toman la responsabilidad de cerrar ambos objetos.
        keep_open = False
        try:
            client.connect(self.path)
            payload = {"v": 1, "request_id": request_id, "op": op, "args": args}
            client.sendall(json.dumps(payload,separators=(",",":")).encode("utf-8")+b"\n")
            stream = client.makefile("rb")
            line = stream.readline(MAX_JSON+1)
            if len(line) > MAX_JSON or not line.endswith(b"\n"):
                raise ValueError("Encuadre inválido")
            reply = json.loads(line)
            if (
                not isinstance(reply, dict)
                or reply.get("request_id") != request_id
                or reply.get("v") != 1
                or type(reply.get("ok")) is not bool
            ):
                raise ValueError("Sobre inválido")
            if not reply["ok"]:
                error = reply.get("error",{})
                code = error.get("code")
                if code not in HTTP_CODES: raise ValueError("Error inválido")
                raise ServiceError(code,str(error.get("message","La operación no pudo completarse.")),**({"persisted":True} if error.get("persisted") is True else {}))
            data=reply.get("data")
            if not isinstance(data,dict): raise ValueError("Datos inválidos")
            keep_open=True
            return client,stream,data
        except ServiceError:
            raise
        except socket.timeout:
            raise ServiceError("TIMEOUT","El gestor no respondió a tiempo. No se reenvió la operación.")
        except (OSError,ValueError,UnicodeError):
            raise ServiceError("INTERNAL","No se pudo consultar el gestor local. Revisá el servicio de la Raspberry.")
        finally:
            if not keep_open:
                if stream is not None: stream.close()
                client.close()

    def call(self, op, args):
        client, stream, data = self.request(op, args)
        try:
            return data
        finally:
            stream.close()
            client.close()

    def export(self, args):
        client,stream,data = self.request("export_history",args,timeout=30)
        if data.get("format")!="csv":
            stream.close(); client.close()
            raise ServiceError("INTERNAL","El gestor no confirmó una exportación CSV.")
        def chunks():
            try:
                while True:
                    # Reusar el lector: el primer bloque CSV puede estar ya en su buffer.
                    chunk = stream.read1(32768)
                    if not chunk:
                        break
                    yield chunk
            finally: stream.close(); client.close()
        return chunks()


def history_args(query, pagination=True):
    args = {}
    for key in ("desde","hasta"):
        values = query.get(key,[])
        if len(values)!=1 or not re.fullmatch(r"\d{4}-\d{2}-\d{2}T\d{2}:\d{2}:\d{2}Z",values[0]):
            raise ServiceError("INVALID_ARGUMENT","Indicá desde y hasta con precisión de segundos y zona UTC.")
        try: datetime.fromisoformat(values[0].replace("Z","+00:00"))
        except ValueError: raise ServiceError("INVALID_ARGUMENT","La fecha indicada no existe.")
        args[key]=values[0]
    if args["desde"]>args["hasta"]: raise ServiceError("INVALID_ARGUMENT","Desde debe ser anterior o igual a hasta.")
    if pagination:
        if "orden" in query:
            orden = query["orden"]
            if len(orden) != 1 or orden[0] not in ("asc", "desc"):
                raise ServiceError("INVALID_ARGUMENT", "Orden de historial inválido.")
            args["orden"] = orden[0]
        for key,default,low,high in (("limit","100",1,500),("offset","0",0,2147483647)):
            values = query.get(key,[default])
            if len(values)!=1 or not re.fullmatch(r"[0-9]{1,10}",values[0]): raise ServiceError("INVALID_ARGUMENT","Paginación inválida.")
            value=int(values[0])
            if not low<=value<=high: raise ServiceError("INVALID_ARGUMENT","Paginación fuera de límites.")
            args[key]=value
    return args


def make_handler(service):
    class Handler(BaseHTTPRequestHandler):
        # HTTP/1.0 cierra una descarga incompleta sin fingir un JSON de éxito.
        def log_message(self, fmt, *args): pass

        def respond(self, data, status=200, mime="application/json; charset=utf-8"):
            body=json.dumps(data,ensure_ascii=False).encode("utf-8") if isinstance(data,dict) else data
            self.send_response(status)
            self.send_header("Content-Type",mime)
            self.send_header("Content-Length",str(len(body)))
            self.send_header("Cache-Control","no-store")
            self.send_header("X-Content-Type-Options","nosniff")
            self.end_headers(); self.wfile.write(body)

        def success(self, data): return self.respond({"ok":True,"data":data,"mode":service.mode,"server_time":utc_now()})

        def failure(self, error):
            return self.respond({"ok":False,"error":dict(code=error.code,message=error.message,**error.details)},HTTP_CODES.get(error.code,500))

        def do_GET(self):
            try:
                url=urlsplit(self.path); query=parse_qs(url.query,keep_blank_values=True)
                if url.path=="/api/v1/status": return self.success(service.call("status",{}))
                if url.path=="/api/v1/config": return self.success(service.call("get_config",{}))
                if url.path=="/api/v1/history": return self.success(service.call("history",history_args(query)))
                if url.path=="/api/v1/history.csv":
                    chunks=service.export(history_args(query,False))
                    self.send_response(200)
                    self.send_header("Content-Type","text/csv; charset=utf-8")
                    self.send_header("Content-Disposition",'attachment; filename="mediciones.csv"')
                    self.send_header("Cache-Control","no-store")
                    self.send_header("X-Content-Type-Options","nosniff")
                    self.end_headers()
                    try:
                        for chunk in chunks: self.wfile.write(chunk)
                    except (OSError,ValueError): logging.exception("Exportación interrumpida")
                    finally:
                        if hasattr(chunks,"close"): chunks.close()
                    return
                files={"/":("index.html","text/html"),"/app.js":("app.js","text/javascript"),"/model.mjs":("model.mjs","text/javascript"),"/style.css":("style.css","text/css"),"/tokens.css":("tokens.css","text/css"),"/base.css":("base.css","text/css")}
                if url.path in files:
                    name,mime=files[url.path]
                    return self.respond((ROOT/"web"/name).read_bytes(),mime=mime+"; charset=utf-8")
                return self.respond({"ok":False,"error":{"code":"NOT_FOUND","message":"Ruta no encontrada."}},404)
            except ServiceError as exc: self.failure(exc)
            except (BrokenPipeError,ConnectionResetError): pass
            except Exception:
                logging.exception("Fallo HTTP")
                self.failure(ServiceError("INTERNAL","No se pudo completar la consulta."))

        def mutate(self, method):
            try:
                origin=self.headers.get("Origin")
                if origin and urlsplit(origin).netloc!=self.headers.get("Host"):
                    return self.respond({"ok":False,"error":{"code":"INVALID_ARGUMENT","message":"Origen no permitido."}},403)
                if self.headers.get("Content-Type","").split(";")[0]!="application/json":
                    return self.respond({"ok":False,"error":{"code":"INVALID_ARGUMENT","message":"Se requiere JSON."}},415)
                length=int(self.headers.get("Content-Length","0"))
                if not 0<length<=2048: raise ServiceError("INVALID_ARGUMENT","Cuerpo de solicitud inválido.")
                body=json.loads(self.rfile.read(length))
                if not isinstance(body,dict): raise ServiceError("INVALID_ARGUMENT","Se requiere un objeto JSON.")
                route=urlsplit(self.path).path
                if method=="POST" and route=="/api/v1/measure" and not body:
                    return self.success(service.call("measure",{}))
                if method=="PUT" and route=="/api/v1/config":
                    a,b=body.get("u1_mm"),body.get("u2_mm")
                    if set(body)!={"u1_mm","u2_mm"} or type(a) is not int or type(b) is not int or not 20<=a<b<=4000:
                        raise ServiceError("INVALID_ARGUMENT","Usá enteros: 20 ≤ U1 < U2 ≤ 4000 mm.")
                    return self.success(service.call("set_config",body))
                if method=="POST" and route=="/api/demo/scenario" and isinstance(service,DemoService):
                    value=body.get("scenario")
                    if value not in ("normal","sensor","offline","pending","database"): raise ServiceError("INVALID_ARGUMENT","Caso de prueba inválido.")
                    with service.lock:
                        service.scenario=value
                        if value=="normal": service.applied=service.desired()
                        if value in ("normal","sensor"): service.call("measure",{})
                    return self.success(service.call("status",{}))
                raise ServiceError("INVALID_ARGUMENT","Operación o cuerpo no admitidos.")
            except ServiceError as exc: self.failure(exc)
            except (ValueError,UnicodeError): self.failure(ServiceError("INVALID_ARGUMENT","JSON inválido."))
            except (BrokenPipeError,ConnectionResetError): pass
            except Exception:
                logging.exception("Fallo HTTP")
                self.failure(ServiceError("INTERNAL","No se pudo completar la operación."))

        def do_POST(self): self.mutate("POST")
        def do_PUT(self): self.mutate("PUT")
    return Handler


def main():
    parser=argparse.ArgumentParser(description="Panel del obligatorio 2: demo explícita o conexión al gestor local.")
    parser.add_argument("--mode",choices=("demo","gestor"),default="demo")
    parser.add_argument("--socket",default="/run/obligatorio2/gestor.sock")
    parser.add_argument("--host",default="127.0.0.1")
    parser.add_argument("--port",type=int,default=8080)
    parser.add_argument("--demo-db",default=str(ROOT/"data"/"demo-v2.sqlite3"))
    args=parser.parse_args()
    if args.mode=="demo":
        Path(args.demo_db).parent.mkdir(parents=True,exist_ok=True)
        service=DemoService(args.demo_db)
    else: service=ManagerClient(args.socket)
    http=ThreadingHTTPServer((args.host,args.port),make_handler(service))
    print("Panel: http://{}:{} | modo {}".format(args.host,http.server_port,args.mode),flush=True)
    try: http.serve_forever()
    except KeyboardInterrupt: pass
    finally: http.server_close()


if __name__=="__main__": main()
