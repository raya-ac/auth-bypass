# osu! auth bypass

bypasses osu!auth calls

## whats in here

- `installer.exe` - pretty gui to install/uninstall the bypass
- `auth_bypass.dll` - hooks LoadLibrary and GetProcAddress to intercept auth calls
- `injector.exe` - alternative method, injects the dll at runtime

## how to use

### easy way (installer)
1. run `installer.exe`
2. pick your osu folder
3. click install
4. done, run osu normally

### manual way (injector)
1. run `injector.exe` as admin
2. start osu
3. it auto-injects the bypass dll
4. check `auth_bypass.log` for debug stuff

## how it works

when osu tries to load `osu!auth.dll` and call its `Load` function, we intercept that and return success without actually contacting any servers. osu thinks everything is fine and just runs.

technically:
- hooks `LoadLibraryA/W` to catch when auth dll loads
- hooks `GetProcAddress` to swap out the real auth functions with our fakes
- fake `Load()` just returns 1 (success)

## building

need visual studio with c++ tools:

```batch
cd auth_bypass
build.bat
```

or manually:
```batch
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars32.bat"
cl /nologo /EHsc /O2 injector.cpp /link /OUT:injector.exe
cl /nologo /LD /EHsc /O2 auth_bypass.cpp /link /OUT:auth_bypass.dll
```

## embedding the proxy dll

the installer needs the proxy dll baked into a header file so it can extract it during install. heres how to make it:

1. build `auth_proxy.dll` first (or use the pre-built one)
2. run this powershell to convert it to a C header:

```powershell
$bytes = [System.IO.File]::ReadAllBytes("auth_proxy.dll")
$hex = ($bytes | ForEach-Object { "0x{0:X2}" -f $_ }) -join ", "
$content = @"
// auto-generated from auth_proxy.dll
#pragma once
const unsigned char EMBEDDED_DLL_DATA[] = { $hex };
const unsigned int EMBEDDED_DLL_SIZE = $($bytes.Length);
"@
$content | Out-File -Encoding ASCII "embedded_dll.h"
```

3. now you can build `installer.exe` and it'll have the dll inside

## if something breaks

- **injection fails** - run as admin
- **no log file** - make sure the dll is next to injector.exe
- **still asks for auth** - the auth dll signature might have changed, check the log

---
made with ♥ by raya.li
