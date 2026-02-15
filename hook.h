#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wininet.h>
#include <winternl.h>

void InstallHooks();
void RemoveHooks();

typedef NTSTATUS(WINAPI *pNtQuerySystemInformation)(
    SYSTEM_INFORMATION_CLASS SystemInformationClass, PVOID SystemInformation,
    ULONG SystemInformationLength, PULONG ReturnLength);

typedef LONG(WINAPI *pRegQueryValueExW)(HKEY hKey, LPCWSTR lpValueName,
                                        LPDWORD lpReserved, LPDWORD lpType,
                                        LPBYTE lpData, LPDWORD lpcbData);

typedef enum _KEY_VALUE_INFORMATION_CLASS {
  KeyValueBasicInformation,
  KeyValueFullInformation,
  KeyValuePartialInformation,
  KeyValueFullInformationAlign64,
  KeyValuePartialInformationAlign64,
  MaxKeyValueInfoClass
} KEY_VALUE_INFORMATION_CLASS;

typedef struct _KEY_VALUE_PARTIAL_INFORMATION {
  ULONG TitleIndex;
  ULONG Type;
  ULONG DataLength;
  UCHAR Data[1];
} KEY_VALUE_PARTIAL_INFORMATION, *PKEY_VALUE_PARTIAL_INFORMATION;

typedef NTSTATUS(WINAPI *pNtQueryValueKey)(
    HANDLE KeyHandle, PUNICODE_STRING ValueName,
    KEY_VALUE_INFORMATION_CLASS KeyValueInformationClass,
    PVOID KeyValueInformation, ULONG Length, PULONG ResultLength);

// File Hooks
typedef HANDLE(WINAPI *pCreateFileW)(LPCWSTR, DWORD, DWORD,
                                     LPSECURITY_ATTRIBUTES, DWORD, DWORD,
                                     HANDLE);
typedef BOOL(WINAPI *pGetFileAttributesExW)(LPCWSTR, GET_FILEEX_INFO_LEVELS,
                                            LPVOID);

typedef NTSTATUS(WINAPI *pNtCreateFile)(
    PHANDLE FileHandle, ACCESS_MASK DesiredAccess,
    POBJECT_ATTRIBUTES ObjectAttributes, PIO_STATUS_BLOCK IoStatusBlock,
    PLARGE_INTEGER AllocationSize, ULONG FileAttributes, ULONG ShareAccess,
    ULONG CreateDisposition, ULONG CreateOptions, PVOID EaBuffer,
    ULONG EaLength);
extern pNtCreateFile Original_NtCreateFile;

typedef NTSTATUS(WINAPI *pNtOpenFile)(PHANDLE FileHandle,
                                      ACCESS_MASK DesiredAccess,
                                      POBJECT_ATTRIBUTES ObjectAttributes,
                                      PIO_STATUS_BLOCK IoStatusBlock,
                                      ULONG ShareAccess, ULONG OpenOptions);
extern pNtOpenFile Original_NtOpenFile;

extern pNtQuerySystemInformation Original_NtQuerySystemInformation;
extern pNtQueryValueKey Original_NtQueryValueKey;
extern pRegQueryValueExW Original_RegQueryValueExW;
extern pCreateFileW Original_CreateFileW;
extern pGetFileAttributesExW Original_GetFileAttributesExW;

// WinINet Hooks for Bancho version spoofing
typedef BOOL(WINAPI *pHttpSendRequestW)(HINTERNET hRequest, LPCWSTR lpszHeaders,
                                        DWORD dwHeadersLength,
                                        LPVOID lpOptional,
                                        DWORD dwOptionalLength);
typedef BOOL(WINAPI *pHttpSendRequestA)(HINTERNET hRequest, LPCSTR lpszHeaders,
                                        DWORD dwHeadersLength,
                                        LPVOID lpOptional,
                                        DWORD dwOptionalLength);
extern pHttpSendRequestW Original_HttpSendRequestW;
extern pHttpSendRequestA Original_HttpSendRequestA;

// Winsock Hooks (lower level - .NET uses this)
// Define manually to avoid winsock2.h conflict with wininet.h's winsock.h
#ifndef SOCKET
typedef UINT_PTR SOCKET;
#endif
typedef int(__stdcall *pSend)(SOCKET s, const char *buf, int len, int flags);
typedef int(__stdcall *pRecv)(SOCKET s, char *buf, int len, int flags);
extern pSend Original_Send;
extern pRecv Original_Recv;
