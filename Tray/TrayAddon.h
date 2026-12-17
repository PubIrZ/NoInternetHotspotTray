#pragma once
#include <windows.h>
#include <shellapi.h>
#include <commctrl.h>
#include <string>
#include <vector>

#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "advapi32.lib")

#define WM_TRAYICON (WM_USER + 101)
#define IDT_TRAY_STATUS 1001

#define ID_TRAY_DISPLAY 2001
#define ID_TRAY_TOGGLE  2002
#define ID_TRAY_CONFIG  2003
#define ID_TRAY_EXIT    2004

#define IDC_EDIT_IP      3001
#define IDC_EDIT_MASK    3002
#define IDC_EDIT_DNS     3003
#define IDC_EDIT_ADAPTER 3004
#define IDC_BTN_SAVE     3005
#define IDC_BTN_CANCEL   3006

struct NetConfig {
    wchar_t ip[64]       = L"192.168.73.1";
    wchar_t mask[64]     = L"255.255.255.0";
    wchar_t dns[64]      = L"8.8.8.8";
    wchar_t adapter[128] = L"Conexión de área local* 12";
};

struct HotspotConfig {
    wchar_t ssid[128]     = L"";
    wchar_t password[128] = L"";
    int autoAccept        = 1;
    int autoStart         = 0;
};

struct TrayState {
    NOTIFYICONDATAW nid = {};
    HHOOK hook = NULL;
    bool exiting = false;
    bool isRunning = false;
    bool inTray = false;
    bool uiPopulated = false;
    HICON iconGreen = NULL;
    HICON iconRed = NULL;
    NetConfig cfg;
    HotspotConfig hs;
    HWND hMainWnd = NULL;
};

inline TrayState& GetTray() {
    static TrayState state;
    return state;
}

inline std::wstring Tray_GetIniPath() {
    wchar_t path[MAX_PATH] = {};
    GetModuleFileNameW(NULL, path, MAX_PATH);
    std::wstring s(path);
    size_t pos = s.find_last_of(L"\\/");
    if (pos != std::wstring::npos) s = s.substr(0, pos + 1);
    return s + L"NoInternetHotspotTray.ini";
}

inline void Tray_FindControls(HWND hWnd, std::vector<HWND>& edits, std::vector<HWND>& checks) {
    edits.clear();
    checks.clear();
    HWND hChild = GetWindow(hWnd, GW_CHILD);
    while (hChild) {
        wchar_t cls[64] = {};
        GetClassNameW(hChild, cls, 64);
        if (_wcsicmp(cls, L"Edit") == 0) {
            edits.push_back(hChild);
        } else if (_wcsicmp(cls, L"Button") == 0) {
            LONG style = GetWindowLongW(hChild, GWL_STYLE);
            if ((style & BS_AUTOCHECKBOX) == BS_AUTOCHECKBOX || (style & BS_CHECKBOX) == BS_CHECKBOX) {
                checks.push_back(hChild);
            }
        }
        hChild = GetWindow(hChild, GW_HWNDNEXT);
    }
}

inline void Tray_PushHotspotToUI(HWND hWnd) {
    if (!hWnd) return;
    TrayState& t = GetTray();
    if (wcslen(t.hs.ssid) == 0) return;

    std::vector<HWND> edits, checks;
    Tray_FindControls(hWnd, edits, checks);

    if (edits.size() >= 1) SetWindowTextW(edits[0], t.hs.ssid);
    if (edits.size() >= 2) SetWindowTextW(edits[1], t.hs.password);
    if (checks.size() >= 1) SendMessageW(checks[0], BM_SETCHECK, t.hs.autoAccept ? BST_CHECKED : BST_UNCHECKED, 0);
    if (checks.size() >= 2) SendMessageW(checks[1], BM_SETCHECK, t.hs.autoStart ? BST_CHECKED : BST_UNCHECKED, 0);
}

inline void Tray_SyncHotspotFromUI(HWND hWnd) {
    if (!hWnd) return;
    TrayState& t = GetTray();
    std::vector<HWND> edits, checks;
    Tray_FindControls(hWnd, edits, checks);

    if (edits.size() >= 1) GetWindowTextW(edits[0], t.hs.ssid, 128);
    if (edits.size() >= 2) GetWindowTextW(edits[1], t.hs.password, 128);
    if (checks.size() >= 1) t.hs.autoAccept = (SendMessageW(checks[0], BM_GETCHECK, 0, 0) == BST_CHECKED) ? 1 : 0;
    if (checks.size() >= 2) t.hs.autoStart  = (SendMessageW(checks[1], BM_GETCHECK, 0, 0) == BST_CHECKED) ? 1 : 0;

    std::wstring ini = Tray_GetIniPath();
    if (wcslen(t.hs.ssid) > 0) {
        WritePrivateProfileStringW(L"Hotspot", L"SSID", t.hs.ssid, ini.c_str());
        WritePrivateProfileStringW(L"Hotspot", L"Password", t.hs.password, ini.c_str());
        WritePrivateProfileStringW(L"Hotspot", L"AutoAccept", t.hs.autoAccept ? L"1" : L"0", ini.c_str());
        WritePrivateProfileStringW(L"Hotspot", L"AutoStart", t.hs.autoStart ? L"1" : L"0", ini.c_str());
    }
}

inline void Tray_CleanAppRegistry() {
    RegDeleteTreeW(HKEY_CURRENT_USER, L"Software\\NoInternetHotspot");
}

inline void Tray_LoadConfig() {
    TrayState& t = GetTray();
    std::wstring ini = Tray_GetIniPath();

    GetPrivateProfileStringW(L"Network", L"IP", L"192.168.73.1", t.cfg.ip, 64, ini.c_str());
    GetPrivateProfileStringW(L"Network", L"Mask", L"255.255.255.0", t.cfg.mask, 64, ini.c_str());
    GetPrivateProfileStringW(L"Network", L"DNS", L"8.8.8.8", t.cfg.dns, 64, ini.c_str());
    GetPrivateProfileStringW(L"Network", L"Adapter", L"Conexión de área local* 12", t.cfg.adapter, 128, ini.c_str());

    GetPrivateProfileStringW(L"Hotspot", L"SSID", L"", t.hs.ssid, 128, ini.c_str());
    GetPrivateProfileStringW(L"Hotspot", L"Password", L"", t.hs.password, 128, ini.c_str());
    t.hs.autoAccept = GetPrivateProfileIntW(L"Hotspot", L"AutoAccept", 1, ini.c_str());
    t.hs.autoStart  = GetPrivateProfileIntW(L"Hotspot", L"AutoStart", 0, ini.c_str());
}

inline void Tray_SaveConfig() {
    TrayState& t = GetTray();
    std::wstring ini = Tray_GetIniPath();
    WritePrivateProfileStringW(L"Network", L"IP", t.cfg.ip, ini.c_str());
    WritePrivateProfileStringW(L"Network", L"Mask", t.cfg.mask, ini.c_str());
    WritePrivateProfileStringW(L"Network", L"DNS", t.cfg.dns, ini.c_str());
    WritePrivateProfileStringW(L"Network", L"Adapter", t.cfg.adapter, ini.c_str());
    Tray_SyncHotspotFromUI(t.hMainWnd);
}
inline void Tray_RunHidden(const std::wstring& cmdLine) {
    STARTUPINFOW si = {};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi = {};
    std::wstring cmd = cmdLine;
    if (CreateProcessW(NULL, &cmd[0], NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) {
        WaitForSingleObject(pi.hProcess, 5000);
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
    }
}

inline bool Tray_ApplyNetworkConfig(HWND hOwner, bool showMsg) {
    TrayState& t = GetTray();
    HKEY hKey = NULL;
    LONG res = RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Services\\SharedAccess\\Parameters", 0, KEY_SET_VALUE, &hKey);
    if (res != ERROR_SUCCESS) {
        if (showMsg) {
            MessageBoxW(hOwner, L"No se pudo escribir ScopeAddress en el Registro.\nAsegúrate de ejecutar el programa como Administrador.", L"Permisos insuficientes", MB_ICONWARNING | MB_OK);
        }
        return false;
    }

    DWORD len = (DWORD)((wcslen(t.cfg.ip) + 1) * sizeof(wchar_t));
    RegSetValueExW(hKey, L"ScopeAddress", 0, REG_SZ, (const BYTE*)t.cfg.ip, len);
    RegSetValueExW(hKey, L"ScopeAddressBackup", 0, REG_SZ, (const BYTE*)t.cfg.ip, len);
    RegCloseKey(hKey);

    Tray_RunHidden(L"powershell.exe -NoProfile -WindowStyle Hidden -Command \"Restart-Service icssvc -Force\"");

    if (wcslen(t.cfg.adapter) > 0) {
        std::wstring cmdIp = L"netsh interface ip set address name=\"" + std::wstring(t.cfg.adapter) + L"\" static " + std::wstring(t.cfg.ip) + L" " + std::wstring(t.cfg.mask);
        Tray_RunHidden(cmdIp);

        if (wcslen(t.cfg.dns) > 0) {
            std::wstring cmdDns = L"netsh interface ip set dns name=\"" + std::wstring(t.cfg.adapter) + L"\" static " + std::wstring(t.cfg.dns);
            Tray_RunHidden(cmdDns);
        }
    }

    if (showMsg) {
        MessageBoxW(hOwner, L"Configuración de red aplicada correctamente.", L"Red configurada", MB_ICONINFORMATION | MB_OK);
    }
    return true;
}

inline LRESULT CALLBACK Tray_ConfigDlgProc(HWND hDlg, UINT msg, WPARAM wParam, LPARAM lParam) {
    TrayState& t = GetTray();
    switch (msg) {
    case WM_CREATE: {
        HFONT hFont = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
        auto addLabel = [&](const wchar_t* text, int y) {
            HWND h = CreateWindowW(L"STATIC", text, WS_CHILD | WS_VISIBLE, 15, y + 3, 120, 20, hDlg, NULL, NULL, NULL);
            SendMessageW(h, WM_SETFONT, (WPARAM)hFont, TRUE);
        };
        auto addEdit = [&](const wchar_t* val, int y, int id) {
            HWND h = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", val, WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL, 140, y, 210, 22, hDlg, (HMENU)(INT_PTR)id, NULL, NULL);
            SendMessageW(h, WM_SETFONT, (WPARAM)hFont, TRUE);
        };

        addLabel(L"IP / Gateway:", 15);
        addEdit(t.cfg.ip, 15, IDC_EDIT_IP);

        addLabel(L"Máscara de subred:", 48);
        addEdit(t.cfg.mask, 48, IDC_EDIT_MASK);

        addLabel(L"Servidor DNS:", 81);
        addEdit(t.cfg.dns, 81, IDC_EDIT_DNS);

        addLabel(L"Nombre Adaptador:", 114);
        addEdit(t.cfg.adapter, 114, IDC_EDIT_ADAPTER);

        HWND hBtnSave = CreateWindowW(L"BUTTON", L"Guardar y Aplicar", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON, 140, 155, 115, 28, hDlg, (HMENU)IDC_BTN_SAVE, NULL, NULL);
        HWND hBtnCancel = CreateWindowW(L"BUTTON", L"Cancelar", WS_CHILD | WS_VISIBLE | WS_TABSTOP, 265, 155, 85, 28, hDlg, (HMENU)IDC_BTN_CANCEL, NULL, NULL);
        SendMessageW(hBtnSave, WM_SETFONT, (WPARAM)hFont, TRUE);
        SendMessageW(hBtnCancel, WM_SETFONT, (WPARAM)hFont, TRUE);
        return 0;
    }
    case WM_COMMAND:
        if (LOWORD(wParam) == IDC_BTN_SAVE) {
            GetDlgItemTextW(hDlg, IDC_EDIT_IP, t.cfg.ip, 64);
            GetDlgItemTextW(hDlg, IDC_EDIT_MASK, t.cfg.mask, 64);
            GetDlgItemTextW(hDlg, IDC_EDIT_DNS, t.cfg.dns, 64);
            GetDlgItemTextW(hDlg, IDC_EDIT_ADAPTER, t.cfg.adapter, 128);
            Tray_SaveConfig();
            Tray_ApplyNetworkConfig(hDlg, true);
            DestroyWindow(hDlg);
            return 0;
        }
        if (LOWORD(wParam) == IDC_BTN_CANCEL) {
            DestroyWindow(hDlg);
            return 0;
        }
        break;
    case WM_CLOSE:
        DestroyWindow(hDlg);
        return 0;
    }
    return DefWindowProcW(hDlg, msg, wParam, lParam);
}

inline void Tray_OpenConfigWindow(HWND hParent) {
    static bool registered = false;
    if (!registered) {
        WNDCLASSW wc = {};
        wc.lpfnWndProc = Tray_ConfigDlgProc;
        wc.hInstance = GetModuleHandleW(NULL);
        wc.hbrBackground = (HBRUSH)(COLOR_WINDOW);
        wc.lpszClassName = L"TrayNetConfigWnd";
        RegisterClassW(&wc);
        registered = true;
    }

    HWND hDlg = CreateWindowExW(WS_EX_DLGMODALFRAME | WS_EX_TOPMOST, L"TrayNetConfigWnd", L"Configuración de Red Hotspot",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU, CW_USEDEFAULT, CW_USEDEFAULT, 380, 235, hParent, NULL, GetModuleHandleW(NULL), NULL);
    ShowWindow(hDlg, SW_SHOW);
    UpdateWindow(hDlg);
}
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
    DWORD* pixels = (DWORD*)pvBits;
    for (int i = 0; i < size * size; i++) pixels[i] = 0x00000000;

    HBRUSH hBrush = CreateSolidBrush(color);
    HPEN hPen = CreatePen(PS_SOLID, 1, RGB(30, 30, 30));
    HGDIOBJ oldBrush = SelectObject(hdcMem, hBrush);
    HGDIOBJ oldPen = SelectObject(hdcMem, hPen);

    Ellipse(hdcMem, 1, 1, size - 1, size - 1);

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
    if (!t.iconGreen) t.iconGreen = Tray_CreateStatusIcon(RGB(40, 200, 70));
    if (!t.iconRed)   t.iconRed   = Tray_CreateStatusIcon(RGB(220, 50, 50));

    bool running = false;
    Tray_FindActionButton(hWnd, running);
    t.isRunning = running;

    t.nid.cbSize = sizeof(NOTIFYICONDATAW);
    t.nid.hWnd = hWnd;
    t.nid.uID = 1;
    t.nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    t.nid.uCallbackMessage = WM_TRAYICON;
    t.nid.hIcon = running ? t.iconGreen : t.iconRed;

    wchar_t tip[128] = {};
    swprintf_s(tip, L"Hotspot (%s) - %s", t.cfg.ip, running ? L"Activo" : L"Detenido");
    wcscpy_s(t.nid.szTip, tip);

    if (forceAdd || !t.inTray) {
        Shell_NotifyIconW(NIM_ADD, &t.nid);
        t.inTray = true;
    } else {
        Shell_NotifyIconW(NIM_MODIFY, &t.nid);
    }
}

inline void Tray_Minimize(HWND hWnd) {
    Tray_SyncHotspotFromUI(hWnd);
    Tray_UpdateIcon(hWnd, true);
    SetTimer(hWnd, IDT_TRAY_STATUS, 1000, NULL);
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
            AppendMenuW(hMenu, MF_STRING, ID_TRAY_CONFIG,  L"Configurar Red (IP / DNS)...");
            AppendMenuW(hMenu, MF_SEPARATOR, 0, NULL);
            AppendMenuW(hMenu, hBtn ? MF_STRING : MF_GRAYED, ID_TRAY_TOGGLE, running ? L"Stop Hotspot" : L"Start Hotspot");
            AppendMenuW(hMenu, MF_SEPARATOR, 0, NULL);
            AppendMenuW(hMenu, MF_STRING, ID_TRAY_EXIT, L"Salir");

            SetForegroundWindow(hWnd);
            int cmd = TrackPopupMenu(hMenu, TPM_RETURNCMD | TPM_NONOTIFY, pt.x, pt.y, 0, hWnd, NULL);
            DestroyMenu(hMenu);

            if (cmd == ID_TRAY_DISPLAY) {
                Tray_Restore(hWnd);
            } else if (cmd == ID_TRAY_CONFIG) {
                Tray_OpenConfigWindow(hWnd);
            } else if (cmd == ID_TRAY_TOGGLE && hBtn) {
                if (!running) {
                    Tray_SyncHotspotFromUI(hWnd);
                    Tray_ApplyNetworkConfig(hWnd, false);
                }
                SendMessageW(hBtn, BM_CLICK, 0, 0);
                Sleep(300);
                if (!running) {
                    Tray_ApplyNetworkConfig(hWnd, false);
                }
                Tray_UpdateIcon(hWnd, false);
            } else if (cmd == ID_TRAY_EXIT) {
                Tray_SyncHotspotFromUI(hWnd);
                t.exiting = true;
                KillTimer(hWnd, IDT_TRAY_STATUS);
                if (t.inTray) Shell_NotifyIconW(NIM_DELETE, &t.nid);
                PostMessageW(hWnd, WM_CLOSE, 0, 0);
            }
        }
        return 0;
    }
    if (msg == WM_NCDESTROY) {
        Tray_SyncHotspotFromUI(hWnd);
        Tray_CleanAppRegistry();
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
            TrayState& t = GetTray();
            t.hMainWnd = hWnd;
            SetWindowSubclass(hWnd, Tray_SubclassProc, 1, 0);
            if (!t.uiPopulated) {
                Tray_PushHotspotToUI(hWnd);
                t.uiPopulated = true;
            }
            UnhookWindowsHookEx(t.hook);
            t.hook = NULL;
        }
    }
    return CallNextHookEx(GetTray().hook, nCode, wParam, lParam);
}

inline void Tray_InstallHook() {
    Tray_LoadConfig();
    GetTray().hook = SetWindowsHookExW(WH_CBT, Tray_CbtProc, NULL, GetCurrentThreadId());
}

