# Trabajar desde dos computadoras

Repositorio: https://github.com/manueloyh/Obligatorio.

Estado vigente19/10: la versión limpia se continúa en
**docs/arquitectura-funcionamiento-protocolo**. Por pedido del usuario,
feature/arquitectura-freertos volvió a62094f2, anterior a la limpieza.
El cierre nuevo incorpora código comentado y evidencia de memoria; consultar
CONTINUAR.md, git log y la rama remota para
identificar el commit publicado; leer CONTINUAR.md y git status antes de sincronizar.
Los ejemplos históricos con main deben adaptarse a la rama que se esté usando;
no publicar el trabajo nuevo en main por copiar un comando. Conservar las
preferencias personales modificadas fuera del commit de firmware.

## Antes de empezar en una PC

Abrir una terminal en la carpeta del proyecto que usa CubeIDE y ejecutar:

```sh
git status
git pull --ff-only
```

Hacer pull con el árbol limpio. Si status muestra cambios, guardarlos con commit y push primero, o pedir ayuda para conservarlos y combinar ambas versiones. Si pull informa divergencia o conflicto, detenerse y pedir ayuda; no usar reset --hard, force push ni borrar carpetas para resolverlo.

Después del pull: refrescar el proyecto con F5 en CubeIDE y compilar Debug. Si cambió .cproject, puede hacer falta cerrar/reabrir el proyecto. No regenerar código para sincronizar.

## Al terminar o cambiar de PC

Guardar todos los archivos en los editores. Actualizar CONTINUAR.md con cambios, pruebas realmente realizadas, problemas y próximo paso. En la terminal:

```sh
git status
git add <archivos-del-cambio>
git diff --cached --stat
git commit -m "Describir el cambio realizado"
git push origin <rama-actual>
```

Revisar la lista antes de commit. Si no hay cambios, no hace falta commit. Confirmar que push terminó sin error: commit solo guarda localmente. Los comandos requieren Git instalado y acceso a GitHub en cada PC. Si Git no está en PATH, usar el control de código fuente de VS Code con un Git configurado o pedir a Codex que los ejecute.

## Primera vez en la otra PC

Si ya existe el clon original con .git, usarlo y revisar git status antes de pull. No clonar encima ni descartar trabajo local. El trabajo anterior fue publicado parcialmente: comparar los cambios locales con este main, que incorpora el puente ESP8266.

Si solo hay una copia ZIP sin .git, pedir a Codex que la vincule preservando los cambios, como se hizo en esta PC. Si es una instalación nueva:

```sh
git clone https://github.com/manueloyh/Obligatorio.git
```

Importar esa carpeta en CubeIDE mediante Existing Projects into Workspace, sin Copy projects into workspace. Abrir la misma carpeta en VS Code/Codex. Cada PC usa su propio workspace de Eclipse.

## Qué viaja y qué queda local

GitHub conserva fuentes, bibliotecas del proyecto, .ioc, configuración compartida, puente ESP8266 y CONTINUAR.md. Debug/Release, binarios, .metadata, perfiles *.launch y tool_paths.txt no viajan. Cada PC recompila y configura las rutas locales de GDB/OpenOCD. tools/openocd/README.md explica cómo crear el perfil desde la plantilla compartida. No sustituir 127.0.0.1 por localhost. No ejecutar OpenOCD y Wokwi sobre el mismo puerto3333.

El historial del chat no viaja con Git. Para continuar en Codex: «Leé AGENTS.md y el estado vigente de CONTINUAR.md. Confirmá git status y trabajá sobre esta carpeta; no cargues firmware ni controles interfaces sin mi pedido».

## Rutina fácil con Codex

Al empezar: «Traé los últimos cambios de GitHub sin perder mis cambios locales y leé CONTINUAR.md».
Al terminar: «Guardá el contexto en CONTINUAR.md, revisá los cambios y hacé commit y push para seguir en la otra PC».

No trabajar simultáneamente sobre los mismos archivos desde ambas PCs sin coordinar. Este repositorio solo corresponde a Obligatorio, no a Practica2.
