#pragma once
#include <windows.h>
#include <shellapi.h>
#include <commctrl.h>
#include <string>
#include <vector>

#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "shell32.lib")

#define WM_TRAYICON (WM_USER + 101)
#define IDT_TRAY_STATUS 1001
#define IDT_AUTO_START  1002

#define ID_TRAY_DISPLAY  2001
#define ID_TRAY_TOGGLE   2002
#define ID_TRAY_CONFIG   2003
#define ID_TRAY_ADAPTERS 2004
#define ID_TRAY_EXIT     2005

#define IDC_EDIT_IP      3001
#define IDC_EDIT_MASK    3002
#define IDC_EDIT_DNS     3003
#define IDC_EDIT_ADAPTER 3004
#define IDC_CHK_AUTO     3005
#define IDC_BTN_SAVE     3006
#define IDC_BTN_CANCEL   3007

struct NetConfig {
    wchar_t ip[64]       = L"192.168.73.1";
    wchar_t mask[64]     = L"255.255.255.0";
    wchar_t dns[64]      = L"8.8.8.8";
    wchar_t adapter[128] = L"Conexi\u00F3n de \u00E1rea local* 12";
};

struct HotspotConfig {
    wchar_t ssid[128]     = L"";
    wchar_t password[128] = L"";
    int autoAccept        = 1;
    int hidePassword      = 0;
    int autoStart         = 0;
};

struct WinGeom {
    int x = CW_USEDEFAULT;
    int y = CW_USEDEFAULT;
    int w = 0;
    int h = 0;
};

struct TrayState {
    NOTIFYICONDATAW nid = {};
    HHOOK hook = NULL;
    bool exiting = false;
    bool isRunning = false;
    bool inTray = false;
    bool uiPopulated = false;
    bool cmdStartFlag = false;
    HICON iconGreen = NULL;
    HICON iconRed = NULL;
    NetConfig cfg;
    HotspotConfig hs;
    WinGeom geom;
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

inline void Tray_FindControls(HWND hWnd, std::vector<HWND>& edits, HWND& outAutoAcceptChk, HWND& outHideChk) {
    edits.clear();
    outAutoAcceptChk = NULL;
    outHideChk = NULL;
    HWND hChild = GetWindow(hWnd, GW_CHILD);
    while (hChild) {
        wchar_t cls[64] = {};
        GetClassNameW(hChild, cls, 64);
        if (_wcsicmp(cls, L"Edit") == 0) {
            edits.push_back(hChild);
        } else if (_wcsicmp(cls, L"Button") == 0) {
            wchar_t txt[64] = {};
            GetWindowTextW(hChild, txt, 64);
            if (wcsstr(txt, L"Auto-accept") != NULL) {
                outAutoAcceptChk = hChild;
            } else if (wcsstr(txt, L"Hide") != NULL) {
                outHideChk = hChild;
            }
        }
        hChild = GetWindow(hChild, GW_HWNDNEXT);
    }
}

inline void Tray_PushHotspotToUI(HWND hWnd) {
    if (!hWnd) return;
    TrayState& t = GetTray();

    std::vector<HWND> edits;
    HWND hAutoAccept = NULL;
    HWND hHide = NULL;
    Tray_FindControls(hWnd, edits, hAutoAccept, hHide);

    if (wcslen(t.hs.ssid) > 0) {
        if (edits.size() >= 1) SetWindowTextW(edits[0], t.hs.ssid);
        if (edits.size() >= 2) SetWindowTextW(edits[1], t.hs.password);
    }
    if (hAutoAccept) {
        SendMessageW(hAutoAccept, BM_SETCHECK, t.hs.autoAccept ? BST_CHECKED : BST_UNCHECKED, 0);
    }
    if (hHide) {
        bool curChecked = (SendMessageW(hHide, BM_GETCHECK, 0, 0) == BST_CHECKED);
        bool targetChecked = (t.hs.hidePassword != 0);
        if (curChecked != targetChecked) {
            SendMessageW(hHide, BM_CLICK, 0, 0);
        }
    }
}

inline void Tray_SaveWindowGeometry(HWND hWnd) {
    if (!hWnd || !IsWindowVisible(hWnd) || IsIconic(hWnd)) return;
    RECT rc = {};
    if (GetWindowRect(hWnd, &rc)) {
        int w = rc.right - rc.left;
        int h = rc.bottom - rc.top;
        if (w > 200 && h > 150) {
            TrayState& t = GetTray();
            t.geom.x = rc.left;
            t.geom.y = rc.top;
            t.geom.w = w;
            t.geom.h = h;

            std::wstring ini = Tray_GetIniPath();
            WritePrivateProfileStringW(L"Window", L"X", std::to_wstring(t.geom.x).c_str(), ini.c_str());
            WritePrivateProfileStringW(L"Window", L"Y", std::to_wstring(t.geom.y).c_str(), ini.c_str());
            WritePrivateProfileStringW(L"Window", L"Width", std::to_wstring(t.geom.w).c_str(), ini.c_str());
            WritePrivateProfileStringW(L"Window", L"Height", std::to_wstring(t.geom.h).c_str(), ini.c_str());
        }
    }
}

inline void Tray_SyncHotspotFromUI(HWND hWnd) {
    if (!hWnd) return;
    TrayState& t = GetTray();
    std::vector<HWND> edits;
    HWND hAutoAccept = NULL;
    HWND hHide = NULL;
    Tray_FindControls(hWnd, edits, hAutoAccept, hHide);

    if (edits.size() >= 1) GetWindowTextW(edits[0], t.hs.ssid, 128);
    if (edits.size() >= 2) GetWindowTextW(edits[1], t.hs.password, 128);
    if (hAutoAccept) t.hs.autoAccept   = (SendMessageW(hAutoAccept, BM_GETCHECK, 0, 0) == BST_CHECKED) ? 1 : 0;
    if (hHide)       t.hs.hidePassword = (SendMessageW(hHide, BM_GETCHECK, 0, 0) == BST_CHECKED) ? 1 : 0;

    std::wstring ini = Tray_GetIniPath();
    if (wcslen(t.hs.ssid) > 0) {
        WritePrivateProfileStringW(L"Hotspot", L"SSID", t.hs.ssid, ini.c_str());
        WritePrivateProfileStringW(L"Hotspot", L"Password", t.hs.password, ini.c_str());
        WritePrivateProfileStringW(L"Hotspot", L"AutoAccept", t.hs.autoAccept ? L"1" : L"0", ini.c_str());
        WritePrivateProfileStringW(L"Hotspot", L"HidePassword", t.hs.hidePassword ? L"1" : L"0", ini.c_str());
        WritePrivateProfileStringW(L"Hotspot", L"AutoStart", t.hs.autoStart ? L"1" : L"0", ini.c_str());
    }
    Tray_SaveWindowGeometry(hWnd);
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
    GetPrivateProfileStringW(L"Network", L"Adapter", L"Conexi\u00F3n de \u00E1rea local* 12", t.cfg.adapter, 128, ini.c_str());

    GetPrivateProfileStringW(L"Hotspot", L"SSID", L"", t.hs.ssid, 128, ini.c_str());
    GetPrivateProfileStringW(L"Hotspot", L"Password", L"", t.hs.password, 128, ini.c_str());
    t.hs.autoAccept   = GetPrivateProfileIntW(L"Hotspot", L"AutoAccept", 1, ini.c_str());
    t.hs.hidePassword = GetPrivateProfileIntW(L"Hotspot", L"HidePassword", 0, ini.c_str());
    t.hs.autoStart    = GetPrivateProfileIntW(L"Hotspot", L"AutoStart", 0, ini.c_str());

    t.geom.x = GetPrivateProfileIntW(L"Window", L"X", CW_USEDEFAULT, ini.c_str());
    t.geom.y = GetPrivateProfileIntW(L"Window", L"Y", CW_USEDEFAULT, ini.c_str());
    t.geom.w = GetPrivateProfileIntW(L"Window", L"Width", 0, ini.c_str());
    t.geom.h = GetPrivateProfileIntW(L"Window", L"Height", 0, ini.c_str());

    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    bool updatedFromArgs = false;

    if (argv) {
        for (int i = 1; i < argc; i++) {
            if (_wcsicmp(argv[i], L"/start") == 0 || _wcsicmp(argv[i], L"-start") == 0) {
                t.cmdStartFlag = true;
            } else if ((_wcsicmp(argv[i], L"/ssid") == 0 || _wcsicmp(argv[i], L"-ssid") == 0) && (i + 1 < argc)) {
                wcscpy_s(t.hs.ssid, argv[++i]);
                updatedFromArgs = true;
            } else if ((_wcsicmp(argv[i], L"/pass") == 0 || _wcsicmp(argv[i], L"-pass") == 0) && (i + 1 < argc)) {
                wcscpy_s(t.hs.password, argv[++i]);
                updatedFromArgs = true;
            } else if ((_wcsicmp(argv[i], L"/auto") == 0 || _wcsicmp(argv[i], L"-auto") == 0) && (i + 1 < argc)) {
                i++;
                t.hs.autoAccept = (_wcsicmp(argv[i], L"true") == 0 || _wcsicmp(argv[i], L"1") == 0) ? 1 : 0;
                updatedFromArgs = true;
            }
        }
        LocalFree(argv);
    }

    if (updatedFromArgs && wcslen(t.hs.ssid) > 0) {
        WritePrivateProfileStringW(L"Hotspot", L"SSID", t.hs.ssid, ini.c_str());
        WritePrivateProfileStringW(L"Hotspot", L"Password", t.hs.password, ini.c_str());
        WritePrivateProfileStringW(L"Hotspot", L"AutoAccept", t.hs.autoAccept ? L"1" : L"0", ini.c_str());
    }
}

inline void Tray_SaveConfig() {
    TrayState& t = GetTray();
    std::wstring ini = Tray_GetIniPath();
    WritePrivateProfileStringW(L"Network", L"IP", t.cfg.ip, ini.c_str());
    WritePrivateProfileStringW(L"Network", L"Mask", t.cfg.mask, ini.c_str());
    WritePrivateProfileStringW(L"Network", L"DNS", t.cfg.dns, ini.c_str());
    WritePrivateProfileStringW(L"Network", L"Adapter", t.cfg.adapter, ini.c_str());
    WritePrivateProfileStringW(L"Hotspot", L"AutoStart", t.hs.autoStart ? L"1" : L"0", ini.c_str());
    Tray_SyncHotspotFromUI(t.hMainWnd);
}

//2
#include <wbemidl.h>
#include <comdef.h>
#pragma comment(lib, "wbemuuid.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "oleaut32.lib")

inline void Tray_EnablePrivilege(LPCWSTR privName) {
    HANDLE hToken = NULL;
    if (OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &hToken)) {
        TOKEN_PRIVILEGES tp = {};
        if (LookupPrivilegeValueW(NULL, privName, &tp.Privileges[0].Luid)) {
            tp.PrivilegeCount = 1;
            tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
            AdjustTokenPrivileges(hToken, FALSE, &tp, sizeof(tp), NULL, NULL);
        }
        CloseHandle(hToken);
    }
}

inline void Tray_RestartIcsServiceNative() {
    SC_HANDLE hSCM = OpenSCManagerW(NULL, NULL, SC_MANAGER_CONNECT);
    if (!hSCM) return;

    SC_HANDLE hSvc = OpenServiceW(hSCM, L"icssvc", SERVICE_STOP | SERVICE_START | SERVICE_QUERY_STATUS);
    if (hSvc) {
        SERVICE_STATUS status = {};
        ControlService(hSvc, SERVICE_CONTROL_STOP, &status);
        for (int i = 0; i < 20; i++) {
            if (!QueryServiceStatus(hSvc, &status) || status.dwCurrentState == SERVICE_STOPPED) break;
            Sleep(250);
        }
        StartServiceW(hSvc, 0, NULL);
        CloseServiceHandle(hSvc);
    }
    CloseServiceHandle(hSCM);
}

inline void Tray_SetAdapterIpWmiNative(const wchar_t* adapterName, const wchar_t* ip, const wchar_t* mask, const wchar_t* dns) {
    if (!adapterName || wcslen(adapterName) == 0) return;

    HRESULT hr = CoInitializeEx(0, COINIT_MULTITHREADED);
    bool didInit = SUCCEEDED(hr);

    IWbemLocator* pLoc = NULL;
    if (SUCCEEDED(CoCreateInstance(CLSID_WbemLocator, 0, CLSCTX_INPROC_SERVER, IID_IWbemLocator, (LPVOID*)&pLoc))) {
        IWbemServices* pSvc = NULL;
        if (SUCCEEDED(pLoc->ConnectServer(_bstr_t(L"ROOT\\CIMV2"), NULL, NULL, 0, 0, 0, 0, &pSvc))) {
            CoSetProxyBlanket(pSvc, RPC_C_AUTHN_WINNT, RPC_C_AUTHZ_NONE, NULL, RPC_C_AUTHN_LEVEL_CALL, RPC_C_IMP_LEVEL_IMPERSONATE, NULL, EOAC_NONE);

            std::wstring query = L"SELECT InterfaceIndex FROM Win32_NetworkAdapter WHERE NetConnectionID = '" + std::wstring(adapterName) + L"'";
            IEnumWbemClassObject* pEnum = NULL;
            if (SUCCEEDED(pSvc->ExecQuery(_bstr_t(L"WQL"), _bstr_t(query.c_str()), WBEM_FLAG_FORWARD_ONLY, NULL, &pEnum))) {
                IWbemClassObject* pObj = NULL;
                ULONG ret = 0;
                if (pEnum->Next(WBEM_INFINITE, 1, &pObj, &ret) == S_OK && ret > 0) {
                    VARIANT vtIdx;
                    VariantInit(&vtIdx);
                    if (SUCCEEDED(pObj->Get(L"InterfaceIndex", 0, &vtIdx, 0, 0)) && vtIdx.vt == VT_I4) {
                        wchar_t objPath[128] = {};
                        swprintf_s(objPath, L"Win32_NetworkAdapterConfiguration.Index=%d", vtIdx.lVal);

                        IWbemClassObject* pClass = NULL;
                        if (SUCCEEDED(pSvc->GetObject(_bstr_t(L"Win32_NetworkAdapterConfiguration"), 0, NULL, &pClass, NULL))) {
                            IWbemClassObject* pInStatic = NULL;
                            if (SUCCEEDED(pClass->GetMethod(L"EnableStatic", 0, &pInStatic, NULL)) && pInStatic) {
                                IWbemClassObject* pInstStatic = NULL;
                                pInStatic->SpawnInstance(0, &pInstStatic);

                                SAFEARRAY* saIp = SafeArrayCreateVector(VT_BSTR, 0, 1);
                                SAFEARRAY* saMask = SafeArrayCreateVector(VT_BSTR, 0, 1);
                                LONG idx = 0;
                                BSTR bIp = SysAllocString(ip);
                                BSTR bMask = SysAllocString(mask);
                                SafeArrayPutElement(saIp, &idx, bIp);
                                SafeArrayPutElement(saMask, &idx, bMask);

                                VARIANT vIp, vMask;
                                vIp.vt = VT_ARRAY | VT_BSTR; vIp.parray = saIp;
                                vMask.vt = VT_ARRAY | VT_BSTR; vMask.parray = saMask;

                                pInstStatic->Put(L"IPAddress", 0, &vIp, 0);
                                pInstStatic->Put(L"SubnetMask", 0, &vMask, 0);

                                IWbemClassObject* pOut = NULL;
                                pSvc->ExecMethod(_bstr_t(objPath), _bstr_t(L"EnableStatic"), 0, NULL, pInstStatic, &pOut, NULL);
                                if (pOut) pOut->Release();
                                VariantClear(&vIp);
                                VariantClear(&vMask);
                                pInstStatic->Release();
                                pInStatic->Release();
                            }

                            if (dns && wcslen(dns) > 0) {
                                IWbemClassObject* pInDns = NULL;
                                if (SUCCEEDED(pClass->GetMethod(L"SetDNSServerSearchOrder", 0, &pInDns, NULL)) && pInDns) {
                                    IWbemClassObject* pInstDns = NULL;
                                    pInDns->SpawnInstance(0, &pInstDns);

                                    SAFEARRAY* saDns = SafeArrayCreateVector(VT_BSTR, 0, 1);
                                    LONG idx = 0;
                                    BSTR bDns = SysAllocString(dns);
                                    SafeArrayPutElement(saDns, &idx, bDns);

                                    VARIANT vDns;
                                    vDns.vt = VT_ARRAY | VT_BSTR; vDns.parray = saDns;
                                    pInstDns->Put(L"DNSServerSearchOrder", 0, &vDns, 0);

                                    IWbemClassObject* pOut = NULL;
                                    pSvc->ExecMethod(_bstr_t(objPath), _bstr_t(L"SetDNSServerSearchOrder"), 0, NULL, pInstDns, &pOut, NULL);
                                    if (pOut) pOut->Release();
                                    VariantClear(&vDns);
                                    pInstDns->Release();
                                    pInDns->Release();
                                }
                            }
                            pClass->Release();
                        }
                    }
                    VariantClear(&vtIdx);
                    pObj->Release();
                }
                pEnum->Release();
            }
            pSvc->Release();
        }
        pLoc->Release();
    }
    if (didInit) CoUninitialize();
}

//3
inline bool Tray_ApplyNetworkConfig(HWND hOwner, bool showMsg) {
    TrayState& t = GetTray();

    Tray_EnablePrivilege(SE_RESTORE_NAME);
    Tray_EnablePrivilege(SE_BACKUP_NAME);

    HKEY hKey = NULL;
    LONG res = RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Services\\SharedAccess\\Parameters", 0, KEY_SET_VALUE | KEY_WOW64_64KEY, &hKey);
    if (res != ERROR_SUCCESS) {
        if (showMsg) {
            MessageBoxW(hOwner, L"No se pudo escribir ScopeAddress en el Registro.\nAseg\u00FArate de ejecutar el programa como Administrador.", L"Permisos insuficientes", MB_ICONWARNING | MB_OK);
        }
        return false;
    }

    DWORD len = (DWORD)((wcslen(t.cfg.ip) + 1) * sizeof(wchar_t));
    RegSetValueExW(hKey, L"ScopeAddress", 0, REG_SZ, (const BYTE*)t.cfg.ip, len);
    RegSetValueExW(hKey, L"ScopeAddressBackup", 0, REG_SZ, (const BYTE*)t.cfg.ip, len);
    RegCloseKey(hKey);

    Tray_RestartIcsServiceNative();
    Tray_SetAdapterIpWmiNative(t.cfg.adapter, t.cfg.ip, t.cfg.mask, t.cfg.dns);

    if (showMsg) {
        MessageBoxW(hOwner, L"Configuraci\u00F3n de red aplicada de forma nativa.", L"Red configurada", MB_ICONINFORMATION | MB_OK);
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

        addLabel(L"M\u00E1scara de subred:", 48);
        addEdit(t.cfg.mask, 48, IDC_EDIT_MASK);

        addLabel(L"Servidor DNS:", 81);
        addEdit(t.cfg.dns, 81, IDC_EDIT_DNS);

        addLabel(L"Nombre Adaptador:", 114);
        addEdit(t.cfg.adapter, 114, IDC_EDIT_ADAPTER);

        HWND hChkAuto = CreateWindowW(L"BUTTON", L"Auto-Start (Encender Wi-Fi y minimizar al abrir)", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX, 15, 148, 335, 22, hDlg, (HMENU)IDC_CHK_AUTO, NULL, NULL);
        SendMessageW(hChkAuto, WM_SETFONT, (WPARAM)hFont, TRUE);
        SendMessageW(hChkAuto, BM_SETCHECK, t.hs.autoStart ? BST_CHECKED : BST_UNCHECKED, 0);

        HWND hBtnSave = CreateWindowW(L"BUTTON", L"Guardar y Aplicar", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON, 140, 182, 115, 28, hDlg, (HMENU)IDC_BTN_SAVE, NULL, NULL);
        HWND hBtnCancel = CreateWindowW(L"BUTTON", L"Cancelar", WS_CHILD | WS_VISIBLE | WS_TABSTOP, 265, 182, 85, 28, hDlg, (HMENU)IDC_BTN_CANCEL, NULL, NULL);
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
            t.hs.autoStart = (SendDlgItemMessageW(hDlg, IDC_CHK_AUTO, BM_GETCHECK, 0, 0) == BST_CHECKED) ? 1 : 0;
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

    HWND hDlg = CreateWindowExW(WS_EX_DLGMODALFRAME | WS_EX_TOPMOST, L"TrayNetConfigWnd", L"Configuraci\u00F3n de Red Hotspot",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU, CW_USEDEFAULT, CW_USEDEFAULT, 380, 260, hParent, NULL, GetModuleHandleW(NULL), NULL);
    ShowWindow(hDlg, SW_SHOW);
    UpdateWindow(hDlg);
}

//4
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

    HPEN hPen = CreatePen(PS_SOLID, 2, color);
    HGDIOBJ oldPen = SelectObject(hdcMem, hPen);

    Arc(hdcMem, 1, 2, 15, 16, 14, 6, 2, 6);
    Arc(hdcMem, 4, 6, 12, 14, 11, 9, 5, 9);

    SelectObject(hdcMem, oldPen);
    DeleteObject(hPen);

    HBRUSH hBrush = CreateSolidBrush(color);
    HPEN hDotPen = CreatePen(PS_SOLID, 1, color);
    HGDIOBJ oldBrush = SelectObject(hdcMem, hBrush);
    oldPen = SelectObject(hdcMem, hDotPen);

    Ellipse(hdcMem, 6, 11, 10, 15);

    for (int i = 0; i < size * size; i++) {
        if ((pixels[i] & 0x00FFFFFF) != 0) pixels[i] |= 0xFF000000;
    }

    SelectObject(hdcMem, oldPen);
    SelectObject(hdcMem, oldBrush);
    SelectObject(hdcMem, oldBmp);
    DeleteObject(hDotPen);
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

inline void Tray_EnsurePersistentIcon(HWND hWnd) {
    Tray_UpdateIcon(hWnd, false);
    SetTimer(hWnd, IDT_TRAY_STATUS, 1000, NULL);
}

inline void Tray_Minimize(HWND hWnd) {
    Tray_SyncHotspotFromUI(hWnd);
    Tray_EnsurePersistentIcon(hWnd);
    ShowWindow(hWnd, SW_HIDE);
}

inline void Tray_ApplyWindowGeometry(HWND hWnd) {
    TrayState& t = GetTray();

    if (t.geom.w > 200 && t.geom.h > 150) {
        UINT flags = SWP_NOZORDER | SWP_FRAMECHANGED;
        if (t.geom.x == CW_USEDEFAULT || t.geom.y == CW_USEDEFAULT) flags |= SWP_NOMOVE;
        SetWindowPos(hWnd, NULL, t.geom.x, t.geom.y, t.geom.w, t.geom.h, flags);
        return;
    }

    RECT rcWin = {};
    GetWindowRect(hWnd, &rcWin);
    int curW = rcWin.right - rcWin.left;
    int curH = rcWin.bottom - rcWin.top;

    int maxRight = 0;
    HWND hChild = GetWindow(hWnd, GW_CHILD);
    while (hChild) {
        RECT rcChild = {};
        GetWindowRect(hChild, &rcChild);
        MapWindowPoints(HWND_DESKTOP, hWnd, (LPPOINT)&rcChild, 2);
        if (rcChild.right > maxRight) maxRight = rcChild.right;
        hChild = GetWindow(hChild, GW_HWNDNEXT);
    }

    RECT rcClient = { 0, 0, (maxRight > 450 ? maxRight + 15 : 880), 100 };
    AdjustWindowRectEx(&rcClient, (DWORD)GetWindowLongPtrW(hWnd, GWL_STYLE), GetMenu(hWnd) != NULL, (DWORD)GetWindowLongPtrW(hWnd, GWL_EXSTYLE));

    int targetW = rcClient.right - rcClient.left;
    if (targetW < curW) targetW = curW;

    SetWindowPos(hWnd, NULL, 0, 0, targetW, curH, SWP_NOMOVE | SWP_NOZORDER | SWP_FRAMECHANGED);
}

inline void Tray_Restore(HWND hWnd) {
    Tray_EnsurePersistentIcon(hWnd);
    ShowWindow(hWnd, SW_SHOW);
    ShowWindow(hWnd, SW_RESTORE);
    Tray_ApplyWindowGeometry(hWnd);
    SetForegroundWindow(hWnd);
}

inline LRESULT CALLBACK Tray_SubclassProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam, UINT_PTR uIdSubclass, DWORD_PTR dwRefData) {
    TrayState& t = GetTray();

    if (msg == WM_EXITSIZEMOVE) {
        Tray_SaveWindowGeometry(hWnd);
        return 0;
    }
    if (msg == WM_TIMER && wParam == IDT_AUTO_START) {
        KillTimer(hWnd, IDT_AUTO_START);
        bool running = false;
        HWND hBtn = Tray_FindActionButton(hWnd, running);
        if (hBtn && !running && wcslen(t.hs.ssid) > 0) {
            Tray_ApplyNetworkConfig(hWnd, false);
            SendMessageW(hBtn, BM_CLICK, 0, 0);
            Sleep(300);
            Tray_ApplyNetworkConfig(hWnd, false);
        }
        Tray_Minimize(hWnd);
        return 0;
    }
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
            AppendMenuW(hMenu, MF_STRING, ID_TRAY_DISPLAY,  L"Display (Mostrar ventana + Logs)");
            AppendMenuW(hMenu, MF_STRING, ID_TRAY_CONFIG,   L"Configurar Red (IP / DNS)...");
            AppendMenuW(hMenu, MF_STRING, ID_TRAY_ADAPTERS, L"Adapter Options (Conexiones de red)");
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
            } else if (cmd == ID_TRAY_ADAPTERS) {
                ShellExecuteW(NULL, L"open", L"control.exe", L"ncpa.cpl", NULL, SW_SHOWNORMAL);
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
                Tray_ApplyWindowGeometry(hWnd);
                Tray_EnsurePersistentIcon(hWnd);
                t.uiPopulated = true;
                if (t.cmdStartFlag || t.hs.autoStart) {
                    Tray_Minimize(hWnd);
                    SetTimer(hWnd, IDT_AUTO_START, 350, NULL);
                }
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
