@echo off
echo ===== restore original auth =====
echo.

REM check for saved location
if exist "%~dp0install_location.txt" (
    set /p OSU_DIR=<"%~dp0install_location.txt"
    echo [*] found saved location: %OSU_DIR%
    echo.
    goto :restore
)

echo where's your osu folder?
echo.
set /p OSU_DIR="path: "

:restore
REM strip trailing slash
if "%OSU_DIR:~-1%"=="\" set "OSU_DIR=%OSU_DIR:~0,-1%"

set "AUTH_DLL=%OSU_DIR%\osu!auth.dll"
set "AUTH_BACKUP=%OSU_DIR%\osu!auth.dll.backup"

REM check it exists
if not exist "%OSU_DIR%" (
    echo.
    echo [!] that folder doesnt exist
    pause
    exit /b 1
)

if not exist "%AUTH_BACKUP%" (
    echo.
    echo [!] no backup found, cant restore
    pause
    exit /b 1
)

REM check if osu is running
tasklist /FI "IMAGENAME eq osu!.exe" 2>NUL | find /I "osu!.exe" >NUL
if %errorlevel% equ 0 (
    echo [!] osu is running, close it first
    pause
    exit /b 1
)

echo [*] restoring original...
copy /Y "%AUTH_BACKUP%" "%AUTH_DLL%" >NUL
if %errorlevel% neq 0 (
    echo [!] restore failed
    pause
    exit /b 1
)

echo.
echo ===== done! =====
echo.
echo original auth dll restored
echo.
pause
