/*
 * osu! auth bypass - hooks LoadLibrary/GetProcAddress to intercept
 * the auth dll and return fake success responses
 *
 * basically we just tell osu "yeah you're authenticated" lol
 */

#include <stdio.h>
#include <string.h>
#include <windows.h>

// hook stuff - 5 byte jmp patch
#pragma pack(push, 1)
struct JmpPatch {
  BYTE jmp;     // 0xE9
  DWORD offset; // relative offset
};
#pragma pack(pop)

// keeping track of the real functions
typedef HMODULE(WINAPI *LoadLibraryA_t)(LPCSTR);
typedef HMODULE(WINAPI *LoadLibraryW_t)(LPCWSTR);
typedef FARPROC(WINAPI *GetProcAddress_t)(HMODULE, LPCSTR);

LoadLibraryA_t OriginalLoadLibraryA = NULL;
LoadLibraryW_t OriginalLoadLibraryW = NULL;
GetProcAddress_t OriginalGetProcAddress = NULL;

BYTE OriginalLoadLibraryABytes[5];
BYTE OriginalLoadLibraryWBytes[5];
BYTE OriginalGetProcAddressBytes[5];

BOOL g_authLoaded = FALSE;
HMODULE g_fakeAuthModule = NULL;

// for debugging
FILE *g_logFile = NULL;

void Log(const char *fmt, ...) {
  if (!g_logFile) {
    char logPath[MAX_PATH];
    GetModuleFileNameA(NULL, logPath, MAX_PATH);
    char *lastSlash = strrchr(logPath, '\\');
    if (lastSlash)
      strcpy(lastSlash + 1, "auth_bypass.log");
    g_logFile = fopen(logPath, "a");
  }
  if (g_logFile) {
    va_list args;
    va_start(args, fmt);
    vfprintf(g_logFile, fmt, args);
    fprintf(g_logFile, "\n");
    fflush(g_logFile);
    va_end(args);
  }
}

// fake auth functions - just return success and move on
typedef int(__cdecl *AuthLoad_t)(void *, const char *, int);
typedef void(__cdecl *AuthUnload_t)(void);

int __cdecl FakeAuthLoad(void *callback, const char *hwid, int flags) {
  Log("[AUTH BYPASS] Load called - returning success");
  Log("[AUTH BYPASS] HWID: %s, Flags: %d", hwid ? hwid : "NULL", flags);
  // Return success (typically 0 or 1 depending on impl)
  return 1;
}

void __cdecl FakeAuthUnload(void) { Log("[AUTH BYPASS] Unload called"); }

// slap a jmp instruction at the start of the target function
void InstallHook(LPVOID target, LPVOID hook, BYTE *originalBytes) {
  DWORD oldProtect;
  VirtualProtect(target, 5, PAGE_EXECUTE_READWRITE, &oldProtect);
  memcpy(originalBytes, target, 5);

  JmpPatch patch;
  patch.jmp = 0xE9;
  patch.offset = (DWORD)((BYTE *)hook - (BYTE *)target - 5);
  memcpy(target, &patch, 5);

  VirtualProtect(target, 5, oldProtect, &oldProtect);
}

void RemoveHook(LPVOID target, BYTE *originalBytes) {
  DWORD oldProtect;
  VirtualProtect(target, 5, PAGE_EXECUTE_READWRITE, &oldProtect);
  memcpy(target, originalBytes, 5);
  VirtualProtect(target, 5, oldProtect, &oldProtect);
}

// intercept LoadLibraryA - check if its the auth dll
HMODULE WINAPI HookedLoadLibraryA(LPCSTR lpLibFileName) {
  // Temporarily remove hook to call original
  RemoveHook(LoadLibraryA, OriginalLoadLibraryABytes);

  HMODULE result = NULL;

  // Check if this is osu!auth.dll
  if (lpLibFileName && (strstr(lpLibFileName, "osu!auth") ||
                        strstr(lpLibFileName, "osu!Auth"))) {
    Log("[AUTH BYPASS] Intercepted LoadLibraryA: %s", lpLibFileName);

    // Load the real DLL but we'll hook its exports
    result = LoadLibraryA(lpLibFileName);
    if (result) {
      g_fakeAuthModule = result;
      g_authLoaded = TRUE;
      Log("[AUTH BYPASS] Auth DLL loaded at: 0x%p", result);
    }
  } else {
    result = LoadLibraryA(lpLibFileName);
  }

  // Reinstall hook
  InstallHook(LoadLibraryA, HookedLoadLibraryA, OriginalLoadLibraryABytes);

  return result;
}

// same thing but for wide strings
HMODULE WINAPI HookedLoadLibraryW(LPCWSTR lpLibFileName) {
  RemoveHook(LoadLibraryW, OriginalLoadLibraryWBytes);

  HMODULE result = NULL;

  if (lpLibFileName && (wcsstr(lpLibFileName, L"osu!auth") ||
                        wcsstr(lpLibFileName, L"osu!Auth"))) {
    char narrowName[MAX_PATH];
    WideCharToMultiByte(CP_ACP, 0, lpLibFileName, -1, narrowName, MAX_PATH,
                        NULL, NULL);
    Log("[AUTH BYPASS] Intercepted LoadLibraryW: %s", narrowName);

    result = LoadLibraryW(lpLibFileName);
    if (result) {
      g_fakeAuthModule = result;
      g_authLoaded = TRUE;
      Log("[AUTH BYPASS] Auth DLL loaded at: 0x%p", result);
    }
  } else {
    result = LoadLibraryW(lpLibFileName);
  }

  InstallHook(LoadLibraryW, HookedLoadLibraryW, OriginalLoadLibraryWBytes);

  return result;
}

// this is where the magic happens - swap out the real auth funcs with ours
FARPROC WINAPI HookedGetProcAddress(HMODULE hModule, LPCSTR lpProcName) {
  RemoveHook(GetProcAddress, OriginalGetProcAddressBytes);

  FARPROC result = NULL;

  // If this is for the auth module, return our fakes
  if (g_authLoaded && hModule == g_fakeAuthModule && lpProcName) {
    if (strcmp(lpProcName, "Load") == 0) {
      Log("[AUTH BYPASS] Intercepted GetProcAddress(Load) - returning fake");
      result = (FARPROC)FakeAuthLoad;
    } else if (strcmp(lpProcName, "Unload") == 0) {
      Log("[AUTH BYPASS] Intercepted GetProcAddress(Unload) - returning fake");
      result = (FARPROC)FakeAuthUnload;
    } else {
      Log("[AUTH BYPASS] Unknown auth export requested: %s", lpProcName);
      result = GetProcAddress(hModule, lpProcName);
    }
  } else {
    result = GetProcAddress(hModule, lpProcName);
  }

  InstallHook(GetProcAddress, HookedGetProcAddress,
              OriginalGetProcAddressBytes);

  return result;
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID reserved) {
  switch (reason) {
  case DLL_PROCESS_ATTACH: {
    DisableThreadLibraryCalls(hModule);

    Log("=== osu! Auth Bypass DLL Loaded ===");
    Log("Hooking LoadLibrary and GetProcAddress...");

    // Get function addresses
    HMODULE kernel32 = GetModuleHandleA("kernel32.dll");
    OriginalLoadLibraryA =
        (LoadLibraryA_t)GetProcAddress(kernel32, "LoadLibraryA");
    OriginalLoadLibraryW =
        (LoadLibraryW_t)GetProcAddress(kernel32, "LoadLibraryW");
    OriginalGetProcAddress =
        (GetProcAddress_t)GetProcAddress(kernel32, "GetProcAddress");

    // Install hooks
    InstallHook(LoadLibraryA, HookedLoadLibraryA, OriginalLoadLibraryABytes);
    InstallHook(LoadLibraryW, HookedLoadLibraryW, OriginalLoadLibraryWBytes);
    InstallHook(GetProcAddress, HookedGetProcAddress,
                OriginalGetProcAddressBytes);

    Log("Hooks installed successfully!");
    break;
  }

  case DLL_PROCESS_DETACH:
    Log("=== Auth Bypass DLL Unloading ===");

    // Remove hooks
    if (OriginalLoadLibraryA)
      RemoveHook(LoadLibraryA, OriginalLoadLibraryABytes);
    if (OriginalLoadLibraryW)
      RemoveHook(LoadLibraryW, OriginalLoadLibraryWBytes);
    if (OriginalGetProcAddress)
      RemoveHook(GetProcAddress, OriginalGetProcAddressBytes);

    if (g_logFile) {
      fclose(g_logFile);
      g_logFile = NULL;
    }
    break;
  }
  return TRUE;
}
