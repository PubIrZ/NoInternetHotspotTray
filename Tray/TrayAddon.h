#pragma once
#include <windows.h>
#include <shellapi.h>
#include <commctrl.h>

#pragma comment(lib, "comctl32.lib")

#define WM_TRAYICON (WM_USER + 101)
#define ID_TRAY_EXIT 2001

inline NOTIFYICONDATAW& Tray_GetNid() {
    static NOTIFYICONDATAW nid = {};
    return nid;
}

inline void Tray_Minimize(HWND hWnd) {
    NOTIFYICONDATAW& nid = Tray_GetNid();
    nid.cbSize = sizeof(NOTIFYICONDATAW);
    nid.hWnd = hWnd;
    nid.uID = 1;
    nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    nid.uCallbackMessage = WM_TRAYICON;
    nid.hIcon = (HICON)GetClassLongPtrW(hWnd, GCLP_HICON);
    if (!nid.hIcon) nid.hIcon = LoadIconW(NULL, IDI_APPLICATION);
    wcscpy_s(nid.szTip, L"NoInternetHotspot");

    Shell_NotifyIconW(NIM_ADD, &nid);
    ShowWindow(hWnd, SW_HIDE);
}

inline void Tray_Restore(HWND hWnd) {
    Shell_NotifyIconW(NIM_DELETE, &Tray_GetNid());
    ShowWindow(hWnd, SW_SHOW);
    SetForegroundWindow(hWnd);
}

inline LRESULT CALLBACK Tray_SubclassProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam, UINT_PTR uIdSubclass, DWORD_PTR dwRefData) {
    if (msg == WM_SYSCOMMAND && (wParam & 0xFFF0) == SC_MINIMIZE) {
        Tray_Minimize(hWnd);
        return 0;
    }
    if (msg == WM_TRAYICON) {
        if (lParam == WM_LBUTTONDBLCLK || lParam == WM_LBUTTONUP) {
            Tray_Restore(hWnd);
        } else if (lParam == WM_RBUTTONUP) {
            POINT pt;
            GetCursorPos(&pt);
            HMENU hMenu = CreatePopupMenu();
            AppendMenuW(hMenu, MF_STRING, ID_TRAY_EXIT, L"Salir");
            SetForegroundWindow(hWnd);
            int cmd = TrackPopupMenu(hMenu, TPM_RETURNCMD | TPM_NONOTIFY, pt.x, pt.y, 0, hWnd, NULL);
            DestroyMenu(hMenu);
            if (cmd == ID_TRAY_EXIT) {
                Shell_NotifyIconW(NIM_DELETE, &Tray_GetNid());
                PostMessageW(hWnd, WM_CLOSE, 0, 0);
            }
        }
        return 0;
    }
    if (msg == WM_NCDESTROY) {
        Shell_NotifyIconW(NIM_DELETE, &Tray_GetNid());
        RemoveWindowSubclass(hWnd, Tray_SubclassProc, uIdSubclass);
    }
    return DefSubclassProc(hWnd, msg, wParam, lParam);
}

inline void Tray_Attach(HWND hWnd) {
    if (hWnd) {
        SetWindowSubclass(hWnd, Tray_SubclassProc, 1, 0);
    }
}
