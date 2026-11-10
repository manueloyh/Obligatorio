"""Encuadre UART y recorrido completo con dispositivos simulados."""
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'raspberry'))
import unittest
from unittest.mock import MagicMock
from queue import Queue
from threading import Event
from datetime import datetime
from recibir_uart import Encuadre, recibir, almacenar


class UartTest(unittest.TestCase):
    def lineas(self, datos):
        encuadre = Encuadre()
        salida = []
        for byte in datos:
            linea = encuadre.alimentar(bytes([byte]), 0)
            if linea is not None:
                salida.append(linea)
        return encuadre, salida

    def test_sincroniza_sin_aceptar_prefijo_de_inicio(self):
        _, salida = self.lineas(b'AS,1,350,P\nMEAS,2,400,B\n')
        self.assertEqual(salida, ['MEAS,2,400,B'])

    def test_dano_y_larga_descartan_hasta_lf(self):
        e, salida = self.lineas(b'\nMEAS,1,350,\xffP\n' + b'X'*96 + b'\nMEAS,3,400,P\n')
        self.assertEqual(salida, ['MEAS,3,400,P'])
        self.assertEqual(e.errores, 2)

    def test_timeout_parcial_no_entrega_medicion(self):
        e = Encuadre()
        for byte in b'\nMEAS,1,350,P':
            self.assertIsNone(e.alimentar(bytes([byte]), 0))
        self.assertIsNone(e.alimentar(b'', 1.1))
        self.assertIsNone(e.alimentar(b'\n', 1.2))
        self.assertEqual(e.errores, 1)

    def test_limite_95_y_silencio_entre_lineas(self):
        e, salida = self.lineas(b'\n' + b'A'*95 + b'\n')
        self.assertEqual(salida, ['A'*95])
        self.assertIsNone(e.alimentar(b'', 20))
        self.assertEqual(e.errores, 0)

    def test_receptor_encola_validas_con_fecha_y_rechaza_otras(self):
        detener, cola = Event(), Queue(256)
        datos = iter(b'\nMEAS,12,350,P\nERR,SENSOR,13,4,B\nMEAS,14,0,P\nSTATUS,1\n')
        puerto = MagicMock()
        def leer(n):
            try:
                return bytes([next(datos)])
            except StopIteration:
                detener.set()
                return b''
        puerto.read.side_effect = leer
        recibir(puerto, cola, detener)
        self.assertEqual(cola.qsize(), 2)
        fecha, trama = cola.get()
        self.assertIsInstance(fecha, datetime)
        self.assertIsNone(fecha.tzinfo)
        self.assertEqual(trama, (12,'P',0,350))
        self.assertEqual(cola.get()[1], (13,'B',4,None))

    def test_cola_llena_no_bloquea_rx(self):
        detener, cola = Event(), Queue(1)
        datos = iter(b'\nMEAS,1,350,P\nMEAS,2,350,P\n')
        puerto = MagicMock()
        def leer(n):
            try: return bytes([next(datos)])
            except StopIteration:
                detener.set()
                return b''
        puerto.read.side_effect = leer
        with self.assertLogs('recibir_uart', level='ERROR') as logs:
            recibir(puerto, cola, detener)
        self.assertEqual(cola.qsize(), 1)
        self.assertIn('descartada', logs.output[0])

    def test_trabajador_drena_y_cierra(self):
        detener, cola, fallos = Event(), Queue(), Queue()
        detener.set()
        cola.put((datetime(2026,11,4), (1,'P',0,350)))
        conexion = MagicMock()
        almacenar(cola, detener, fallos, lambda: conexion)
        conexion.commit.assert_called_once()
        conexion.close.assert_called_once()
        self.assertTrue(cola.empty())
        self.assertTrue(fallos.empty())

    def test_fallo_base_detiene_sin_reintentar(self):
        detener, cola, fallos = Event(), Queue(), Queue()
        cola.put((datetime(2026,11,4), (1,'P',0,350)))
        conexion = MagicMock()
        conexion.cursor.return_value.__enter__.return_value.execute.side_effect = RuntimeError('DB')
        almacenar(cola, detener, fallos, lambda: conexion)
        self.assertTrue(detener.is_set())
        self.assertIsInstance(fallos.get_nowait(), RuntimeError)
        conexion.rollback.assert_called_once()
        conexion.close.assert_called_once()
