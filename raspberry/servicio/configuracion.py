"""Lectura y escritura de los umbrales deseados en MariaDB."""

from contextlib import closing

if __package__:
    from .protocolo import Umbrales
else:
    from protocolo import Umbrales


class ErrorConfiguracion(Exception):
    pass


class AlmacenConfiguracion:
    def __init__(self, conectar, error_db):
        self.conectar = conectar
        self.error_db = error_db

    def leer(self):
        try:
            with closing(self.conectar()) as db, db.cursor() as cursor:
                cursor.execute('SELECT u1_mm, u2_mm FROM configuracion WHERE id = 1')
                fila = cursor.fetchone()
        except self.error_db as error:
            raise ErrorConfiguracion('No se pudo leer la configuración en MariaDB') from error
        if fila is None or not 20 <= fila[0] < fila[1] <= 4000:
            raise ErrorConfiguracion('La configuración de MariaDB falta o es inválida')
        return Umbrales(*fila)

    def guardar(self, umbrales):
        try:
            with closing(self.conectar()) as db, db.cursor() as cursor:
                cursor.execute(
                    'INSERT INTO configuracion (id, u1_mm, u2_mm, actualizado_en) '
                    'VALUES (1, %s, %s, UTC_TIMESTAMP(3)) '
                    'ON DUPLICATE KEY UPDATE u1_mm=VALUES(u1_mm), u2_mm=VALUES(u2_mm), '
                    'actualizado_en=VALUES(actualizado_en)',
                    (umbrales.u1_mm, umbrales.u2_mm),
                )
                db.commit()
        except self.error_db as error:
            raise ErrorConfiguracion('MariaDB no confirmó el guardado de los umbrales') from error
