"""Contrato de bytes/texto del gestor; no requiere UART ni MariaDB."""

import unittest

from raspberry.servicio import protocolo as p


class InterpretacionTest(unittest.TestCase):
    def test_adquisiciones_base_y_remotas(self):
        casos = [
            ("MEAS,12,350,P", p.Adquisicion(12, "P", 0, 350), None),
            ("ERR,SENSOR,13,4,B\r\n", p.Adquisicion(13, "B", 4, None), None),
            ("RSP,102,MEAS,14,360,W\n", p.Adquisicion(14, "W", 0, 360), 102),
            ("RSP,105,ERR,SENSOR,15,4,W", p.Adquisicion(15, "W", 4, None), 105),
            ("MEAS,0,20,B", p.Adquisicion(0, "B", 0, 20), None),
            ("RSP,4294967295,MEAS,4294967295,4000,W",
             p.Adquisicion(4294967295, "W", 0, 4000), 4294967295),
        ]
        for linea, contenido, request_id in casos:
            with self.subTest(linea=linea):
                self.assertEqual(p.interpretar(linea), p.Mensaje(contenido, request_id))
        for codigo in range(1, 9):
            self.assertEqual(p.interpretar(f"ERR,SENSOR,1,{codigo},P").contenido.resultado,
                             codigo)

    def test_estado_conserva_valida_ante_error_y_no_ordena_ids(self):
        estado = p.interpretar(
            "RSP,101,STATUS,1,4294967295,350,W,1800,0,4,B,200,600,250"
        )
        self.assertEqual(estado.request_id, 101)
        self.assertEqual(estado.contenido, p.Estado(
            p.MedidaValida(4294967295, 350, "W", 1800),
            p.Intento(0, 4, "B"), p.Umbrales(200, 600), 250))
        # La válida puede llegar después de un error más nuevo; no exigir ID igual.
        self.assertEqual(p.interpretar(
            "STATUS,1,12,350,P,1800,13,4,B,200,600,250").request_id, None)

    def test_estado_ausencia_no_es_distancia_cero(self):
        estado = p.interpretar("STATUS,0,0,0,-,0,0,N,-,200,600,0").contenido
        self.assertIsNone(estado.ultima_valida)
        self.assertIsNone(estado.ultimo_intento)
        fallo = p.interpretar("RSP,1,STATUS,0,0,0,-,0,0,4,W,200,600,0").contenido
        self.assertIsNone(fallo.ultima_valida)
        self.assertEqual(fallo.ultimo_intento, p.Intento(0, 4, "W"))

    def test_limites_status_caben_en_buffer_extendendido(self):
        for semiperiodo in (100, 250, 1000):
            linea = ("RSP,4294967295,STATUS,1,4294967295,4000,W,4294967295,"
                     f"4294967295,8,W,3999,4000,{semiperiodo}\n")
            self.assertLessEqual(len(linea), p.MAX_SALIDA_STM32)
            self.assertEqual(p.interpretar(linea).contenido.semiperiodo_ms, semiperiodo)

    def test_ack_arranque_y_errores_no_son_adquisiciones(self):
        self.assertEqual(p.interpretar("BOOT,2"), p.Mensaje(p.Arranque(2)))
        self.assertEqual(p.interpretar("RSP,103,ACK,SET_THRESH,400,800"),
                         p.Mensaje(p.Umbrales(400, 800), 103))
        self.assertEqual(p.interpretar("ACK,SET_THRESH,20,4000"),
                         p.Mensaje(p.Umbrales(20, 4000)))
        for codigo in p.ERRORES_COMANDO:
            self.assertEqual(p.interpretar(f"RSP,7,ERR,{codigo}"),
                             p.Mensaje(p.ErrorRemoto(codigo), 7))
        for codigo in p.ERRORES_ENCUADRE:
            self.assertEqual(p.interpretar(f"ERR,{codigo}"),
                             p.Mensaje(p.ErrorRemoto(codigo)))

    def test_danos_rechazados_sin_adivinar_datos(self):
        for linea in [
            "", "RSP,1", "RSP,0,MEAS,1,20,W", "RSP,-1,MEAS,1,20,W",
            "RSP,4294967296,MEAS,1,20,W", "RSP,1,RSP,2,MEAS,1,20,W",
            "MEAS,1,20,W", "RSP,1,MEAS,1,20,P", "RSP,1,ERR,SENSOR,1,4,B",
            "ERR,SENSOR,1,4,W", "MEAS,4294967296,20,P", "MEAS,1,19,P",
            "MEAS,1,4001,P", "MEAS,1,20,X", "MEAS,1, 20,P", "MEAS,1,+20,P",
            "MEAS,1,٢٠,P", "MEAS,1,20,P,otro", "MEAS,1,20,P\n\n",
            "MEAS,1,20,P\x00", "MEAS,1,20,P\t", "MEAS,1,20,P\rX",
            "MEAS,1,20,P\nMEAS,2,30,P", "ERR,SENSOR,1,0,P", "ERR,SENSOR,1,9,P",
            "RSP,1,ERR,RX_LOSS", "ERR,DESCONOCIDO", "BOOT,3", "RSP,1,BOOT,2",
            "ACK,SET_THRESH,400,400", "RSP,1,ACK,SET_THRESH,20,4001", "X" * 128,
            None, b"BOOT,2",
        ]:
            with self.subTest(linea=linea):
                with self.assertRaises(ValueError):
                    p.interpretar(linea)

    def test_status_inconsistente_se_rechaza(self):
        for linea in [
            "STATUS,2,0,0,-,0,0,N,-,200,600,0",
            "STATUS,0,0,20,-,0,0,N,-,200,600,0",
            "STATUS,0,1,0,-,0,0,N,-,200,600,0",
            "STATUS,0,0,0,P,0,0,N,-,200,600,0",
            "STATUS,0,0,0,-,1,0,N,-,200,600,0",
            "STATUS,0,0,0,-,0,1,N,-,200,600,0",
            "STATUS,0,0,0,-,0,0,N,P,200,600,0",
            "STATUS,0,0,0,-,0,1,0,P,200,600,0",
            "STATUS,0,0,0,-,0,1,4,P,200,600,100",
            "STATUS,1,1,19,P,0,1,0,P,200,600,100",
            "STATUS,1,1,20,X,0,1,0,P,200,600,100",
            "STATUS,1,1,20,P,0,1,9,P,200,600,100",
            "STATUS,1,1,20,P,0,1,0,-,200,600,100",
            "STATUS,1,1,20,P,0,1,0,P,600,200,100",
            "STATUS,1,1,20,P,0,1,0,P,200,600,101",
            "STATUS,1,1,20,P,0,1,0,P,200,600,0",
            "STATUS,1,1,20,P,0,0,N,-,200,600,100",
            "STATUS,0,0,0,-,0,0,N,-,200,600",
        ]:
            with self.subTest(linea=linea):
                with self.assertRaises(ValueError):
                    p.interpretar(linea)


class SolicitudesTest(unittest.TestCase):
    def test_comandos_exactos_y_limites(self):
        self.assertEqual(p.crear_solicitud(101, "GET_STATUS"), b"REQ,101,GET_STATUS\n")
        self.assertEqual(p.crear_solicitud(102, "MEASURE"), b"REQ,102,MEASURE\n")
        self.assertEqual(p.crear_solicitud(103, "SET_THRESH", 400, 800),
                         b"REQ,103,SET_THRESH,400,800\n")
        orden = p.crear_solicitud(p.UINT32_MAX, "SET_THRESH", 20, 4000)
        self.assertLessEqual(len(orden) - 1, p.MAX_ENTRADA_STM32)
        self.assertEqual(orden, b"REQ,4294967295,SET_THRESH,20,4000\n")

    def test_id_cero_booleanos_y_argumentos_invalidos(self):
        casos = [(identificador, "MEASURE") for identificador in
                 (0, -1, p.UINT32_MAX + 1, True, 1.0, "1", None)]
        casos += [
            (1, "GET_STATUS", 200, 600), (1, "MEASURE", 200), (1, "GET_STATUS\n"),
            (1, "PING"), (1, "SET_THRESH"), (1, "SET_THRESH", 20, 20),
            (1, "SET_THRESH", 19, 600), (1, "SET_THRESH", 200, 4001),
            (1, "SET_THRESH", 600, 200), (1, "SET_THRESH", True, 600),
            (1, "SET_THRESH", 200.0, 600), (1, "SET_THRESH", "200", 600),
        ]
        for argumentos in casos:
            with self.subTest(argumentos=argumentos):
                with self.assertRaises(ValueError):
                    p.crear_solicitud(*argumentos)


class EncuadreTest(unittest.TestCase):
    def test_lectura_partida_en_cualquier_posicion(self):
        datos = b"MEAS,12,350,P\r\nRSP,105,ERR,SENSOR,15,4,W\nBOOT,2\n"
        esperado = ["MEAS,12,350,P", "RSP,105,ERR,SENSOR,15,4,W", "BOOT,2"]
        for posicion in range(len(datos) + 1):
            with self.subTest(posicion=posicion):
                encuadre = p.Encuadrador()
                obtenido = encuadre.alimentar(datos[:posicion])
                obtenido += encuadre.alimentar(datos[posicion:])
                self.assertEqual(obtenido, esperado)
                self.assertEqual(encuadre.lineas_descartadas, 0)
        encuadre = p.Encuadrador()
        obtenido = []
        for byte in datos:
            obtenido += encuadre.alimentar(bytes([byte]))
        self.assertEqual(obtenido, esperado)

    def test_larga_se_descarta_hasta_lf_incluso_si_sufijo_parece_valido(self):
        encuadre = p.Encuadrador()
        self.assertEqual(encuadre.alimentar(b"X" * 100000), [])
        self.assertEqual(encuadre.alimentar(b"MEAS,1,20,P\nBOOT,2\n"), ["BOOT,2"])
        self.assertEqual(encuadre.lineas_descartadas, 1)

    def test_bytes_danados_y_cr_intermedio_no_se_convierten_en_orden(self):
        for byte in (b"\x00", b"\x80", b"\xff", b"\t", b"\r"):
            with self.subTest(byte=byte):
                encuadre = p.Encuadrador()
                self.assertEqual(encuadre.alimentar(b"X" + byte + b"BOOT,2\nBOOT,2\n"),
                                 ["BOOT,2"])
                self.assertEqual(encuadre.lineas_descartadas, 1)

    def test_limite_buffer_y_lineas_vacias(self):
        encuadre = p.Encuadrador()
        self.assertEqual(encuadre.alimentar(b"\n\r\n"), [])
        self.assertEqual(encuadre.alimentar(b"X" * 127 + b"\n"), ["X" * 127])
        self.assertEqual(encuadre.alimentar(b"X" * 128 + b"\n"), [])
        self.assertEqual(encuadre.lineas_descartadas, 1)

    def test_reconexion_no_concatena_fragmentos_de_dos_sesiones(self):
        encuadre = p.Encuadrador()
        self.assertEqual(encuadre.alimentar(b"MEAS,12,"), [])
        encuadre.reiniciar()
        self.assertEqual(encuadre.alimentar(b"BOOT,2\n"), ["BOOT,2"])
        encuadre.alimentar(b"\xff")
        encuadre.reiniciar()
        self.assertEqual(encuadre.alimentar(b"BOOT,2\n"), ["BOOT,2"])
        self.assertEqual(encuadre.lineas_descartadas, 1)


if __name__ == "__main__":
    unittest.main()
