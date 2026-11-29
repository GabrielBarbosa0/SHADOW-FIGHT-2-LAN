@echo off
setlocal

set "LAN_DIR=%~dp0lan-multiplayer"

if not exist "%LAN_DIR%\lan_bridge\relay_gui.py" (
    echo Nao foi possivel encontrar o aplicativo do relay LAN.
    echo Caminho esperado: %LAN_DIR%\lan_bridge\relay_gui.py
    echo.
    pause
    exit /b 1
)

where pyw.exe >nul 2>nul
if not errorlevel 1 (
    start "" /D "%LAN_DIR%" pyw.exe -3 -m lan_bridge.relay_gui
    exit /b 0
)

where pythonw.exe >nul 2>nul
if not errorlevel 1 (
    start "" /D "%LAN_DIR%" pythonw.exe -m lan_bridge.relay_gui
    exit /b 0
)

echo Python 3 com suporte ao Tkinter nao foi encontrado no PATH do Windows.
echo Instale o Python 3 e tente novamente.
echo.
pause
exit /b 1
