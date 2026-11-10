@echo off
setlocal
cd /d "%~dp0"

rem La demo no abre UART ni MariaDB. Dejar esta ventana abierta al usarla.
py -3 --version >nul 2>&1
if not errorlevel 1 goto python_launcher
python --version >nul 2>&1
if not errorlevel 1 goto python_path

rem Alternativa local si la PC tiene el runtime de Codex y no Python en PATH.
set "NODO_PYTHON=%USERPROFILE%\.cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe"
if exist "%NODO_PYTHON%" goto python_codex
echo No se encontro Python 3.9 o posterior.
echo Instala Python o ejecuta server.py con tu interprete Python 3.
pause
exit /b 1

:python_launcher
start "" "http://127.0.0.1:8080"
py -3 server.py --mode demo --host 127.0.0.1 --port 8080
goto finished

:python_path
start "" "http://127.0.0.1:8080"
python server.py --mode demo --host 127.0.0.1 --port 8080
goto finished

:python_codex
start "" "http://127.0.0.1:8080"
"%NODO_PYTHON%" server.py --mode demo --host 127.0.0.1 --port 8080

:finished
if errorlevel 1 pause
endlocal
