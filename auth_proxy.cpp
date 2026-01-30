/*
 * drop-in replacement for osu!auth.dll
 * just stubs out the Load/Unload funcs and returns success
 * rename to "osu!auth.dll" and put in osu folder (backup original first!)
 */

#define WIN32_LEAN_AND_MEAN
#include <stdarg.h>
#include <stdio.h>
#include <windows.h>

static FILE *g_logFile = NULL;

static void Log(const char *fmt, ...) {
  if (!g_logFile) {
    char logPath[MAX_PATH];
    GetModuleFileNameA(NULL, logPath, MAX_PATH);
    char *lastSlash = strrchr(logPath, '\\');
    if (lastSlash) {
      strcpy(lastSlash + 1, "auth_proxy.log");
    }
    g_logFile = fopen(logPath, "a");
  }
  if (g_logFile) {
    SYSTEMTIME st;
    GetLocalTime(&st);
    fprintf(g_logFile, "[%02d:%02d:%02d.%03d] ", st.wHour, st.wMinute,
            st.wSecond, st.wMilliseconds);

    va_list args;
    va_start(args, fmt);
    vfprintf(g_logFile, fmt, args);
    fprintf(g_logFile, "\n");
    fflush(g_logFile);
    va_end(args);
  }
}

// the main auth function - just log and return success
// takes a bunch of args we dont care about
extern "C" __declspec(dllexport) int __cdecl Load(void *arg1, void *arg2,
                                                  void *arg3, void *arg4,
                                                  void *arg5, void *arg6,
                                                  void *arg7, void *arg8) {
  Log("Load called!");
  Log("  arg1=%p arg2=%p arg3=%p arg4=%p", arg1, arg2, arg3, arg4);
  Log("  arg5=%p arg6=%p arg7=%p arg8=%p", arg5, arg6, arg7, arg8);

  // 1 = success, good enough
  Log("  Returning 1 (success)");
  return 1;
}

extern "C" __declspec(dllexport) void __cdecl Unload() {
  Log("Unload called!");
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID reserved) {
  switch (reason) {
  case DLL_PROCESS_ATTACH:
    DisableThreadLibraryCalls(hModule);
    Log("=== AUTH PROXY DLL LOADED ===");
    Log("Module handle: 0x%p", hModule);
    break;
  case DLL_PROCESS_DETACH:
    Log("=== AUTH PROXY DLL UNLOADING ===");
    if (g_logFile) {
      fclose(g_logFile);
      g_logFile = NULL;
    }
    break;
  }
  return TRUE;
}
