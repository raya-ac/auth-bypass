/*
 * osu! Auth Proxy Installer/Uninstaller
 * Windows GUI version
 */

#define WIN32_LEAN_AND_MEAN
#include <commctrl.h>
#include <shlobj.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>


#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(linker, "/SUBSYSTEM:WINDOWS")

/* Embedded DLL data */
#include "embedded_dll.h"

#define MAX_PATH_LEN 512
#define WINDOW_WIDTH 480
#define WINDOW_HEIGHT 360

/* Control IDs */
#define ID_BROWSE_BTN 101
#define ID_PATH_EDIT 102
#define ID_INSTALL_BTN 103
#define ID_STATUS_LABEL 104

/* Colors */
#define COLOR_BG RGB(30, 20, 40)
#define COLOR_PANEL RGB(50, 40, 65)
#define COLOR_TEXT RGB(230, 230, 250)

/* Global handles */
static HWND g_hWnd = NULL;
static HWND g_hPathEdit = NULL;
static HWND g_hInstallBtn = NULL;
static HWND g_hStatusLabel = NULL;
static HBRUSH g_hBgBrush = NULL;
static HBRUSH g_hPanelBrush = NULL;
static HFONT g_hTitleFont = NULL;
static HFONT g_hMainFont = NULL;
static HFONT g_hBtnFont = NULL;

/* State */
static BOOL g_isInstalled = FALSE;
static char g_osuDir[MAX_PATH_LEN] = {0};

/* Forward declarations */
LRESULT CALLBACK WndProc(HWND, UINT, WPARAM, LPARAM);

/* Check if file exists */
static BOOL FileExistsA(const char *path) {
  DWORD attr = GetFileAttributesA(path);
  return (attr != INVALID_FILE_ATTRIBUTES &&
          !(attr & FILE_ATTRIBUTE_DIRECTORY));
}

/* Write embedded DLL to file */
static BOOL WriteEmbeddedDll(const char *path) {
  HANDLE hFile;
  DWORD written;
  BOOL success;

  hFile = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                      FILE_ATTRIBUTE_NORMAL, NULL);
  if (hFile == INVALID_HANDLE_VALUE) {
    return FALSE;
  }
  success =
      WriteFile(hFile, EMBEDDED_DLL_DATA, EMBEDDED_DLL_SIZE, &written, NULL);
  CloseHandle(hFile);
  return success && (written == EMBEDDED_DLL_SIZE);
}

static void UpdateStatus(const char *msg) {
  SetWindowTextA(g_hStatusLabel, msg);
}

static void CheckInstallState(void) {
  char osuExe[MAX_PATH_LEN];
  char authDll[MAX_PATH_LEN];
  char authBackup[MAX_PATH_LEN];
  size_t len;

  if (g_osuDir[0] == '\0') {
    UpdateStatus("Enter path to osu! folder");
    SetWindowTextA(g_hInstallBtn, "Select Folder");
    EnableWindow(g_hInstallBtn, FALSE);
    return;
  }

  /* Remove trailing backslash */
  len = strlen(g_osuDir);
  if (len > 0 && g_osuDir[len - 1] == '\\') {
    g_osuDir[len - 1] = '\0';
  }

  wsprintfA(osuExe, "%s\\osu!.exe", g_osuDir);
  wsprintfA(authDll, "%s\\osu!auth.dll", g_osuDir);
  wsprintfA(authBackup, "%s\\osu!auth.dll.backup", g_osuDir);

  if (!FileExistsA(osuExe)) {
    UpdateStatus("osu!.exe not found in this folder");
    EnableWindow(g_hInstallBtn, FALSE);
    return;
  }

  if (!FileExistsA(authDll)) {
    UpdateStatus("osu!auth.dll not found");
    EnableWindow(g_hInstallBtn, FALSE);
    return;
  }

  EnableWindow(g_hInstallBtn, TRUE);

  if (FileExistsA(authBackup)) {
    g_isInstalled = TRUE;
    UpdateStatus("Bypass is INSTALLED - Click to Uninstall");
    SetWindowTextA(g_hInstallBtn, "Uninstall Bypass");
  } else {
    g_isInstalled = FALSE;
    UpdateStatus("Ready to install bypass");
    SetWindowTextA(g_hInstallBtn, "Install Bypass");
  }
}

static void DoInstallUninstall(void) {
  char authDll[MAX_PATH_LEN];
  char authBackup[MAX_PATH_LEN];

  wsprintfA(authDll, "%s\\osu!auth.dll", g_osuDir);
  wsprintfA(authBackup, "%s\\osu!auth.dll.backup", g_osuDir);

  if (g_isInstalled) {
    /* Uninstall */
    if (!DeleteFileA(authDll)) {
      MessageBoxA(g_hWnd,
                  "Failed to delete proxy DLL.\nMake sure osu! is not running!",
                  "Error", MB_ICONERROR);
      return;
    }
    if (!MoveFileA(authBackup, authDll)) {
      MessageBoxA(g_hWnd, "Failed to restore backup.", "Error", MB_ICONERROR);
      return;
    }
    MessageBoxA(g_hWnd,
                "Bypass uninstalled!\nOriginal authentication restored.",
                "Success", MB_ICONINFORMATION);
  } else {
    /* Install */
    if (!MoveFileA(authDll, authBackup)) {
      MessageBoxA(
          g_hWnd,
          "Failed to backup original DLL.\nMake sure osu! is not running!",
          "Error", MB_ICONERROR);
      return;
    }
    if (!WriteEmbeddedDll(authDll)) {
      MoveFileA(authBackup, authDll);
      MessageBoxA(g_hWnd, "Failed to write proxy DLL.", "Error", MB_ICONERROR);
      return;
    }
    MessageBoxA(
        g_hWnd,
        "Bypass installed!\nYou can now run osu! without authentication.",
        "Success", MB_ICONINFORMATION);
  }
  CheckInstallState();
}

static int CALLBACK BrowseCallbackProc(HWND hwnd, UINT uMsg, LPARAM lParam,
                                       LPARAM lpData) {
  (void)lParam;
  if (uMsg == BFFM_INITIALIZED && lpData != 0) {
    SendMessageA(hwnd, BFFM_SETSELECTIONA, TRUE, lpData);
  }
  return 0;
}

static void BrowseForFolder(void) {
  BROWSEINFOA bi;
  char path[MAX_PATH];
  LPITEMIDLIST pidl;

  ZeroMemory(&bi, sizeof(bi));
  bi.hwndOwner = g_hWnd;
  bi.lpszTitle = "Select osu! folder";
  bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
  bi.lpfn = BrowseCallbackProc;
  if (g_osuDir[0] != '\0') {
    bi.lParam = (LPARAM)g_osuDir;
  }

  pidl = SHBrowseForFolderA(&bi);
  if (pidl) {
    if (SHGetPathFromIDListA(pidl, path)) {
      SetWindowTextA(g_hPathEdit, path);
      lstrcpynA(g_osuDir, path, MAX_PATH_LEN);
      CheckInstallState();
    }
    CoTaskMemFree(pidl);
  }
}

static void CreateControls(HWND hWnd) {
  HWND hLabel;

  /* Title */
  hLabel = CreateWindowA("STATIC", "osu! Auth Bypass",
                         WS_CHILD | WS_VISIBLE | SS_CENTER, 20, 30,
                         WINDOW_WIDTH - 40, 40, hWnd, NULL, NULL, NULL);
  SendMessage(hLabel, WM_SETFONT, (WPARAM)g_hTitleFont, TRUE);

  /* Path label */
  hLabel =
      CreateWindowA("STATIC", "osu! Installation Path:", WS_CHILD | WS_VISIBLE,
                    30, 100, 200, 20, hWnd, NULL, NULL, NULL);
  SendMessage(hLabel, WM_SETFONT, (WPARAM)g_hMainFont, TRUE);

  /* Path edit */
  g_hPathEdit = CreateWindowExA(
      WS_EX_CLIENTEDGE, "EDIT", "", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 30,
      125, WINDOW_WIDTH - 120, 26, hWnd, (HMENU)ID_PATH_EDIT, NULL, NULL);
  SendMessage(g_hPathEdit, WM_SETFONT, (WPARAM)g_hMainFont, TRUE);

  /* Browse button */
  hLabel = CreateWindowA("BUTTON", "...", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                         WINDOW_WIDTH - 80, 125, 45, 26, hWnd,
                         (HMENU)ID_BROWSE_BTN, NULL, NULL);
  SendMessage(hLabel, WM_SETFONT, (WPARAM)g_hMainFont, TRUE);

  /* Status */
  g_hStatusLabel = CreateWindowA(
      "STATIC", "Enter path to osu! folder", WS_CHILD | WS_VISIBLE | SS_CENTER,
      30, 175, WINDOW_WIDTH - 60, 25, hWnd, (HMENU)ID_STATUS_LABEL, NULL, NULL);
  SendMessage(g_hStatusLabel, WM_SETFONT, (WPARAM)g_hMainFont, TRUE);

  /* Install button */
  g_hInstallBtn =
      CreateWindowA("BUTTON", "Select Folder",
                    WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON | WS_DISABLED,
                    (WINDOW_WIDTH - 180) / 2, 220, 180, 45, hWnd,
                    (HMENU)ID_INSTALL_BTN, NULL, NULL);
  SendMessage(g_hInstallBtn, WM_SETFONT, (WPARAM)g_hBtnFont, TRUE);

  /* Footer */
  hLabel =
      CreateWindowA("STATIC", "Run again to toggle install/uninstall",
                    WS_CHILD | WS_VISIBLE | SS_CENTER, 30, WINDOW_HEIGHT - 50,
                    WINDOW_WIDTH - 60, 20, hWnd, NULL, NULL, NULL);
  SendMessage(hLabel, WM_SETFONT, (WPARAM)g_hMainFont, TRUE);
}

LRESULT CALLBACK WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
  switch (msg) {
  case WM_CREATE:
    CreateControls(hWnd);
    break;

  case WM_COMMAND:
    switch (LOWORD(wParam)) {
    case ID_BROWSE_BTN:
      BrowseForFolder();
      break;
    case ID_PATH_EDIT:
      if (HIWORD(wParam) == EN_CHANGE) {
        GetWindowTextA(g_hPathEdit, g_osuDir, MAX_PATH_LEN);
        CheckInstallState();
      }
      break;
    case ID_INSTALL_BTN:
      DoInstallUninstall();
      break;
    }
    break;

  case WM_CTLCOLORSTATIC: {
    HDC hdc = (HDC)wParam;
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, COLOR_TEXT);
    return (LRESULT)g_hBgBrush;
  }

  case WM_CTLCOLOREDIT: {
    HDC hdc = (HDC)wParam;
    SetBkColor(hdc, COLOR_PANEL);
    SetTextColor(hdc, COLOR_TEXT);
    return (LRESULT)g_hPanelBrush;
  }

  case WM_ERASEBKGND: {
    HDC hdc = (HDC)wParam;
    RECT rc;
    GetClientRect(hWnd, &rc);
    FillRect(hdc, &rc, g_hBgBrush);
    return 1;
  }

  case WM_DESTROY:
    if (g_hBgBrush)
      DeleteObject(g_hBgBrush);
    if (g_hPanelBrush)
      DeleteObject(g_hPanelBrush);
    if (g_hTitleFont)
      DeleteObject(g_hTitleFont);
    if (g_hMainFont)
      DeleteObject(g_hMainFont);
    if (g_hBtnFont)
      DeleteObject(g_hBtnFont);
    PostQuitMessage(0);
    break;

  default:
    return DefWindowProcA(hWnd, msg, wParam, lParam);
  }
  return 0;
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance,
                   LPSTR lpCmdLine, int nCmdShow) {
  WNDCLASSEXA wc;
  MSG msg;
  INITCOMMONCONTROLSEX icc;
  int screenW, screenH, posX, posY;

  (void)hPrevInstance;
  (void)lpCmdLine;

  /* Init COM for folder browser */
  CoInitialize(NULL);

  /* Common controls */
  icc.dwSize = sizeof(icc);
  icc.dwICC = ICC_STANDARD_CLASSES;
  InitCommonControlsEx(&icc);

  /* Create brushes */
  g_hBgBrush = CreateSolidBrush(COLOR_BG);
  g_hPanelBrush = CreateSolidBrush(COLOR_PANEL);

  /* Create fonts */
  g_hTitleFont =
      CreateFontA(32, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                  OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                  DEFAULT_PITCH | FF_SWISS, "Segoe UI");

  g_hMainFont =
      CreateFontA(15, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                  OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                  DEFAULT_PITCH | FF_SWISS, "Segoe UI");

  g_hBtnFont =
      CreateFontA(17, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                  DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                  CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, "Segoe UI");

  /* Register class */
  ZeroMemory(&wc, sizeof(wc));
  wc.cbSize = sizeof(wc);
  wc.style = CS_HREDRAW | CS_VREDRAW;
  wc.lpfnWndProc = WndProc;
  wc.hInstance = hInstance;
  wc.hCursor = LoadCursor(NULL, IDC_ARROW);
  wc.hIcon = LoadIcon(NULL, IDI_APPLICATION);
  wc.lpszClassName = "OsuAuthBypass";
  RegisterClassExA(&wc);

  /* Center window */
  screenW = GetSystemMetrics(SM_CXSCREEN);
  screenH = GetSystemMetrics(SM_CYSCREEN);
  posX = (screenW - WINDOW_WIDTH) / 2;
  posY = (screenH - WINDOW_HEIGHT) / 2;

  /* Create window */
  g_hWnd = CreateWindowExA(
      0, "OsuAuthBypass", "osu! Auth Bypass Installer",
      WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, posX, posY,
      WINDOW_WIDTH, WINDOW_HEIGHT, NULL, NULL, hInstance, NULL);

  if (!g_hWnd) {
    CoUninitialize();
    return 1;
  }

  ShowWindow(g_hWnd, nCmdShow);
  UpdateWindow(g_hWnd);

  while (GetMessage(&msg, NULL, 0, 0)) {
    TranslateMessage(&msg);
    DispatchMessage(&msg);
  }

  CoUninitialize();
  return (int)msg.wParam;
}
