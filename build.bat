@echo off
echo === Building osu! Auth Bypass ===
echo.

REM Try to setup VS environment if cl not found
where cl >nul 2>&1
if %errorlevel% neq 0 (
    echo [*] Checking for Visual Studio environment...
    if exist "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars32.bat" (
        call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars32.bat"
    ) else (
        echo [!] Could not find vcvars32.bat. Please run from VS Native Tools Command Prompt.
        pause
        exit /b 1
    )
)

echo [*] Building injector.exe (32-bit)...
if exist injector.cpp (
    cl /nologo /EHsc /O2 /W3 injector.cpp /link /OUT:injector.exe /MACHINE:X86
) else (
    echo [!] injector.cpp not found, skipping...
)

echo [*] Compiling auth_proxy.cpp...
cl /nologo /c /EHsc /O2 /W3 auth_proxy.cpp
if %errorlevel% neq 0 ( exit /b 1 )

echo [*] Compiling hook.cpp...
cl /nologo /c /EHsc /O2 /W3 hook.cpp
if %errorlevel% neq 0 ( exit /b 1 )

echo [*] Linking auth_bypass.dll...
link /nologo /DLL /OUT:auth_bypass.dll /DEF:auth_proxy.def /MACHINE:X86 auth_proxy.obj hook.obj user32.lib advapi32.lib
if %errorlevel% neq 0 (
    echo [!] DLL link failed!
    pause
    exit /b 1
)

echo [*] Embedding DLL into header...
python embed_dll.py
if %errorlevel% neq 0 (
    echo [!] Embedding failed!
    pause
    exit /b 1
)

echo [*] Building installer.exe (GUI)...
cl /nologo /EHsc /O2 /W3 installer.cpp /link /OUT:installer.exe /MACHINE:X86 /SUBSYSTEM:WINDOWS user32.lib gdi32.lib shell32.lib ole32.lib
if %errorlevel% neq 0 (
    echo [!] Installer build failed!
    pause
    exit /b 1
)

echo.
echo [+] Done!
echo.
echo Artifacts:
echo   - auth_bypass.dll (Proxy DLL)
echo   - installer.exe   (GUI Installer)
echo.
pause
