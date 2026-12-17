#pragma once
#include <windows.h>
#include <shellapi.h>
#include <commctrl.h>

#pragma comment(lib, "comctl32.lib")

#define WM_TRAYICON (WM_USER + 101)
#define IDT_TRAY_STATUS 1001

#define ID_TRAY_DISPLAY 2001
#define ID_TRAY_TOGGLE  2002
#define ID_TRAY_EXIT    2003

struct TrayState {
    NOTIFYICONDATAW nid = {};
    HHOOK hook = NULL;
    bool exiting = false;
    bool isRunning = false;
    bool inTray = false;
    HICON iconGreen = NULL;
    HICON iconRed = NULL;
};

inline TrayState& GetTray() {
    static TrayState state;
    return state;
}

// Genera un icono circular verde o rojo en memoria sin archivos externos
inline HICON Tray_CreateStatusIcon(COLORREF color) {
    int size = 16;
    HDC hdcScreen = GetDC(NULL);
    HDC hdcMem = CreateCompatibleDC(hdcScreen);
    
    BITMAPINFO bmi = {};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = size;
    bmi.bmiHeader.biHeight = size;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    void* pvBits = NULL;
    HBITMAP hbmColor = CreateDIBSection(hdcMem, &bmi, DIB_RGB_COLORS, &pvBits, NULL, 0);
    HBITMAP hbmMask = CreateBitmap(size, size, 1, 1, NULL);

    HGDIOBJ oldBmp = SelectObject(hdcMem, hbmColor);
    
    // Fondo transparente (alpha 0)
    DWORD* pixels = (DWORD*)pvBits;
    for (int i = 0; i < size * size; i++) pixels[i] = 0x00000000;

    // Dibujar círculo sólido con borde oscuro
    HBRUSH hBrush = CreateSolidBrush(color);
    HPEN hPen = CreatePen(PS_SOLID, 1, RGB(30, 30, 30));
    HGDIOBJ oldBrush = SelectObject(hdcMem, hBrush);
    HGDIOBJ oldPen = SelectObject(hdcMem, hPen);

    Ellipse(hdcMem, 1, 1, size - 1, size - 1);

    // Asegurar canal Alpha opaco donde se dibujó
    for (int i = 0; i < size * size; i++) {
        if ((pixels[i] & 0x00FFFFFF) != 0) pixels[i] |= 0xFF000000;
    }

    SelectObject(hdcMem, oldPen);
    SelectObject(hdcMem, oldBrush);
    SelectObject(hdcMem, oldBmp);
    DeleteObject(hPen);
    DeleteObject(hBrush);
    DeleteDC(hdcMem);
    ReleaseDC(NULL, hdcScreen);

    ICONINFO ii = {};
    ii.fIcon = TRUE;
    ii.hbmMask = hbmMask;
    ii.hbmColor = hbmColor;
    HICON hIcon = CreateIconIndirect(&ii);

    DeleteObject(hbmColor);
    DeleteObject(hbmMask);
    return hIcon;
}

// Busca el botón Start/Stop dentro de la ventana principal
inline HWND Tray_FindActionButton(HWND hWndParent, bool& outIsRunning) {
    HWND hChild = GetWindow(hWndParent, GW_CHILD);
    while (hChild) {
        wchar_t className[64] = {};
        GetClassNameW(hChild, className, 64);
        if (_wcsicmp(className, L"Button") == 0) {
            wchar_t text[64] = {};
            GetWindowTextW(hChild, text, 64);
            if (_wcsicmp(text, L"Stop") == 0) {
                outIsRunning = true;
                return hChild;
            }
            if (_wcsicmp(text, L"Start") == 0) {
                outIsRunning = false;
                return hChild;
            }
        }
        hChild = GetWindow(hChild, GW_HWNDNEXT);
    }
    return NULL;
}

inline void Tray_UpdateIcon(HWND hWnd, bool forceAdd = false) {
    TrayState& t = GetTray();
    if (!t.iconGreen) t.iconGreen = Tray_CreateStatusIcon(RGB(40, 200, 70));  // Verde
    if (!t.iconRed)   t.iconRed   = Tray_CreateStatusIcon(RGB(220, 50, 50));  // Rojo

    bool running = false;
    Tray_FindActionButton(hWnd, running);
    t.isRunning = running;

    t.nid.cbSize = sizeof(NOTIFYICONDATAW);
    t.nid.hWnd = hWnd;
    t.nid.uID = 1;
    t.nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    t.nid.uCallbackMessage = WM_TRAYICON;
    t.nid.hIcon = running ? t.iconGreen : t.iconRed;
    wcscpy_s(t.nid.szTip, running ? L"NoInternetHotspot (Activo)" : L"NoInternetHotspot (Detenido)");

    if (forceAdd || !t.inTray) {
        Shell_NotifyIconW(NIM_ADD, &t.nid);
        t.inTray = true;
    } else {
        Shell_NotifyIconW(NIM_MODIFY, &t.nid);
    }
}

inline void Tray_Minimize(HWND hWnd) {
    Tray_UpdateIcon(hWnd, true);
    SetTimer(hWnd, IDT_TRAY_STATUS, 1000, NULL); // Vigila estado cada 1s
    ShowWindow(hWnd, SW_HIDE);
}

inline void Tray_Restore(HWND hWnd) {
    TrayState& t = GetTray();
    KillTimer(hWnd, IDT_TRAY_STATUS);
    if (t.inTray) {
        Shell_NotifyIconW(NIM_DELETE, &t.nid);
        t.inTray = false;
    }
    ShowWindow(hWnd, SW_SHOW);
    ShowWindow(hWnd, SW_RESTORE);
    SetForegroundWindow(hWnd);
}

inline LRESULT CALLBACK Tray_SubclassProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam, UINT_PTR uIdSubclass, DWORD_PTR dwRefData) {
    TrayState& t = GetTray();

    if (msg == WM_TIMER && wParam == IDT_TRAY_STATUS) {
        if (t.inTray) Tray_UpdateIcon(hWnd, false);
        return 0;
    }
    if (msg == WM_SYSCOMMAND && (wParam & 0xFFF0) == SC_MINIMIZE) {
        Tray_Minimize(hWnd);
        return 0;
    }
    if (msg == WM_CLOSE && !t.exiting) {
        Tray_Minimize(hWnd);
        return 0;
    }
    if (msg == WM_TRAYICON) {
        if (lParam == WM_LBUTTONDBLCLK || lParam == WM_LBUTTONUP) {
            Tray_Restore(hWnd);
        } else if (lParam == WM_RBUTTONUP) {
            bool running = false;
            HWND hBtn = Tray_FindActionButton(hWnd, running);

            POINT pt;
            GetCursorPos(&pt);
            HMENU hMenu = CreatePopupMenu();
            AppendMenuW(hMenu, MF_STRING, ID_TRAY_DISPLAY, L"Display (Mostrar ventana)");
            AppendMenuW(hMenu, MF_SEPARATOR, 0, NULL);
            AppendMenuW(hMenu, hBtn ? MF_STRING : MF_GRAYED, ID_TRAY_TOGGLE, running ? L"Stop Hotspot" : L"Start Hotspot");
            AppendMenuW(hMenu, MF_SEPARATOR, 0, NULL);
            AppendMenuW(hMenu, MF_STRING, ID_TRAY_EXIT, L"Salir");

            SetForegroundWindow(hWnd);
            int cmd = TrackPopupMenu(hMenu, TPM_RETURNCMD | TPM_NONOTIFY, pt.x, pt.y, 0, hWnd, NULL);
            DestroyMenu(hMenu);

            if (cmd == ID_TRAY_DISPLAY) {
                Tray_Restore(hWnd);
            } else if (cmd == ID_TRAY_TOGGLE && hBtn) {
                SendMessageW(hBtn, BM_CLICK, 0, 0);
                Sleep(150);
                Tray_UpdateIcon(hWnd, false);
            } else if (cmd == ID_TRAY_EXIT) {
                t.exiting = true;
                KillTimer(hWnd, IDT_TRAY_STATUS);
                if (t.inTray) Shell_NotifyIconW(NIM_DELETE, &t.nid);
                PostMessageW(hWnd, WM_CLOSE, 0, 0);
            }
        }
        return 0;
    }
    if (msg == WM_NCDESTROY) {
        KillTimer(hWnd, IDT_TRAY_STATUS);
        if (t.inTray) Shell_NotifyIconW(NIM_DELETE, &t.nid);
        if (t.iconGreen) DestroyIcon(t.iconGreen);
        if (t.iconRed) DestroyIcon(t.iconRed);
        RemoveWindowSubclass(hWnd, Tray_SubclassProc, uIdSubclass);
    }
    return DefSubclassProc(hWnd, msg, wParam, lParam);
}

inline LRESULT CALLBACK Tray_CbtProc(int nCode, WPARAM wParam, LPARAM lParam) {
    if (nCode == HCBT_ACTIVATE) {
        HWND hWnd = (HWND)wParam;
        if (hWnd && GetParent(hWnd) == NULL && (GetWindowLongPtrW(hWnd, GWL_STYLE) & WS_OVERLAPPEDWINDOW)) {
            SetWindowSubclass(hWnd, Tray_SubclassProc, 1, 0);
            UnhookWindowsHookEx(GetTray().hook);
            GetTray().hook = NULL;
        }
    }
    return CallNextHookEx(GetTray().hook, nCode, wParam, lParam);
}

inline void Tray_InstallHook() {
    GetTray().hook = SetWindowsHookExW(WH_CBT, Tray_CbtProc, NULL, GetCurrentThreadId());
}
