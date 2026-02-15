/*
 * drop-in replacement for osu!auth.dll
 * just stubs out the Load/Unload funcs and returns success
 * rename to "osu!auth.dll" and put in osu folder (backup original first!)
 */

// #define WIN32_LEAN_AND_MEAN
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>

// Fake client hash (MD5-like, 16 bytes or 32 chars)
// Returning a pointer to this when the game asks for the hash.
static char g_fakeHash[] = "0123456789abcdeffedcba9876543210";

// Version string to search for and replace
// osu! sends this version to Bancho; if too old, it gets rejected
// Full version format is YYYYMMDD.X where X is a build number
static const char *g_oldVersionFull = "20260101.1";
static const char *g_newVersionFull = "20260130.1"; // Today's date
static const char *g_oldVersionDate = "20260101";
static const char *g_newVersionDate = "20260130";

static bool g_versionPatched = false;

// Forward declaration
void Log(const char *fmt, ...);

// Helper to patch a memory region
int PatchPattern(const char *pattern, size_t patternLen,
                 const char *replacement, size_t replaceLen, const char *desc) {
  SYSTEM_INFO si;
  GetSystemInfo(&si);
  int patchCount = 0;

  MEMORY_BASIC_INFORMATION mbi;
  char *addr = (char *)si.lpMinimumApplicationAddress;

  while (addr < (char *)si.lpMaximumApplicationAddress) {
    if (VirtualQuery(addr, &mbi, sizeof(mbi)) == sizeof(mbi)) {
      if (mbi.State == MEM_COMMIT &&
          (mbi.Protect == PAGE_READWRITE ||
           mbi.Protect == PAGE_EXECUTE_READWRITE ||
           mbi.Protect == PAGE_WRITECOPY || mbi.Protect == PAGE_READONLY ||
           mbi.Protect == PAGE_EXECUTE_READ)) {

        char *regionEnd = (char *)mbi.BaseAddress + mbi.RegionSize - patternLen;
        for (char *p = (char *)mbi.BaseAddress; p < regionEnd; p++) {
          if (memcmp(p, pattern, patternLen) == 0) {
            Log("[VERSION] Found %s at %p", desc, p);

            DWORD oldProtect;
            if (VirtualProtect(p, replaceLen, PAGE_READWRITE, &oldProtect)) {
              memcpy(p, replacement, replaceLen);
              VirtualProtect(p, replaceLen, oldProtect, &oldProtect);
              Log("[VERSION] Patched %s at %p", desc, p);
              patchCount++;
            }
          }
        }
      }
      addr = (char *)mbi.BaseAddress + mbi.RegionSize;
    } else {
      addr += 4096;
    }
  }
  return patchCount;
}

// Scan and patch version string in memory (ANSI and Unicode)
void PatchVersionInMemory() {
  if (g_versionPatched)
    return;

  Log("[VERSION] Scanning memory for version strings...");
  int totalPatches = 0;

  // Patch ANSI full version (20260101.1)
  totalPatches +=
      PatchPattern(g_oldVersionFull, strlen(g_oldVersionFull), g_newVersionFull,
                   strlen(g_newVersionFull), "ANSI full");

  // Patch ANSI date only (for partial matches)
  totalPatches +=
      PatchPattern(g_oldVersionDate, strlen(g_oldVersionDate), g_newVersionDate,
                   strlen(g_newVersionDate), "ANSI date");

  // Create Unicode (UTF-16LE) patterns for .NET strings
  // "20260101.1" in UTF-16LE: each char is 2 bytes
  wchar_t oldVersionFullW[] = L"20260101.1";
  wchar_t newVersionFullW[] = L"20260130.1";
  wchar_t oldVersionDateW[] = L"20260101";
  wchar_t newVersionDateW[] = L"20260130";

  totalPatches += PatchPattern(
      (char *)oldVersionFullW, wcslen(oldVersionFullW) * 2,
      (char *)newVersionFullW, wcslen(newVersionFullW) * 2, "UTF16 full");

  totalPatches += PatchPattern(
      (char *)oldVersionDateW, wcslen(oldVersionDateW) * 2,
      (char *)newVersionDateW, wcslen(newVersionDateW) * 2, "UTF16 date");

  Log("[VERSION] Memory scan complete. Total patches: %d", totalPatches);
  g_versionPatched = true;
}

#include "hook.h"
static bool g_hooksInstalled = false;

static FILE *g_logFile = NULL;

void Log(const char *fmt, ...) {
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

// Helper to check if a pointer follows the pattern of an encoded command string
// "5!M..." or similar
// Helper memory check
bool IsValidPtr(void *ptr) {
  if (!ptr)
    return false;
  // Quick bounds check for 32-bit user-mode pointers
  if ((uintptr_t)ptr < 0x10000 || (uintptr_t)ptr > 0x7FFFFFFF)
    return false;
  MEMORY_BASIC_INFORMATION mbi;
  if (!VirtualQuery(ptr, &mbi, sizeof(mbi)))
    return false;
  if (mbi.State != MEM_COMMIT || mbi.Protect == PAGE_NOACCESS)
    return false;
  return true;
}

void HexDump(const char *label, void *ptr, int size) {
  if (!g_logFile)
    return;
  if (!IsValidPtr(ptr)) {
    Log("%s: %p (Invalid)", label, ptr);
    return;
  }

  unsigned char *p = (unsigned char *)ptr;
  fprintf(g_logFile, "%s: %p -> ", label, ptr);
  for (int i = 0; i < size; i++) {
    fprintf(g_logFile, "%02X ", p[i]);
  }
  fprintf(g_logFile, "\n");
  fflush(g_logFile);
}

bool IsCommandString(void *ptr) {
  if (!IsValidPtr(ptr))
    return false;

  __try {
    const char *s = (const char *)ptr;
    if (s[0] == '5' && s[1] == '!' && s[2] == 'M') {
      return true;
    }
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return false;
  }
  return false;
}

// Try to find command string by traversing pointer table
const char *FindCommandString(void **ptrTable, int maxDepth) {
  if (!IsValidPtr(ptrTable))
    return NULL;

  __try {
    // Check if ptrTable itself contains a command string
    if (IsCommandString(ptrTable)) {
      return (const char *)ptrTable;
    }

    // Traverse up to maxDepth pointers in the table
    for (int i = 0; i < maxDepth; i++) {
      void *entry = ptrTable[i];

      // Check if this entry is a command string directly
      if (IsCommandString(entry)) {
        return (const char *)entry;
      }

      // Check if this entry points to a command string (one level deeper)
      if (IsValidPtr(entry)) {
        void **subTable = (void **)entry;
        if (IsCommandString(subTable)) {
          return (const char *)subTable;
        }

        // Check first few entries of subtable
        for (int j = 0; j < 4; j++) {
          if (IsValidPtr(subTable) && IsCommandString(subTable[j])) {
            return (const char *)subTable[j];
          }
        }
      }
    }
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    Log("  Exception while searching for command string");
  }

  return NULL;
}

// the main auth function - acts as a dispatcher
// arg2 seems to be the command string in the obfuscated calls
extern "C" __declspec(dllexport) void *__cdecl Load(void *arg1, void *arg2,
                                                    void *arg3, void *arg4,
                                                    void *arg5, void *arg6,
                                                    void *arg7, void *arg8) {
  Log("Load called!");
  Log("  Args: %p %p %p %p", arg1, arg2, arg3, arg4);

  // Load the original DLL if present (rename original to osu!auth_real.dll)
  static HMODULE hRealDll = NULL;
  static void *(*Original_Load)(void *, void *, void *, void *, void *, void *,
                                void *, void *) = NULL;

  if (!hRealDll) {
    // Strategy 1: Check for auth_data.bin in game folder (safest rename)
    hRealDll = LoadLibraryA("auth_data.bin");

    // Strategy 2: Check for original_auth.dll in parent folder (evades cleanup)
    if (!hRealDll) {
      hRealDll = LoadLibraryA("..\\original_auth.dll");
    }

    if (hRealDll) {
      Log("[PROXY] Loaded real DLL at %p", hRealDll);
      Original_Load =
          (void *(*)(void *, void *, void *, void *, void *, void *, void *,
                     void *))GetProcAddress(hRealDll, "Load");
    } else {
      Log("[PROXY] Real authentication DLL not found (checked 'auth_data.bin' "
          "and '..\\original_auth.dll')");
      Log("[PROXY] Falling back to internal bypass (offline only)");
    }
  }

  if (Original_Load) {
    Log("[PROXY] Forwarding to real authentication module...");
    void *result =
        Original_Load(arg1, arg2, arg3, arg4, arg5, arg6, arg7, arg8);
    Log("[PROXY] Authentication complete. Result: %p", result);
    return result;
  }

  // Fallback to our bypass if real DLL missing
  Log("[PROXY] Using internal bypass logic...");

  if (!g_hooksInstalled) {
    InstallHooks();
    g_hooksInstalled = true;
  }

  // Patch version string in memory to bypass "client too old" error
  PatchVersionInMemory();

  const char *cmd = NULL;

  // Dump args to see what they are (16 bytes each)
  HexDump("  Arg1", arg1, 16);
  HexDump("  Arg2", arg2, 16);
  HexDump("  Arg3", arg3, 16);
  HexDump("  Arg4", arg4, 16);

  // First check if any arg is directly a command string
  if (IsCommandString(arg1)) {
    cmd = (const char *)arg1;
    Log("  Command (arg1 direct): %s", cmd);
  } else if (IsCommandString(arg2)) {
    cmd = (const char *)arg2;
    Log("  Command (arg2 direct): %s", cmd);
  } else if (IsCommandString(arg3)) {
    cmd = (const char *)arg3;
    Log("  Command (arg3 direct): %s", cmd);
  } else if (IsCommandString(arg4)) {
    cmd = (const char *)arg4;
    Log("  Command (arg4 direct): %s", cmd);
  }

  // If not found directly, try traversing pointer tables
  if (!cmd && IsValidPtr(arg2)) {
    cmd = FindCommandString((void **)arg2, 8);
    if (cmd)
      Log("  Command (arg2 table): %s", cmd);
  }
  if (!cmd && IsValidPtr(arg1)) {
    cmd = FindCommandString((void **)arg1, 8);
    if (cmd)
      Log("  Command (arg1 table): %s", cmd);
  }
  if (!cmd && IsValidPtr(arg3)) {
    cmd = FindCommandString((void **)arg3, 8);
    if (cmd)
      Log("  Command (arg3 table): %s", cmd);
  }

  void *result = (void *)0; // Default to NULL (safer for pointers)

  if (cmd) {
    if (strcmp(cmd, "5!M0\\Qod8f") == 0) {
      Log("  -> ACTION: InitializeAuth");
      result = (void *)1; // Success
    } else if (strcmp(cmd, "5!M0SR6*Ag") == 0) {
      Log("  -> ACTION: CleanupAuth");
      result = (void *)1;
    } else if (strcmp(cmd, "5!M.g1cmZW") == 0) {
      Log("  -> ACTION: Int Return (Check 1)");
      result = (void *)1;
    }
    // Handle GetHash command (returns byte array)
    else if (strcmp(cmd, "5!M0q.6BLL") == 0) {
      Log("  -> ACTION: GetHash (Bytes)");
      // Return pointer to our fake hash buffer
      result = (void *)g_fakeHash;
    }
    // Handle other known integer/check commands
    // We return 1 (Success/True) for all of these to pass checks
    else if (strcmp(cmd, "5!M1#5!(_a") == 0 || strcmp(cmd, "5!M0=2ENlY") == 0 ||
             strcmp(cmd, "5!M.5-p'CK") == 0 || strcmp(cmd, "5!M0M0fq?T") == 0 ||
             strcmp(cmd, "5!M0`.Q]UM") == 0 || strcmp(cmd, "5!M/+-9F1I") == 0) {
      Log("  -> ACTION: Generic Check (returning 1)");
      result = (void *)1;
    }
    // Add more cases here as we identify them from logs
    else {
      Log("  -> ACTION: Unknown Command");
      // For unknown commands, returning 1 is often safer than 0 (NULL/False)
      // if the game expects a success code. But if it expects a pointer to
      // data, 1 crashes. We stick to 0 for unknown, unless identified.
    }
  } else {
    Log("  -> Unknown usage (no command string found)");
    // Fallback: if no command passed, maybe it's a direct init call?
    // But based on analysis, Load is always called with the string.
    result = (void *)1;
  }

  Log("  Returning %p", result);
  return result;
}

extern "C" __declspec(dllexport) void __cdecl Unload() {
  Log("Unload called!");
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID reserved) {
  switch (reason) {
  case DLL_PROCESS_ATTACH:
    DisableThreadLibraryCalls(hModule);
    Log("=== AUTH PROXY DLL LOADED ===");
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
