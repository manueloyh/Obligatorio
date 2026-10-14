@echo off
setlocal enabledelayedexpansion

echo Buscando STM32CubeIDE en C:\ST ...
echo.

set "CUBEIDE_ROOT="
for /d %%D in ("C:\ST\STM32CubeIDE_*") do (
    set "CUBEIDE_ROOT=%%D\STM32CubeIDE"
)

if "%CUBEIDE_ROOT%"=="" (
    echo No se encontro ninguna carpeta C:\ST\STM32CubeIDE_...
    echo Si CubeIDE esta instalado en otro lado, edita este archivo y
    echo escribi la ruta a mano en la variable CUBEIDE_ROOT.
    pause
    exit /b 1
)

echo Instalacion encontrada: %CUBEIDE_ROOT%
echo.

set "PLUGINS=%CUBEIDE_ROOT%\plugins"
set "OPENOCD_EXE="
set "ST_SCRIPTS="
set "GDB_EXE="

for /d %%D in ("%PLUGINS%\*externaltools.openocd*") do (
    if exist "%%D\tools\bin\openocd.exe" set "OPENOCD_EXE=%%D\tools\bin\openocd.exe"
)

for /d %%D in ("%PLUGINS%\*mcu.debug.openocd*") do (
    if exist "%%D\resources\openocd\st_scripts" set "ST_SCRIPTS=%%D\resources\openocd\st_scripts"
)

for /d %%D in ("%PLUGINS%\*gnu-tools-for-stm32*") do (
    if exist "%%D\tools\bin\arm-none-eabi-gdb.exe" set "GDB_EXE=%%D\tools\bin\arm-none-eabi-gdb.exe"
)

echo ============================================================
echo   RUTAS ENCONTRADAS (copiar tal cual)
echo ============================================================
echo.
echo OpenOCD:
echo   !OPENOCD_EXE!
echo.
echo Scripts de OpenOCD:
echo   !ST_SCRIPTS!
echo.
echo GDB:
echo   !GDB_EXE!
echo.
echo ============================================================

if "%OPENOCD_EXE%"=="" echo [AVISO] No se encontro openocd.exe
if "%ST_SCRIPTS%"=="" echo [AVISO] No se encontro la carpeta st_scripts
if "%GDB_EXE%"=="" echo [AVISO] No se encontro arm-none-eabi-gdb.exe

echo.
echo Guardando tambien en tool_paths.txt en esta misma carpeta...
(
    echo OPENOCD_EXE=!OPENOCD_EXE!
    echo ST_SCRIPTS=!ST_SCRIPTS!
    echo GDB_EXE=!GDB_EXE!
) > "%~dp0tool_paths.txt"

echo Listo. Revisa tool_paths.txt si preferis copiar desde ahi.
pause
