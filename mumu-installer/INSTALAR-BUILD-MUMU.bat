@echo off
setlocal
cd /d "%~dp0"

set "INSTALLER=%~dp0mumu_installer\app.py"

where pyw.exe >nul 2>nul
if %errorlevel% equ 0 (
    start "" pyw.exe -3 "%INSTALLER%"
    exit /b 0
)

where pythonw.exe >nul 2>nul
if %errorlevel% equ 0 (
    start "" pythonw.exe "%INSTALLER%"
    exit /b 0
)

where py.exe >nul 2>nul
if %errorlevel% equ 0 (
    py.exe -3 "%INSTALLER%"
    if not errorlevel 1 exit /b 0
)

echo Python 3 nao foi encontrado.
echo Instale o Python 3 ou adicione python.exe ao PATH.
pause
exit /b 1
