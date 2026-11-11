"""Envia un patron alternante para medir el canal Raspberry a STM32."""
import argparse
from time import sleep


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--puerto', default='/dev/serial0')
    args = parser.parse_args()
    import serial

    with serial.Serial(args.puerto, baudrate=4800, timeout=0.2,
                       write_timeout=1, exclusive=True) as puerto:
        print('Enviando 10 rafagas de UUUUUUUU a 4800/8N1, una cada segundo.', flush=True)
        for _ in range(10):
            # LF cierra la linea en el firmware; ERR,COMMAND es esperado.
            puerto.write(b'UUUUUUUU\n')
            puerto.flush()
            sleep(1)
    print('Fin del patron.')


if __name__ == '__main__':
    try:
        main()
    except KeyboardInterrupt:
        raise SystemExit(130)
    except (ImportError, OSError) as exc:
        raise SystemExit(f'No se pudo ejecutar la prueba UART: {exc}')
