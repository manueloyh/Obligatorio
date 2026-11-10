"""Entrada de la web y compatibilidad del prototipo de octubre.

main() inicia web_gateway, sin acceder directamente a UART o MariaDB.
Store, Device y make_handler se conservan para los bancos heredados;
su implementación no participa del arranque nuevo.
"""
import argparse
import csv
import io
import json
import math
import queue
import random
import sqlite3
import threading
import time
from contextlib import contextmanager
from datetime import datetime, timezone
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import parse_qs, urlsplit

ROOT = Path(__file__).resolve().parent


def stamp(seconds=None):
    return datetime.fromtimestamp(time.time() if seconds is None else seconds, timezone.utc).isoformat(timespec="milliseconds")


class Store:
    def __init__(self, path):
        self.path = str(path)
        with self.connect() as db:
            db.execute("PRAGMA journal_mode=WAL")
            db.execute("CREATE TABLE IF NOT EXISTS readings (row_id INTEGER PRIMARY KEY, received_at TEXT NOT NULL, device_id INTEGER, mm INTEGER, origin TEXT, error INTEGER, mode TEXT NOT NULL)")
            db.execute("CREATE INDEX IF NOT EXISTS readings_time ON readings(received_at)")
            db.execute("CREATE TABLE IF NOT EXISTS configurations (id INTEGER PRIMARY KEY, received_at TEXT NOT NULL, u1 INTEGER, u2 INTEGER, mode TEXT)")

    @contextmanager
    def connect(self):
        db = sqlite3.connect(self.path, timeout=5)
        try:
            with db:
                yield db
        finally:
            db.close()

    def add(self, device_id, mm, origin, error, mode, when=None):
        with self.connect() as db:
            db.execute("INSERT INTO readings(received_at,device_id,mm,origin,error,mode) VALUES(?,?,?,?,?,?)", (when or stamp(), device_id, mm, origin, error, mode))

    def config(self, u1, u2, mode):
        with self.connect() as db:
            db.execute("INSERT INTO configurations(received_at,u1,u2,mode) VALUES(?,?,?,?)", (stamp(), u1, u2, mode))

    def history(self, since, until, mode, limit=500):
        with self.connect() as db:
            db.row_factory = sqlite3.Row
            args = (since, until, mode)
            count = db.execute("SELECT count(*) FROM readings WHERE received_at>=? AND received_at<=? AND mode=?", args).fetchone()[0]
            rows = db.execute("SELECT * FROM readings WHERE received_at>=? AND received_at<=? AND mode=? ORDER BY received_at DESC,row_id DESC LIMIT ?", args + (limit,)).fetchall()
            total = db.execute("SELECT count(*) FROM readings WHERE mode=?", (mode,)).fetchone()[0]
        return {"rows": [dict(r) for r in rows], "count": count, "total": total, "limit": limit}


def uint(text, maximum=4294967295):
    if not text.isascii() or not text.isdigit() or len(text) > 10:
        raise ValueError("Numero serial invalido")
    value = int(text)
    if value > maximum:
        raise ValueError("Numero serial fuera de rango")
    return value


def parse_line(line):
    p = line.split(",")
    if p[0] == "MEAS" and len(p) == 4 and p[3] in ("P", "B"):
        n, mm = uint(p[1]), uint(p[2], 4000)
        if mm < 20:
            raise ValueError("Distancia invalida")
        return "measurement", {"id": n, "mm": mm, "origin": p[3], "error": None}
    if p[:2] == ["ERR", "SENSOR"] and len(p) == 5 and p[4] in ("P", "B"):
        code = uint(p[3], 8)
        if code == 0:
            raise ValueError("Codigo de error invalido")
        return "measurement", {"id": uint(p[2]), "mm": None, "origin": p[4], "error": code}
    if p[0] == "STATUS" and len(p) == 12:
        valid = uint(p[1], 1)
        result = None if p[7] == "N" else uint(p[7], 8)
        u1, u2 = uint(p[9]), uint(p[10])
        if not 20 <= u1 < u2 <= 4000 or p[4] not in ("P", "B", "-") or p[8] not in ("P", "B", "-"):
            raise ValueError("Estado invalido")
        half = uint(p[11])
        if half not in (0, 100, 250, 1000):
            raise ValueError("Semiperiodo invalido")
        mm = uint(p[3], 4000)
        if valid and (mm < 20 or p[4] == "-"):
            raise ValueError("Medida de estado invalida")
        return "status", {"valid": bool(valid), "valid_id": uint(p[2]), "mm": mm if valid else None,
                          "valid_origin": p[4], "age_ms": uint(p[5]), "last_id": uint(p[6]),
                          "last_error": result, "last_origin": p[8], "u1": u1, "u2": u2, "half_ms": half}
    if p[:2] == ["ACK", "SET_THRESH"] and len(p) == 4:
        u1, u2 = uint(p[2]), uint(p[3])
        if not 20 <= u1 < u2 <= 4000:
            raise ValueError("ACK invalido")
        return "ack", {"u1": u1, "u2": u2}
    if len(p) == 2 and p[0] == "ERR" and p[1] in ("COMMAND", "THRESH", "EVENT_QUEUE", "LINE_LONG", "CHAR", "INCOMPLETE", "RX_LOSS"):
        return "error", {"message": "STM32: ERR," + p[1]}
    raise ValueError("Trama desconocida")


class Device:
    def __init__(self, store, port=None, baud=9600):
        self.store, self.port, self.baud = store, port, baud
        self.mode = "serial" if port else "demo"
        self.lock = threading.Lock()
        self.jobs = queue.Queue(maxsize=8)
        self.stop = threading.Event()
        self.last_seen = 0
        self.valid_seen = 0
        self.message = "Esperando datos del STM32" if port else "Datos simulados; no hay hardware conectado"
        self.state = {"valid": False, "valid_id": 0, "mm": None, "valid_origin": "-", "age_ms": 0,
                      "last_id": 0, "last_error": None, "last_origin": "-", "u1": None, "u2": None, "half_ms": None}
        self.confirmed = False
        self.invalid_lines = 0
        self.thread = threading.Thread(target=self.run_serial if port else self.run_demo, daemon=True)

    def snapshot(self):
        with self.lock:
            data = dict(self.state)
            if data["valid"]:
                data["age_ms"] += int((time.monotonic() - self.valid_seen) * 1000)
            data.update(mode=self.mode, connected=bool(self.last_seen and time.monotonic() - self.last_seen < 12),
                        message=self.message, port=self.port, baud=self.baud, confirmed=self.confirmed,
                        invalid_lines=self.invalid_lines, server_time=stamp())
            return data

    def request(self, kind, u1=None, u2=None):
        job = {"kind": kind, "u1": u1, "u2": u2, "event": threading.Event(), "deadline": time.monotonic() + 3.5}
        try:
            self.jobs.put_nowait(job)
        except queue.Full:
            raise RuntimeError("Hay demasiadas solicitudes pendientes. Reintenta en unos segundos.")
        if not job["event"].wait(4):
            raise RuntimeError("Sin confirmacion del STM32. Consulta estado antes de repetir un cambio.")
        if "error" in job:
            raise RuntimeError(job["error"])
        return self.snapshot()

    @staticmethod
    def finish(job, error=None):
        if job:
            if error:
                job["error"] = error
            job["event"].set()

    def receive(self, line):
        try:
            kind, data = parse_line(line)
        except ValueError:
            with self.lock:
                self.invalid_lines += 1
            return None, None
        if kind == "measurement":
            self.store.add(data["id"], data["mm"], data["origin"], data["error"], self.mode)
        with self.lock:
            self.last_seen = time.monotonic()
            self.message = "Recibiendo datos" if self.port else "Datos simulados; no hay hardware conectado"
            if kind == "status":
                self.state.update(data)
                self.valid_seen = time.monotonic()
                self.confirmed = True
            elif kind == "ack":
                self.state.update(data)
                self.confirmed = True
                self.state["half_ms"] = None  # GET_STATUS confirma la orden LED vigente.
            elif kind == "measurement":
                # La telemetria puede llegar fuera de orden: STATUS es la autoridad.
                # Hasta el primer STATUS se muestra solo disponibilidad del enlace.
                pass
        if kind == "ack":
            self.store.config(data["u1"], data["u2"], self.mode)
        return kind, data

    def run_demo(self):
        self.state.update(u1=200, u2=600)
        self.confirmed = True
        self.demo_id = 0
        with self.store.connect() as db:
            empty = db.execute("SELECT count(*) FROM readings WHERE mode='demo'").fetchone()[0] == 0
        if empty:
            for i in range(60):
                self.store.add(i + 1, int(450 + 230 * math.sin(i / 7)), "P", None, "demo", stamp(time.time() - (60 - i) * 3))
            self.demo_id = 60
        next_read = 0
        while not self.stop.is_set():
            if time.monotonic() >= next_read:
                self.demo_id += 1
                mm = int(440 + 280 * math.sin(time.monotonic() / 12) + random.uniform(-12, 12))
                error = 4 if random.random() < 0.035 else None
                self.receive("ERR,SENSOR,{},4,P".format(self.demo_id) if error else "MEAS,{},{},P".format(self.demo_id, mm))
                with self.lock:
                    self.state.update(last_id=self.demo_id, last_error=error or 0, last_origin="P")
                    if not error:
                        self.state.update(valid=True, valid_id=self.demo_id, mm=mm, valid_origin="P", age_ms=0)
                        self.valid_seen = time.monotonic()
                    if self.state["valid"]:
                        self.state["half_ms"] = 100 if self.state["mm"] < self.state["u1"] else (250 if self.state["mm"] < self.state["u2"] else 1000)
                next_read = time.monotonic() + 3
            try:
                job = self.jobs.get(timeout=0.05)
            except queue.Empty:
                continue
            if time.monotonic() > job["deadline"]:
                self.finish(job, "Solicitud vencida; no aplicada")
                continue
            if job["kind"] == "config":
                self.receive("ACK,SET_THRESH,{},{}".format(job["u1"], job["u2"]))
                with self.lock:
                    if self.state["valid"]:
                        mm = self.state["mm"]
                        self.state["half_ms"] = 100 if mm < job["u1"] else (250 if mm < job["u2"] else 1000)
            self.finish(job)

    def run_serial(self):
        import serial
        while not self.stop.is_set():
            current = None
            try:
                with serial.Serial(self.port, self.baud, timeout=0.05, write_timeout=0.5) as uart:
                    buffer = bytearray()
                    discarding = False
                    polling = 0
                    while not self.stop.is_set():
                        now = time.monotonic()
                        if current and now > current["deadline"]:
                            self.finish(current, "Sin confirmacion. El cambio podria haberse aplicado: consulta estado.")
                            current = None
                            raise RuntimeError("Tiempo de respuesta agotado; reconectando")
                        if not current:
                            try:
                                current = self.jobs.get_nowait()
                            except queue.Empty:
                                if now >= polling:
                                    current = {"kind": "status", "deadline": now + 2, "event": threading.Event()}
                                    polling = now + 3
                            if current:
                                if now >= current["deadline"]:
                                    self.finish(current, "Solicitud vencida; no enviada")
                                    current = None
                                else:
                                    command = "SET_THRESH,{},{}\n".format(current["u1"], current["u2"]) if current["kind"] == "config" else "GET_STATUS\n"
                                    uart.write(command.encode("ascii"))
                        for byte in uart.read(256):
                            if byte in (10, 13):
                                if buffer and not discarding:
                                    try:
                                        kind, data = self.receive(buffer.decode("ascii"))
                                    except UnicodeDecodeError:
                                        kind, data = None, None
                                    if current:
                                        if kind == "error":
                                            self.finish(current, data["message"])
                                            current = None
                                        elif (kind == "status" and current["kind"] == "status") or (kind == "ack" and current["kind"] == "config" and data == {"u1": current["u1"], "u2": current["u2"]}):
                                            self.finish(current)
                                            current = None
                                            if kind == "ack":
                                                polling = 0
                                buffer.clear()
                                discarding = False
                            elif len(buffer) < 512 and not discarding:
                                buffer.append(byte)
                            else:
                                discarding = True
                                buffer.clear()
            except Exception as exc:
                self.finish(current, str(exc))
                with self.lock:
                    self.message = "UART: " + str(exc)
                    self.last_seen = 0
                self.stop.wait(1)


def date_arg(value, default):
    if not value:
        return default
    try:
        parsed = datetime.fromisoformat(value.replace("Z", "+00:00"))
        if parsed.tzinfo is None:
            raise ValueError()
        return parsed.astimezone(timezone.utc).isoformat(timespec="milliseconds")
    except ValueError:
        raise ValueError("Fecha invalida; usa ISO 8601 con zona horaria")


def make_handler(device, store):
    class Handler(BaseHTTPRequestHandler):
        def log_message(self, fmt, *args):
            pass

        def respond(self, data, status=200, content_type="application/json; charset=utf-8"):
            body = json.dumps(data, ensure_ascii=False).encode("utf-8") if isinstance(data, (dict, list)) else data
            self.send_response(status)
            self.send_header("Content-Type", content_type)
            self.send_header("Content-Length", str(len(body)))
            self.send_header("Cache-Control", "no-store")
            self.send_header("X-Content-Type-Options", "nosniff")
            self.end_headers()
            self.wfile.write(body)

        def do_GET(self):
            try:
                url = urlsplit(self.path)
                params = parse_qs(url.query)
                if url.path == "/api/status":
                    return self.respond(device.snapshot())
                if url.path in ("/api/history", "/api/export"):
                    now = time.time()
                    if "seconds" in params:
                        if "desde" in params or "hasta" in params:
                            raise ValueError("Usa seconds o desde/hasta, no ambos")
                        seconds = int(params["seconds"][0])
                        if not 1 <= seconds <= 86400:
                            raise ValueError("seconds debe estar entre 1 y 86400")
                        since, until = stamp(now - seconds), stamp(now)
                    else:
                        since = date_arg(params.get("desde", [None])[0], "1970-01-01T00:00:00.000+00:00")
                        until = date_arg(params.get("hasta", [None])[0], stamp(now))
                    if since > until:
                        raise ValueError("Desde debe ser anterior o igual a hasta")
                    result = store.history(since, until, device.mode, 10000 if url.path == "/api/export" else 500)
                    result["server_time"] = stamp(now)
                    if url.path == "/api/history":
                        return self.respond(result)
                    output = io.StringIO(newline="")
                    writer = csv.writer(output)
                    writer.writerow(["fecha_utc", "id_stm32", "distancia_mm", "origen", "error", "modo"])
                    for row in result["rows"]:
                        writer.writerow([row[k] for k in ("received_at", "device_id", "mm", "origin", "error", "mode")])
                    return self.respond(output.getvalue().encode("utf-8-sig"), content_type="text/csv; charset=utf-8")
                files = {"/": ("index.html", "text/html"), "/app.js": ("app.js", "text/javascript"), "/style.css": ("style.css", "text/css")}
                if url.path in files:
                    name, mime = files[url.path]
                    return self.respond((ROOT / "static" / name).read_bytes(), content_type=mime + "; charset=utf-8")
                self.respond({"error": "No encontrado"}, 404)
            except ValueError as exc:
                self.respond({"error": str(exc)}, 400)
            except Exception:
                self.respond({"error": "Error interno al consultar datos"}, 500)

        def do_POST(self):
            try:
                # Rechaza formularios/calls desde otros sitios en el navegador.
                origin = self.headers.get("Origin")
                if origin and urlsplit(origin).netloc != self.headers.get("Host"):
                    return self.respond({"error": "Origen no permitido"}, 403)
                if self.headers.get("Content-Type", "").split(";")[0] != "application/json":
                    return self.respond({"error": "Se requiere application/json"}, 415)
                length = int(self.headers.get("Content-Length", "0"))
                if not 0 < length <= 2048:
                    raise ValueError("Cuerpo invalido")
                body = json.loads(self.rfile.read(length))
                if not isinstance(body, dict):
                    raise ValueError("Se requiere un objeto JSON")
                if self.path == "/api/status/refresh":
                    return self.respond(device.request("status"))
                if self.path == "/api/config":
                    u1, u2 = body.get("u1"), body.get("u2")
                    if type(u1) is not int or type(u2) is not int or not 20 <= u1 < u2 <= 4000:
                        raise ValueError("Los umbrales deben ser enteros: 20 <= U1 < U2 <= 4000 mm")
                    return self.respond(device.request("config", u1, u2))
                self.respond({"error": "No encontrado"}, 404)
            except (ValueError, json.JSONDecodeError) as exc:
                self.respond({"error": str(exc)}, 400)
            except RuntimeError as exc:
                self.respond({"error": str(exc)}, 503)
            except Exception:
                self.respond({"error": "Error interno al procesar solicitud"}, 500)
    return Handler


def legacy_main():
    parser = argparse.ArgumentParser(description="Panel STM32: demo por defecto, UART con --serial")
    parser.add_argument("--serial", help="Puerto UART, por ejemplo /dev/serial0 o /dev/ttyUSB0")
    parser.add_argument("--baud", type=int, default=9600)
    parser.add_argument("--host", default="0.0.0.0")
    parser.add_argument("--port", type=int, default=8080)
    parser.add_argument("--db", default=str(ROOT / "data" / "panel.sqlite3"))
    args = parser.parse_args()
    if args.serial:
        try:
            import serial  # noqa: F401
        except ImportError:
            parser.error("Instala pyserial: sudo apt install python3-serial")
    Path(args.db).parent.mkdir(parents=True, exist_ok=True)
    store = Store(args.db)
    device = Device(store, args.serial, args.baud)
    server = ThreadingHTTPServer((args.host, args.port), make_handler(device, store))
    device.thread.start()
    print("Panel en http://127.0.0.1:{} | Modo: {}".format(args.port, device.mode), flush=True)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        device.stop.set()
        server.server_close()
        device.thread.join(timeout=2)


def main():
    from web_gateway import main as iniciar_web
    iniciar_web()


if __name__ == "__main__":
    main()
