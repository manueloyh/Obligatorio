"""Doble del gestor para revisar la web sin UART ni MariaDB.

Sólo escribe su archivo de demostración; nunca abre la base del prototipo.
Usa los nombres del contrato del equipo. Sus resultados no validan hardware.
"""
import csv
import io
import math
import sqlite3
import threading
from contextlib import contextmanager
from datetime import datetime, timedelta, timezone


def utc_now():
    return datetime.now(timezone.utc).isoformat(timespec="milliseconds").replace("+00:00", "Z")


class ServiceError(Exception):
    def __init__(self, code, message, **details):
        super().__init__(message)
        self.code, self.message, self.details = code, message, details


class DemoService:
    mode = "demo"

    def __init__(self, path):
        self.path, self.lock = str(path), threading.RLock()
        self.scenario = "normal"
        with self.connect() as db:
            db.execute("CREATE TABLE IF NOT EXISTS muestras (id INTEGER PRIMARY KEY, recibido_en TEXT, id_stm32 INTEGER, origen TEXT, resultado INTEGER, distancia_mm INTEGER)")
            db.execute("CREATE TABLE IF NOT EXISTS ajustes (id INTEGER PRIMARY KEY CHECK(id=1), u1 INTEGER, u2 INTEGER)")
            db.execute("INSERT OR IGNORE INTO ajustes VALUES (1,200,600)")
            if not db.execute("SELECT 1 FROM muestras LIMIT 1").fetchone():
                now = datetime.now(timezone.utc)
                for n in range(1, 25):
                    when = (now - timedelta(seconds=(24-n)*3)).isoformat(timespec="milliseconds").replace("+00:00", "Z")
                    failed = n == 18
                    db.execute("INSERT INTO muestras VALUES (?,?,?,?,?,?)", (n,when,n,"B" if n==14 else "P",4 if failed else 0,None if failed else round(350+80*math.sin(n/4))))
            self.sequence = db.execute("SELECT COALESCE(MAX(id_stm32),0) FROM muestras").fetchone()[0]
        self.applied = self.desired()

    @contextmanager
    def connect(self):
        db = sqlite3.connect(self.path, timeout=3)
        db.row_factory = sqlite3.Row
        try:
            with db: yield db
        finally: db.close()

    def desired(self):
        with self.connect() as db:
            row = db.execute("SELECT u1,u2 FROM ajustes WHERE id=1").fetchone()
        return {"u1_mm":row[0], "u2_mm":row[1]}

    def config(self):
        desired = self.desired()
        return {"deseada":desired, "aplicada":self.applied,
                "sincronizada":self.applied == desired and self.scenario not in ("offline","pending")}

    @staticmethod
    def acquisition(row):
        data = dict(row)
        data["id"] = str(data["id"])
        return data

    def call(self, op, args):
        with self.lock:
            if op == "get_config": return self.config()
            if op == "status": return self.status()
            if op == "history":
                self.require_database()
                lower = datetime.fromisoformat(args["desde"].replace("Z","+00:00")).isoformat(timespec="milliseconds").replace("+00:00","Z")
                upper = (datetime.fromisoformat(args["hasta"].replace("Z","+00:00")) + timedelta(seconds=1)).isoformat(timespec="milliseconds").replace("+00:00","Z")
                columnas = "recibido_en DESC, id DESC" if args.get("orden") == "desc" else "recibido_en,id"
                with self.connect() as db:
                    rows = db.execute(
                        "SELECT * FROM muestras WHERE recibido_en>=? AND recibido_en<? "
                        f"ORDER BY {columnas} LIMIT ? OFFSET ?",
                        (lower, upper, args["limit"] + 1, args["offset"])).fetchall()
                return {"items":[self.acquisition(r) for r in rows[:args["limit"]]], "hay_mas":len(rows)>args["limit"]}
            if op == "set_config":
                self.require_database()
                with self.connect() as db:
                    db.execute("UPDATE ajustes SET u1=?,u2=? WHERE id=1", (args["u1_mm"],args["u2_mm"]))
                if self.scenario in ("offline","pending"):
                    raise ServiceError("CONFIG_PENDING","Los umbrales de demostración quedaron guardados; falta aplicarlos.", persisted=True)
                self.applied = self.desired()
                return dict(self.config(), persisted=True)
            if op == "measure":
                if self.scenario == "offline": raise ServiceError("SERIAL_OFFLINE","La STM32 está desconectada en este caso de prueba.")
                if self.scenario == "pending": raise ServiceError("CONFIG_PENDING","La configuración de demostración está pendiente.")
                self.sequence += 1
                failed = self.scenario == "sensor"
                row = {"id":None,"recibido_en":utc_now(),"id_stm32":self.sequence,"origen":"W","resultado":4 if failed else 0,"distancia_mm":None if failed else 300+self.sequence%9*20}
                if self.scenario != "database":
                    with self.connect() as db:
                        cur = db.execute("INSERT INTO muestras(recibido_en,id_stm32,origen,resultado,distancia_mm) VALUES (?,?,?,?,?)",tuple(row[k] for k in ("recibido_en","id_stm32","origen","resultado","distancia_mm")))
                        row["id"] = str(cur.lastrowid)
                return {"adquisicion":row,"persisted":row["id"] is not None}
            raise ServiceError("INVALID_ARGUMENT","Operación no reconocida.")

    def require_database(self):
        if self.scenario == "database": raise ServiceError("DB_UNAVAILABLE","Almacenamiento no disponible en este caso de prueba.")

    def status(self):
        with self.connect() as db:
            valid = db.execute("SELECT * FROM muestras WHERE resultado=0 ORDER BY id DESC LIMIT 1").fetchone()
            last = db.execute("SELECT * FROM muestras ORDER BY id DESC LIMIT 1").fetchone()
        ultima = None
        if valid:
            age = max(0,int((datetime.now(timezone.utc)-datetime.fromisoformat(valid["recibido_en"].replace("Z","+00:00"))).total_seconds()*1000))
            ultima = {"id_stm32":valid["id_stm32"],"distancia_mm":valid["distancia_mm"],"origen":valid["origen"],"edad_ms":age}
        intento = None if not last else {"id_stm32":last["id_stm32"],"resultado":last["resultado"],"origen":last["origen"]}
        cfg = self.applied
        half = 0 if not ultima or not cfg else (100 if ultima["distancia_mm"]<cfg["u1_mm"] else 250 if ultima["distancia_mm"]<cfg["u2_mm"] else 1000)
        return {"conectado":self.scenario!="offline", "observado_en":utc_now() if self.scenario!="offline" else None,
                "almacenamiento_ok":self.scenario!="database","ultima_valida":ultima,"ultimo_intento":intento,
                "semiperiodo_ms":half,"configuracion":self.config()}

    def export(self, args):
        self.require_database()
        lower = datetime.fromisoformat(args["desde"].replace("Z","+00:00")).isoformat(timespec="milliseconds").replace("+00:00","Z")
        upper = (datetime.fromisoformat(args["hasta"].replace("Z","+00:00"))+timedelta(seconds=1)).isoformat(timespec="milliseconds").replace("+00:00","Z")
        # Un límite superior de ID fija el conjunto; el cursor no acumula el CSV.
        with self.connect() as db:
            maximum = db.execute("SELECT COALESCE(MAX(id),0) FROM muestras").fetchone()[0]
        def chunks():
            buf = io.StringIO(newline="")
            writer = csv.writer(buf)
            writer.writerow(["id","recibido_en","id_stm32","origen","resultado","distancia_mm"])
            yield buf.getvalue().encode("utf-8")
            buf.seek(0); buf.truncate(0)
            with self.connect() as db:
                cursor = db.execute("SELECT * FROM muestras WHERE recibido_en>=? AND recibido_en<? AND id<=? ORDER BY recibido_en,id",(lower,upper,maximum))
                while True:
                    rows = cursor.fetchmany(500)
                    if not rows: break
                    for row in rows: writer.writerow(tuple(row))
                    yield buf.getvalue().encode("utf-8")
                    buf.seek(0); buf.truncate(0)
        return chunks()
