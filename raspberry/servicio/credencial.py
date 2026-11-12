"""Provisiona la clave local del gestor tras verificar acceso a MariaDB."""

import argparse
from contextlib import closing
from getpass import getpass
import os
from pathlib import Path
import stat
from tempfile import NamedTemporaryFile

import pymysql

from .gestor import conectar_mariadb, leer_clave


ARCHIVO = Path('/etc/obligatorio2/mariadb-password')


def guardar(ruta, clave):
    auxiliar = None
    try:
        with NamedTemporaryFile(dir=ruta.parent, delete=False) as temporal:
            auxiliar = Path(temporal.name)
            os.fchmod(temporal.fileno(), 0o600)
            temporal.write((clave + '\n').encode('utf-8'))
            temporal.flush()
            os.fsync(temporal.fileno())
        auxiliar.replace(ruta)
    finally:
        if auxiliar is not None:
            auxiliar.unlink(missing_ok=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cambiar-clave', action='store_true')
    args = parser.parse_args()
    if os.geteuid() != 0:
        parser.error('Ejecutar como administrador de la Raspberry')
    ARCHIVO.parent.mkdir(mode=0o700, exist_ok=True)
    if (ARCHIVO.parent.is_symlink() or ARCHIVO.parent.stat().st_uid != 0
            or stat.S_IMODE(ARCHIVO.parent.stat().st_mode) != 0o700):
        parser.error('El directorio de la credencial debe pertenecer a root y tener modo 0700')
    if ARCHIVO.is_symlink() or (ARCHIVO.exists() and (
            not ARCHIVO.is_file() or ARCHIVO.stat().st_uid != 0
            or stat.S_IMODE(ARCHIVO.stat().st_mode) != 0o600)):
        parser.error('El archivo de credencial debe pertenecer a root y tener modo 0600')
    nueva = args.cambiar_clave or not ARCHIVO.exists()
    try:
        clave = getpass('Clave MariaDB de embebidos: ') if nueva else leer_clave(ARCHIVO)
        if not clave:
            parser.error('La clave no puede estar vacía')
        with closing(conectar_mariadb(clave)) as db, db.cursor() as cursor:
            cursor.execute('SELECT u1_mm, u2_mm FROM configuracion WHERE id = 1')
            if cursor.fetchone() is None:
                parser.error('Falta la fila de umbrales. Aplicá 002_configuracion.sql.')
            cursor.execute('SELECT id FROM adquisiciones LIMIT 1')
    except pymysql.MySQLError as error:
        numero = error.args[0] if error.args else None
        if numero == 1045:
            parser.error('MariaDB rechazó la clave de embebidos. Revisala o usá --cambiar-clave.')
        if numero in (1142, 1146):
            parser.error('Revisá la migración y los permisos de embebidos en obligatorio2.')
        parser.error('No se pudo comprobar la conexión a MariaDB.')
    except (OSError, ValueError):
        parser.error('No se pudo leer la credencial de MariaDB.')
    if nueva:
        guardar(ARCHIVO, clave)
    print('Credencial de MariaDB verificada.')


if __name__ == '__main__':
    main()
