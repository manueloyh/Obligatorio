-- Aplicar como administrador sobre obligatorio2.
CREATE TABLE IF NOT EXISTS configuracion (
    id TINYINT UNSIGNED NOT NULL,
    u1_mm SMALLINT UNSIGNED NOT NULL,
    u2_mm SMALLINT UNSIGNED NOT NULL,
    actualizado_en DATETIME(3) NOT NULL,
    PRIMARY KEY (id),
    CONSTRAINT chk_config_fila CHECK (id = 1),
    CONSTRAINT chk_config_umbrales CHECK (20 <= u1_mm AND u1_mm < u2_mm AND u2_mm <= 4000)
) ENGINE=InnoDB;

INSERT INTO configuracion (id, u1_mm, u2_mm, actualizado_en)
VALUES (1, 200, 600, UTC_TIMESTAMP(3))
ON DUPLICATE KEY UPDATE id = 1;

GRANT SELECT, INSERT, UPDATE ON obligatorio2.configuracion TO 'embebidos'@'localhost';
