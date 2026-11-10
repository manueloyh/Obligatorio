# Trabajo en equipo y sincronización

Flujo vigente desde el 04/11/2026 para los tres integrantes.
Repositorio: https://github.com/manueloyh/Obligatorio.

Desde el 10/11/2026 se usa este único repositorio para firmware, gestor y web.
La web está en raspberry/web; no hacer nuevos cambios en obligatorio-2 ni
mantener dos copias activas. Ver docs/tareas/web-obl2.md para el traslado.

## Ramas y responsabilidades

`main` reúne el trabajo integrado. Crear una rama corta por tarea desde
`main` actualizado, con prefijo `codex/`, por ejemplo
`codex/raspi-guardar-tramas`. Una rama tiene un responsable; otro integrante
la revisa. Evitar ramas permanentes por persona y una rama `develop` adicional.

Acordar antes de editar el objetivo, responsable, archivos previstos y contratos
compartidos: tramas UART, columnas SQL y solicitudes/respuestas de la API.
Reparto orientativo, no asignación de personas:

| Área | Ubicación |
| --- | --- |
| Firmware STM32 | `Proyecto/`, y `Core/` cuando corresponda |
| Software Raspberry y SQL | `raspberry/`, ubicación acordada para el nuevo desarrollo |
| Web | `raspberry/web/` |

Coordinar un único editor por cambio de `.ioc`, `.cproject` o configuración
compartida de CubeIDE. Un merge sin conflictos de texto no garantiza que dos
módulos sean compatibles. Integrar tareas pequeñas y frecuentes.

## Empezar una tarea nueva

En el clon local que abre también CubeIDE:

```sh
git status
git switch main
git pull --ff-only
git switch -c codex/nombre-de-tarea
```

El nombre del ejemplo se reemplaza por uno descriptivo y único. Antes de cambiar
de rama o sincronizar, revisar los cambios existentes: guardar el trabajo de
producto en su rama y conservar por separado las preferencias personales.
No incluirlas en commits para conseguir un árbol limpio. Si impiden cambiar de
rama, hacer un respaldo o stash selectivo revisado y restaurarlo después,
verificando su contenido. No usar `reset --hard`, `clean` ni borrar carpetas.
`pull --ff-only` se detiene ante divergencia: investigar antes de integrar.

## Guardar avances y continuar una tarea existente

Revisar el diff y seleccionar archivos concretos. Estos comandos son un ejemplo
para una tarea que efectivamente creó ese archivo:

```sh
git diff
git add raspberry/guardar_tramas.py
git diff --cached
git commit -m "Agregar guardado de tramas en MariaDB"
git push -u origin codex/nombre-de-tarea
```

No usar `git add .` sin revisar todo lo incluido. Un commit debe tener un objetivo
entendible. Subir avances permite continuar desde otra PC, pero no integra a main.
Para retomar una rama existente, no crearla otra vez:

```sh
git fetch origin
git switch codex/nombre-de-tarea
git pull --ff-only
```

Si no existe localmente, usar `git switch --track origin/codex/nombre-de-tarea`.
No editar la misma rama desde dos computadoras al mismo tiempo.

## Incorporar cambios de main

Con el trabajo de la tarea guardado en commits y sin cambios pendientes que puedan
interferir, ejecutar desde su rama:

```sh
git fetch origin
git merge origin/main
```

Resolver conflictos entendiendo ambos cambios, coordinar con su autor y verificar
los contratos afectados. Después revisar el diff, agregar sólo los archivos
resueltos y completar el commit si Git lo solicita. Si no se puede resolver con
certeza, conservar el trabajo y consultar al equipo. Repetir los checks pertinentes
y subir la rama. No reescribir historia de ramas compartidas ni usar force push.

## Revisión e integración

1. Abrir un pull request de la rama de tarea hacia `main`, incluso como borrador
   para coordinar dependencias.
2. Explicar problema, comportamiento resultante, pruebas ejecutadas y limitaciones.
   Indicar cualquier instalación, configuración o migración SQL necesaria.
3. Pedir revisión a otro integrante. Exigir una aprobación antes de integrar.
4. Incorporar `origin/main` si hay conflictos o cambios relevantes y volver a
   verificar. Usar **Squash and merge** para dejar un commit por tarea terminada.
5. Confirmar integración; actualizar el main local con `git pull --ff-only`.
   La siguiente tarea empieza con una rama nueva desde ese main.

Tras squash, no reutilizar la rama integrada para trabajo nuevo ni intentar
sincronizarla con main mediante pull: conserva una historia distinta.
Si se elimina una rama, comprobar antes que no contiene trabajo pendiente.

Configurar en GitHub una regla para main que exija PR, una aprobación y prohíba
force push, si las opciones del repositorio lo permiten. Este documento establece
el acuerdo del equipo; no afirma que esas protecciones ya estén configuradas.
Los checks automáticos se exigirán cuando exista un workflow adecuado.

## Contexto compartido y uso de Codex

Leer `AGENTS.md`, `CONTINUAR.md`, esta guía y el contexto de la tarea antes de editar.
Cada tarea mantiene su propio archivo `docs/tareas/nombre-de-tarea.md` con objetivo,
responsable, rama, decisiones, contratos, verificaciones reales y próximo paso.
Crear la carpeta al necesitarla. No guardar credenciales en esos archivos.

`CONTINUAR.md` conserva el estado integrado. El responsable de integración actualiza
su resumen cuando corresponde; evitar que las tres tareas lo reescriban a la vez.
`AGENTS.md` contiene reglas comunes y se cambia de forma coordinada. Los chats no
viajan con Git y las rutas locales pueden ser diferentes en cada laptop.

Pedido sugerido a Codex al empezar:

> Leé AGENTS.md, CONTINUAR.md, SINCRONIZAR.md y el contexto de esta tarea.
> Revisá git status y la rama. Trabajá en la tarea acordada conservando los cambios
> existentes. Explicá qué archivos vas a tocar y cómo verificarás el cambio.

Las operaciones sobre firmware/hardware requieren pedido explícito. Crear una
rama y editar archivos no autoriza por sí solo commit, push, merge o despliegue;
seguir la autorización concreta del usuario en cada sesión. Antes de publicar,
revisar el diff y excluir archivos personales. No asumir autorización a partir de
pedidos históricos ya completados.

## Raspberry y base de datos

Coordinar quién prueba o despliega sobre la Raspberry compartida. Registrar rama,
commit, configuración y prueba ejecutada; nadie debe cambiar archivos o reiniciar
servicios mientras otro realiza una prueba sin acordarlo. Cada servicio debe tener
un responsable de ejecución para evitar dos procesos compitiendo por la UART.

Versionar cambios de estructura como scripts SQL numerados y ordenados, indicando
prerrequisitos, forma de aplicación y efecto sobre datos existentes. Un `git pull`
no instala dependencias, no ejecuta migraciones ni carga firmware. No modificar
un script ya aplicado en otras máquinas: agregar otro para el siguiente cambio.
Separar pruebas ficticias de datos reales y documentar cómo limpiarlas.

No versionar contraseñas, `.env` con secretos, volcados con datos privados,
Debug/Release/build, binarios, metadata, perfiles y rutas personales. Versionar
plantillas de configuración sin secretos. Revisar `.gitignore` al agregar nuevos
archivos: no asumir que un archivo sensible ya está excluido.
Conservar `.settings/stm32cubeide.project.prefs` fuera de los commits de producto.

## CubeIDE y primera instalación

Clonar el repo sólo si no existe ya un clon. No clonar encima de trabajo local:

```sh
git clone https://github.com/manueloyh/Obligatorio.git
```

Importar la misma carpeta en CubeIDE con Existing Projects into Workspace, sin
Copy projects into workspace. Cada laptop conserva su workspace y rutas propias.
Después de incorporar cambios: guardar, F5 y compilar; si se retiraron fuentes,
Clean Project/Build Project. Si cambió `.cproject`, puede requerir reabrir el proyecto.
No regenerar `.ioc` ni editar makefiles generados para sincronizar.
Ver `tools/openocd/README.md` para depuración; conservar 127.0.0.1 según ese perfil.

## Referencias

- https://docs.github.com/en/get-started/using-github/github-flow
- https://git-scm.com/docs/git-pull
- https://git-scm.com/docs/git-merge
