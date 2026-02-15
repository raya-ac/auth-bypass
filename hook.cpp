#define WIN32_LEAN_AND_MEAN
#include "hook.h"
#include <iphlpapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <windows.h>
#include <winsock2.h>

// #include <winternl.h> // Inside hook.h

// Function typing
// (Typedefs are now in hook.h)

pNtQuerySystemInformation Original_NtQuerySystemInformation = NULL;
pNtCreateFile Original_NtCreateFile = NULL;
pNtOpenFile Original_NtOpenFile = NULL;
pNtQueryValueKey Original_NtQueryValueKey = NULL;
pCreateFileW Original_CreateFileW = NULL;
pGetFileAttributesExW Original_GetFileAttributesExW = NULL;
pHttpSendRequestW Original_HttpSendRequestW = NULL;
pHttpSendRequestA Original_HttpSendRequestA = NULL;
pSend Original_Send = NULL;
pRecv Original_Recv = NULL;

// Structures for Code Integrity match
#define SystemCodeIntegrityInformation 103

typedef struct _MY_SYSTEM_CODEINTEGRITY_INFORMATION {
  ULONG Length;
  ULONG CodeIntegrityOptions;
} MY_SYSTEM_CODEINTEGRITY_INFORMATION, *PMY_SYSTEM_CODEINTEGRITY_INFORMATION;

#ifndef CODEINTEGRITY_OPTION_TESTSIGN
#define CODEINTEGRITY_OPTION_TESTSIGN 0x00000002
#endif

extern void Log(const char *fmt, ...);

#ifndef STATUS_NOT_IMPLEMENTED
#define STATUS_NOT_IMPLEMENTED ((NTSTATUS)0xC0000002L)
#endif

NTSTATUS WINAPI Hooked_NtQuerySystemInformation(
    SYSTEM_INFORMATION_CLASS SystemInformationClass, PVOID SystemInformation,
    ULONG SystemInformationLength, PULONG ReturnLength) {
  // Call original
  NTSTATUS status;
  if (Original_NtQuerySystemInformation) {
    status = Original_NtQuerySystemInformation(
        SystemInformationClass, SystemInformation, SystemInformationLength,
        ReturnLength);
  } else {
    // Fallback if original missing (shouldn't happen)
    // Try getting it again
    HMODULE hNtDll = GetModuleHandleA("ntdll.dll");
    pNtQuerySystemInformation trueFunc =
        (pNtQuerySystemInformation)GetProcAddress(hNtDll,
                                                  "NtQuerySystemInformation");
    status = trueFunc(SystemInformationClass, SystemInformation,
                      SystemInformationLength, ReturnLength);
  }

  // Generic Logging (Rate limited or brief)
  if (NT_SUCCESS(status) && SystemInformationClass != 5 &&
      SystemInformationClass != 2 &&
      SystemInformationClass != 8) { // Skip Process/Thread info (Spam)
    Log("[HOOK] NtQuerySystemInformation Class: %d (Len: %d)",
        SystemInformationClass, SystemInformationLength);
  }

  if (NT_SUCCESS(status)) {
    // ... Log skipped for brevity ...
    if (SystemInformationClass ==
        (SYSTEM_INFORMATION_CLASS)103) { // SystemCodeIntegrityInformation
      PMY_SYSTEM_CODEINTEGRITY_INFORMATION info =
          (PMY_SYSTEM_CODEINTEGRITY_INFORMATION)SystemInformation;
      // Log("       Flags: %X", info->CodeIntegrityOptions);

      // Force standard secure flags (1 = Enabled)
      // Clear high bits and TestSign/Debug
      info->CodeIntegrityOptions = 0x1;
      // Log("       Forced Flags to 0x1");
    } else if (SystemInformationClass == (SYSTEM_INFORMATION_CLASS)164) {
      // Class 164 (SystemCodeIntegrityPolicyInformation?)
      unsigned long *data = (unsigned long *)SystemInformation;
      if (SystemInformationLength >= 8) {
        Log("[HOOK] Intercepted Class 164. Data: %X %X", data[0], data[1]);

        // FORCE 0x1 (Standard Enabled)
        if (data[0] != 0x1) {
          data[0] = 0x1;
          Log("       [AUTO-PATCH] Forced Class 164 to 0x1");
        }

        // Also clear Offset 4 just in case
        if (data[1] & 0x2) {
          data[1] &= ~0x2;
          Log("       [AUTO-PATCH] Clr Bit 2 (Offset 4)");
        }
      }
    } else if (SystemInformationClass == (SYSTEM_INFORMATION_CLASS)182) {
      // Hex dump the result
      unsigned char *p = (unsigned char *)SystemInformation;
      if (SystemInformationLength >= 8 && p) {
        // Log("[HOOK] Class 182 (Len %d) Data: %02X %02X %02X %02X %02X %02X
        // %02X %02X...",
        //    SystemInformationLength, p[0], p[1], p[2], p[3], p[4], p[5], p[6],
        //    p[7]);

        DWORD *pOpts0 = (DWORD *)p;
        DWORD *pOpts4 = (DWORD *)(p + 4);

        // Check Offset 0 for TestSign(2)
        if (*pOpts0 & 0x2) {
          *pOpts0 &= ~0x2;
          // Log("       [AUTO-PATCH] Cleared TestSign from OFFSET 0");
        }

        // Check Offset 4 for TestSign(2) OR Debug (4)
        if (*pOpts4 & (0x00000002 | 0x00000004)) {
          *pOpts4 &= ~(0x00000002 | 0x00000004);
          // Log("       [AUTO-PATCH] Cleared TestSign/Debug from OFFSET 4");
        }
      }
    } else if (
        SystemInformationClass ==
        (SYSTEM_INFORMATION_CLASS)35) { // SystemKernelDebuggerInformation
      // struct { BOOLEAN DebuggerEnabled; BOOLEAN DebuggerNotPresent; }
      unsigned char *p = (unsigned char *)SystemInformation;
      if (SystemInformationLength >= 2) {
        Log("[HOOK] Class 35 (Debugger). Orig: %02X %02X", p[0], p[1]);
        p[0] = 0; // DebuggerEnabled = FALSE
        p[1] = 1; // DebuggerNotPresent = TRUE
        Log("       [AUTO-PATCH] Forced Debugger OFF");
      }
    }
  }
  return status;
}

// Registry Hook
pRegQueryValueExW Original_RegQueryValueExW = NULL;
LONG WINAPI Hook_RegQueryValueExW(HKEY hKey, LPCWSTR lpValueName,
                                  LPDWORD lpReserved, LPDWORD lpType,
                                  LPBYTE lpData, LPDWORD lpcbData) {

  // Call Original First
  LONG result = Original_RegQueryValueExW(hKey, lpValueName, lpReserved, lpType,
                                          lpData, lpcbData);

  if (result == ERROR_SUCCESS && lpValueName != NULL) {
    char name[256];
    size_t converted = 0;
    wcstombs_s(&converted, name, 256, lpValueName, 255);
    name[255] = 0;

    // Log ALL registry queries to SystemStartOptions just in case
    if (strstr(name, "SystemStartOptions")) {
      Log("[REG-HOOK] Query Value: %s", name);
      if (lpData && lpcbData && *lpcbData > 0) {
        wchar_t *dataStr = (wchar_t *)lpData;
        wchar_t *match = wcsstr(dataStr, L"TESTSIGNING");
        if (match) {
          Log("           [AUTO-PATCH] Found TESTSIGNING in Registry Data! "
              "Removing it...");
          size_t chars_to_replace = wcslen(L"TESTSIGNING");
          size_t remaining_wchars_in_buffer =
              (*lpcbData / sizeof(wchar_t)) - (match - dataStr);

          if (chars_to_replace <= remaining_wchars_in_buffer) {
            for (size_t i = 0; i < chars_to_replace; i++) {
              match[i] = L' ';
            }
            Log("           [AUTO-PATCH] Replaced with spaces.");
          }
        }
      }
    }
  }
  return result;
}

// -----------------------------------------------------------------------------
// Hook: CreateProcessW (External Command Check)
// -----------------------------------------------------------------------------
typedef BOOL(WINAPI *pCreateProcessW)(LPCWSTR, LPWSTR, LPSECURITY_ATTRIBUTES,
                                      LPSECURITY_ATTRIBUTES, BOOL, DWORD,
                                      LPVOID, LPCWSTR, LPSTARTUPINFOW,
                                      LPPROCESS_INFORMATION);
pCreateProcessW Original_CreateProcessW = NULL;

BOOL WINAPI Hooked_CreateProcessW(
    LPCWSTR lpApplicationName, LPWSTR lpCommandLine,
    LPSECURITY_ATTRIBUTES lpProcessAttributes,
    LPSECURITY_ATTRIBUTES lpThreadAttributes, BOOL bInheritHandles,
    DWORD dwCreationFlags, LPVOID lpEnvironment, LPCWSTR lpCurrentDirectory,
    LPSTARTUPINFOW lpStartupInfo, LPPROCESS_INFORMATION lpProcessInformation) {
  if (lpCommandLine) {
    char cmd[1024];
    size_t converted = 0;
    wcstombs_s(&converted, cmd, 1024, lpCommandLine, 1023);
    cmd[1023] = 0;

    Log("[PROCESS] Creating Process: %s", cmd);

    // Block bcdedit or other integrity checks?
    if (strstr(cmd, "bcdedit") || strstr(cmd, "SystemInfo")) {
      Log("[PROCESS] BLOCKED Suspicious Process: %s", cmd);
      SetLastError(ERROR_ACCESS_DENIED);
      return FALSE;
    }
  }

  return Original_CreateProcessW(
      lpApplicationName, lpCommandLine, lpProcessAttributes, lpThreadAttributes,
      bInheritHandles, dwCreationFlags, lpEnvironment, lpCurrentDirectory,
      lpStartupInfo, lpProcessInformation);
}

// NtQueryValueKey Hook
NTSTATUS WINAPI Hooked_NtQueryValueKey(
    HANDLE KeyHandle, PUNICODE_STRING ValueName,
    KEY_VALUE_INFORMATION_CLASS KeyValueInformationClass,
    PVOID KeyValueInformation, ULONG Length, PULONG ResultLength) {
  NTSTATUS status;
  if (Original_NtQueryValueKey) {
    status =
        Original_NtQueryValueKey(KeyHandle, ValueName, KeyValueInformationClass,
                                 KeyValueInformation, Length, ResultLength);
  } else {
    HMODULE hNtDll = GetModuleHandleA("ntdll.dll");
    pNtQueryValueKey trueFunc =
        (pNtQueryValueKey)GetProcAddress(hNtDll, "NtQueryValueKey");
    if (trueFunc)
      status = trueFunc(KeyHandle, ValueName, KeyValueInformationClass,
                        KeyValueInformation, Length, ResultLength);
    else
      return STATUS_NOT_IMPLEMENTED;
  }

  if (NT_SUCCESS(status) && ValueName && ValueName->Buffer &&
      ValueName->Length > 0) {

    // Generic Log (Filter noisy ones)
    // wchar_t nameBuf[256];
    // size_t lenCopy = min(255, ValueName->Length / 2);
    // wcsncpy_s(nameBuf, ValueName->Buffer, lenCopy);
    // nameBuf[lenCopy] = 0;
    // Log("[ValueKey] %S", nameBuf);

    // Check for "SystemStartOptions"
    if (Length >= 0 && KeyValueInformation) {
      // We can check if ValueName contains "SystemStartOptions"
      // Since ValueName is UNICODE_STRING, buffer might not be null terminated
      // at Length/2. But usually it is.
      if (_wcsnicmp(ValueName->Buffer, L"SystemStartOptions",
                    ValueName->Length / 2) == 0) {
        Log("[HOOK] Intercepted NtQueryValueKey for SystemStartOptions!");
        if (KeyValueInformationClass == KeyValuePartialInformation) {
          PKEY_VALUE_PARTIAL_INFORMATION info =
              (PKEY_VALUE_PARTIAL_INFORMATION)KeyValueInformation;
          // Prevent reading past buffer
          if ((ULONG_PTR)info + sizeof(KEY_VALUE_PARTIAL_INFORMATION) <=
              (ULONG_PTR)KeyValueInformation + Length) {
            if (info->Type == REG_SZ && info->DataLength > 0) {
              wchar_t *str = (wchar_t *)info->Data;
              // Search and Destroy "TESTSIGNING"
              // Scan assuming data is within KeyValueInformation + Length
              // Safe bound check
              for (ULONG i = 0; i < (info->DataLength / 2) - 11; i++) {
                if (_wcsnicmp(&str[i], L"TESTSIGNING", 11) == 0) {
                  // Overwrite
                  for (int j = 0; j < 11; j++)
                    str[i + j] = L' ';
                  Log("       [AUTO-PATCH] Removed TESTSIGNING from Registry!");
                }
              }
            }
          }
        }
      }
    }
  }
  return status;
}

// File Redirection Hooks
// Safe Logger
void SafeLog(const wchar_t *format, ...) {
  static volatile LONG locking = 0;
  if (InterlockedCompareExchange(&locking, 1, 0) == 1)
    return; // Recursion guard

  wchar_t buffer[1024];
  va_list args;
  va_start(args, format);
  _vsnwprintf_s(buffer, _TRUNCATE, format, args);
  va_end(args);

  // Write to debug file
  HANDLE hLog =
      Original_CreateFileW(L"C:\\Users\\ari\\Desktop\\osud\\hook_debug.log",
                           FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE,
                           NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
  if (hLog != INVALID_HANDLE_VALUE) {
    char mbBuffer[2048];
    int len = WideCharToMultiByte(CP_UTF8, 0, buffer, -1, mbBuffer,
                                  sizeof(mbBuffer), NULL, NULL);
    if (len > 0) {
      DWORD written;
      WriteFile(hLog, mbBuffer, len - 1, &written, NULL);
      WriteFile(hLog, "\r\n", 2, &written, NULL);
    }
    CloseHandle(hLog);
  }
}

HANDLE WINAPI Hooked_CreateFileW(LPCWSTR lpFileName, DWORD dwDesiredAccess,
                                 DWORD dwShareMode,
                                 LPSECURITY_ATTRIBUTES lpSecurityAttributes,
                                 DWORD dwCreationDisposition,
                                 DWORD dwFlagsAndAttributes,
                                 HANDLE hTemplateFile) {
  // Check if targeting osu!auth.dll
  if (lpFileName) {
    size_t len = wcslen(lpFileName);
    if (len >= 12) {
      const wchar_t *suffix = lpFileName + len - 12;
      if (_wcsnicmp(suffix, L"osu!auth.dll", 12) == 0) {
        // Redirect to backup
        wchar_t backupPath[MAX_PATH];
        wcscpy_s(backupPath, MAX_PATH, lpFileName);
        wcscat_s(backupPath, MAX_PATH, L".backup");

        // Try opening backup directly via ORIGINAL function
        HANDLE hBackup = Original_CreateFileW(
            backupPath, dwDesiredAccess, dwShareMode, lpSecurityAttributes,
            dwCreationDisposition, dwFlagsAndAttributes, hTemplateFile);
        if (hBackup != INVALID_HANDLE_VALUE) {
          SafeLog(L"[CreateFileW] REDIRECT SUCCESS: %s", lpFileName);
          return hBackup;
        } else {
          SafeLog(L"[CreateFileW] REDIRECT FAIL: %s", lpFileName);
        }
      }
    }
  }
  return Original_CreateFileW(lpFileName, dwDesiredAccess, dwShareMode,
                              lpSecurityAttributes, dwCreationDisposition,
                              dwFlagsAndAttributes, hTemplateFile);
}

BOOL WINAPI Hooked_GetFileAttributesExW(LPCWSTR lpFileName,
                                        GET_FILEEX_INFO_LEVELS fInfoLevelId,
                                        LPVOID lpFileInformation) {
  if (lpFileName) {
    size_t len = wcslen(lpFileName);
    if (len >= 12) {
      const wchar_t *suffix = lpFileName + len - 12;
      if (_wcsnicmp(suffix, L"osu!auth.dll", 12) == 0) {
        // Redirect to backup
        wchar_t backupPath[MAX_PATH];
        wcscpy_s(backupPath, MAX_PATH, lpFileName);
        wcscat_s(backupPath, MAX_PATH, L".backup");

        // Try getting attributes of backup via ORIGINAL function
        if (Original_GetFileAttributesExW(backupPath, fInfoLevelId,
                                          lpFileInformation)) {
          SafeLog(L"[GetFileAttributesExW] REDIRECT SUCCESS: %s", lpFileName);
          return TRUE;
        } else {
          SafeLog(L"[GetFileAttributesExW] REDIRECT FAIL: %s", lpFileName);
        }
      }
    }
  }
  return Original_GetFileAttributesExW(lpFileName, fInfoLevelId,
                                       lpFileInformation);
}

// IAT Hook Helper
bool HookIAT(const char *moduleName, const char *importedModuleName,
             const char *functionName, void *newFunc, void **oldFunc) {
  HMODULE hModule = GetModuleHandleA(moduleName);
  if (!hModule) {
    hModule = GetModuleHandle(NULL);
  } // Default to current exe
  if (!hModule)
    return false;

  // Manual PE Parsing
  PIMAGE_DOS_HEADER dos = (PIMAGE_DOS_HEADER)hModule;
  if (dos->e_magic != IMAGE_DOS_SIGNATURE)
    return false;
  PIMAGE_NT_HEADERS nt = (PIMAGE_NT_HEADERS)((BYTE *)hModule + dos->e_lfanew);
  if (nt->Signature != IMAGE_NT_SIGNATURE)
    return false;

  DWORD importRva =
      nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT]
          .VirtualAddress;
  if (importRva == 0)
    return false;

  PIMAGE_IMPORT_DESCRIPTOR pImportDesc =
      (PIMAGE_IMPORT_DESCRIPTOR)((BYTE *)hModule + importRva);

  // Iterate imports
  while (pImportDesc->Name) {
    char *name = (char *)((BYTE *)hModule + pImportDesc->Name);
    if (_stricmp(name, importedModuleName) == 0) {
      // Found the DLL
      PIMAGE_THUNK_DATA pThunk =
          (PIMAGE_THUNK_DATA)((BYTE *)hModule + pImportDesc->FirstThunk);
      PIMAGE_THUNK_DATA pOrgThunk =
          (PIMAGE_THUNK_DATA)((BYTE *)hModule +
                              pImportDesc->OriginalFirstThunk);

      while (pThunk->u1.Function) {
        // Check by name if possible, or assume order matches if
        // OriginalFirstThunk is valid
        char *funcName = NULL;
        if (pOrgThunk && (pOrgThunk->u1.Ordinal & IMAGE_ORDINAL_FLAG) == 0) {
          PIMAGE_IMPORT_BY_NAME pImport =
              (PIMAGE_IMPORT_BY_NAME)((BYTE *)hModule +
                                      pOrgThunk->u1.AddressOfData);
          funcName = (char *)pImport->Name;

          if (funcName && _stricmp(funcName, functionName) == 0) {
            // Found function
            DWORD oldProtect;
            if (VirtualProtect(&pThunk->u1.Function, sizeof(DWORD),
                               PAGE_READWRITE, &oldProtect)) {
              if (oldFunc)
                *oldFunc = (void *)pThunk->u1.Function;
              pThunk->u1.Function = (DWORD)(uintptr_t)newFunc;
              VirtualProtect(&pThunk->u1.Function, sizeof(DWORD), oldProtect,
                             &oldProtect);
              Log("[HOOK] Installed IAT Hook for %s", functionName);
              return true;
            }
          }
        }
        pThunk++;
        if (pOrgThunk)
          pOrgThunk++;
      }
    }
    pImportDesc++;
  }
  return false;
}

// Inline Hook Helper (Simple 5-byte)
bool HookInline(const char *moduleName, const char *functionName, void *newFunc,
                void **oldFunc) {
  HMODULE hModule = GetModuleHandleA(moduleName);
  if (!hModule)
    hModule = LoadLibraryA(moduleName);
  if (!hModule)
    return false;

  void *targetFunc = (void *)GetProcAddress(hModule, functionName);
  if (!targetFunc)
    return false;

  // Allocate Trampoline
  void *trampoline =
      VirtualAlloc(NULL, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
  if (!trampoline)
    return false;

  // Copy original 5 bytes to trampoline
  memcpy(trampoline, targetFunc, 5);

  // Create JMP back to Target+5 in Trampoline
  BYTE *trampByte = (BYTE *)trampoline + 5;
  *trampByte = 0xE9;
  *(DWORD *)(trampByte + 1) =
      ((uintptr_t)targetFunc + 5) - ((uintptr_t)trampoline + 5) - 5;

  // Default: Set oldFunc to trampoline so we can call original
  if (oldFunc)
    *oldFunc = trampoline;

  // Overwrite Target with JMP to NewFunc
  DWORD oldProtect;
  if (VirtualProtect(targetFunc, 5, PAGE_EXECUTE_READWRITE, &oldProtect)) {
    BYTE *targetByte = (BYTE *)targetFunc;
    *targetByte = 0xE9;
    *(DWORD *)(targetByte + 1) = (uintptr_t)newFunc - (uintptr_t)targetFunc - 5;

    VirtualProtect(targetFunc, 5, oldProtect, &oldProtect);
    FlushInstructionCache(GetCurrentProcess(), targetFunc, 5);
    Log("[HOOK] Installed Inline Hook for %s at %p", functionName, targetFunc);
    return true;
  }

  return false;
}

#ifndef STATUS_NOT_IMPLEMENTED
#define STATUS_NOT_IMPLEMENTED ((NTSTATUS)0xC0000002L)
#endif

NTSTATUS WINAPI Hooked_NtCreateFile(
    PHANDLE FileHandle, ACCESS_MASK DesiredAccess,
    POBJECT_ATTRIBUTES ObjectAttributes, PIO_STATUS_BLOCK IoStatusBlock,
    PLARGE_INTEGER AllocationSize, ULONG FileAttributes, ULONG ShareAccess,
    ULONG CreateDisposition, ULONG CreateOptions, PVOID EaBuffer,
    ULONG EaLength) {
  if (ObjectAttributes && ObjectAttributes->ObjectName &&
      ObjectAttributes->ObjectName->Buffer) {
    UNICODE_STRING *name = ObjectAttributes->ObjectName;
    if (name->Length > 24) {
      wchar_t *buf = name->Buffer;
      int numChars = name->Length / 2;
      if (numChars >= 12) {
        if (_wcsnicmp(buf + numChars - 12, L"osu!auth.dll", 12) == 0) {
          SafeLog(L"[NtCreateFile] Intercepted access to osu!auth.dll");

          wchar_t newPath[MAX_PATH];
          if (numChars < MAX_PATH - 10) {
            memcpy(newPath, buf, name->Length);
            newPath[numChars] = 0;
            wcscat_s(newPath, MAX_PATH, L".backup");

            UNICODE_STRING newName;
            newName.Buffer = newPath;
            newName.Length = (USHORT)(wcslen(newPath) * 2);
            newName.MaximumLength = (USHORT)(sizeof(newPath));

            OBJECT_ATTRIBUTES newAttrs = *ObjectAttributes;
            newAttrs.ObjectName = &newName;

            NTSTATUS status = Original_NtCreateFile(
                FileHandle, DesiredAccess, &newAttrs, IoStatusBlock,
                AllocationSize, FileAttributes, ShareAccess, CreateDisposition,
                CreateOptions, EaBuffer, EaLength);

            if (NT_SUCCESS(status)) {
              SafeLog(L"[NtCreateFile] SUCCESS Redirect to .backup");
              return status;
            }
            SafeLog(L"[NtCreateFile] FAILED Redirect (Status: %X)", status);
          }
        }
      }
    }
  }
  return Original_NtCreateFile(FileHandle, DesiredAccess, ObjectAttributes,
                               IoStatusBlock, AllocationSize, FileAttributes,
                               ShareAccess, CreateDisposition, CreateOptions,
                               EaBuffer, EaLength);
}

NTSTATUS WINAPI Hooked_NtOpenFile(PHANDLE FileHandle, ACCESS_MASK DesiredAccess,
                                  POBJECT_ATTRIBUTES ObjectAttributes,
                                  PIO_STATUS_BLOCK IoStatusBlock,
                                  ULONG ShareAccess, ULONG OpenOptions) {
  if (ObjectAttributes && ObjectAttributes->ObjectName &&
      ObjectAttributes->ObjectName->Buffer) {
    UNICODE_STRING *name = ObjectAttributes->ObjectName;
    if (name->Length > 24) {
      wchar_t *buf = name->Buffer;
      int numChars = name->Length / 2;
      if (numChars >= 12) {
        if (_wcsnicmp(buf + numChars - 12, L"osu!auth.dll", 12) == 0) {
          SafeLog(L"[NtOpenFile] Intercepted access to osu!auth.dll");

          wchar_t newPath[MAX_PATH];
          if (numChars < MAX_PATH - 10) {
            memcpy(newPath, buf, name->Length);
            newPath[numChars] = 0;
            wcscat_s(newPath, MAX_PATH, L".backup");

            UNICODE_STRING newName;
            newName.Buffer = newPath;
            newName.Length = (USHORT)(wcslen(newPath) * 2);
            newName.MaximumLength = (USHORT)(sizeof(newPath));

            OBJECT_ATTRIBUTES newAttrs = *ObjectAttributes;
            newAttrs.ObjectName = &newName;

            NTSTATUS status =
                Original_NtOpenFile(FileHandle, DesiredAccess, &newAttrs,
                                    IoStatusBlock, ShareAccess, OpenOptions);

            if (NT_SUCCESS(status)) {
              SafeLog(L"[NtOpenFile] SUCCESS Redirect to .backup");
              return status;
            }
            SafeLog(L"[NtOpenFile] FAILED Redirect (Status: %X)", status);
          }
        }
      }
    }
  }
  return Original_NtOpenFile(FileHandle, DesiredAccess, ObjectAttributes,
                             IoStatusBlock, ShareAccess, OpenOptions);
}

// ============= WinINet Hooks for Bancho Version Spoofing =============

BOOL WINAPI Hooked_HttpSendRequestW(HINTERNET hRequest, LPCWSTR lpszHeaders,
                                    DWORD dwHeadersLength, LPVOID lpOptional,
                                    DWORD dwOptionalLength) {
  Log("[HTTP] HttpSendRequestW called");

  // Log headers if present
  if (lpszHeaders && dwHeadersLength > 0) {
    // Convert to ANSI for logging (limited chars)
    char headerBuf[512] = {0};
    WideCharToMultiByte(CP_UTF8, 0, lpszHeaders, min(dwHeadersLength, 200),
                        headerBuf, sizeof(headerBuf) - 1, NULL, NULL);
    Log("[HTTP] Headers: %.400s", headerBuf);
  }

  // Log optional data (body) if present
  if (lpOptional && dwOptionalLength > 0) {
    // Check if it contains version info
    char *body = (char *)lpOptional;
    Log("[HTTP] Body length: %lu", dwOptionalLength);

    // Log first 200 bytes of body
    char bodyPreview[201] = {0};
    memcpy(bodyPreview, body, min(dwOptionalLength, 200));
    Log("[HTTP] Body preview: %.200s", bodyPreview);
  }

  return Original_HttpSendRequestW(hRequest, lpszHeaders, dwHeadersLength,
                                   lpOptional, dwOptionalLength);
}

BOOL WINAPI Hooked_HttpSendRequestA(HINTERNET hRequest, LPCSTR lpszHeaders,
                                    DWORD dwHeadersLength, LPVOID lpOptional,
                                    DWORD dwOptionalLength) {
  Log("[HTTP] HttpSendRequestA called");

  // Log headers if present
  if (lpszHeaders && dwHeadersLength > 0) {
    Log("[HTTP] Headers: %.400s", lpszHeaders);
  }

  // Log optional data (body) if present
  if (lpOptional && dwOptionalLength > 0) {
    Log("[HTTP] Body length: %lu", dwOptionalLength);

    // Log first 200 bytes of body
    char bodyPreview[201] = {0};
    memcpy(bodyPreview, lpOptional, min(dwOptionalLength, 200));
    Log("[HTTP] Body preview: %.200s", bodyPreview);
  }

  return Original_HttpSendRequestA(hRequest, lpszHeaders, dwHeadersLength,
                                   lpOptional, dwOptionalLength);
}

// ============= Winsock Hooks for Lower-Level Traffic =============

int __stdcall Hooked_Send(SOCKET s, const char *buf, int len, int flags) {
  if (buf && len > 0) {
    // Log first 300 bytes of each packet to find version info
    Log("[SOCKET] send() called, len=%d", len);

    // Check if this looks like HTTP traffic
    if (len > 4 &&
        (strncmp(buf, "GET ", 4) == 0 || strncmp(buf, "POST", 4) == 0 ||
         strncmp(buf, "HTTP", 4) == 0)) {
      Log("[SOCKET] HTTP traffic detected!");
      // Log more of HTTP traffic
      char preview[401] = {0};
      memcpy(preview, buf, min(len, 400));
      // Replace non-printable chars with dots for logging
      for (int i = 0; i < 400 && preview[i]; i++) {
        if (preview[i] < 32 && preview[i] != '\n' && preview[i] != '\r')
          preview[i] = '.';
      }
      Log("[SOCKET] HTTP: %s", preview);
    } else {
      // Log first 100 bytes as hex for binary protocols
      char hexBuf[601] = {0};
      int hexLen = min(len, 100);
      for (int i = 0; i < hexLen; i++) {
        sprintf(hexBuf + i * 3, "%02X ", (unsigned char)buf[i]);
      }
      Log("[SOCKET] Data (hex): %s", hexBuf);

      // Also try to show as string if it looks printable
      bool printable = true;
      for (int i = 0; i < min(len, 50) && printable; i++) {
        unsigned char c = (unsigned char)buf[i];
        if (c < 32 && c != '\n' && c != '\r' && c != '\t')
          printable = false;
      }
      if (printable && len > 0) {
        char strBuf[101] = {0};
        memcpy(strBuf, buf, min(len, 100));
        Log("[SOCKET] Data (str): %.100s", strBuf);
      }
    }
  }

  return Original_Send(s, buf, len, flags);
}

// --- HWID Spoofing ---

// IPHLPAPI GetAdaptersInfo
typedef DWORD(WINAPI *pGetAdaptersInfo)(PIP_ADAPTER_INFO pAdapterInfo,
                                        PULONG pOutBufLen);
pGetAdaptersInfo Original_GetAdaptersInfo = NULL;

DWORD WINAPI Hooked_GetAdaptersInfo(PIP_ADAPTER_INFO pAdapterInfo,
                                    PULONG pOutBufLen) {
  DWORD result = Original_GetAdaptersInfo(pAdapterInfo, pOutBufLen);

  if (result == NO_ERROR && pAdapterInfo) {
    Log("[HOOK] GetAdaptersInfo called - Spoofing MACs");
    PIP_ADAPTER_INFO current = pAdapterInfo;
    while (current) {
      // Randomize MAC address
      for (int i = 0; i < (int)current->AddressLength; i++) {
        current->Address[i] = (BYTE)(rand() % 256);
      }
      // Generate valid Organizationally Unique Identifier (OUI) locally
      // administrated
      if (current->AddressLength >= 1) {
        current->Address[0] &= 0xFE; // Clear multicast bit
        current->Address[0] |= 0x02; // Set local bit
      }

      Log("       Spoofed MAC: %02X-%02X-%02X-%02X-%02X-%02X",
          current->Address[0], current->Address[1], current->Address[2],
          current->Address[3], current->Address[4], current->Address[5]);

      current = current->Next;
    }
  }
  return result;
}

// KERNEL32 GetVolumeInformationW
typedef BOOL(WINAPI *pGetVolumeInformationW)(
    LPCWSTR lpRootPathName, LPWSTR lpVolumeNameBuffer, DWORD nVolumeNameSize,
    LPDWORD lpVolumeSerialNumber, LPDWORD lpMaximumComponentLength,
    LPDWORD lpFileSystemFlags, LPWSTR lpFileSystemNameBuffer,
    DWORD nFileSystemNameSize);
pGetVolumeInformationW Original_GetVolumeInformationW = NULL;

BOOL WINAPI Hooked_GetVolumeInformationW(
    LPCWSTR lpRootPathName, LPWSTR lpVolumeNameBuffer, DWORD nVolumeNameSize,
    LPDWORD lpVolumeSerialNumber, LPDWORD lpMaximumComponentLength,
    LPDWORD lpFileSystemFlags, LPWSTR lpFileSystemNameBuffer,
    DWORD nFileSystemNameSize) {
  BOOL result = Original_GetVolumeInformationW(
      lpRootPathName, lpVolumeNameBuffer, nVolumeNameSize, lpVolumeSerialNumber,
      lpMaximumComponentLength, lpFileSystemFlags, lpFileSystemNameBuffer,
      nFileSystemNameSize);

  if (result && lpVolumeSerialNumber) {
    DWORD oldSerial = *lpVolumeSerialNumber;
    // Simple randomization based on time or just static junk
    // We want it to be constant per session but different from real?
    // Or totally random every call? Random might look suspicious if called
    // multiple times. Let's make it deterministic per session or just
    // consistent junk.
    *lpVolumeSerialNumber = 0xDEADBEEF + (GetTickCount() & 0xFFFF);

    Log("[HOOK] GetVolumeInformationW called. Spoofed Serial: %08X -> %08X",
        oldSerial, *lpVolumeSerialNumber);
  }
  return result;
}

void InstallHooks() {
  Log("[HOOK] Installing hooks...");

  // Need to load IPHLPAPI.DLL for GetAdaptersInfo
  LoadLibraryA("iphlpapi.dll");

  void *original =
      NULL; // This was missing from the provided snippet, added for consistency

  // 1. NtQuerySystemInformation
  if (!HookInline("ntdll.dll", "NtQuerySystemInformation",
                  (void *)Hooked_NtQuerySystemInformation,
                  (void **)&Original_NtQuerySystemInformation)) {
    Log("[HOOK] FAILED to hook NtQuerySystemInformation");
  } else {
    Log("[HOOK] Installed Inline Hook for NtQuerySystemInformation at %p",
        Original_NtQuerySystemInformation);
  }

  // Hook GetAdaptersInfo
  if (!HookInline("iphlpapi.dll", "GetAdaptersInfo",
                  (void *)Hooked_GetAdaptersInfo,
                  (void **)&Original_GetAdaptersInfo)) {
    Log("[HOOK] FAILED to hook GetAdaptersInfo");
  } else {
    Log("[HOOK] Installed Inline Hook for GetAdaptersInfo");
  }

  // Hook GetVolumeInformationW
  if (!HookInline("kernel32.dll", "GetVolumeInformationW",
                  (void *)Hooked_GetVolumeInformationW,
                  (void **)&Original_GetVolumeInformationW)) {
    Log("[HOOK] FAILED to hook GetVolumeInformationW");
  } else {
    Log("[HOOK] Installed Inline Hook for GetVolumeInformationW");
  }

  // The following hooks are from the original InstallHooks, re-added to
  // complete the function.
  // 2. NtQueryValueKey
  if (HookInline("ntdll.dll", "NtQueryValueKey", (void *)Hooked_NtQueryValueKey,
                 &original)) {
    Original_NtQueryValueKey = (pNtQueryValueKey)original;
    Log("[HOOK] Installed NtQueryValueKey.");
  } else {
    Log("[HOOK] FAILED to install NtQueryValueKey.");
  }

  // 3. RegQueryValueExW
  if (!HookInline("advapi32.dll", "RegQueryValueExW",
                  (void *)Hook_RegQueryValueExW,
                  (void **)&Original_RegQueryValueExW)) {
    Log("[HOOK] FAILED to hook RegQueryValueExW (trying KernelBase.dll...)");
    if (!HookInline("KernelBase.dll", "RegQueryValueExW",
                    (void *)Hook_RegQueryValueExW,
                    (void **)&Original_RegQueryValueExW)) {
      Log("[HOOK] FAILED to hook RegQueryValueExW.");
    } else {
      Log("[HOOK] Installed RegQueryValueExW (KernelBase)");
    }
  } else {
    Log("[HOOK] Installed RegQueryValueExW (Advapi32)");
  }

  // 4. CreateProcessW
  if (!HookInline("kernel32.dll", "CreateProcessW",
                  (void *)Hooked_CreateProcessW,
                  (void **)&Original_CreateProcessW)) {
    Log("[HOOK] FAILED to hook CreateProcessW.");
  } else {
    Log("[HOOK] Installed CreateProcessW.");
  }

  // 5. HttpSendRequestW (WinINet) for Bancho version spoofing
  if (!HookInline("wininet.dll", "HttpSendRequestW",
                  (void *)Hooked_HttpSendRequestW,
                  (void **)&Original_HttpSendRequestW)) {
    Log("[HOOK] FAILED to hook HttpSendRequestW.");
  } else {
    Log("[HOOK] Installed HttpSendRequestW.");
  }

  // 6. HttpSendRequestA (WinINet)
  if (!HookInline("wininet.dll", "HttpSendRequestA",
                  (void *)Hooked_HttpSendRequestA,
                  (void **)&Original_HttpSendRequestA)) {
    Log("[HOOK] FAILED to hook HttpSendRequestA.");
  } else {
    Log("[HOOK] Installed HttpSendRequestA.");
  }

  // 7. Winsock send() - .NET uses this directly
  if (!HookInline("ws2_32.dll", "send", (void *)Hooked_Send,
                  (void **)&Original_Send)) {
    Log("[HOOK] FAILED to hook ws2_32.dll send().");
  } else {
    Log("[HOOK] Installed ws2_32.dll send().");
  }

  // 8-11: File hooks DISABLED for stability testing
  /*
  if (!HookInline("KernelBase.dll", "CreateFileW", (void *)Hooked_CreateFileW,
                  (void **)&Original_CreateFileW)) {
    Log("[HOOK] FAILED to hook CreateFileW.");
  } else {
    Log("[HOOK] Installed CreateFileW.");
  }

  if (!HookInline("KernelBase.dll", "GetFileAttributesExW",
                  (void *)Hooked_GetFileAttributesExW,
                  (void **)&Original_GetFileAttributesExW)) {
    Log("[HOOK] FAILED to hook GetFileAttributesExW.");
  } else {
    Log("[HOOK] Installed GetFileAttributesExW.");
  }
  */
}

void RemoveHooks() {
  // Ideally restore IAT, but for proxy we assume process exit cleans up.
}
