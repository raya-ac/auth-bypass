/*
 * watches for osu to start then injects the bypass dll
 * pretty simple - just loops looking for the process
 */

#include <stdio.h>
#include <string.h>
#include <tlhelp32.h>
#include <windows.h>


#pragma comment(lib, "advapi32.lib")

// need this to open processes we dont own
BOOL EnableDebugPrivilege() {
  HANDLE hToken;
  TOKEN_PRIVILEGES tp;
  LUID luid;

  if (!OpenProcessToken(GetCurrentProcess(),
                        TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &hToken))
    return FALSE;

  if (!LookupPrivilegeValue(NULL, SE_DEBUG_NAME, &luid)) {
    CloseHandle(hToken);
    return FALSE;
  }

  tp.PrivilegeCount = 1;
  tp.Privileges[0].Luid = luid;
  tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;

  AdjustTokenPrivileges(hToken, FALSE, &tp, sizeof(tp), NULL, NULL);
  CloseHandle(hToken);
  return GetLastError() == ERROR_SUCCESS;
}

// look through running processes to find our target
DWORD FindProcessByName(const char *processName) {
  HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
  if (snapshot == INVALID_HANDLE_VALUE)
    return 0;

  PROCESSENTRY32 pe32;
  pe32.dwSize = sizeof(pe32);

  if (Process32First(snapshot, &pe32)) {
    do {
      if (_stricmp(pe32.szExeFile, processName) == 0) {
        CloseHandle(snapshot);
        return pe32.th32ProcessID;
      }
    } while (Process32Next(snapshot, &pe32));
  }

  CloseHandle(snapshot);
  return 0;
}

// the classic CreateRemoteThread injection technique
BOOL InjectDLL(DWORD pid, const char *dllPath) {
  HANDLE hProcess = OpenProcess(PROCESS_ALL_ACCESS, FALSE, pid);
  if (!hProcess) {
    printf("[!] Failed to open process: %lu\n", GetLastError());
    return FALSE;
  }

  // stick our dll path in the target's memory
  size_t pathLen = strlen(dllPath) + 1;
  LPVOID remotePath = VirtualAllocEx(hProcess, NULL, pathLen,
                                     MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
  if (!remotePath) {
    printf("[!] Failed to allocate memory: %lu\n", GetLastError());
    CloseHandle(hProcess);
    return FALSE;
  }

  // copy the path string over
  if (!WriteProcessMemory(hProcess, remotePath, dllPath, pathLen, NULL)) {
    printf("[!] Failed to write memory: %lu\n", GetLastError());
    VirtualFreeEx(hProcess, remotePath, 0, MEM_RELEASE);
    CloseHandle(hProcess);
    return FALSE;
  }

  // find LoadLibraryA so we can call it remotely
  LPVOID loadLibAddr =
      (LPVOID)GetProcAddress(GetModuleHandleA("kernel32.dll"), "LoadLibraryA");
  if (!loadLibAddr) {
    printf("[!] Failed to get LoadLibraryA address\n");
    VirtualFreeEx(hProcess, remotePath, 0, MEM_RELEASE);
    CloseHandle(hProcess);
    return FALSE;
  }

  // spawn a thread in the target that calls LoadLibraryA(our_dll)
  HANDLE hThread =
      CreateRemoteThread(hProcess, NULL, 0, (LPTHREAD_START_ROUTINE)loadLibAddr,
                         remotePath, 0, NULL);
  if (!hThread) {
    printf("[!] Failed to create remote thread: %lu\n", GetLastError());
    VirtualFreeEx(hProcess, remotePath, 0, MEM_RELEASE);
    CloseHandle(hProcess);
    return FALSE;
  }

  // give it a sec to load
  WaitForSingleObject(hThread, 5000);

  DWORD exitCode;
  GetExitCodeThread(hThread, &exitCode);

  CloseHandle(hThread);
  VirtualFreeEx(hProcess, remotePath, 0, MEM_RELEASE);
  CloseHandle(hProcess);

  return exitCode != 0;
}

int main(int argc, char *argv[]) {
  printf("=== osu! Auth Bypass Injector ===\n\n");

  // figure out where the dll is (same folder as us)
  char dllPath[MAX_PATH];
  GetModuleFileNameA(NULL, dllPath, MAX_PATH);
  char *lastSlash = strrchr(dllPath, '\\');
  if (lastSlash) {
    strcpy(lastSlash + 1, "auth_bypass.dll");
  }

  printf("[*] Bypass DLL: %s\n", dllPath);

  // make sure the dll actually exists
  if (GetFileAttributesA(dllPath) == INVALID_FILE_ATTRIBUTES) {
    printf("[!] ERROR: auth_bypass.dll not found!\n");
    printf("[!] Make sure auth_bypass.dll is in the same folder as this "
           "injector.\n");
    return 1;
  }

  EnableDebugPrivilege();

  printf("[*] Waiting for osu!.exe to start...\n");
  printf("[*] Press Ctrl+C to exit\n\n");

  DWORD lastPid = 0;
  while (1) {
    DWORD pid = FindProcessByName("osu!.exe");

    if (pid != 0 && pid != lastPid) {
      printf("[+] Found osu!.exe (PID: %lu)\n", pid);

      // tiny delay to let process init but before auth loads
      Sleep(100);

      printf("[*] Injecting bypass DLL...\n");
      if (InjectDLL(pid, dllPath)) {
        printf("[+] Injection successful!\n");
      } else {
        printf("[-] Injection failed!\n");
      }

      lastPid = pid;
      printf("\n[*] Waiting for next osu! instance...\n");
    }

    Sleep(100);
  }

  return 0;
}
