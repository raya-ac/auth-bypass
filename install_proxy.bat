@echo off
echo ===== install auth proxy =====
echo.

REM check if path was passed
if not "%~1"=="" (
    set "OSU_DIR=%~1"
    goto :validate
)

echo where's your osu folder?
echo (the one with osu!.exe in it)
echo.
echo example: C:\Games\osu!
echo.
set /p OSU_DIR="path: "

:validate
REM strip trailing slash
if "%OSU_DIR:~-1%"=="\" set "OSU_DIR=%OSU_DIR:~0,-1%"

REM make sure it exists
if not exist "%OSU_DIR%" (
    echo.
    echo [!] that folder doesnt exist: %OSU_DIR%
    pause
    exit /b 1
)

if not exist "%OSU_DIR%\osu!.exe" (
    echo.
    echo [!] no osu!.exe in there, wrong folder?
    pause
    exit /b 1
)

set "AUTH_DLL=%OSU_DIR%\osu!auth.dll"
set "AUTH_BACKUP=%OSU_DIR%\osu!auth.dll.backup"

if not exist "%AUTH_DLL%" (
    echo.
    echo [!] no osu!auth.dll found - might already be modded?
    pause
    exit /b 1
)

echo.
echo [*] found osu at: %OSU_DIR%
echo.

REM check if osu is running
tasklist /FI "IMAGENAME eq osu!.exe" 2>NUL | find /I "osu!.exe" >NUL
if %errorlevel% equ 0 (
    echo [!] osu is running, close it first
    pause
    exit /b 1
)

REM backup original
if exist "%AUTH_BACKUP%" (
    echo [*] backup already exists, skipping
) else (
    echo [*] backing up original dll...
    copy "%AUTH_DLL%" "%AUTH_BACKUP%" >NUL
    if %errorlevel% neq 0 (
        echo [!] couldnt create backup
        pause
        exit /b 1
    )
    echo [+] backed up
)

echo [*] installing proxy...
copy /Y "%~dp0osu!auth_fake.dll" "%AUTH_DLL%" >NUL
if %errorlevel% neq 0 (
    echo [!] install failed
    pause
    exit /b 1
)

REM save location for restore script
echo %OSU_DIR%> "%~dp0install_location.txt"

echo.
echo ===== done! =====
echo.
echo installed to: %OSU_DIR%
echo.
echo just run osu normally now
echo check auth_proxy.log if something breaks
echo.
echo to undo: run restore_original.bat
echo.
pause
