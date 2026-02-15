/*
 * fancy installer gui for the auth bypass
 * pretty purple theme to match osu vibes
 */

#include <shlobj.h>
#include <string>
#include <windows.h>

#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(linker, "/SUBSYSTEM:WINDOWS")

// the dll bytes get baked in here
#include "embedded_dll.h"

// Window dimensions
constexpr int WINDOW_WIDTH = 500;
constexpr int WINDOW_HEIGHT = 480;

// colors - dark purple aesthetic
#define COL_BG_DARK RGB(15, 15, 35)
#define COL_CONTAINER RGB(30, 20, 50)
#define COL_CARD RGB(50, 40, 70)
#define COL_CARD_BORDER RGB(90, 50, 150)
#define COL_ACCENT RGB(138, 43, 226)
#define COL_ACCENT_DARK RGB(107, 31, 168)
#define COL_PINK RGB(255, 102, 171)
#define COL_TEXT RGB(224, 224, 255)
#define COL_TEXT_DIM RGB(136, 136, 170)
#define COL_TEXT_MUTED RGB(85, 85, 112)
#define COL_SUCCESS RGB(50, 205, 50)
#define COL_ERROR RGB(220, 20, 60)
#define COL_HELP_BG RGB(45, 30, 65)

// Control IDs
constexpr int ID_PATH_EDIT = 101;
constexpr int ID_TITLE_TIMER = 1;

// random chars for the glitchy taskbar title
const wchar_t *GLITCH_CHARS = L"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstu"
                              L"vwxyz0123456789!@#$%^&*()_+-=[]{}|;':,./<>?";
std::wstring g_titleText = L"osu!";

// app state
HWND g_hWnd = nullptr;
HWND g_hPathEdit = nullptr;
std::wstring g_osuDir;
bool g_isInstalled = false;
std::wstring g_statusText = L"Enter path to osu! folder";
COLORREF g_statusColor = COL_TEXT_DIM;
bool g_actionBtnEnabled = false;

// hit testing areas for custom buttons
RECT g_closeBtnRect = {0};
RECT g_browseBtnRect = {0};
RECT g_actionBtnRect = {0};

// Fonts
HFONT g_hTitleFont = nullptr;
HFONT g_hSubtitleFont = nullptr;
HFONT g_hNormalFont = nullptr;
HFONT g_hButtonFont = nullptr;
HFONT g_hSmallFont = nullptr;

// Brushes
HBRUSH g_hBgBrush = nullptr;
HBRUSH g_hContainerBrush = nullptr;
HBRUSH g_hCardBrush = nullptr;

// prototypes
LRESULT CALLBACK WndProc(HWND, UINT, WPARAM, LPARAM);
void DrawGUI(HDC hdc, RECT &clientRect);
void CheckInstallState();
bool DoInstallUninstall();

// Helper: Check if file exists
bool FileExists(const std::wstring &path) {
  DWORD attr = GetFileAttributesW(path.c_str());
  return (attr != INVALID_FILE_ATTRIBUTES &&
          !(attr & FILE_ATTRIBUTE_DIRECTORY));
}

// Helper: Write embedded DLL
bool WriteEmbeddedDll(const std::wstring &path) {
  HANDLE hFile = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr,
                             CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (hFile == INVALID_HANDLE_VALUE)
    return false;

  DWORD written;
  BOOL success =
      WriteFile(hFile, EMBEDDED_DLL_DATA, EMBEDDED_DLL_SIZE, &written, nullptr);
  CloseHandle(hFile);
  return success && (written == EMBEDDED_DLL_SIZE);
}

// Draw rounded rectangle with optional border
void DrawRoundRect(HDC hdc, RECT &r, int radius, HBRUSH brush,
                   COLORREF borderColor = 0, int borderWidth = 0) {
  HPEN oldPen;
  if (borderWidth > 0) {
    HPEN borderPen = CreatePen(PS_SOLID, borderWidth, borderColor);
    oldPen = (HPEN)SelectObject(hdc, borderPen);
  } else {
    oldPen = (HPEN)SelectObject(hdc, GetStockObject(NULL_PEN));
  }
  HBRUSH oldBrush = (HBRUSH)SelectObject(hdc, brush);
  RoundRect(hdc, r.left, r.top, r.right, r.bottom, radius, radius);
  SelectObject(hdc, oldBrush);
  HPEN pen = (HPEN)SelectObject(hdc, oldPen);
  if (borderWidth > 0)
    DeleteObject(pen);
}

// Draw button with shadow
void DrawButton(HDC hdc, RECT &r, const wchar_t *text, COLORREF bgColor,
                bool enabled, bool fullWidth = false) {
  // Shadow
  if (enabled) {
    RECT shadowRect = {r.left + 2, r.top + 5, r.right + 2, r.bottom + 5};
    HBRUSH shadowBrush = CreateSolidBrush(RGB(0, 0, 0));
    DrawRoundRect(hdc, shadowRect, 16, shadowBrush);
    DeleteObject(shadowBrush);
  }

  // Button body
  HBRUSH btnBrush = CreateSolidBrush(enabled ? bgColor : RGB(51, 51, 69));
  DrawRoundRect(hdc, r, 16, btnBrush);
  DeleteObject(btnBrush);

  // Text
  SetBkMode(hdc, TRANSPARENT);
  SetTextColor(hdc, enabled ? RGB(255, 255, 255) : RGB(102, 102, 128));
  HFONT oldFont = (HFONT)SelectObject(hdc, g_hButtonFont);
  DrawTextW(hdc, text, -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
  SelectObject(hdc, oldFont);
}

void DrawGUI(HDC hdc, RECT &clientRect) {
  int w = clientRect.right - clientRect.left;
  int h = clientRect.bottom - clientRect.top;

  // Background gradient simulation (dark edges)
  FillRect(hdc, &clientRect, g_hBgBrush);

  // Container with border (like HTML mockup)
  RECT containerRect = {20, 20, w - 20, h - 20};
  HBRUSH containerBrush = CreateSolidBrush(COL_CONTAINER);
  DrawRoundRect(hdc, containerRect, 24, containerBrush, COL_CARD_BORDER, 1);
  DeleteObject(containerBrush);

  // Close button (X) in top-right corner
  g_closeBtnRect = {w - 55, 30, w - 30, 55};
  HBRUSH closeBrush = CreateSolidBrush(RGB(70, 50, 90));
  DrawRoundRect(hdc, g_closeBtnRect, 8, closeBrush);
  DeleteObject(closeBrush);
  SetBkMode(hdc, TRANSPARENT);
  SetTextColor(hdc, COL_TEXT_DIM);
  HFONT oldFont = (HFONT)SelectObject(hdc, g_hButtonFont);
  DrawTextW(hdc, L"\u00D7", -1, &g_closeBtnRect,
            DT_CENTER | DT_VCENTER | DT_SINGLELINE);

  // Title "osu!" - pink like HTML
  SetTextColor(hdc, COL_PINK);
  SelectObject(hdc, g_hTitleFont);
  RECT titleRect = {0, 50, w, 105};
  DrawTextW(hdc, L"osu!", -1, &titleRect,
            DT_CENTER | DT_VCENTER | DT_SINGLELINE);

  // Subtitle - uppercase, spaced
  SetTextColor(hdc, COL_TEXT_DIM);
  SelectObject(hdc, g_hSubtitleFont);
  RECT subRect = {0, 105, w, 130};
  DrawTextW(hdc, L"AUTH BYPASS INSTALLER", -1, &subRect,
            DT_CENTER | DT_VCENTER | DT_SINGLELINE);

  // Path card with border (like HTML status-card)
  RECT cardRect = {45, 150, w - 45, 225};
  HBRUSH cardBrush = CreateSolidBrush(COL_CARD);
  DrawRoundRect(hdc, cardRect, 14, cardBrush, COL_CARD_BORDER, 1);
  DeleteObject(cardBrush);

  // "Installation Path" label
  SetTextColor(hdc, COL_TEXT_DIM);
  SelectObject(hdc, g_hSmallFont);
  RECT labelRect = {60, 160, 250, 175};
  DrawTextW(hdc, L"INSTALLATION PATH", -1, &labelRect,
            DT_LEFT | DT_VCENTER | DT_SINGLELINE);

  // Browse button (styled like HTML)
  g_browseBtnRect = {w - 125, 185, w - 60, 213};
  DrawButton(hdc, g_browseBtnRect, L"Browse", COL_ACCENT, true);

  // Status indicator with colored border (like HTML)
  RECT statusRect = {45, 245, w - 45, 300};
  HBRUSH statusBg;
  COLORREF statusBorder;
  if (g_statusColor == COL_SUCCESS) {
    statusBg = CreateSolidBrush(RGB(25, 50, 25));
    statusBorder = RGB(50, 150, 50);
  } else if (g_statusColor == COL_PINK) {
    statusBg = CreateSolidBrush(RGB(50, 30, 45));
    statusBorder = RGB(180, 80, 120);
  } else if (g_statusColor == COL_ERROR) {
    statusBg = CreateSolidBrush(RGB(50, 25, 25));
    statusBorder = RGB(150, 50, 50);
  } else {
    statusBg = CreateSolidBrush(RGB(40, 40, 55));
    statusBorder = RGB(80, 80, 100);
  }
  DrawRoundRect(hdc, statusRect, 12, statusBg, statusBorder, 1);
  DeleteObject(statusBg);

  // Status dot with glow effect
  int dotX = 65, dotY = 265;
  // Outer glow
  HBRUSH glowBrush = CreateSolidBrush(RGB(GetRValue(g_statusColor) / 4,
                                          GetGValue(g_statusColor) / 4,
                                          GetBValue(g_statusColor) / 4));
  HPEN oldPen = (HPEN)SelectObject(hdc, GetStockObject(NULL_PEN));
  HBRUSH oldBrush = (HBRUSH)SelectObject(hdc, glowBrush);
  Ellipse(hdc, dotX - 8, dotY - 8, dotX + 16, dotY + 16);
  DeleteObject(glowBrush);
  // Core dot
  HBRUSH dotBrush = CreateSolidBrush(g_statusColor);
  SelectObject(hdc, dotBrush);
  Ellipse(hdc, dotX - 2, dotY - 2, dotX + 10, dotY + 10);
  SelectObject(hdc, oldBrush);
  SelectObject(hdc, oldPen);
  DeleteObject(dotBrush);

  // Status text
  SetTextColor(hdc, COL_TEXT);
  SelectObject(hdc, g_hNormalFont);
  RECT statusTextRect = {90, 245, w - 55, 300};
  DrawTextW(hdc, g_statusText.c_str(), -1, &statusTextRect,
            DT_LEFT | DT_VCENTER | DT_SINGLELINE);

  // Action button - full width like HTML
  g_actionBtnRect = {45, 320, w - 45, 375};
  const wchar_t *btnText =
      g_actionBtnEnabled
          ? (g_isInstalled ? L"UNINSTALL BYPASS" : L"INSTALL BYPASS")
          : L"SELECT FOLDER FIRST";
  COLORREF btnColor = g_isInstalled ? COL_PINK : COL_ACCENT;
  DrawButton(hdc, g_actionBtnRect, btnText, btnColor, g_actionBtnEnabled, true);

  // Help text box (like HTML)
  RECT helpRect = {45, 390, w - 45, 435};
  HBRUSH helpBrush = CreateSolidBrush(COL_HELP_BG);
  DrawRoundRect(hdc, helpRect, 10, helpBrush);
  DeleteObject(helpBrush);
  SetTextColor(hdc, RGB(153, 153, 187));
  SelectObject(hdc, g_hSmallFont);
  RECT helpTextRect = {55, 395, w - 55, 430};
  DrawTextW(hdc,
            L"Replaces osu!auth.dll with a proxy that bypasses "
            L"authentication.\nRun again to toggle install/uninstall.",
            -1, &helpTextRect, DT_CENTER | DT_WORDBREAK);

  // Footer with colored heart
  SelectObject(hdc, g_hSmallFont);
  SetTextColor(hdc, COL_TEXT_MUTED);
  RECT footerRect1 = {0, h - 45, w / 2 + 30, h - 25};
  DrawTextW(hdc, L"Works with osu! stable \u2022 made with ", -1, &footerRect1,
            DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
  // Pink heart
  SetTextColor(hdc, COL_PINK);
  RECT heartRect = {w / 2 + 30, h - 45, w / 2 + 50, h - 25};
  DrawTextW(hdc, L"\u2665", -1, &heartRect,
            DT_LEFT | DT_VCENTER | DT_SINGLELINE);
  // by raya.li
  SetTextColor(hdc, COL_TEXT_MUTED);
  RECT footerRect2 = {w / 2 + 43, h - 45, w, h - 25};
  DrawTextW(hdc, L" by raya.li", -1, &footerRect2,
            DT_LEFT | DT_VCENTER | DT_SINGLELINE);

  SelectObject(hdc, oldFont);
}

void CheckInstallState() {
  wchar_t pathBuf[512];
  GetWindowTextW(g_hPathEdit, pathBuf, 512);
  g_osuDir = pathBuf;

  while (!g_osuDir.empty() && g_osuDir.back() == L'\\')
    g_osuDir.pop_back();

  if (g_osuDir.empty()) {
    g_statusText = L"Enter path to osu! folder";
    g_statusColor = COL_TEXT_DIM;
    g_actionBtnEnabled = false;
    InvalidateRect(g_hWnd, nullptr, FALSE);
    return;
  }

  std::wstring osuExe = g_osuDir + L"\\osu!.exe";
  std::wstring authDll = g_osuDir + L"\\osu!auth.dll";
  std::wstring authRenamed = g_osuDir + L"\\auth_data.bin"; // New rename target

  if (!FileExists(osuExe)) {
    g_statusText = L"osu!.exe not found in this folder";
    g_statusColor = COL_ERROR;
    g_actionBtnEnabled = false;
    InvalidateRect(g_hWnd, nullptr, FALSE);
    return;
  }

  // If auth_data.bin exists, we are likely installed (or partially installed)
  if (FileExists(authRenamed)) {
    g_isInstalled = true;
    g_statusText = L"Bypass is INSTALLED";
    g_statusColor = COL_PINK;
    g_actionBtnEnabled = true;

    // Check if osu!auth.dll is missing (edge case)
    if (!FileExists(authDll)) {
      g_statusText = L"Bypass installed (proxy missing?)";
    }
  } else if (FileExists(authDll)) {
    g_isInstalled = false;
    g_statusText = L"Ready to install bypass";
    g_statusColor = COL_SUCCESS;
    g_actionBtnEnabled = true;
  } else {
    g_statusText = L"osu!auth.dll unavailable";
    g_statusColor = COL_ERROR;
    g_actionBtnEnabled = false;
  }

  InvalidateRect(g_hWnd, nullptr, FALSE);
}

bool DoInstallUninstall() {
  std::wstring authDll = g_osuDir + L"\\osu!auth.dll";
  std::wstring authRenamed = g_osuDir + L"\\auth_data.bin";
  std::wstring authParentBackup = g_osuDir + L"\\..\\original_auth.dll";

  if (g_isInstalled) {
    // UNINSTALL: Restore auth_data.bin -> osu!auth.dll
    if (!DeleteFileW(authDll.c_str())) {
      // It might not exist, proceed
    }

    if (!MoveFileW(authRenamed.c_str(), authDll.c_str())) {
      // Try failing back to parent backup?
      if (FileExists(authParentBackup)) {
        CopyFileW(authParentBackup.c_str(), authDll.c_str(), FALSE);
      } else {
        MessageBoxW(g_hWnd,
                    L"Failed to restore original DLL.\nCheck for auth_data.bin "
                    L"or original_auth.dll",
                    L"Error", MB_ICONERROR);
        return false;
      }
    }

    // Clean up parent backup? Maybe keep it for safety.
    // DeleteFileW(authParentBackup.c_str());

    MessageBoxW(
        g_hWnd,
        L"\u2713 Bypass uninstalled!\n\nOriginal authentication restored.",
        L"Success", MB_ICONINFORMATION);
  } else {
    // INSTALL: Rename osu!auth.dll -> auth_data.bin AND copy to parent

    // 1. Rename local
    if (!MoveFileW(authDll.c_str(), authRenamed.c_str())) {
      MessageBoxW(g_hWnd,
                  L"Failed to rename original DLL to auth_data.bin.\nMake sure "
                  L"osu! is not running!",
                  L"Error", MB_ICONERROR);
      return false;
    }

    // 2. Create safety backup in parent dir
    CopyFileW(authRenamed.c_str(), authParentBackup.c_str(), FALSE);

    // 3. Drop Proxy
    if (!WriteEmbeddedDll(authDll)) {
      // Restore if write failed
      MoveFileW(authRenamed.c_str(), authDll.c_str());
      MessageBoxW(g_hWnd, L"Failed to write proxy DLL.", L"Error",
                  MB_ICONERROR);
      return false;
    }
    MessageBoxW(g_hWnd,
                L"\u2713 Bypass installed!\n\nPrivacy Shield Active.\nBackup "
                L"saved to ../original_auth.dll",
                L"Success", MB_ICONINFORMATION);
  }

  CheckInstallState();
  return true;
}

void BrowseForFolder() {
  wchar_t path[MAX_PATH] = {0};

  BROWSEINFOW bi = {0};
  bi.hwndOwner = g_hWnd;
  bi.lpszTitle = L"Select osu! folder";
  bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;

  LPITEMIDLIST pidl = SHBrowseForFolderW(&bi);
  if (pidl) {
    if (SHGetPathFromIDListW(pidl, path)) {
      SetWindowTextW(g_hPathEdit, path);
      CheckInstallState();
    }
    CoTaskMemFree(pidl);
  }
}

LRESULT CALLBACK WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
  switch (msg) {
  case WM_CREATE: {
    // Create path edit - positioned to match card
    g_hPathEdit = CreateWindowExW(
        0, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 60, 185,
        WINDOW_WIDTH - 200, 26, hWnd, (HMENU)ID_PATH_EDIT, nullptr, nullptr);
    SendMessage(g_hPathEdit, WM_SETFONT, (WPARAM)g_hNormalFont, TRUE);

    // Start window title animation timer (50ms interval)
    srand((unsigned)GetTickCount());
    SetTimer(hWnd, ID_TITLE_TIMER, 50, nullptr);
    break;
  }

  case WM_TIMER:
    if (wParam == ID_TITLE_TIMER) {
      // Generate random string for window title
      int len = (int)wcslen(GLITCH_CHARS);
      std::wstring title = L"";
      for (int i = 0; i < 16; i++) {
        title += GLITCH_CHARS[rand() % len];
      }
      SetWindowTextW(hWnd, title.c_str());
    }
    break;

  case WM_COMMAND:
    if (LOWORD(wParam) == ID_PATH_EDIT && HIWORD(wParam) == EN_CHANGE) {
      CheckInstallState();
    }
    break;

  case WM_LBUTTONDOWN: {
    POINT pt = {LOWORD(lParam), HIWORD(lParam)};
    if (PtInRect(&g_closeBtnRect, pt)) {
      PostQuitMessage(0);
    } else if (PtInRect(&g_browseBtnRect, pt)) {
      BrowseForFolder();
    } else if (PtInRect(&g_actionBtnRect, pt) && g_actionBtnEnabled) {
      DoInstallUninstall();
    }
    break;
  }

  case WM_PAINT: {
    PAINTSTRUCT ps;
    HDC hdc = BeginPaint(hWnd, &ps);

    RECT clientRect;
    GetClientRect(hWnd, &clientRect);

    // Double buffering
    HDC memDC = CreateCompatibleDC(hdc);
    HBITMAP memBitmap =
        CreateCompatibleBitmap(hdc, clientRect.right - clientRect.left,
                               clientRect.bottom - clientRect.top);
    HBITMAP oldBitmap = (HBITMAP)SelectObject(memDC, memBitmap);

    DrawGUI(memDC, clientRect);

    BitBlt(hdc, 0, 0, clientRect.right, clientRect.bottom, memDC, 0, 0,
           SRCCOPY);

    SelectObject(memDC, oldBitmap);
    DeleteObject(memBitmap);
    DeleteDC(memDC);

    EndPaint(hWnd, &ps);
    break;
  }

  case WM_CTLCOLOREDIT: {
    HDC hdcEdit = (HDC)wParam;
    SetTextColor(hdcEdit, COL_TEXT);
    SetBkColor(hdcEdit, RGB(30, 22, 45));
    static HBRUSH hEditBrush = CreateSolidBrush(RGB(30, 22, 45));
    return (LRESULT)hEditBrush;
  }

  case WM_ERASEBKGND:
    return 1;

  case WM_DESTROY:
    KillTimer(hWnd, ID_TITLE_TIMER);
    DeleteObject(g_hTitleFont);
    DeleteObject(g_hSubtitleFont);
    DeleteObject(g_hNormalFont);
    DeleteObject(g_hButtonFont);
    DeleteObject(g_hSmallFont);
    DeleteObject(g_hBgBrush);
    DeleteObject(g_hContainerBrush);
    DeleteObject(g_hCardBrush);
    PostQuitMessage(0);
    break;

  default:
    return DefWindowProcW(hWnd, msg, wParam, lParam);
  }
  return 0;
}

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, LPWSTR, int nCmdShow) {
  CoInitialize(nullptr);

  // Create fonts - larger sizes for readability
  g_hTitleFont =
      CreateFontW(58, 0, 0, 0, FW_EXTRABOLD, FALSE, FALSE, FALSE,
                  DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                  CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");

  g_hSubtitleFont =
      CreateFontW(14, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                  OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                  DEFAULT_PITCH | FF_SWISS, L"Segoe UI");

  g_hNormalFont =
      CreateFontW(18, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                  OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                  DEFAULT_PITCH | FF_SWISS, L"Segoe UI");

  g_hButtonFont =
      CreateFontW(17, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                  OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                  DEFAULT_PITCH | FF_SWISS, L"Segoe UI");

  g_hSmallFont =
      CreateFontW(14, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                  OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                  DEFAULT_PITCH | FF_SWISS, L"Segoe UI");

  // Create brushes
  g_hBgBrush = CreateSolidBrush(COL_BG_DARK);
  g_hContainerBrush = CreateSolidBrush(COL_CONTAINER);
  g_hCardBrush = CreateSolidBrush(COL_CARD);

  // Register window class
  WNDCLASSEXW wc = {sizeof(wc)};
  wc.style = CS_HREDRAW | CS_VREDRAW;
  wc.lpfnWndProc = WndProc;
  wc.hInstance = hInstance;
  wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
  wc.hIcon = LoadIcon(nullptr, IDI_APPLICATION);
  wc.lpszClassName = L"OsuAuthBypassModern";
  RegisterClassExW(&wc);

  // Center window
  int screenW = GetSystemMetrics(SM_CXSCREEN);
  int screenH = GetSystemMetrics(SM_CYSCREEN);
  int posX = (screenW - WINDOW_WIDTH) / 2;
  int posY = (screenH - WINDOW_HEIGHT) / 2;

  // Create borderless window
  g_hWnd = CreateWindowExW(WS_EX_LAYERED, L"OsuAuthBypassModern",
                           L"osu! Auth Bypass", WS_POPUP | WS_VISIBLE, posX,
                           posY, WINDOW_WIDTH, WINDOW_HEIGHT, nullptr, nullptr,
                           hInstance, nullptr);

  SetLayeredWindowAttributes(g_hWnd, 0, 255, LWA_ALPHA);

  ShowWindow(g_hWnd, nCmdShow);
  UpdateWindow(g_hWnd);

  MSG msg;
  while (GetMessage(&msg, nullptr, 0, 0)) {
    TranslateMessage(&msg);
    DispatchMessage(&msg);
  }

  CoUninitialize();
  return (int)msg.wParam;
}
