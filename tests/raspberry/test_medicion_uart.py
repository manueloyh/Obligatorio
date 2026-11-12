"""Ejercita gestor y coordinador reales con USART y MariaDB simuladas."""
from contextlib import ExitStack, nullcontext
from queue import Empty, Queue
from time import monotonic, sleep
import unittest

from raspberry.servicio.configuracion import ErrorConfiguracion, Umbrales
from raspberry.servicio.gestor import ErrorOperacion, Gestor
from raspberry.servicio.uart_vivo import EnlaceUART


class ErrorDB(Exception):
    pass


class Puerto:
    def __init__(self, anuncia=True):
        self.entrada = Queue()
        self.ordenes = []
        self.umbrales = (200, 600)
        self.despues_de_set = lambda valores: valores
        self.respuesta_medida = lambda rid: f'RSP,{rid},MEAS,23,350,W'
        self.enviar('BOOT,2' if anuncia else 'MEAS,21,321,P', 'MEAS,22,321,P')

    def enviar(self, *lineas):
        for linea in lineas:
            for byte in (linea + '\n').encode('ascii'):
                self.entrada.put(bytes([byte]))

    def read(self, cantidad):
        try:
            return self.entrada.get(timeout=0.01)
        except Empty:
            return b''

    def write(self, trama):
        _, rid, operacion, *args = trama.decode('ascii').strip().split(',')
        self.ordenes.append((rid, operacion, args))
        if operacion == 'GET_STATUS':
            u1, u2 = self.umbrales
            self.enviar(f'RSP,{rid},STATUS,1,22,321,P,5,22,0,P,{u1},{u2},250')
        elif operacion == 'SET_THRESH':
            u1, u2 = map(int, args)
            self.umbrales = self.despues_de_set((u1, u2))
            self.enviar(f'RSP,{rid},ACK,SET_THRESH,{u1},{u2}')
        else:
            self.enviar(f'RSP,{int(rid) - 1},MEAS,99,800,W',
                        self.respuesta_medida(rid), self.respuesta_medida(rid))
        return len(trama)


class Conexion:
    def close(self):
        pass


class Configuracion:
    def __init__(self):
        self.umbrales = Umbrales(300, 700)

    def leer(self):
        return self.umbrales

    def guardar(self, umbrales):
        self.umbrales = umbrales


class MedicionUARTTest(unittest.TestCase):
    def esperar(self, condicion):
        vence = monotonic() + 2
        while not condicion():
            if monotonic() >= vence:
                self.fail('No se completó la operación simulada')
            sleep(0.005)

    def montar(self, guardar, configuracion=None, anuncia=True):
        self.puerto = Puerto(anuncia)
        configuracion = configuracion or Configuracion()
        recursos = ExitStack()
        self.addCleanup(recursos.close)
        puerto = self.puerto
        uart = recursos.enter_context(EnlaceUART(
            lambda: nullcontext(puerto), Conexion, guardar, configuracion.leer))
        self.esperar(lambda: uart.listo)
        return Gestor(Conexion, ErrorDB, uart, configuracion)

    def test_estado_y_medicion_correlacionada_con_persistencia_unica(self):
        registros = []

        def guardar(conexion, recibido, datos):
            registros.append(datos)
            return len(registros)

        gestor = self.montar(guardar)
        estado = gestor.operar('status', {})
        self.assertTrue(estado['conectado'])
        self.assertEqual(estado['ultima_valida']['distancia_mm'], 321)
        res = gestor.operar('measure', {})
        self.assertTrue(res['persisted'])
        self.assertEqual(res['adquisicion']['id'], '2')
        self.assertEqual(res['adquisicion']['origen'], 'W')
        self.assertEqual(res['adquisicion']['distancia_mm'], 350)
        gestor.operar('status', {})  # consumir también el RSP duplicado
        self.assertEqual(registros, [(22, 'P', 0, 321), (23, 'W', 0, 350)])
        self.assertEqual(self.puerto.ordenes[0][1:], ('SET_THRESH', ['300', '700']))
        ids = [rid for rid, _, _ in self.puerto.ordenes]
        self.assertEqual(len(set(ids)), len(ids))

    def test_error_de_sensor_y_fallo_de_almacenamiento_son_independientes(self):
        def guardar(conexion, recibido, datos):
            if datos[1] == 'W':
                raise ErrorDB('detalle privado')
            return 1

        gestor = self.montar(guardar)
        self.puerto.respuesta_medida = lambda rid: f'RSP,{rid},ERR,SENSOR,23,4,W'
        res = gestor.operar('measure', {})
        self.assertFalse(res['persisted'])
        self.assertIsNone(res['adquisicion']['id'])
        self.assertIsNone(res['adquisicion']['distancia_mm'])
        self.assertEqual(res['adquisicion']['resultado'], 4)

    def test_medicion_sin_eco_se_guarda_con_distancia_nula(self):
        registros = []

        def guardar(conexion, recibido, datos):
            registros.append(datos)
            return len(registros)

        gestor = self.montar(guardar)
        self.puerto.respuesta_medida = lambda rid: f'RSP,{rid},ERR,SENSOR,23,4,W'
        res = gestor.operar('measure', {})
        self.assertTrue(res['persisted'])
        self.assertEqual(res['adquisicion']['resultado'], 4)
        self.assertIsNone(res['adquisicion']['distancia_mm'])
        self.assertEqual(registros[-1], (23, 'W', 4, None))

    def test_boot_cancela_medicion_sin_reenviarla(self):
        gestor = self.montar(lambda *_: 1)
        self.puerto.respuesta_medida = lambda _: 'BOOT,2'
        with self.assertRaises(ErrorOperacion) as fallo:
            gestor.operar('measure', {})
        self.assertEqual(fallo.exception.code, 'DEVICE_RESTARTED')
        self.esperar(lambda: gestor.uart.listo and
                     sum(op == 'SET_THRESH' for _, op, _ in self.puerto.ordenes) == 2)
        self.assertEqual(sum(op == 'MEASURE' for _, op, _ in self.puerto.ordenes), 1)

    def test_configuracion_guardada_se_aplica_y_restaura_tras_boot(self):
        gestor = self.montar(lambda *_: 1)
        deseada = {'u1_mm': 400, 'u2_mm': 800}
        observado_al_enviar = []

        def aplicar(valores):
            observado_al_enviar.append(gestor.configuracion.leer())
            return valores

        self.puerto.despues_de_set = aplicar
        respuesta = gestor.operar('set_config', deseada)
        self.assertEqual(respuesta, dict(deseada=deseada, aplicada=deseada,
                                        sincronizada=True, persisted=True))
        self.assertEqual(observado_al_enviar, [Umbrales(400, 800)])
        self.assertEqual([op for _, op, _ in self.puerto.ordenes[-2:]],
                         ['SET_THRESH', 'GET_STATUS'])
        self.puerto.umbrales = (200, 600)
        self.puerto.enviar('BOOT,2', 'BOOT,2')
        self.esperar(lambda: gestor.uart.listo and self.puerto.umbrales == (400, 800))
        self.assertTrue(gestor.operar('get_config', {})['sincronizada'])
        self.assertEqual(len(observado_al_enviar), 2)

    def test_gestor_nuevo_restaura_desde_maria_db_aunque_no_reciba_boot(self):
        configuracion = Configuracion()
        configuracion.guardar(Umbrales(410, 820))
        gestor = self.montar(lambda *_: 1, configuracion, anuncia=False)
        self.assertEqual(self.puerto.umbrales, (410, 820))
        self.assertTrue(gestor.operar('status', {})['configuracion']['sincronizada'])

    def test_fallo_de_commit_no_envia_set_thresh(self):
        gestor = self.montar(lambda *_: 1)
        antes = list(self.puerto.ordenes)

        def fallar(_):
            raise ErrorConfiguracion('Error de MariaDB')

        gestor.configuracion.guardar = fallar
        with self.assertRaises(ErrorOperacion) as fallo:
            gestor.operar('set_config', {'u1_mm': 400, 'u2_mm': 800})
        self.assertEqual(fallo.exception.code, 'DB_UNAVAILABLE')
        self.assertFalse(fallo.exception.persisted)
        self.assertEqual(self.puerto.ordenes, antes)

    def test_ack_solo_no_alcanza_para_confirmar(self):
        gestor = self.montar(lambda *_: 1)
        self.puerto.despues_de_set = lambda _: (300, 700)
        esperar = gestor.uart.aplicar_guardada
        gestor.uart.aplicar_guardada = lambda umbrales, _: esperar(umbrales, 0.3)
        with self.assertRaises(ErrorOperacion) as fallo:
            gestor.operar('set_config', {'u1_mm': 400, 'u2_mm': 800})
        self.assertEqual(fallo.exception.code, 'CONFIG_PENDING')
        self.assertTrue(fallo.exception.persisted)
        resultado = gestor.operar('get_config', {})
        self.assertEqual(resultado['deseada'], {'u1_mm': 400, 'u2_mm': 800})
        self.assertEqual(resultado['aplicada'], {'u1_mm': 300, 'u2_mm': 700})
        self.assertFalse(resultado['sincronizada'])
