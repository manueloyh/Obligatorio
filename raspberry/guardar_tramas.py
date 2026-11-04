"""Primera prueba: leer tramas por teclado y guardarlas en MariaDB.

No abre la UART. Cada linea ingresada simula una linea recibida completa.
Instalar dependencia en Raspberry: sudo apt install python3-pymysql
"""

from datetime import datetime, timezone
from getpass import getpass
import re
import sys


def numero(texto, minimo, maximo):
    if not re.fullmatch(r"[0-9]{1,10}", texto):
        raise ValueError("Numero decimal invalido")
    valor = int(texto)
    if not minimo <= valor <= maximo:
        raise ValueError("Numero fuera de rango")
    return valor


def interpretar(linea):
    """Devuelve id_stm32, origen, resultado, distancia; solo protocolo actual P/B."""
    # Limitar a una trama de salida STM32 (96 bytes incluyendo LF).
    texto = linea.removesuffix("\n").removesuffix("\r")
    if len(texto) > 95 or any(not 0x20 <= ord(c) <= 0x7e for c in texto):
        raise ValueError("Longitud o caracteres invalidos")
    campos = texto.split(",")
    if len(campos) == 4 and campos[0] == "MEAS":
        identificador = numero(campos[1], 0, 4294967295)
        distancia = numero(campos[2], 20, 4000)
        origen = campos[3]
        resultado = 0
    elif len(campos) == 5 and campos[:2] == ["ERR", "SENSOR"]:
        identificador = numero(campos[2], 0, 4294967295)
        resultado = numero(campos[3], 1, 8)
        origen = campos[4]
        distancia = None
    else:
        raise ValueError("Se espera MEAS,id,mm,P/B o ERR,SENSOR,id,codigo,P/B")
    if origen not in ("P", "B"):
        raise ValueError("Origen invalido: el firmware actual usa P o B")
    return identificador, origen, resultado, distancia


def guardar(conexion, recibido_en, datos):
    """Confirmar cada fila explicitamente; ninguna trama se reintenta a ciegas."""
    try:
        with conexion.cursor() as cursor:
            cursor.execute(
                "INSERT INTO adquisiciones "
                "(recibido_en, id_stm32, origen, resultado, distancia_mm) "
                "VALUES (%s, %s, %s, %s, %s)",
                (recibido_en, *datos),
            )
            identificador = cursor.lastrowid
        conexion.commit()
        return identificador
    except Exception:
        conexion.rollback()
        raise


def main():
    import pymysql

    clave = getpass("Clave de MariaDB del usuario embebidos: ")
    conexion = pymysql.connect(
        unix_socket="/run/mysqld/mysqld.sock",
        user="embebidos", password=clave, database="obligatorio2",
        charset="utf8mb4", autocommit=False,
        connect_timeout=5, read_timeout=10, write_timeout=10,
    )
    print("Conectado. PRUEBA MANUAL: las filas se guardan permanentemente.")
    print("Ingrese una trama por linea; escriba salir para terminar.")
    try:
        while True:
            try:
                linea = input("trama> ")
            except EOFError:
                break
            # DATETIME no guarda zona: convertimos UTC explicita a UTC sin tzinfo.
            recibido_en = datetime.now(timezone.utc).replace(tzinfo=None)
            if linea == "salir":
                break
            try:
                datos = interpretar(linea)
            except ValueError as error:
                print(f"Rechazada, no se guarda: {error}")
                continue
            registro = guardar(conexion, recibido_en, datos)
            print(f"Guardado registro {registro}, recibido {recibido_en} UTC")
    finally:
        conexion.close()


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        print("\nPrograma detenido.")
    except Exception as error:
        print(f"Programa detenido por error: {error}", file=sys.stderr)
        sys.exit(1)
