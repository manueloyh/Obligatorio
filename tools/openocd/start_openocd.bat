@echo off
setlocal
cd /d "%~dp0"
if not exist "tool_paths.txt" call "%~dp0find_cubeide_tools.bat"
if not exist "tool_paths.txt" goto missing
for /f "usebackq tokens=1,* delims==" %%A in ("tool_paths.txt") do set "%%A=%%B"
if not defined OPENOCD_EXE goto missing
if not defined ST_SCRIPTS goto missing
if not exist "%OPENOCD_EXE%" goto missing
if not exist "%ST_SCRIPTS%" goto missing
"%OPENOCD_EXE%" -s "%ST_SCRIPTS%" -f "%~dp0session.cfg"
pause
exit /b
:missing
echo Faltan rutas validas de herramientas. Ejecuta find_cubeide_tools.bat.
pause
exit /b 1
