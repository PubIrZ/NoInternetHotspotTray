#pragma once
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <shellapi.h>
#include <commctrl.h>
#include <netcon.h>
#include <iphlpapi.h>
#include <wbemidl.h>
#include <comdef.h>
#include <gdiplus.h>
#include <string>
#include <vector>

#pragma comment(lib, "ws2_32.lib")
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "iphlpapi.lib")
#pragma comment(lib, "wbemuuid.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "oleaut32.lib")
#pragma comment(lib, "gdiplus.lib")


#define WM_TRAYICON (WM_USER + 101)
#define IDT_TRAY_STATUS 1001
#define IDT_AUTO_START  1002
#define IDT_INIT_GEOM   1003

#define ID_TRAY_DISPLAY  2001
#define ID_TRAY_TOGGLE   2002
#define ID_TRAY_SHARE    2003
#define ID_TRAY_CONFIG   2004
#define ID_TRAY_ADAPTERS 2005
#define ID_TRAY_EXIT     2006

#define IDC_EDIT_IP          3001
#define IDC_EDIT_MASK        3002
#define IDC_EDIT_DNS         3003
#define IDC_EDIT_DNS_ALT     3010
#define IDC_EDIT_ADAPTER     3004
#define IDC_COMBO_SHARE      3005
#define IDC_CHK_AUTO         3006
#define IDC_CHK_AUTOSHARE    3007
#define IDC_BTN_SAVE         3008
#define IDC_BTN_CANCEL       3009

struct NetConfig {
    wchar_t ip[64]            = L"192.168.137.1";
    wchar_t mask[64]          = L"255.255.255.0";
    wchar_t dns[64]           = L"8.8.8.8";
    wchar_t dnsAlt[64]        = L"8.8.4.4";
    wchar_t adapter[128]      = L"";
    wchar_t shareAdapter[128] = L"";
    int autoShare             = 0;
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
    bool isSharing = false;
    bool inTray = false;
    bool uiPopulated = false;
    bool cmdStartFlag = false;
    HICON iconGreen = NULL;
    HICON iconRed = NULL;
    HICON iconBlue = NULL;
    wchar_t prevPublicAdapter[128] = L"";
    wchar_t prevPrivateAdapter[128] = L"";
    bool hasSavedPrevShare = false;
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
    size_t dotPos = s.find_last_of(L'.');
    size_t slashPos = s.find_last_of(L"\\/");
    if (dotPos != std::wstring::npos && (slashPos == std::wstring::npos || dotPos > slashPos)) {
        return s.substr(0, dotPos) + L".ini";
    }
    return s + L".ini";
}

//2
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
        if (edits.size() >= 1) {
            SetWindowTextW(edits[0], t.hs.ssid);
        }
        if (edits.size() >= 2) {
            SetWindowTextW(edits[1], t.hs.password);
        }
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

    if (edits.size() >= 1) {
        GetWindowTextW(edits[0], t.hs.ssid, 128);
    }
    if (edits.size() >= 2) {
        GetWindowTextW(edits[1], t.hs.password, 128);
    }
    if (hAutoAccept) {
        t.hs.autoAccept = (SendMessageW(hAutoAccept, BM_GETCHECK, 0, 0) == BST_CHECKED) ? 1 : 0;
    }
    if (hHide) {
        t.hs.hidePassword = (SendMessageW(hHide, BM_GETCHECK, 0, 0) == BST_CHECKED) ? 1 : 0;
    }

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

//3
inline void Tray_LoadConfig() {
    TrayState& t = GetTray();
    std::wstring ini = Tray_GetIniPath();

    GetPrivateProfileStringW(L"Network", L"IP", L"192.168.137.1", t.cfg.ip, 64, ini.c_str());
    GetPrivateProfileStringW(L"Network", L"Mask", L"255.255.255.0", t.cfg.mask, 64, ini.c_str());
    GetPrivateProfileStringW(L"Network", L"DNS", L"8.8.8.8", t.cfg.dns, 64, ini.c_str());
    GetPrivateProfileStringW(L"Network", L"DNSAlt", L"8.8.4.4", t.cfg.dnsAlt, 64, ini.c_str());
    GetPrivateProfileStringW(L"Network", L"Adapter", L"", t.cfg.adapter, 128, ini.c_str());
    GetPrivateProfileStringW(L"Network", L"shareAdapter", L"", t.cfg.shareAdapter, 128, ini.c_str());
    t.cfg.autoShare = GetPrivateProfileIntW(L"Network", L"AutoShare", 0, ini.c_str());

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
    WritePrivateProfileStringW(L"Network", L"DNSAlt", t.cfg.dnsAlt, ini.c_str());
    WritePrivateProfileStringW(L"Network", L"Adapter", t.cfg.adapter, ini.c_str());
    WritePrivateProfileStringW(L"Network", L"shareAdapter", t.cfg.shareAdapter, ini.c_str());
    WritePrivateProfileStringW(L"Network", L"AutoShare", t.cfg.autoShare ? L"1" : L"0", ini.c_str());
    WritePrivateProfileStringW(L"Hotspot", L"AutoStart", t.hs.autoStart ? L"1" : L"0", ini.c_str());

    Tray_SyncHotspotFromUI(t.hMainWnd);
}

//4
inline std::vector<std::wstring> Tray_GetNetworkAdapters() {
    std::vector<std::wstring> list;
    HRESULT hr = CoInitializeEx(0, COINIT_APARTMENTTHREADED);
    bool didInit = SUCCEEDED(hr);

    INetSharingManager* pNSM = NULL;
    if (SUCCEEDED(CoCreateInstance(__uuidof(NetSharingManager), NULL, CLSCTX_ALL, __uuidof(INetSharingManager), (void**)&pNSM)) && pNSM) {
        INetSharingEveryConnectionCollection* pEnumColl = NULL;
        if (SUCCEEDED(pNSM->get_EnumEveryConnection(&pEnumColl)) && pEnumColl) {
            IUnknown* pUnkEnum = NULL;
            if (SUCCEEDED(pEnumColl->get__NewEnum(&pUnkEnum)) && pUnkEnum) {
                IEnumVARIANT* pEnumVar = NULL;
                if (SUCCEEDED(pUnkEnum->QueryInterface(__uuidof(IEnumVARIANT), (void**)&pEnumVar)) && pEnumVar) {
                    VARIANT var;
                    VariantInit(&var);
                    while (pEnumVar->Next(1, &var, NULL) == S_OK) {
                        if (var.vt == VT_UNKNOWN && var.punkVal) {
                            INetConnection* pNetConn = NULL;
                            if (SUCCEEDED(var.punkVal->QueryInterface(__uuidof(INetConnection), (void**)&pNetConn)) && pNetConn) {
                                NETCON_PROPERTIES* pProps = NULL;
                                if (SUCCEEDED(pNetConn->GetProperties(&pProps)) && pProps) {
                                    if (pProps->pszwName && wcslen(pProps->pszwName) > 0) {
                                        list.push_back(pProps->pszwName);
                                    }
                                    if (pProps->pszwName) CoTaskMemFree(pProps->pszwName);
                                    if (pProps->pszwDeviceName) CoTaskMemFree(pProps->pszwDeviceName);
                                    CoTaskMemFree(pProps);
                                }
                                pNetConn->Release();
                            }
                        }
                        VariantClear(&var);
                    }
                    pEnumVar->Release();
                }
                pUnkEnum->Release();
            }
            pEnumColl->Release();
        }
        pNSM->Release();
    }

    if (didInit) {
        CoUninitialize();
    }
    return list;
}

inline std::wstring Tray_FindWifiDirectAdapterName() {
    std::wstring foundName;
    HRESULT hr = CoInitializeEx(0, COINIT_MULTITHREADED);
    bool didInit = SUCCEEDED(hr);

    IWbemLocator* pLoc = NULL;
    if (SUCCEEDED(CoCreateInstance(CLSID_WbemLocator, 0, CLSCTX_INPROC_SERVER, IID_IWbemLocator, (LPVOID*)&pLoc))) {
        IWbemServices* pSvc = NULL;
        if (SUCCEEDED(pLoc->ConnectServer(_bstr_t(L"ROOT\\CIMV2"), NULL, NULL, 0, 0, 0, 0, &pSvc))) {
            CoSetProxyBlanket(pSvc, RPC_C_AUTHN_WINNT, RPC_C_AUTHZ_NONE, NULL, RPC_C_AUTHN_LEVEL_CALL, RPC_C_IMP_LEVEL_IMPERSONATE, NULL, EOAC_NONE);

            std::wstring query = L"SELECT NetConnectionID, PNPDeviceID, NetEnabled FROM Win32_NetworkAdapter WHERE PNPDeviceID LIKE '%VWIFIMP_WFD%'";
            IEnumWbemClassObject* pEnum = NULL;
            if (SUCCEEDED(pSvc->ExecQuery(_bstr_t(L"WQL"), _bstr_t(query.c_str()), WBEM_FLAG_FORWARD_ONLY, NULL, &pEnum))) {
                IWbemClassObject* pObj = NULL;
                ULONG ret = 0;
                while (pEnum->Next(WBEM_INFINITE, 1, &pObj, &ret) == S_OK && ret > 0) {
                    VARIANT vtName, vtEnabled;
                    VariantInit(&vtName);
                    VariantInit(&vtEnabled);

                    if (SUCCEEDED(pObj->Get(L"NetConnectionID", 0, &vtName, 0, 0)) && vtName.vt == VT_BSTR && vtName.bstrVal) {
                        std::wstring candidate(vtName.bstrVal);
                        if (!candidate.empty()) {
                            foundName = candidate;
                            if (SUCCEEDED(pObj->Get(L"NetEnabled", 0, &vtEnabled, 0, 0)) && vtEnabled.vt == VT_BOOL && vtEnabled.boolVal == VARIANT_TRUE) {
                                VariantClear(&vtName);
                                VariantClear(&vtEnabled);
                                pObj->Release();
                                break;
                            }
                        }
                    }
                    VariantClear(&vtName);
                    VariantClear(&vtEnabled);
                    pObj->Release();
                }
                pEnum->Release();
            }
            pSvc->Release();
        }
        pLoc->Release();
    }

    if (didInit) {
        CoUninitialize();
    }
    return foundName;
}

inline void Tray_BackupCurrentIcsSharing(INetSharingManager* pNSM) {
    TrayState& t = GetTray();
    if (t.hasSavedPrevShare || !pNSM) return;

    wchar_t foundPub[128] = {};
    wchar_t foundPriv[128] = {};

    INetSharingEveryConnectionCollection* pEnumColl = NULL;
    if (SUCCEEDED(pNSM->get_EnumEveryConnection(&pEnumColl)) && pEnumColl) {
        IUnknown* pUnkEnum = NULL;
        if (SUCCEEDED(pEnumColl->get__NewEnum(&pUnkEnum)) && pUnkEnum) {
            IEnumVARIANT* pEnumVar = NULL;
            if (SUCCEEDED(pUnkEnum->QueryInterface(__uuidof(IEnumVARIANT), (void**)&pEnumVar)) && pEnumVar) {
                VARIANT var;
                VariantInit(&var);
                while (pEnumVar->Next(1, &var, NULL) == S_OK) {
                    if (var.vt == VT_UNKNOWN && var.punkVal) {
                        INetConnection* pNetConn = NULL;
                        if (SUCCEEDED(var.punkVal->QueryInterface(__uuidof(INetConnection), (void**)&pNetConn)) && pNetConn) {
                            NETCON_PROPERTIES* pProps = NULL;
                            if (SUCCEEDED(pNetConn->GetProperties(&pProps)) && pProps) {
                                INetSharingConfiguration* pShareCfg = NULL;
                                if (SUCCEEDED(pNSM->get_INetSharingConfigurationForINetConnection(pNetConn, &pShareCfg)) && pShareCfg) {
                                    VARIANT_BOOL enabled = VARIANT_FALSE;
                                    SHARINGCONNECTIONTYPE type = ICSSHARINGTYPE_PUBLIC;
                                    if (SUCCEEDED(pShareCfg->get_SharingEnabled(&enabled)) && enabled == VARIANT_TRUE) {
                                        if (SUCCEEDED(pShareCfg->get_SharingConnectionType(&type)) && pProps->pszwName) {
                                            if (type == ICSSHARINGTYPE_PUBLIC) {
                                                wcscpy_s(foundPub, pProps->pszwName);
                                            } else if (type == ICSSHARINGTYPE_PRIVATE) {
                                                wcscpy_s(foundPriv, pProps->pszwName);
                                            }
                                        }
                                    }
                                    pShareCfg->Release();
                                }
                                if (pProps->pszwName) CoTaskMemFree(pProps->pszwName);
                                if (pProps->pszwDeviceName) CoTaskMemFree(pProps->pszwDeviceName);
                                CoTaskMemFree(pProps);
                            }
                            pNetConn->Release();
                        }
                    }
                    VariantClear(&var);
                }
                pEnumVar->Release();
            }
            pUnkEnum->Release();
        }
        pEnumColl->Release();
    }

    // Solo lo guarda y desactiva si había un Share previo distinto al de nuestro Hotspot
    if (wcslen(foundPub) > 0 && wcslen(foundPriv) > 0) {
        if (_wcsicmp(foundPub, t.cfg.shareAdapter) != 0 || _wcsicmp(foundPriv, t.cfg.adapter) != 0) {
            wcscpy_s(t.prevPublicAdapter, foundPub);
            wcscpy_s(t.prevPrivateAdapter, foundPriv);
            t.hasSavedPrevShare = true;

            // Desactiva el Share previo para dejar libre el servicio ICS antes de activar el nuevo
            INetSharingEveryConnectionCollection* pEnumDis = NULL;
            if (SUCCEEDED(pNSM->get_EnumEveryConnection(&pEnumDis)) && pEnumDis) {
                IUnknown* pUnkDis = NULL;
                if (SUCCEEDED(pEnumDis->get__NewEnum(&pUnkDis)) && pUnkDis) {
                    IEnumVARIANT* pVarDis = NULL;
                    if (SUCCEEDED(pUnkDis->QueryInterface(__uuidof(IEnumVARIANT), (void**)&pVarDis)) && pVarDis) {
                        VARIANT v;
                        VariantInit(&v);
                        while (pVarDis->Next(1, &v, NULL) == S_OK) {
                            if (v.vt == VT_UNKNOWN && v.punkVal) {
                                INetConnection* pConn = NULL;
                                if (SUCCEEDED(v.punkVal->QueryInterface(__uuidof(INetConnection), (void**)&pConn)) && pConn) {
                                    NETCON_PROPERTIES* pProps = NULL;
                                    if (SUCCEEDED(pConn->GetProperties(&pProps)) && pProps) {
                                        if (pProps->pszwName && (_wcsicmp(pProps->pszwName, foundPub) == 0 || _wcsicmp(pProps->pszwName, foundPriv) == 0)) {
                                            INetSharingConfiguration* pCfg = NULL;
                                            if (SUCCEEDED(pNSM->get_INetSharingConfigurationForINetConnection(pConn, &pCfg)) && pCfg) {
                                                pCfg->DisableSharing();
                                                pCfg->Release();
                                            }
                                        }
                                        if (pProps->pszwName) CoTaskMemFree(pProps->pszwName);
                                        if (pProps->pszwDeviceName) CoTaskMemFree(pProps->pszwDeviceName);
                                        CoTaskMemFree(pProps);
                                    }
                                    pConn->Release();
                                }
                            }
                            VariantClear(&v);
                        }
                        pVarDis->Release();
                    }
                    pUnkDis->Release();
                }
                pEnumDis->Release();
            }
        }
    }
}


inline void Tray_RestorePreviousIcsSharing(INetSharingManager* pNSM) {
    TrayState& t = GetTray();
    if (!t.hasSavedPrevShare || !pNSM) return;

    INetSharingEveryConnectionCollection* pEnumColl = NULL;
    if (SUCCEEDED(pNSM->get_EnumEveryConnection(&pEnumColl)) && pEnumColl) {
        IUnknown* pUnkEnum = NULL;
        if (SUCCEEDED(pEnumColl->get__NewEnum(&pUnkEnum)) && pUnkEnum) {
            IEnumVARIANT* pEnumVar = NULL;
            if (SUCCEEDED(pUnkEnum->QueryInterface(__uuidof(IEnumVARIANT), (void**)&pEnumVar)) && pEnumVar) {
                VARIANT var;
                VariantInit(&var);
                while (pEnumVar->Next(1, &var, NULL) == S_OK) {
                    if (var.vt == VT_UNKNOWN && var.punkVal) {
                        INetConnection* pNetConn = NULL;
                        if (SUCCEEDED(var.punkVal->QueryInterface(__uuidof(INetConnection), (void**)&pNetConn)) && pNetConn) {
                            NETCON_PROPERTIES* pProps = NULL;
                            if (SUCCEEDED(pNetConn->GetProperties(&pProps)) && pProps) {
                                INetSharingConfiguration* pShareCfg = NULL;
                                if (SUCCEEDED(pNSM->get_INetSharingConfigurationForINetConnection(pNetConn, &pShareCfg)) && pShareCfg) {
                                    if (pProps->pszwName) {
                                        if (_wcsicmp(pProps->pszwName, t.prevPublicAdapter) == 0) {
                                            pShareCfg->EnableSharing(ICSSHARINGTYPE_PUBLIC);
                                        } else if (_wcsicmp(pProps->pszwName, t.prevPrivateAdapter) == 0) {
                                            pShareCfg->EnableSharing(ICSSHARINGTYPE_PRIVATE);
                                        }
                                    }
                                    pShareCfg->Release();
                                }
                                if (pProps->pszwName) CoTaskMemFree(pProps->pszwName);
                                if (pProps->pszwDeviceName) CoTaskMemFree(pProps->pszwDeviceName);
                                CoTaskMemFree(pProps);
                            }
                            pNetConn->Release();
                        }
                    }
                    VariantClear(&var);
                }
                pEnumVar->Release();
            }
            pUnkEnum->Release();
        }
        pEnumColl->Release();
    }

    t.prevPublicAdapter[0] = L'\0';
    t.prevPrivateAdapter[0] = L'\0';
    t.hasSavedPrevShare = false;
}

inline bool Tray_SetIcsSharing(bool enable, HWND hOwner = NULL, bool showMsg = false) {
    TrayState& t = GetTray();
    if (wcslen(t.cfg.shareAdapter) == 0 || wcslen(t.cfg.adapter) == 0) {
        if (showMsg) {
            MessageBoxW(hOwner, L"Debes seleccionar el adaptador de Internet y el adaptador Hotspot en Configurar Red.", L"Faltan adaptadores", MB_ICONWARNING | MB_OK);
        }
        return false;
    }

    HRESULT hr = CoInitializeEx(0, COINIT_APARTMENTTHREADED);
    bool didInit = SUCCEEDED(hr);
    bool okPublic = false;
    bool okPrivate = false;

    INetSharingManager* pNSM = NULL;
    if (SUCCEEDED(CoCreateInstance(__uuidof(NetSharingManager), NULL, CLSCTX_ALL, __uuidof(INetSharingManager), (void**)&pNSM)) && pNSM) {
        if (enable) {
            Tray_BackupCurrentIcsSharing(pNSM);
        }

        INetSharingEveryConnectionCollection* pEnumColl = NULL;
        if (SUCCEEDED(pNSM->get_EnumEveryConnection(&pEnumColl)) && pEnumColl) {
            IUnknown* pUnkEnum = NULL;
            if (SUCCEEDED(pEnumColl->get__NewEnum(&pUnkEnum)) && pUnkEnum) {
                IEnumVARIANT* pEnumVar = NULL;
                if (SUCCEEDED(pUnkEnum->QueryInterface(__uuidof(IEnumVARIANT), (void**)&pEnumVar)) && pEnumVar) {
                    VARIANT var;
                    VariantInit(&var);

                    while (pEnumVar->Next(1, &var, NULL) == S_OK) {
                        if (var.vt == VT_UNKNOWN && var.punkVal) {
                            INetConnection* pNetConn = NULL;
                            if (SUCCEEDED(var.punkVal->QueryInterface(__uuidof(INetConnection), (void**)&pNetConn)) && pNetConn) {
                                NETCON_PROPERTIES* pProps = NULL;
                                if (SUCCEEDED(pNetConn->GetProperties(&pProps)) && pProps) {
                                    INetSharingConfiguration* pShareCfg = NULL;
                                    if (SUCCEEDED(pNSM->get_INetSharingConfigurationForINetConnection(pNetConn, &pShareCfg)) && pShareCfg) {
                                        if (_wcsicmp(pProps->pszwName, t.cfg.shareAdapter) == 0) {
                                            if (enable) {
                                                okPublic = SUCCEEDED(pShareCfg->EnableSharing(ICSSHARINGTYPE_PUBLIC));
                                            } else {
                                                okPublic = SUCCEEDED(pShareCfg->DisableSharing());
                                            }
                                        } else if (_wcsicmp(pProps->pszwName, t.cfg.adapter) == 0) {
                                            if (enable) {
                                                okPrivate = SUCCEEDED(pShareCfg->EnableSharing(ICSSHARINGTYPE_PRIVATE));
                                            } else {
                                                okPrivate = SUCCEEDED(pShareCfg->DisableSharing());
                                            }
                                        }
                                        pShareCfg->Release();
                                    }
                                    if (pProps->pszwName) CoTaskMemFree(pProps->pszwName);
                                    if (pProps->pszwDeviceName) CoTaskMemFree(pProps->pszwDeviceName);
                                    CoTaskMemFree(pProps);
                                }
                                pNetConn->Release();
                            }
                        }
                        VariantClear(&var);
                    }
                    pEnumVar->Release();
                }
                pUnkEnum->Release();
            }
            pEnumColl->Release();
        }

        if (!enable) {
            Tray_RestorePreviousIcsSharing(pNSM);
        }
        pNSM->Release();
    }

    if (didInit) {
        CoUninitialize();
    }

    if (enable) {
        t.isSharing = (okPublic && okPrivate);
    } else {
        t.isSharing = false;
    }

    if (showMsg) {
        if (okPublic && okPrivate) {
            MessageBoxW(hOwner, enable ? L"Internet Share (ICS) activado correctamente." : L"Internet Share (ICS) detenido.", L"Share ICS", MB_ICONINFORMATION | MB_OK);
        } else {
            MessageBoxW(hOwner, L"No se pudo cambiar el estado de Share.\nComprueba que el Hotspot est\u00E9 encendido y ambos nombres de adaptador sean exactos.", L"Aviso Share ICS", MB_ICONWARNING | MB_OK);
        }
    }
    return (okPublic && okPrivate);
}

//5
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
    // Respalda el Share previo antes de reiniciar icssvc para no perderlo
    HRESULT hr = CoInitializeEx(0, COINIT_APARTMENTTHREADED);
    bool didInit = SUCCEEDED(hr);
    INetSharingManager* pNSM = NULL;
    if (SUCCEEDED(CoCreateInstance(__uuidof(NetSharingManager), NULL, CLSCTX_ALL, __uuidof(INetSharingManager), (void**)&pNSM)) && pNSM) {
        Tray_BackupCurrentIcsSharing(pNSM);
        pNSM->Release();
    }
    if (didInit) {
        CoUninitialize();
    }

    SC_HANDLE hSCM = OpenSCManagerW(NULL, NULL, SC_MANAGER_CONNECT);
    if (!hSCM) return;

    SC_HANDLE hSvc = OpenServiceW(hSCM, L"icssvc", SERVICE_STOP | SERVICE_START | SERVICE_QUERY_STATUS);
    if (hSvc) {
        SERVICE_STATUS status = {};
        ControlService(hSvc, SERVICE_CONTROL_STOP, &status);
        for (int i = 0; i < 20; i++) {
            if (!QueryServiceStatus(hSvc, &status) || status.dwCurrentState == SERVICE_STOPPED) {
                break;
            }
            Sleep(250);
        }
        StartServiceW(hSvc, 0, NULL);
        CloseServiceHandle(hSvc);
    }
    CloseServiceHandle(hSCM);
}

inline bool Tray_RunNetsh(const std::wstring& args) {
    STARTUPINFOW si = {};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi = {};

    std::wstring cmd = L"netsh.exe " + args;
    if (CreateProcessW(NULL, &cmd[0], NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) {
        WaitForSingleObject(pi.hProcess, 5000);
        DWORD exitCode = 1;
        GetExitCodeProcess(pi.hProcess, &exitCode);
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
        return (exitCode == 0);
    }
    return false;
}

inline bool Tray_RenameAdapter(const wchar_t* oldName, const wchar_t* newName) {
    if (!oldName || !newName || wcslen(oldName) == 0 || wcslen(newName) == 0) return false;
    if (_wcsicmp(oldName, newName) == 0) return true;
    std::wstring args = L"interface set interface name=\"" + std::wstring(oldName) + L"\" newname=\"" + std::wstring(newName) + L"\"";
    return Tray_RunNetsh(args);
}

inline void Tray_SetAdapterIpAndDns(const wchar_t* adapterName, const wchar_t* ip, const wchar_t* mask, const wchar_t* dns, const wchar_t* dnsAlt) {
    if (!adapterName || wcslen(adapterName) == 0) return;
    std::wstring name(adapterName);

    if (ip && wcslen(ip) > 0 && mask && wcslen(mask) > 0) {
        std::wstring cmdIp = L"interface ipv4 set address name=\"" + name + L"\" source=static address=" + std::wstring(ip) + L" mask=" + std::wstring(mask) + L" gateway=none";
        Tray_RunNetsh(cmdIp);
    }

    if (dns && wcslen(dns) > 0) {
        std::wstring cmdDns1 = L"interface ipv4 set dnsservers name=\"" + name + L"\" source=static address=" + std::wstring(dns) + L" register=primary validate=no";
        Tray_RunNetsh(cmdDns1);

        if (dnsAlt && wcslen(dnsAlt) > 0) {
            std::wstring cmdDns2 = L"interface ipv4 add dnsservers name=\"" + name + L"\" address=" + std::wstring(dnsAlt) + L" index=2 validate=no";
            Tray_RunNetsh(cmdDns2);
        }
    } else {
        Tray_RunNetsh(L"interface ipv4 set dnsservers name=\"" + name + L"\" source=dhcp");
    }
}

//6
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

    // Detecta unívocamente el adaptador por driver VWIFIMP_WFD y lo renombra si el usuario indicó otro nombre
    std::wstring currentWifiDirect = Tray_FindWifiDirectAdapterName();
    if (!currentWifiDirect.empty()) {
        if (wcslen(t.cfg.adapter) == 0) {
            wcscpy_s(t.cfg.adapter, currentWifiDirect.c_str());
        } else if (_wcsicmp(currentWifiDirect.c_str(), t.cfg.adapter) != 0) {
            Tray_RenameAdapter(currentWifiDirect.c_str(), t.cfg.adapter);
        }
    }

    Tray_SetAdapterIpAndDns(t.cfg.adapter, t.cfg.ip, t.cfg.mask, t.cfg.dns, t.cfg.dnsAlt);

    if (showMsg) {
        MessageBoxW(hOwner, L"Configuraci\u00F3n de red aplicada correctamente.", L"Red configurada", MB_ICONINFORMATION | MB_OK);
    }
    return true;
}

inline LRESULT CALLBACK Tray_ConfigDlgProc(HWND hDlg, UINT msg, WPARAM wParam, LPARAM lParam) {
    TrayState& t = GetTray();

    switch (msg) {
    case WM_CREATE: {
        HFONT hFont = (HFONT)GetStockObject(DEFAULT_GUI_FONT);

        auto addLabel = [&](const wchar_t* text, int y) {
            HWND h = CreateWindowW(L"STATIC", text, WS_CHILD | WS_VISIBLE, 15, y + 3, 130, 20, hDlg, NULL, NULL, NULL);
            SendMessageW(h, WM_SETFONT, (WPARAM)hFont, TRUE);
        };

        auto addEdit = [&](const wchar_t* val, int y, int id) {
            HWND h = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", val, WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL, 150, y, 210, 22, hDlg, (HMENU)(INT_PTR)id, NULL, NULL);
            SendMessageW(h, WM_SETFONT, (WPARAM)hFont, TRUE);
        };

        addLabel(L"IP / Gateway:", 15);
        addEdit(t.cfg.ip, 15, IDC_EDIT_IP);

        addLabel(L"M\u00E1scara de subred:", 48);
        addEdit(t.cfg.mask, 48, IDC_EDIT_MASK);

        addLabel(L"DNS Primario:", 81);
        addEdit(t.cfg.dns, 81, IDC_EDIT_DNS);

        addLabel(L"DNS Alternativo:", 114);
        addEdit(t.cfg.dnsAlt, 114, IDC_EDIT_DNS_ALT);

        std::wstring detected = Tray_FindWifiDirectAdapterName();
        const wchar_t* adapterInit = (wcslen(t.cfg.adapter) > 0) ? t.cfg.adapter : detected.c_str();
        addLabel(L"Adaptador Hotspot:", 147);
        addEdit(adapterInit, 147, IDC_EDIT_ADAPTER);

        addLabel(L"Internet (Share):", 180);
        HWND hCmbShare = CreateWindowW(L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWN | CBS_AUTOHSCROLL | WS_VSCROLL, 150, 179, 210, 200, hDlg, (HMENU)IDC_COMBO_SHARE, NULL, NULL);
        SendMessageW(hCmbShare, WM_SETFONT, (WPARAM)hFont, TRUE);

        std::vector<std::wstring> adapters = Tray_GetNetworkAdapters();
        for (size_t i = 0; i < adapters.size(); i++) {
            SendMessageW(hCmbShare, CB_ADDSTRING, 0, (LPARAM)adapters[i].c_str());
        }
        SetWindowTextW(hCmbShare, t.cfg.shareAdapter);

        HWND hChkAuto = CreateWindowW(L"BUTTON", L"Auto-Start (Encender Wi-Fi y minimizar al abrir)", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX, 15, 215, 345, 22, hDlg, (HMENU)IDC_CHK_AUTO, NULL, NULL);
        SendMessageW(hChkAuto, WM_SETFONT, (WPARAM)hFont, TRUE);
        SendMessageW(hChkAuto, BM_SETCHECK, t.hs.autoStart ? BST_CHECKED : BST_UNCHECKED, 0);

        HWND hChkShare = CreateWindowW(L"BUTTON", L"Auto-Share (Activar compartir Internet al arrancar)", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX, 15, 241, 345, 22, hDlg, (HMENU)IDC_CHK_AUTOSHARE, NULL, NULL);
        SendMessageW(hChkShare, WM_SETFONT, (WPARAM)hFont, TRUE);
        SendMessageW(hChkShare, BM_SETCHECK, t.cfg.autoShare ? BST_CHECKED : BST_UNCHECKED, 0);

        HWND hBtnSave = CreateWindowW(L"BUTTON", L"Guardar y Aplicar", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON, 150, 275, 115, 28, hDlg, (HMENU)IDC_BTN_SAVE, NULL, NULL);
        HWND hBtnCancel = CreateWindowW(L"BUTTON", L"Cancelar", WS_CHILD | WS_VISIBLE | WS_TABSTOP, 275, 275, 85, 28, hDlg, (HMENU)IDC_BTN_CANCEL, NULL, NULL);
        SendMessageW(hBtnSave, WM_SETFONT, (WPARAM)hFont, TRUE);
        SendMessageW(hBtnCancel, WM_SETFONT, (WPARAM)hFont, TRUE);
        return 0;
    }

    case WM_COMMAND:
        if (LOWORD(wParam) == IDC_BTN_SAVE) {
            GetDlgItemTextW(hDlg, IDC_EDIT_IP, t.cfg.ip, 64);
            GetDlgItemTextW(hDlg, IDC_EDIT_MASK, t.cfg.mask, 64);
            GetDlgItemTextW(hDlg, IDC_EDIT_DNS, t.cfg.dns, 64);
            GetDlgItemTextW(hDlg, IDC_EDIT_DNS_ALT, t.cfg.dnsAlt, 64);
            GetDlgItemTextW(hDlg, IDC_EDIT_ADAPTER, t.cfg.adapter, 128);
            GetDlgItemTextW(hDlg, IDC_COMBO_SHARE, t.cfg.shareAdapter, 128);

            // Para leer el estado de los checkboxes:
            t.hs.autoStart = (SendDlgItemMessageW(hDlg, IDC_CHK_AUTO, BM_GETCHECK, 0, 0) == BST_CHECKED) ? 1 : 0;
            t.cfg.autoShare = (SendDlgItemMessageW(hDlg, IDC_CHK_AUTOSHARE, BM_GETCHECK, 0, 0) == BST_CHECKED) ? 1 : 0;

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
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU, CW_USEDEFAULT, CW_USEDEFAULT, 390, 355, hParent, NULL, GetModuleHandleW(NULL), NULL);
    ShowWindow(hDlg, SW_SHOW);
    UpdateWindow(hDlg);
}

//7
inline HICON Tray_CreateStatusIcon(COLORREF color) {
    static ULONG_PTR gdiplusToken = 0;
    if (gdiplusToken == 0) {
        Gdiplus::GdiplusStartupInput gdiplusStartupInput;
        Gdiplus::GdiplusStartup(&gdiplusToken, &gdiplusStartupInput, NULL);
    }

    // Usa el tamaño nativo exacto de icono pequeño del sistema (16, 20, 24 o 32 según DPI)
    int size = GetSystemMetrics(SM_CXSMICON);
    if (size < 16) size = 16;

    Gdiplus::Bitmap bmp(size, size, PixelFormat32bppARGB);
    Gdiplus::Graphics g(&bmp);

    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
    g.Clear(Gdiplus::Color(0, 0, 0, 0));

    float s = (float)size;
    Gdiplus::Color gdipColor(255, GetRValue(color), GetGValue(color), GetBValue(color));

    // Trazo más firme y proporcionado para que no se difumine en la barra de tareas
    float stroke = s * 0.115f;
    if (stroke < 1.7f) stroke = 1.7f;

    Gdiplus::Pen pen(gdipColor, stroke);
    pen.SetStartCap(Gdiplus::LineCapRound);
    pen.SetEndCap(Gdiplus::LineCapRound);

    // Vértice concéntrico inferior (centro de los 3 arcos y del punto)
    float cx = s * 0.50f;
    float cy = s * 0.81f;

    // Ángulo de 78 grados (más esbelto como el de Windows, centrado arriba en 270°)
    float sweepAngle = 78.0f;
    float startAngle = 270.0f - (sweepAngle * 0.5f);

    // Radios concéntricos con separación clara entre ondas
    float radii[3] = { s * 0.65f, s * 0.45f, s * 0.25f };
    for (int i = 0; i < 3; i++) {
        float r = radii[i];
        g.DrawArc(&pen, cx - r, cy - r, r * 2.0f, r * 2.0f, startAngle, sweepAngle);
    }

    // Punto emisor inferior bien definido
    float dotR = s * 0.095f;
    if (dotR < 1.35f) dotR = 1.35f;
    Gdiplus::SolidBrush brush(gdipColor);
    g.FillEllipse(&brush, cx - dotR, cy - dotR, dotR * 2.0f, dotR * 2.0f);

    HICON hIcon = NULL;
    bmp.GetHICON(&hIcon);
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
    if (!t.iconGreen) t.iconGreen = Tray_CreateStatusIcon(RGB(50, 225, 90));
    if (!t.iconRed)   t.iconRed   = Tray_CreateStatusIcon(RGB(255, 75, 75));
    if (!t.iconBlue)  t.iconBlue  = Tray_CreateStatusIcon(RGB(55, 165, 255));

    bool running = false;
    Tray_FindActionButton(hWnd, running);
    t.isRunning = running;

    t.nid.cbSize = sizeof(NOTIFYICONDATAW);
    t.nid.hWnd = hWnd;
    t.nid.uID = 1;
    t.nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    t.nid.uCallbackMessage = WM_TRAYICON;

    if (!running) {
        t.nid.hIcon = t.iconRed;
    } else if (t.isSharing) {
        t.nid.hIcon = t.iconBlue;
    } else {
        t.nid.hIcon = t.iconGreen;
    }

    wchar_t tip[128] = {};
    swprintf_s(tip, L"Hotspot (%s) - %s%s", t.cfg.ip, running ? L"Activo" : L"Detenido", t.isSharing ? L" [Share ON]" : L"");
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

inline void Tray_ResizeLogsControl(HWND hWnd) {
    RECT rcClient = {};
    GetClientRect(hWnd, &rcClient);

    HWND hLogs = NULL;
    int maxRight = 0;
    HWND hChild = GetWindow(hWnd, GW_CHILD);

    while (hChild) {
        wchar_t cls[64] = {};
        GetClassNameW(hChild, cls, 64);
        LONG style = GetWindowLongW(hChild, GWL_STYLE);

        if (_wcsicmp(cls, L"Edit") == 0 && ((style & ES_MULTILINE) || (style & ES_READONLY))) {
            RECT rcC = {};
            GetWindowRect(hChild, &rcC);
            MapWindowPoints(HWND_DESKTOP, hWnd, (LPPOINT)&rcC, 2);
            if (rcC.left >= maxRight) {
                maxRight = rcC.left;
                hLogs = hChild;
            }
        }
        hChild = GetWindow(hChild, GW_HWNDNEXT);
    }

    if (hLogs) {
        RECT rcLogs = {};
        GetWindowRect(hLogs, &rcLogs);
        MapWindowPoints(HWND_DESKTOP, hWnd, (LPPOINT)&rcLogs, 2);
        int newW = rcClient.right - rcLogs.left - 10;
        int newH = rcClient.bottom - rcLogs.top - 10;
        if (newW > 80 && newH > 50) {
            SetWindowPos(hLogs, NULL, 0, 0, newW, newH, SWP_NOMOVE | SWP_NOZORDER);
        }
    }
}

inline void Tray_ApplyWindowGeometry(HWND hWnd) {
    TrayState& t = GetTray();

    if (t.geom.w > 200 && t.geom.h > 150) {
        UINT flags = SWP_NOZORDER | SWP_FRAMECHANGED;
        if (t.geom.x == CW_USEDEFAULT || t.geom.y == CW_USEDEFAULT) {
            flags |= SWP_NOMOVE;
        }
        SetWindowPos(hWnd, NULL, t.geom.x, t.geom.y, t.geom.w, t.geom.h, flags);
        Tray_ResizeLogsControl(hWnd);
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
        if (rcChild.right > maxRight) {
            maxRight = rcChild.right;
        }
        hChild = GetWindow(hChild, GW_HWNDNEXT);
    }

    int targetW = (maxRight > 0) ? (maxRight + 24) : (curW + 280);
    SetWindowPos(hWnd, NULL, 0, 0, targetW, curH, SWP_NOMOVE | SWP_NOZORDER | SWP_FRAMECHANGED);
    Tray_ResizeLogsControl(hWnd);
}

inline void Tray_Restore(HWND hWnd) {
    Tray_EnsurePersistentIcon(hWnd);
    ShowWindow(hWnd, SW_SHOW);
    ShowWindow(hWnd, SW_RESTORE);
    Tray_ApplyWindowGeometry(hWnd);
    SetForegroundWindow(hWnd);
}

//8
inline LRESULT CALLBACK Tray_SubclassProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam, UINT_PTR uIdSubclass, DWORD_PTR dwRefData) {
    TrayState& t = GetTray();
    static bool s_initialHideDone = false;

    if (msg == WM_WINDOWPOSCHANGING && !s_initialHideDone) {
        WINDOWPOS* wp = (WINDOWPOS*)lParam;
        if (wp && (wp->flags & SWP_SHOWWINDOW)) {
            wp->flags &= ~SWP_SHOWWINDOW;
            wp->flags |= SWP_HIDEWINDOW;
            s_initialHideDone = true;
        }
    }

    if (msg == WM_SIZE && wParam != SIZE_MINIMIZED) {
        Tray_ResizeLogsControl(hWnd);
    }

    if (msg == WM_EXITSIZEMOVE) {
        Tray_SaveWindowGeometry(hWnd);
        return 0;
    }

    if (msg == WM_TIMER && wParam == IDT_INIT_GEOM) {
        KillTimer(hWnd, IDT_INIT_GEOM);
        if (t.cfg.autoShare) {
            Tray_SetIcsSharing(true, hWnd, false);
            Tray_UpdateIcon(hWnd, false);
        }
        return 0;
    }

    if (msg == WM_TIMER && wParam == IDT_AUTO_START) {
        KillTimer(hWnd, IDT_AUTO_START);
        bool running = false;
        HWND hBtn = Tray_FindActionButton(hWnd, running);
        if (hBtn && !running && wcslen(t.hs.ssid) > 0) {
            Tray_ApplyNetworkConfig(hWnd, false);
            SendMessageW(hBtn, BM_CLICK, 0, 0);
            Sleep(800);
            Tray_ApplyNetworkConfig(hWnd, false);
        }
        if (t.cfg.autoShare) {
            Tray_SetIcsSharing(true, hWnd, false);
        }
        Tray_Minimize(hWnd);
        Tray_UpdateIcon(hWnd, false);
        return 0;
    }

    if (msg == WM_TIMER && wParam == IDT_TRAY_STATUS) {
        if (t.inTray) {
            Tray_UpdateIcon(hWnd, false);
        }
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
        if (lParam == WM_LBUTTONUP || lParam == WM_LBUTTONDBLCLK) {
            if (IsWindowVisible(hWnd)) {
                Tray_Minimize(hWnd);
            } else {
                s_initialHideDone = true;
                Tray_Restore(hWnd);
            }
        } else if (lParam == WM_RBUTTONUP) {
            bool running = false;
            bool visible = (IsWindowVisible(hWnd) != FALSE);
            HWND hBtn = Tray_FindActionButton(hWnd, running);

            POINT pt;
            GetCursorPos(&pt);
            HMENU hMenu = CreatePopupMenu();
            AppendMenuW(hMenu, MF_STRING, ID_TRAY_DISPLAY,
                visible ? L"Hotspot (Ocultar ventana + Logs)" : L"Hotspot (Mostrar ventana + Logs)");
            AppendMenuW(hMenu, MF_STRING, ID_TRAY_CONFIG, L"Configurar Red (IP / DNS / Share)...");
            AppendMenuW(hMenu, MF_STRING, ID_TRAY_ADAPTERS, L"Adapter Options (Conexiones de red)");
            AppendMenuW(hMenu, MF_SEPARATOR, 0, NULL);
            AppendMenuW(hMenu, hBtn ? MF_STRING : MF_GRAYED, ID_TRAY_TOGGLE, running ? L"Stop Hotspot" : L"Start Hotspot");
            AppendMenuW(hMenu, MF_STRING, ID_TRAY_SHARE, t.isSharing ? L"Stop Share (ICS)" : L"Start Share (ICS)");
            AppendMenuW(hMenu, MF_SEPARATOR, 0, NULL);
            AppendMenuW(hMenu, MF_STRING, ID_TRAY_EXIT, L"Salir");

            SetForegroundWindow(hWnd);
            int cmd = TrackPopupMenu(hMenu, TPM_RETURNCMD | TPM_NONOTIFY, pt.x, pt.y, 0, hWnd, NULL);
            DestroyMenu(hMenu);

            if (cmd == ID_TRAY_DISPLAY) {
                if (visible) {
                    Tray_Minimize(hWnd);
                } else {
                    s_initialHideDone = true;
                    Tray_Restore(hWnd);
                }
            } else if (cmd == ID_TRAY_CONFIG) {
                Tray_OpenConfigWindow(hWnd);
            } else if (cmd == ID_TRAY_ADAPTERS) {
                ShellExecuteW(NULL, L"open", L"control.exe", L"ncpa.cpl", NULL, SW_SHOWNORMAL);
            } else if (cmd == ID_TRAY_SHARE) {
                Tray_SetIcsSharing(!t.isSharing, hWnd, true);
                Tray_UpdateIcon(hWnd, false);
            } else if (cmd == ID_TRAY_TOGGLE && hBtn) {
                if (!running) {
                    Tray_SyncHotspotFromUI(hWnd);
                    Tray_ApplyNetworkConfig(hWnd, false);
                }
                SendMessageW(hBtn, BM_CLICK, 0, 0);
                Sleep(800);
                if (!running) {
                    Tray_ApplyNetworkConfig(hWnd, false);
                    if (t.cfg.autoShare) {
                        Tray_SetIcsSharing(true, hWnd, false);
                    }
                } else if (t.isSharing || t.hasSavedPrevShare) {
                    Tray_SetIcsSharing(false, hWnd, false);
                }
                Tray_UpdateIcon(hWnd, false);
            } else if (cmd == ID_TRAY_EXIT) {
                Tray_SyncHotspotFromUI(hWnd);
                if (t.isSharing || t.hasSavedPrevShare) {
                    Tray_SetIcsSharing(false, hWnd, false);
                }
                t.exiting = true;
                KillTimer(hWnd, IDT_TRAY_STATUS);
                if (t.inTray) {
                    Shell_NotifyIconW(NIM_DELETE, &t.nid);
                }
                PostMessageW(hWnd, WM_CLOSE, 0, 0);
            }
        }
        return 0;
    }

    if (msg == WM_NCDESTROY) {
        Tray_SyncHotspotFromUI(hWnd);
        Tray_CleanAppRegistry();
        KillTimer(hWnd, IDT_TRAY_STATUS);
        if (t.inTray) {
            Shell_NotifyIconW(NIM_DELETE, &t.nid);
        }
        if (t.iconGreen) DestroyIcon(t.iconGreen);
        if (t.iconRed) DestroyIcon(t.iconRed);
        if (t.iconBlue) DestroyIcon(t.iconBlue);
        RemoveWindowSubclass(hWnd, Tray_SubclassProc, uIdSubclass);
    }

    return DefSubclassProc(hWnd, msg, wParam, lParam);
}

inline LRESULT CALLBACK Tray_CbtProc(int nCode, WPARAM wParam, LPARAM lParam) {
    if (nCode == HCBT_CREATEWND) {
        HWND hWnd = (HWND)wParam;
        CBT_CREATEWNDW* pCreate = (CBT_CREATEWNDW*)lParam;
        if (hWnd && pCreate && pCreate->lpcs && pCreate->lpcs->hwndParent == NULL && (pCreate->lpcs->style & WS_OVERLAPPEDWINDOW)) {
            TrayState& t = GetTray();
            t.hMainWnd = hWnd;
            SetWindowSubclass(hWnd, Tray_SubclassProc, 1, 0);
        }
    } else if (nCode == HCBT_ACTIVATE) {
        HWND hWnd = (HWND)wParam;
        TrayState& t = GetTray();
        if (hWnd && hWnd == t.hMainWnd && !t.uiPopulated) {
            Tray_PushHotspotToUI(hWnd);
            Tray_EnsurePersistentIcon(hWnd);
            t.uiPopulated = true;
            Tray_Minimize(hWnd);

            if (t.cmdStartFlag || t.hs.autoStart) {
                SetTimer(hWnd, IDT_AUTO_START, 350, NULL);
            } else if (t.cfg.autoShare) {
                SetTimer(hWnd, IDT_INIT_GEOM, 50, NULL);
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

