@echo off
echo === osu bypass launcher ===
echo.

REM make sure files exist
if not exist "%~dp0auth_bypass.dll" (
    echo [!] auth_bypass.dll is missing!
    pause
    exit /b 1
)

if not exist "%~dp0injector.exe" (
    echo [!] injector.exe is missing!
    pause
    exit /b 1
)

echo [*] starting injector...
start "" "%~dp0injector.exe"

echo [*] waiting a sec...
timeout /t 2 /nobreak >nul

echo [*] launching osu...
start "" "%~dp0..\osu!.exe"

echo.
echo [+] injector is running in the background
echo [+] check auth_bypass.log for status
echo.
pause
