@echo off
setlocal
cd /d "%~dp0"

if exist "%~dp0blockverse_server.exe" (
    set "SERVER=%~dp0blockverse_server.exe"
) else if exist "%~dp0build\Release\blockverse_server.exe" (
    set "SERVER=%~dp0build\Release\blockverse_server.exe"
) else (
    echo BLOCKVERSE Dedicated Server was not found.
    echo Build the project or extract the Windows package first.
    pause
    exit /b 1
)

if exist "%~dp0StarterWorld.bvxscene" (
    set "SCENE=%~dp0StarterWorld.bvxscene"
) else (
    set "SCENE=%~dp0Projects\StarterWorld.bvxscene"
)

if not exist "%SCENE%" (
    echo StarterWorld.bvxscene was not found.
    pause
    exit /b 1
)

echo Starting BLOCKVERSE server for Place parkour-main...
echo Local players can connect to 127.0.0.1:27015.
echo Other devices on your LAN can use this PC's local IP address.
echo.
"%SERVER%" --place-id parkour-main --scene "%SCENE%" --port 27015 --max-players 12
echo.
echo Server stopped.
pause
