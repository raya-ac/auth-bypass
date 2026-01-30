@echo off
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars32.bat"
cd /d c:\Users\ari\Desktop\osud\auth_bypass
echo Building installer.exe with pure GDI...
cl /nologo /EHsc /O2 /W3 installer.cpp /link /OUT:installer.exe /MACHINE:X86 /SUBSYSTEM:WINDOWS user32.lib gdi32.lib shell32.lib ole32.lib
if errorlevel 1 (
    echo Build failed!
    pause
) else (
    echo Build successful!
    echo Created: installer.exe
)
