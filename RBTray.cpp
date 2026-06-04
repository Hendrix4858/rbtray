// ****************************************************************************
//
// RBTray
// Copyright (C) 1998-2010  Nikolay Redko, J.D. Purcell
// Copyright (C) 2015 Benbuck Nason
//
// This program is free software; you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation; either version 2 of the License, or
// (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program; if not, write to the Free Software
// Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
//
// ****************************************************************************

#include <windows.h>
#include "RBTray.h"
#include "resource.h"

#define MAXTRAYITEMS 64

static UINT WM_TASKBAR_CREATED;

static HINSTANCE _hInstance;
static HMODULE _hLib;
static HWND _hwndHook;
static HWND _hwndItems[MAXTRAYITEMS];
static HWND _hwndForMenu;
static HWND _hwndStack[MAXTRAYITEMS];
static int _stackCount = 0;

BOOL gDebug = FALSE;
BOOL gPaused = FALSE;

int FindInTray(HWND hwnd) {
    for (int i = 0; i < MAXTRAYITEMS; i++) {
        if (_hwndItems[i] == hwnd) {
            return i;
        }
    }
    return -1;
}

static void PushToStack(HWND hwnd) {
    for (int i = 0; i < _stackCount; i++) {
        if (_hwndStack[i] == hwnd) {
            return;
        }
    }
    if (_stackCount < MAXTRAYITEMS) {
        _hwndStack[_stackCount++] = hwnd;
    }
}

static void RemoveFromStack(HWND hwnd) {
    for (int i = 0; i < _stackCount; i++) {
        if (_hwndStack[i] == hwnd) {
            for (int j = i; j < _stackCount - 1; j++) {
                _hwndStack[j] = _hwndStack[j + 1];
            }
            _stackCount--;
            break;
        }
    }
}

static bool AddGlobalTrayIcon() {
    NOTIFYICONDATA nid;
    ZeroMemory(&nid, sizeof(nid));
    nid.cbSize           = NOTIFYICONDATA_V2_SIZE;
    nid.hWnd             = _hwndHook;
    nid.uID              = GLOBAL_TRAY_ID;
    nid.uFlags           = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    nid.uCallbackMessage = WM_TRAYCMD;
    nid.uVersion         = NOTIFYICON_VERSION;
    nid.hIcon            = LoadIcon(_hInstance, MAKEINTRESOURCE(IDI_RBTRAY));
    wcscpy_s(nid.szTip, L"RBTray");
    if (!Shell_NotifyIcon(NIM_ADD, &nid)) {
        DEBUG_PRINTF("%s: NIM_ADD failed, GetLastError=%lu\n", __FUNCTION__, GetLastError());
        return false;
    }
    if (!Shell_NotifyIcon(NIM_SETVERSION, &nid)) {
        DEBUG_PRINTF("%s: NIM_SETVERSION failed, GetLastError=%lu\n", __FUNCTION__, GetLastError());
        Shell_NotifyIcon(NIM_DELETE, &nid);
        return false;
    }
    return true;
}

static void UpdateGlobalTrayTip() {
    NOTIFYICONDATA nid;
    ZeroMemory(&nid, sizeof(nid));
    nid.cbSize = NOTIFYICONDATA_V2_SIZE;
    nid.hWnd   = _hwndHook;
    nid.uID    = GLOBAL_TRAY_ID;
    nid.uFlags = NIF_TIP;
    wcscpy_s(nid.szTip, gPaused ? L"RBTray (Paused)" : L"RBTray");
    Shell_NotifyIcon(NIM_MODIFY, &nid);
}

static void RemoveGlobalTrayIcon() {
    NOTIFYICONDATA nid;
    ZeroMemory(&nid, sizeof(nid));
    nid.cbSize = NOTIFYICONDATA_V2_SIZE;
    nid.hWnd   = _hwndHook;
    nid.uID    = GLOBAL_TRAY_ID;
    Shell_NotifyIcon(NIM_DELETE, &nid);
}

HICON GetWindowIcon(HWND hwnd) {
    HICON icon;
    if (icon = (HICON)SendMessage(hwnd, WM_GETICON, ICON_SMALL, 0)) {
        return icon;
    }
    if (icon = (HICON)SendMessage(hwnd, WM_GETICON, ICON_BIG, 0)) {
        return icon;
    }
    if (icon = (HICON)GetClassLongPtr(hwnd, GCLP_HICONSM)) {
        return icon;
    }
    if (icon = (HICON)GetClassLongPtr(hwnd, GCLP_HICON)) {
        return icon;
    }
    return LoadIcon(NULL, IDI_WINLOGO);
}

static bool AddToTray(int i) {
    NOTIFYICONDATA nid;
    ZeroMemory(&nid, sizeof(nid));
    nid.cbSize           = NOTIFYICONDATA_V2_SIZE;
    nid.hWnd             = _hwndHook;
    nid.uID              = (UINT)i;
    nid.uFlags           = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    nid.uCallbackMessage = WM_TRAYCMD;
    nid.hIcon            = GetWindowIcon(_hwndItems[i]);
    GetWindowText(_hwndItems[i], nid.szTip, sizeof(nid.szTip) / sizeof(nid.szTip[0]));
    nid.uVersion         = NOTIFYICON_VERSION;
    if (!Shell_NotifyIcon(NIM_ADD, &nid)) {
        DEBUG_PRINTF("%s: NIM_ADD failed, GetLastError=%lu\n", __FUNCTION__, GetLastError());
        return false;
    }
    if (!Shell_NotifyIcon(NIM_SETVERSION, &nid)) {
        DEBUG_PRINTF("%s: NIM_SETVERSION failed, GetLastError=%lu\n", __FUNCTION__, GetLastError());
        Shell_NotifyIcon(NIM_DELETE, &nid);
        return false;
    }
    return true;
}

static bool AddWindowToTray(HWND hwnd) {
    int i = FindInTray(NULL);
    if (i == -1) {
        DEBUG_PRINTF("%s: tray full, cannot add hwnd=%p\n", __FUNCTION__, hwnd);
        return false;
    }
    _hwndItems[i] = hwnd;
    DEBUG_PRINTF("%s: hwnd=%p at slot %d\n", __FUNCTION__, hwnd, i);
    return AddToTray(i);
}

static void MinimizeWindowToTray(HWND hwnd) {
    DEBUG_PRINTF("%s: hwnd=%p\n", __FUNCTION__, hwnd);

    if (gPaused) {
        DEBUG_PRINTF("%s: paused, skipping\n", __FUNCTION__);
        return;
    }

    // Don't minimize MDI child windows
    if ((UINT)GetWindowLongPtr(hwnd, GWL_EXSTYLE) & WS_EX_MDICHILD) {
        DEBUG_PRINTF("%s: skipping MDI child\n", __FUNCTION__);
        return;
    }

    // If hwnd is a child window, find parent window (e.g. minimize button in
    // Office 2007 (ribbon interface) is in a child window)
    HWND origHwnd = hwnd;
    if ((UINT)GetWindowLongPtr(hwnd, GWL_STYLE) & WS_CHILD) {
        HWND parent = GetAncestor(hwnd, GA_ROOT);
        DEBUG_PRINTF("%s: child window, parent=%p\n", __FUNCTION__, parent);
        hwnd = parent;
    }

    // Hide window before AddWindowToTray call because sometimes RefreshWindowInTray
    // can be called from inside ShowWindow before program window is actually hidden
    // and as a result RemoveWindowFromTray is called which immediately removes just
    // added tray icon.
    ShowWindow(hwnd, SW_HIDE);

    // Add icon to tray if it's not already there
    if (FindInTray(hwnd) == -1) {
        if (!AddWindowToTray(hwnd)) {
          DEBUG_PRINTF("%s: AddWindowToTray failed for hwnd=%p (orig=%p)\n", __FUNCTION__, hwnd, origHwnd);
          // If there is something wrong with tray icon restore program window.
          ShowWindow(hwnd, SW_SHOW);
          SetForegroundWindow(hwnd);
          return;
        }
    }

    PushToStack(hwnd);
}

static bool RemoveFromTray(int i) {
    NOTIFYICONDATA nid;
    ZeroMemory(&nid, sizeof(nid));
    nid.cbSize = NOTIFYICONDATA_V2_SIZE;
    nid.hWnd   = _hwndHook;
    nid.uID    = (UINT)i;
    if (!Shell_NotifyIcon(NIM_DELETE, &nid)) {
        DEBUG_PRINTF("%s: NIM_DELETE failed, GetLastError=%lu\n", __FUNCTION__, GetLastError());
        return false;
    }
    return true;
}

static bool RemoveWindowFromTray(HWND hwnd) {
    int i = FindInTray(hwnd);
    if (i == -1) {
        DEBUG_PRINTF("%s: hwnd=%p not found in tray\n", __FUNCTION__, hwnd);
        return false;
    }
    DEBUG_PRINTF("%s: removing hwnd=%p from slot %d\n", __FUNCTION__, hwnd, i);
    if (!RemoveFromTray(i)) {
        return false;
    }
    _hwndItems[i] = NULL;
    RemoveFromStack(hwnd);
    return true;
}

static void RestoreWindowFromTray(HWND hwnd) {
    DEBUG_PRINTF("%s: restoring hwnd=%p\n", __FUNCTION__, hwnd);
    ShowWindow(hwnd, SW_SHOW);
    SetForegroundWindow(hwnd);
    RemoveWindowFromTray(hwnd);
}

static void RestoreLastWindowFromTray() {
    if (_stackCount == 0) {
        DEBUG_PRINTF("%s: no windows in stack\n", __FUNCTION__);
        return;
    }
    HWND hwnd = _hwndStack[_stackCount - 1];
    if (IsWindow(hwnd)) {
        RestoreWindowFromTray(hwnd);
    } else {
        RemoveFromStack(hwnd);
    }
}

static void RestoreAllWindowsFromTray() {
    for (int i = 0; i < MAXTRAYITEMS; i++) {
        if (_hwndItems[i]) {
            RestoreWindowFromTray(_hwndItems[i]);
        }
    }
}

static void CloseWindowFromTray(HWND hwnd) {
    // Use PostMessage to avoid blocking if the program brings up a dialog on exit.
    // Also, Explorer windows ignore WM_CLOSE messages from SendMessage.
    PostMessage(hwnd, WM_CLOSE, 0, 0);

    Sleep(50);
    if (IsWindow(hwnd)) {
        Sleep(50);
    }

    if (!IsWindow(hwnd)) {
        // Closed successfully
        RemoveWindowFromTray(hwnd);
    }
}

void RefreshWindowInTray(HWND hwnd) {
    int i = FindInTray(hwnd);
    if (i == -1) {
        return;
    }
    if (!IsWindow(hwnd) || IsWindowVisible(hwnd)) {
        RemoveWindowFromTray(hwnd);
    } else {
        NOTIFYICONDATA nid;
        ZeroMemory(&nid, sizeof(nid));
        nid.cbSize = NOTIFYICONDATA_V2_SIZE;
        nid.hWnd   = _hwndHook;
        nid.uID    = (UINT)i;
        nid.uFlags = NIF_TIP;
        GetWindowText(hwnd, nid.szTip, sizeof(nid.szTip) / sizeof(nid.szTip[0]));
        Shell_NotifyIcon(NIM_MODIFY, &nid);
    }
}

static void BuildPopupMenu(HMENU hMenu, bool hasWindow) {
    if (hasWindow) {
        AppendMenu(hMenu, MF_STRING, IDM_RESTORE, L"Restore Window");
        AppendMenu(hMenu, MF_STRING, IDM_CLOSE,   L"Close Window");
        AppendMenu(hMenu, MF_SEPARATOR, 0, NULL);
    }
    AppendMenu(hMenu, MF_STRING, IDM_SETTINGS, L"Settings");
    AppendMenu(hMenu, MF_STRING, gPaused ? IDM_PAUSE : IDM_PAUSE,
        gPaused ? L"Resume" : L"Pause");
    AppendMenu(hMenu, MF_SEPARATOR, 0, NULL);
    AppendMenu(hMenu, MF_STRING, IDM_ABOUT,   L"About RBTray");
    AppendMenu(hMenu, MF_STRING, IDM_EXIT,    L"Exit RBTray");
}

void ExecuteMenu() {
    HMENU hMenu;
    POINT point;

    hMenu = CreatePopupMenu();
    if (!hMenu) {
        MessageBox(NULL, L"Error creating menu.", L"RBTray", MB_OK | MB_ICONERROR);
        return;
    }

    BuildPopupMenu(hMenu, _hwndForMenu != NULL);

    GetCursorPos(&point);
    SetForegroundWindow(_hwndHook);

    TrackPopupMenu(hMenu, TPM_LEFTBUTTON | TPM_RIGHTBUTTON | TPM_RIGHTALIGN | TPM_BOTTOMALIGN, point.x, point.y, 0, _hwndHook, NULL);

    PostMessage(_hwndHook, WM_USER, 0, 0);
    DestroyMenu(hMenu);
}

BOOL CALLBACK AboutDlgProc(HWND hWnd, UINT Msg, WPARAM wParam, LPARAM lParam) {
    switch (Msg) {
        case WM_CLOSE:
            PostMessage(hWnd, WM_COMMAND, IDCANCEL, 0);
            break;
        case WM_COMMAND:
            switch (LOWORD(wParam)) {
                case IDOK:
                    EndDialog(hWnd, TRUE);
                    break;
                case IDCANCEL:
                    EndDialog(hWnd, FALSE);
                    break;
            }
            break;
        default:
            return FALSE;
    }
    return TRUE;
}

BOOL CALLBACK SettingsDlgProc(HWND hWnd, UINT Msg, WPARAM wParam, LPARAM lParam) {
    switch (Msg) {
        case WM_INITDIALOG:
            SetDlgItemText(hWnd, IDC_STATUS_TEXT, gPaused ? L"Status: Paused" : L"Status: Running");
            CheckDlgButton(hWnd, IDC_PAUSE_CHECK, gPaused ? BST_CHECKED : BST_UNCHECKED);
            break;
        case WM_CLOSE:
            PostMessage(hWnd, WM_COMMAND, IDOK, 0);
            break;
        case WM_COMMAND:
            switch (LOWORD(wParam)) {
                case IDOK:
                {
                    BOOL pauseChecked = IsDlgButtonChecked(hWnd, IDC_PAUSE_CHECK) == BST_CHECKED;
                    if (pauseChecked != gPaused) {
                        gPaused = pauseChecked;
                        if (_hLib) {
                            SetPaused(gPaused);
                        }
                        UpdateGlobalTrayTip();
                        DEBUG_PRINTF("%s: pause toggled to %d\n", __FUNCTION__, gPaused);
                    }
                    EndDialog(hWnd, TRUE);
                    break;
                }
                case IDCANCEL:
                    EndDialog(hWnd, FALSE);
                    break;
            }
            break;
        default:
            return FALSE;
    }
    return TRUE;
}

LRESULT CALLBACK HookWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_COMMAND:
            DEBUG_PRINTF("%s: WM_COMMAND wParam=%llx\n", __FUNCTION__, (long long int)wParam);
            switch (LOWORD(wParam)) {
                case IDM_RESTORE:
                    if (_hwndForMenu) {
                        RestoreWindowFromTray(_hwndForMenu);
                    }
                    break;
                case IDM_CLOSE:
                    if (_hwndForMenu) {
                        CloseWindowFromTray(_hwndForMenu);
                    }
                    break;
                case IDM_ABOUT:
                    DialogBox(_hInstance, MAKEINTRESOURCE(IDD_ABOUT), hwnd, (DLGPROC)AboutDlgProc);
                    break;
                case IDM_SETTINGS:
                    DialogBox(_hInstance, MAKEINTRESOURCE(IDD_SETTINGS), hwnd, (DLGPROC)SettingsDlgProc);
                    break;
                case IDM_PAUSE:
                    gPaused = !gPaused;
                    if (_hLib) {
                        SetPaused(gPaused);
                    }
                    UpdateGlobalTrayTip();
                    DEBUG_PRINTF("%s: pause toggled to %d\n", __FUNCTION__, gPaused);
                    break;
                case IDM_EXIT:
                    PostMessage(hwnd, WM_CLOSE, 0, 0);
                    break;
            }
            break;
        case WM_ADDTRAY:
            DEBUG_PRINTF("%s: WM_ADDTRAY hwnd=%p\n", __FUNCTION__, (HWND)lParam);
            MinimizeWindowToTray((HWND)lParam);
            break;
        case WM_REMTRAY:
            DEBUG_PRINTF("%s: WM_REMTRAY hwnd=%p\n", __FUNCTION__, (HWND)lParam);
            RestoreWindowFromTray((HWND)lParam);
            break;
        case WM_REFRTRAY:
            DEBUG_PRINTF("%s: WM_REFRTRAY hwnd=%p\n", __FUNCTION__, (HWND)lParam);
            RefreshWindowInTray((HWND)lParam);
            break;
        case WM_TRAYCMD:
            DEBUG_PRINTF("%s: WM_TRAYCMD wParam=%llx, lParam=%llx\n", __FUNCTION__, (long long int)wParam, (long long int)lParam);
            if (wParam == GLOBAL_TRAY_ID) {
                switch ((UINT)lParam) {
                    case NIN_SELECT:
                        if (_stackCount > 0) {
                            RestoreLastWindowFromTray();
                        }
                        break;
                    case WM_CONTEXTMENU:
                        _hwndForMenu = NULL;
                        ExecuteMenu();
                        break;
                    case WM_MOUSEMOVE:
                        break;
                }
            } else {
                switch ((UINT)lParam) {
                    case NIN_SELECT:
                        RestoreWindowFromTray(_hwndItems[wParam]);
                        break;
                    case WM_CONTEXTMENU:
                        _hwndForMenu = _hwndItems[wParam];
                        ExecuteMenu();
                        break;
                    case WM_MOUSEMOVE:
                        RefreshWindowInTray(_hwndItems[wParam]);
                        break;
                }
            }
            break;
        case WM_HOTKEY:
        {
            if (wParam == 1) {
                // Ctrl+Alt+Up: restore last minimized window
                DEBUG_PRINTF("%s: WM_HOTKEY restore last\n", __FUNCTION__);
                RestoreLastWindowFromTray();
                break;
            }

            // wParam == 0: Ctrl+Alt+Down: minimize foreground window
            HWND fgWnd = GetForegroundWindow();
            if (!fgWnd)
                break;

            DEBUG_PRINTF("%s: WM_HOTKEY minimize, fgWnd=%p\n", __FUNCTION__, fgWnd);

            LONG style = GetWindowLong(fgWnd, GWL_STYLE);
            if (!(style & WS_MINIMIZEBOX)) {
                DEBUG_PRINTF("%s: fgWnd has no WS_MINIMIZEBOX, skipping\n", __FUNCTION__);
                break;
            }

            MinimizeWindowToTray(fgWnd);

            break;
        }
        case WM_CLOSE:
            RestoreAllWindowsFromTray();
            RemoveGlobalTrayIcon();
            DestroyWindow(hwnd);
            break;
        case WM_DESTROY:
            if (_hLib) {
                UnRegisterHook();
                FreeLibrary(_hLib);
                _hLib = NULL;
            }
            PostQuitMessage(0);
            break;
        default:
            if (msg == WM_TASKBAR_CREATED) {
                AddGlobalTrayIcon();
                for (int i = 0; i < MAXTRAYITEMS; i++) {
                    if (_hwndItems[i]) {
                        AddToTray(i);
                    }
                }
            }
            break;
    }

    return DefWindowProc(hwnd, msg, wParam, lParam);
}

int WINAPI WinMain(_In_ HINSTANCE hInstance, _In_opt_ HINSTANCE /*hPrevInstance*/, _In_ LPSTR /*szCmdLine*/, _In_ int /*iCmdShow*/) {
    _hInstance = hInstance;

    int argc;
    LPWSTR * argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    bool shouldExit = false;
    bool useHook = true;
    for (int a = 0; a < argc; ++a) {
        if (!wcscmp(argv[a], L"--exit")) {
            shouldExit = true;
        }
        if (!wcscmp(argv[a], L"--no-hook")) {
            useHook = false;
        }
        if (!wcscmp(argv[a], L"--debug")) {
            gDebug = TRUE;
        }
    }

    _hwndHook = FindWindow(NAME, NAME);
    if (_hwndHook) {
        if (shouldExit) {
            PostMessage(_hwndHook, WM_CLOSE, 0, 0);
        } else {
            MessageBox(NULL, L"RBTray is already running.", L"RBTray", MB_OK | MB_ICONINFORMATION);
        }
        return 0;
    }

    DEBUG_PRINTF("%s: starting, useHook=%d, debug=%d\n", __FUNCTION__, useHook, gDebug);

    if (useHook) {
        if (!(_hLib = LoadLibrary(L"RBHook.dll"))) {
            DEBUG_PRINTF("%s: failed to load RBHook.dll\n", __FUNCTION__);
            MessageBox(NULL, L"Error loading RBHook.dll.", L"RBTray", MB_OK | MB_ICONERROR);
            return 0;
        }
        if (!RegisterHook(_hLib)) {
            DEBUG_PRINTF("%s: failed to register hooks\n", __FUNCTION__);
            MessageBox(NULL, L"Error setting hook procedure.", L"RBTray", MB_OK | MB_ICONERROR);
            return 0;
        }
        if (gDebug) {
            SetDebugMode(TRUE);
        }
    }

    WNDCLASS wc;
    wc.style         = 0;
    wc.lpfnWndProc   = HookWndProc;
    wc.cbClsExtra    = 0;
    wc.cbWndExtra    = 0;
    wc.hInstance     = hInstance;
    wc.hIcon         = NULL;
    wc.hCursor       = NULL;
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.lpszMenuName  = NULL;
    wc.lpszClassName = NAME;
    if (!RegisterClass(&wc)) {
        MessageBox(NULL, L"Error creating window class", L"RBTray", MB_OK | MB_ICONERROR);
        return 0;
    }

    if (!(_hwndHook = CreateWindow(NAME, NAME, WS_OVERLAPPED, 0, 0, 0, 0, (HWND)NULL, (HMENU)NULL, (HINSTANCE)hInstance, (LPVOID)NULL))) {
        MessageBox(NULL, L"Error creating window", L"RBTray", MB_OK | MB_ICONERROR);
        return 0;
    }

    for (int i = 0; i < MAXTRAYITEMS; i++) {
        _hwndItems[i] = NULL;
    }

    WM_TASKBAR_CREATED = RegisterWindowMessage(L"TaskbarCreated");

    AddGlobalTrayIcon();

    BOOL registeredHotKey0 = RegisterHotKey(_hwndHook, 0, MOD_ALT | MOD_CONTROL, VK_DOWN);
    if (!registeredHotKey0) {
        DEBUG_PRINTF("%s: RegisterHotKey Ctrl+Alt+Down failed, err=%lu\n", __FUNCTION__, GetLastError());
    } else {
        DEBUG_PRINTF("%s: hotkey Ctrl+Alt+Down registered\n", __FUNCTION__);
    }

    BOOL registeredHotKey1 = RegisterHotKey(_hwndHook, 1, MOD_ALT | MOD_CONTROL, VK_UP);
    if (!registeredHotKey1) {
        DEBUG_PRINTF("%s: RegisterHotKey Ctrl+Alt+Up failed, err=%lu\n", __FUNCTION__, GetLastError());
    } else {
        DEBUG_PRINTF("%s: hotkey Ctrl+Alt+Up registered\n", __FUNCTION__);
    }

    MSG msg;
    while (GetMessage(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }

    if (registeredHotKey0) {
        UnregisterHotKey(_hwndHook, 0);
    }
    if (registeredHotKey1) {
        UnregisterHotKey(_hwndHook, 1);
    }

    return (int)msg.wParam;
}
