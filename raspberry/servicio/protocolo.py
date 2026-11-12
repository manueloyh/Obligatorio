"""Traducción del contrato UART v1, independiente del puerto y de MariaDB.

interpretar recibe UNA línea completa. Devuelve datos inmutables: no guarda,
no actualiza estado y no resuelve solicitudes. Un futuro coordinador comparará
request_id y decidirá qué hacer con respuestas tardías o avisos BOOT.
"""

from dataclasses import dataclass
import re
from typing import List, Optional, Union


UINT32_MAX = 4294967295
MAX_SALIDA_STM32 = 128  # Incluye LF; contrato de la extensión, no firmware base.
MAX_ENTRADA_STM32 = 63  # Caracteres antes de LF en las órdenes enviadas.
ORIGENES = ("P", "B", "W")
ERRORES_COMANDO = ("COMMAND", "THRESH", "EVENT_QUEUE", "BUSY")
ERRORES_ENCUADRE = ("CHAR", "LINE_LONG", "INCOMPLETE", "RX_LOSS")


@dataclass(frozen=True)
class Adquisicion:
    id_stm32: int
    origen: str
    resultado: int
    distancia_mm: Optional[int]


@dataclass(frozen=True)
class MedidaValida:
    id_stm32: int
    distancia_mm: int
    origen: str
    edad_ms: int


@dataclass(frozen=True)
class Intento:
    id_stm32: int
    resultado: int
    origen: str


@dataclass(frozen=True)
class Umbrales:
    u1_mm: int
    u2_mm: int


@dataclass(frozen=True)
class Estado:
    ultima_valida: Optional[MedidaValida]
    ultimo_intento: Optional[Intento]
    umbrales: Umbrales
    semiperiodo_ms: int


@dataclass(frozen=True)
class ErrorRemoto:
    codigo: str


@dataclass(frozen=True)
class Arranque:
    version: int


Contenido = Union[Adquisicion, Estado, Umbrales, ErrorRemoto, Arranque]


@dataclass(frozen=True)
class Mensaje:
    contenido: Contenido
    request_id: Optional[int] = None


def _numero(texto: str, minimo: int = 0, maximo: int = UINT32_MAX) -> int:
    # ASCII explícito: int() también aceptaría espacios, signos y otros dígitos.
    if not re.fullmatch(r"[0-9]{1,10}", texto):
        raise ValueError("Se espera un entero decimal ASCII")
    valor = int(texto)
    if not minimo <= valor <= maximo:
        raise ValueError("Entero fuera de rango")
    return valor


def _umbrales(u1: int, u2: int) -> Umbrales:
    if type(u1) is not int or type(u2) is not int or not 20 <= u1 < u2 <= 4000:
        raise ValueError("Se requiere 20 <= U1 < U2 <= 4000")
    return Umbrales(u1, u2)


def _origen(texto: str) -> str:
    if texto not in ORIGENES:
        raise ValueError("Origen desconocido")
    return texto


def _estado(campos: List[str]) -> Estado:
    if len(campos) != 12:
        raise ValueError("STATUS requiere once campos")
    valida = _numero(campos[1], 0, 1)
    id_valida = _numero(campos[2])
    mm = _numero(campos[3], 0, 4000)
    edad = _numero(campos[5])
    if valida:
        if mm < 20:
            raise ValueError("Distancia válida fuera de rango")
        ultima = MedidaValida(id_valida, mm, _origen(campos[4]), edad)
    else:
        if (id_valida, mm, campos[4], edad) != (0, 0, "-", 0):
            raise ValueError("STATUS sin válida contiene una medida")
        ultima = None

    id_intento = _numero(campos[6])
    if campos[7] == "N":
        if id_intento != 0 or campos[8] != "-" or ultima is not None:
            raise ValueError("STATUS sin intento inconsistente")
        intento = None
    else:
        resultado = _numero(campos[7], 0, 8)
        intento = Intento(id_intento, resultado, _origen(campos[8]))
        if resultado == 0 and ultima is None:
            raise ValueError("Intento exitoso sin medida válida")

    umbrales = _umbrales(_numero(campos[9]), _numero(campos[10]))
    semiperiodo = _numero(campos[11])
    if semiperiodo not in (0, 100, 250, 1000) or (semiperiodo == 0) != (ultima is None):
        raise ValueError("Semiperíodo inconsistente con la presencia de medida")
    # No comparar IDs: el resultado válido y el último intento son independientes.
    return Estado(ultima, intento, umbrales, semiperiodo)


def interpretar(linea: str) -> Mensaje:
    """Valida una trama base o extendida; lo desconocido se rechaza con ValueError.

    Sólo RSP puede producir una adquisición W. Una trama sin request_id nunca
    debe completar una solicitud correlacionada, aunque tenga contenido similar.
    BOOT,2 anuncia la versión del protocolo, no un identificador de arranque.
    """
    if not isinstance(linea, str):
        raise ValueError("Se espera una línea de texto")
    texto = linea.removesuffix("\n").removesuffix("\r")
    if not texto or len(texto) >= MAX_SALIDA_STM32 or any(
        not 0x20 <= ord(c) <= 0x7e for c in texto
    ):
        raise ValueError("Longitud o caracteres inválidos")
    campos = texto.split(",")
    request_id = None
    if campos[0] == "RSP":
        if len(campos) < 4:
            raise ValueError("RSP incompleta")
        request_id = _numero(campos[1], 1)
        campos = campos[2:]

    if campos[0] == "MEAS" and len(campos) == 4:
        contenido = Adquisicion(_numero(campos[1]), _origen(campos[3]), 0,
                                _numero(campos[2], 20, 4000))
    elif campos[:2] == ["ERR", "SENSOR"] and len(campos) == 5:
        contenido = Adquisicion(_numero(campos[2]), _origen(campos[4]),
                                _numero(campos[3], 1, 8), None)
    elif campos[0] == "STATUS":
        contenido = _estado(campos)
    elif campos[:2] == ["ACK", "SET_THRESH"] and len(campos) == 4:
        contenido = _umbrales(_numero(campos[2]), _numero(campos[3]))
    elif campos[0] == "ERR" and len(campos) == 2 and campos[1] in (
        ERRORES_COMANDO + ("INTERNAL",) if request_id is not None
        else ERRORES_COMANDO + ERRORES_ENCUADRE
    ):
        contenido = ErrorRemoto(campos[1])
    elif campos == ["BOOT", "2"] and request_id is None:
        contenido = Arranque(2)
    else:
        raise ValueError("Trama desconocida o cantidad de campos incorrecta")

    if isinstance(contenido, Adquisicion):
        if (contenido.origen == "W") != (request_id is not None):
            raise ValueError("P/B son espontáneas; W requiere RSP")
    return Mensaje(contenido, request_id)


def crear_solicitud(request_id: int, operacion: str,
                    u1_mm: Optional[int] = None, u2_mm: Optional[int] = None) -> bytes:
    """Codifica una orden; el futuro coordinador asigna ID único y espera su RSP.

    Esta función no asigna/reutiliza IDs, no envía y no reintenta comandos.
    bool se rechaza aunque Python lo considere un subtipo de int.
    """
    if type(request_id) is not int or not 1 <= request_id <= UINT32_MAX:
        raise ValueError("request_id debe ser uint32 no nulo")
    if operacion == "SET_THRESH":
        umbrales = _umbrales(u1_mm, u2_mm)
        texto = f"REQ,{request_id},SET_THRESH,{umbrales.u1_mm},{umbrales.u2_mm}"
    elif operacion in ("GET_STATUS", "MEASURE") and u1_mm is None and u2_mm is None:
        texto = f"REQ,{request_id},{operacion}"
    else:
        raise ValueError("Operación o argumentos inválidos")
    if len(texto) > MAX_ENTRADA_STM32:
        raise ValueError("La orden excede la entrada STM32")
    return (texto + "\n").encode("ascii")


class Encuadrador:
    """Acumula lecturas parciales hasta LF con memoria acotada.

    Una línea dañada se descarta ENTERA hasta LF; nunca se interpreta su sufijo
    como otra trama. Se acepta CRLF. No abre puertos ni decide timeouts: al
    reconectar el futuro lector debe llamar reiniciar para retirar el fragmento.
    """

    def __init__(self):
        self._parcial = bytearray()
        self._descartando = False
        self.lineas_descartadas = 0

    def reiniciar(self):
        self._parcial.clear()
        self._descartando = False

    def alimentar(self, datos: bytes) -> List[str]:
        lineas = []
        for byte in datos:
            if byte == 10:
                if not self._descartando and self._parcial:
                    texto = self._parcial.decode("ascii").removesuffix("\r")
                    if texto:
                        lineas.append(texto)
                self.reiniciar()
            elif not self._descartando:
                if (len(self._parcial) >= MAX_SALIDA_STM32 - 1
                        or not (0x20 <= byte <= 0x7e or byte == 13)
                        or self._parcial.endswith(b"\r")):
                    self._parcial.clear()
                    self._descartando = True
                    self.lineas_descartadas += 1
                else:
                    self._parcial.append(byte)
        return lineas
