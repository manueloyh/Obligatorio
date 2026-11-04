"""Contratos de parser e inserción; no conecta a MariaDB."""
import importlib.util
from pathlib import Path
import unittest
from unittest.mock import MagicMock
from datetime import datetime

ruta = Path(__file__).resolve().parents[2] / "raspberry" / "guardar_tramas.py"
spec = importlib.util.spec_from_file_location("guardar_tramas", ruta)
modulo = importlib.util.module_from_spec(spec)
spec.loader.exec_module(modulo)


class TramasTest(unittest.TestCase):
    def test_validas(self):
        for linea, esperado in [
            ("MEAS,12,350,P", (12, "P", 0, 350)),
            ("ERR,SENSOR,13,4,B", (13, "B", 4, None)),
            ("MEAS,0,20,B\n", (0, "B", 0, 20)),
            ("MEAS,4294967295,4000,P\r\n", (4294967295, "P", 0, 4000)),
        ]:
            with self.subTest(linea=linea):
                self.assertEqual(modulo.interpretar(linea), esperado)
        for codigo in range(1, 9):
            self.assertEqual(modulo.interpretar(f"ERR,SENSOR,1,{codigo},P"),
                             (1, "P", codigo, None))

    def test_rechazos(self):
        for linea in ["", "STATUS,1", "ACK,SET_THRESH,200,600", "ERR,COMMAND",
                      "MEAS,1,0,P", "MEAS,1,4001,P", "MEAS,-1,350,P",
                      "MEAS,4294967296,350,P", "MEAS,1,350,W",
                      "MEAS,1,350,P,extra", "MEAS,1,,P", "MEAS,1, 350,P",
                      "MEAS,1,350,P\n\n", "MEAS,1,350,P\x00",
                      "ERR,SENSOR,1,0,B", "ERR,SENSOR,1,9,B", "X" * 96]:
            with self.subTest(linea=linea):
                with self.assertRaises(ValueError):
                    modulo.interpretar(linea)

    def test_insercion_parametrizada_y_commit(self):
        conexion = MagicMock()
        cursor = conexion.cursor.return_value.__enter__.return_value
        cursor.lastrowid = 7
        fecha = datetime(2026, 11, 4, 18, 0)
        datos = (13, "B", 4, None)
        self.assertEqual(modulo.guardar(conexion, fecha, datos), 7)
        sql, parametros = cursor.execute.call_args.args
        self.assertIn("VALUES (%s, %s, %s, %s, %s)", sql)
        self.assertEqual(parametros, (fecha, 13, "B", 4, None))
        conexion.commit.assert_called_once()
        conexion.rollback.assert_not_called()

    def test_error_no_se_confirma(self):
        conexion = MagicMock()
        cursor = conexion.cursor.return_value.__enter__.return_value
        cursor.execute.side_effect = RuntimeError("Insercion fallida")
        with self.assertRaises(RuntimeError):
            modulo.guardar(conexion, datetime(2026, 11, 4), (1, "P", 0, 350))
        conexion.commit.assert_not_called()
        conexion.rollback.assert_called_once()

    def test_error_commit_se_propaga_sin_reintentar(self):
        conexion = MagicMock()
        conexion.commit.side_effect = RuntimeError("Conexion interrumpida")
        with self.assertRaises(RuntimeError):
            modulo.guardar(conexion, datetime(2026, 11, 4), (1, "P", 0, 350))
        conexion.commit.assert_called_once()
        conexion.rollback.assert_called_once()
        conexion.cursor.return_value.__enter__.return_value.execute.assert_called_once()
