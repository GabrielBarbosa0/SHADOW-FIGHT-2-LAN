@echo off
setlocal

set "LAN_DIR=%~dp0lan-multiplayer"

if not exist "%LAN_DIR%\lan_bridge\relay_web.py" (
    echo Nao foi possivel encontrar o aplicativo do relay LAN.
    echo Caminho esperado: %LAN_DIR%\lan_bridge\relay_web.py
    echo.
    pause
    exit /b 1
)

where py.exe >nul 2>nul
if not errorlevel 1 (
    start "Shadow Fight 2 LAN Relay Web" /D "%LAN_DIR%" py.exe -3 -m lan_bridge.relay_web
    exit /b 0
)

where python.exe >nul 2>nul
if not errorlevel 1 (
    start "Shadow Fight 2 LAN Relay Web" /D "%LAN_DIR%" python.exe -m lan_bridge.relay_web
    exit /b 0
)

echo Python 3 nao foi encontrado no PATH do Windows.
echo Instale o Python 3 e tente novamente.
echo.
pause
exit /b 1
