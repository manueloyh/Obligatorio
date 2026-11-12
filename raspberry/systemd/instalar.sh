#!/bin/bash
set -euo pipefail

fallar() {
    printf '%s\n' "$*" >&2
    exit 1
}

if (( EUID != 0 )); then
    fallar 'Ejecutá este instalador con sudo.'
fi
if (( $# > 1 )) || { (( $# == 1 )) && [[ $1 != --cambiar-clave ]]; }; then
    fallar 'Uso: sudo bash raspberry/systemd/instalar.sh [--cambiar-clave]'
fi

origen=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd)
destino=/opt/obligatorio2
gestor=obligatorio2-gestor.service
web=raspi-panel.service
archivos=(
    raspberry/guardar_tramas.py
    raspberry/servicio/configuracion.py
    raspberry/servicio/credencial.py
    raspberry/servicio/gestor.py
    raspberry/servicio/protocolo.py
    raspberry/servicio/uart_vivo.py
    raspberry/web/server.py
    raspberry/web/web_demo.py
    raspberry/web/web_gateway.py
    raspberry/web/web/LICENSE-hallmark.txt
    raspberry/web/web/app.js
    raspberry/web/web/base.css
    raspberry/web/web/index.html
    raspberry/web/web/model.mjs
    raspberry/web/web/style.css
    raspberry/web/web/tokens.css
)

for herramienta in fuser getent ss systemctl systemd-analyze; do
    command -v "$herramienta" >/dev/null || fallar "Falta $herramienta en la Raspberry."
done
id -u pi >/dev/null || fallar 'Falta el usuario pi.'
getent group dialout >/dev/null || fallar 'Falta el grupo dialout.'
/usr/bin/python3 -B -c 'import serial, pymysql' ||
    fallar 'Se requieren python3-serial y python3-pymysql.'
uart=$(readlink -f /dev/serial0)
[[ -c "$uart" ]] || fallar 'No se encontró la UART de la Raspberry en /dev/serial0.'
for archivo in "${archivos[@]}" "raspberry/systemd/$gestor" "raspberry/web/$web"; do
    [[ -f "$origen/$archivo" ]] || fallar "Falta $archivo en el paquete."
done

# Permitir reinstalación sobre nuestros servicios y detectar procesos manuales.
pid_gestor=$(systemctl show -p MainPID --value "$gestor" 2>/dev/null || true)
pid_web=$(systemctl show -p MainPID --value "$web" 2>/dev/null || true)
ocupantes=$(fuser "$uart" 2>/dev/null || true)
read -r -a pids_uart <<< "$ocupantes"
for pid in "${pids_uart[@]}"; do
    if [[ $pid != "$pid_gestor" ]]; then
        fuser -v "$uart" >&2 || true
        fallar 'La UART está en uso. Detené el gestor o receptor manual y repetí.'
    fi
done
escuchas=$(ss -Hltnp 'sport = :8080')
while IFS= read -r escucha; do
    if [[ -n $escucha && ( -z $pid_web || $escucha != *"pid=$pid_web,"* ) ]]; then
        printf '%s\n' "$escucha" >&2
        fallar 'El puerto 8080 está en uso. Detené la web manual y repetí.'
    fi
done <<< "$escuchas"

systemctl start mariadb.service
systemd-analyze verify "$origen/raspberry/systemd/$gestor" "$origen/raspberry/web/$web"

# Detener solo los servicios que el instalador administra antes de reemplazar su código.
for unidad in "$web" "$gestor"; do
    if systemctl is-active --quiet "$unidad"; then
        systemctl stop "$unidad"
    fi
done
umask 022
for directorio in "$destino" "$destino/raspberry" "$destino/raspberry/servicio" \
    "$destino/raspberry/web" "$destino/raspberry/web/web"; do
    [[ ! -L "$directorio" ]] || fallar "El destino $directorio no puede ser un enlace simbólico."
    install -d -o root -g root -m 0755 -- "$directorio"
done
for archivo in "${archivos[@]}"; do
    install -D -m 0644 -- "$origen/$archivo" "$destino/$archivo"
done
(
    cd "$destino"
    /usr/bin/python3 -B -m raspberry.servicio.credencial "$@"
)
install -m 0644 -- "$origen/raspberry/systemd/$gestor" "/etc/systemd/system/$gestor"
install -m 0644 -- "$origen/raspberry/web/$web" "/etc/systemd/system/$web"
systemctl daemon-reload
systemctl start "$gestor" "$web"

for intento in {1..10}; do
    if [[ -S /run/obligatorio2/gestor.sock ]] && /usr/bin/python3 -B -c '
import json
from urllib.request import urlopen
with urlopen("http://127.0.0.1:8080/api/v1/status", timeout=4) as respuesta:
    estado = json.load(respuesta)
if estado.get("ok") is not True or estado.get("mode") != "gestor":
    raise SystemExit(1)
' 2>/dev/null; then
        systemctl enable mariadb.service "$gestor" "$web"
        systemctl --no-pager is-active mariadb.service "$gestor" "$web"
        printf '%s\n' 'Arranque automático habilitado. La web responde a través del gestor.'
        exit 0
    fi
    sleep 1
done
journalctl -u "$gestor" -u "$web" -n 25 --no-pager >&2
fallar 'No se pudo confirmar el arranque local de la web y el gestor.'
