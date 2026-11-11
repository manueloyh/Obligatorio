"""Envia una consulta y distingue la respuesta de la telemetria espontanea."""
import argparse
from time import monotonic


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--puerto', default='/dev/serial0')
    parser.add_argument('--extendido', action='store_true', help='Firmware con REQ/RSP')
    args = parser.parse_args()
    import serial

    comando = b'REQ,101,GET_STATUS\n' if args.extendido else b'GET_STATUS\n'
    prefijo = b'RSP,101,STATUS,' if args.extendido else b'STATUS,'
    error = False
    with serial.Serial(args.puerto, baudrate=4800, timeout=0.2,
                       write_timeout=1, exclusive=True) as puerto:
        # Buscar el final de la trama espontanea antes de enviar la consulta.
        limite = monotonic() + 4
        sincronizado = False
        while monotonic() < limite:
            if puerto.read(1) == b'\n':
                sincronizado = True
                break
        if not sincronizado:
            print('No se vio un LF previo; se intentara la consulta igualmente.')
        print('TX:', repr(comando), flush=True)
        puerto.write(comando)
        puerto.flush()

        limite = monotonic() + 4
        linea = bytearray()
        descartar = False
        while monotonic() < limite:
            b = puerto.read(1)
            if b == b'\n':
                if not descartar:
                    trama = bytes(linea)
                    print('RX:', repr(trama + b), flush=True)
                    if trama.startswith(prefijo):
                        print('OK: la STM32 respondio a la consulta.')
                        return 0
                    if trama.startswith((b'ERR,COMMAND', b'ERR,CHAR', b'ERR,INCOMPLETE',
                                         b'ERR,RX_LOSS', b'ERR,LINE_LONG', b'ERR,EVENT_QUEUE',
                                         b'RSP,101,ERR,')):
                        error = True
                linea.clear()
                descartar = False
            elif b and not descartar:
                if len(linea) < 127:
                    linea.extend(b)
                else:
                    descartar = True
        print('Sin STATUS esperado.' + (' Se recibio un error de protocolo.' if error else ''))
        return 1


if __name__ == '__main__':
    try:
        raise SystemExit(main())
    except KeyboardInterrupt:
        raise SystemExit(130)
    except (ImportError, OSError) as exc:
        raise SystemExit(f'No se pudo ejecutar la prueba UART: {exc}')
