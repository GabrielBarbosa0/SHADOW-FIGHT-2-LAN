@echo off
setlocal

set "LAB_FILE=%~dp0index.html"

if not exist "%LAB_FILE%" (
    echo Nao foi possivel encontrar o laboratorio:
    echo %LAB_FILE%
    echo.
    pause
    exit /b 1
)

start "" "%LAB_FILE%"
exit /b 0
