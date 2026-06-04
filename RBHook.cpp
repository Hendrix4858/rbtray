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
#include <stdio.h>
#include "RBTray.h"

#pragma warning(disable: 4996)

static HHOOK _hMouse = NULL;
static HHOOK _hWndProcRet = NULL;
static HWND _hLastHit = NULL;

BOOL gDebug = FALSE;
BOOL gPaused = FALSE;

static BOOL IsInTitleBarButtonArea(HWND hwnd, POINT pt) {
    if (GetWindowLong(hwnd, GWL_STYLE) & WS_CHILD) {
        hwnd = GetAncestor(hwnd, GA_ROOT);
    }

    // Skip MDI child windows
    if (GetWindowLongPtr(hwnd, GWL_EXSTYLE) & WS_EX_MDICHILD) {
        return FALSE;
    }

    RECT rc;
    GetWindowRect(hwnd, &rc);
    int relX = pt.x - rc.left;
    int relY = pt.y - rc.top;
    int winW = rc.right - rc.left;

    return (relY >= 0) && (relY < 30) && (relX > winW - 120);
}

// Works for 32-bit and 64-bit apps
LRESULT CALLBACK MouseProc(int nCode, WPARAM wParam, LPARAM lParam) {
    if (nCode >= 0) {
        if (gPaused) {
            return CallNextHookEx(_hMouse, nCode, wParam, lParam);
        }

        MOUSEHOOKSTRUCT * info = (MOUSEHOOKSTRUCT *)lParam;

        BOOL isNcRightBtn = (wParam == WM_NCRBUTTONDOWN) || (wParam == WM_NCRBUTTONUP);
        BOOL isRightBtn = (wParam == WM_RBUTTONDOWN) || (wParam == WM_RBUTTONUP);
        BOOL isDown = (wParam == WM_NCRBUTTONDOWN) || (wParam == WM_RBUTTONDOWN);

        if (isNcRightBtn) {
            DEBUG_PRINTF("%s(%d): wParam=%llx, hwnd=%p, hitTest=%u, pt=(%ld,%ld)\n",
                __FUNCTION__, __LINE__, (long long int)wParam,
                info->hwnd, info->wHitTestCode, info->pt.x, info->pt.y);
        }

        BOOL hit = FALSE;
        if (isNcRightBtn) {
            BOOL shiftKeyDown = (GetKeyState(VK_SHIFT) & 0x8000) ? TRUE : FALSE;
            hit = (info->wHitTestCode == HTMINBUTTON) ||
                  ((info->wHitTestCode == HTCAPTION) && shiftKeyDown) ||
                  ((info->wHitTestCode == HTCLIENT) && IsInTitleBarButtonArea(info->hwnd, info->pt));

            char hitDesc[64];
            switch (info->wHitTestCode) {
                case HTMINBUTTON: strcpy_s(hitDesc, "HTMINBUTTON"); break;
                case HTCAPTION:   strcpy_s(hitDesc, "HTCAPTION");   break;
                case HTCLIENT:    strcpy_s(hitDesc, "HTCLIENT");    break;
                case HTSYSMENU:   strcpy_s(hitDesc, "HTSYSMENU");   break;
                case HTNOWHERE:   strcpy_s(hitDesc, "HTNOWHERE");   break;
                case HTTOP:       strcpy_s(hitDesc, "HTTOP");       break;
                case HTTOPLEFT:   strcpy_s(hitDesc, "HTTOPLEFT");   break;
                case HTTOPRIGHT:  strcpy_s(hitDesc, "HTTOPRIGHT");  break;
                case HTBOTTOM:    strcpy_s(hitDesc, "HTBOTTOM");    break;
                case HTBOTTOMLEFT: strcpy_s(hitDesc, "HTBOTTOMLEFT"); break;
                case HTBOTTOMRIGHT: strcpy_s(hitDesc, "HTBOTTOMRIGHT"); break;
                case HTLEFT:      strcpy_s(hitDesc, "HTLEFT");      break;
                case HTRIGHT:     strcpy_s(hitDesc, "HTRIGHT");     break;
                case HTCLOSE:     strcpy_s(hitDesc, "HTCLOSE");     break;
                case HTMAXBUTTON: strcpy_s(hitDesc, "HTMAXBUTTON"); break;
                case HTHELP:      strcpy_s(hitDesc, "HTHELP");      break;
                case HTMENU:      strcpy_s(hitDesc, "HTMENU");      break;
                default:          snprintf(hitDesc, sizeof(hitDesc), "%u", info->wHitTestCode); break;
            }
            DEBUG_PRINTF("%s(%d): shift=%d, hitTestCode=%s, isHit=%d\n",
                __FUNCTION__, __LINE__, shiftKeyDown, hitDesc, hit);
        } else if (isRightBtn) {
            hit = IsInTitleBarButtonArea(info->hwnd, info->pt);
            DEBUG_PRINTF("%s(%d): WM_RBUTTONDOWN/UP in client area, hwnd=%p, pt=(%ld,%ld), isHit=%d\n",
                __FUNCTION__, __LINE__, info->hwnd, info->pt.x, info->pt.y, hit);
        }

        if (hit) {
            if (isDown) {
                DEBUG_PRINTF("%s(%d): down hit\n", __FUNCTION__, __LINE__);
                _hLastHit = info->hwnd;
                return 1;
            } else {
                DEBUG_PRINTF("%s(%d): up hit\n", __FUNCTION__, __LINE__);
                if (info->hwnd == _hLastHit) {
                    DEBUG_PRINTF("%s(%d): up hit match, posting WM_ADDTRAY\n", __FUNCTION__, __LINE__);
                    PostMessage(FindWindow(NAME, NAME), WM_ADDTRAY, 0, (LPARAM)info->hwnd);
                }
                _hLastHit = NULL;
                return 1;
            }
        } else if (isNcRightBtn || isRightBtn) {
            DEBUG_PRINTF("%s(%d): miss\n", __FUNCTION__, __LINE__);
            _hLastHit = NULL;
        }

        if ((wParam != WM_MOUSEMOVE) && (wParam != WM_NCMOUSEMOVE) && (wParam != WM_RBUTTONDOWN) && (wParam != WM_NCRBUTTONDOWN)) {
            DEBUG_PRINTF("%s(%d): other mouse event wParam=%llx\n", __FUNCTION__, __LINE__, (long long int)wParam);
        }
    }
    return CallNextHookEx(_hMouse, nCode, wParam, lParam);
}

// Only works for 32-bit apps or 64-bit apps depending on whether this is complied
// as 32-bit or 64-bit
LRESULT CALLBACK CallWndProcRet(int nCode, WPARAM wParam, LPARAM lParam) {
    if (nCode >= 0) {
        CWPRETSTRUCT * msg = (CWPRETSTRUCT *)lParam;
        if (((msg->message == WM_WINDOWPOSCHANGED) &&
            (((WINDOWPOS *)msg->lParam)->flags & SWP_SHOWWINDOW) != 0) ||
            (msg->message == WM_NCDESTROY))
        {
            PostMessage(FindWindow(NAME, NAME), WM_REFRTRAY, 0, (LPARAM)msg->hwnd);
        }
    }
    return CallNextHookEx(_hWndProcRet, nCode, wParam, lParam);
}

BOOL DLLIMPORT RegisterHook(HMODULE hLib) {
    DEBUG_PRINTF("%s(%d): register hook\n", __FUNCTION__, __LINE__);
    _hMouse = SetWindowsHookEx(WH_MOUSE, (HOOKPROC)MouseProc, hLib, 0);
    _hWndProcRet = SetWindowsHookEx(WH_CALLWNDPROCRET, (HOOKPROC)CallWndProcRet, hLib, 0);
    if ((_hMouse == NULL) || (_hWndProcRet == NULL)) {
        DEBUG_PRINTF("%s(%d): hook registration failed, mouse=%p, wndproc=%p, err=%lu\n",
            __FUNCTION__, __LINE__, _hMouse, _hWndProcRet, GetLastError());
        UnRegisterHook();
        return FALSE;
    }
    return TRUE;
}

void DLLIMPORT UnRegisterHook() {
    DEBUG_PRINTF("%s(%d): unregister hook\n", __FUNCTION__, __LINE__);
    if (_hMouse) {
        UnhookWindowsHookEx(_hMouse);
        _hMouse = NULL;
    }
    if (_hWndProcRet) {
        UnhookWindowsHookEx(_hWndProcRet);
        _hWndProcRet = NULL;
    }
}

void DLLIMPORT SetDebugMode(BOOL enable) {
    gDebug = enable;
    DEBUG_PRINTF("%s(%d): debug mode %s\n", __FUNCTION__, __LINE__, enable ? "ON" : "OFF");
}

void DLLIMPORT SetPaused(BOOL enable) {
    gPaused = enable;
    DEBUG_PRINTF("%s(%d): pause %s\n", __FUNCTION__, __LINE__, enable ? "ON" : "OFF");
}
