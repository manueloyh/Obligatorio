-- Esquema inicial acordado y probado manualmente en la Raspberry.
-- Ejecutar con administrador sobre obligatorio2 SOLO si la tabla no existe.
-- Si ya existe, comparar SHOW CREATE TABLE adquisiciones; no recrear ni borrar.
CREATE TABLE adquisiciones (
    id BIGINT UNSIGNED NOT NULL AUTO_INCREMENT,
    recibido_en DATETIME(3) NOT NULL,
    id_stm32 INT UNSIGNED NOT NULL,
    origen CHAR(1) NOT NULL,
    resultado TINYINT UNSIGNED NOT NULL,
    distancia_mm SMALLINT UNSIGNED NULL,
    PRIMARY KEY (id),
    INDEX idx_adquisiciones_fecha (recibido_en, id),
    CONSTRAINT chk_origen CHECK (origen IN ('P', 'B', 'W')),
    CONSTRAINT chk_resultado CHECK (resultado BETWEEN 0 AND 8),
    CONSTRAINT chk_distancia CHECK (
        (resultado = 0 AND distancia_mm IS NOT NULL
         AND distancia_mm BETWEEN 20 AND 4000)
        OR (resultado <> 0 AND distancia_mm IS NULL)
    )
) ENGINE=InnoDB;
