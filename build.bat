@echo off
echo === building the auth bypass ===
echo.

REM make sure we have the compiler
where cl >nul 2>&1
if %errorlevel% neq 0 (
    echo [!] cant find cl.exe - run this from a VS dev prompt
    echo [!] or run: "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars32.bat"
    pause
    exit /b 1
)

echo [*] building injector...
cl /nologo /EHsc /O2 /W3 injector.cpp /link /OUT:injector.exe /MACHINE:X86
if %errorlevel% neq 0 (
    echo [!] injector build failed
    pause
    exit /b 1
)

echo [*] building bypass dll...
cl /nologo /LD /EHsc /O2 /W3 auth_bypass.cpp /link /OUT:auth_bypass.dll /MACHINE:X86
if %errorlevel% neq 0 (
    echo [!] dll build failed
    pause
    exit /b 1
)

echo [*] building installer gui...
cl /nologo /EHsc /O2 /W3 installer.cpp /link /OUT:installer.exe /MACHINE:X86 /SUBSYSTEM:WINDOWS user32.lib gdi32.lib shell32.lib ole32.lib
if %errorlevel% neq 0 (
    echo [!] installer build failed
    pause
    exit /b 1
)

echo.
echo [+] done!
echo.
echo what you got:
echo   - injector.exe   (waits for osu then injects)
echo   - auth_bypass.dll (the actual bypass)
echo   - installer.exe   (pretty gui installer)
echo.
echo how to use:
echo   1. run injector.exe (admin helps)
echo   2. start osu
echo   3. check auth_bypass.log if something breaks
echo.
pause
