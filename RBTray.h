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

#include <stdio.h>
#include <string.h>
#include <share.h>

#define NAME L"RBTrayHook"

#define WM_ADDTRAY  0x0401
#define WM_REMTRAY  0x0402
#define WM_REFRTRAY 0x0403
#define WM_TRAYCMD  0x0404
#define IDM_RESTORE 0x1001
#define IDM_CLOSE   0x1002
#define IDM_EXIT    0x1003
#define IDM_ABOUT   0x1004
#define IDM_SETTINGS 0x1005
#define IDM_PAUSE   0x1006

#define GLOBAL_TRAY_ID 0xFFFF

#define DLLIMPORT __declspec(dllexport)

extern BOOL gDebug;
extern BOOL gPaused;

#pragma warning(disable: 4996)

#define DEBUG_PRINTF(fmt, ...) do { \
    if (gDebug) { \
        static bool _init = false; \
        static FILE * _fp = NULL; \
        if (!_init) { \
            _init = true; \
            AllocConsole(); \
            SetConsoleTitleA("RBTray Debug"); \
            freopen("CONOUT$", "w", stderr); \
            freopen("CONOUT$", "w", stdout); \
            char path[MAX_PATH]; \
            GetModuleFileNameA(NULL, path, MAX_PATH); \
            char * sep = strrchr(path, '\\'); \
            if (sep) { \
                char logdir[MAX_PATH]; \
                strncpy_s(logdir, MAX_PATH, path, sep - path + 1); \
                logdir[sep - path + 1] = '\0'; \
                strcat_s(logdir, MAX_PATH, "log"); \
                CreateDirectoryA(logdir, NULL); \
                char * dot = strrchr(path, '.'); \
                if (dot) *dot = '\0'; \
                char * fname = strrchr(path, '\\') + 1; \
                snprintf(path, MAX_PATH, "%s\\%s.log", logdir, fname); \
            } else { \
                strcat_s(path, MAX_PATH, ".log"); \
            } \
            _fp = _fsopen(path, "a", _SH_DENYNO); \
        } \
        char buf[2048]; \
        snprintf(buf, sizeof(buf), fmt, ##__VA_ARGS__); \
        OutputDebugStringA(buf); \
        fprintf(stderr, "%s", buf); \
        if (_fp) { \
            fprintf(_fp, "%s", buf); \
            fflush(_fp); \
        } \
    } \
} while (0)

BOOL DLLIMPORT RegisterHook(HMODULE);
void DLLIMPORT UnRegisterHook();
void DLLIMPORT SetDebugMode(BOOL);
void DLLIMPORT SetPaused(BOOL);
