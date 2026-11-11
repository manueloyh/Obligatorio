"""Escucha pasiva de UART: muestra bytes crudos sin escribir en el puerto."""
import argparse
from time import monotonic


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--puerto', default='/dev/serial0')
    parser.add_argument('--segundos', type=int, default=15)
    args = parser.parse_args()
    if args.segundos <= 0:
        parser.error('--segundos debe ser mayor que cero')

    try:
        import serial
    except ImportError:
        parser.exit(1, 'Falta pySerial: sudo apt install python3-serial\n')

    total = 0
    try:
        with serial.Serial(args.puerto, baudrate=4800, bytesize=serial.EIGHTBITS,
                           parity=serial.PARITY_NONE, stopbits=serial.STOPBITS_ONE,
                           timeout=0.2, exclusive=True) as puerto:
            print(f'Escuchando {args.puerto} a 4800/8N1 durante {args.segundos} s...', flush=True)
            inicio = monotonic()
            while monotonic() - inicio < args.segundos:
                datos = puerto.read(1)
                if not datos:
                    continue
                datos += puerto.read(min(puerto.in_waiting, 127))
                total += len(datos)
                print(f'{monotonic() - inicio:6.2f} s  {datos!r}', flush=True)
    except KeyboardInterrupt:
        pass
    except serial.SerialException as exc:
        parser.exit(1, f'Error UART: {exc}\n')
    print(f'Bytes recibidos: {total}')
    return 0 if total else 1


if __name__ == '__main__':
    raise SystemExit(main())
