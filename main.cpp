#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#include <tchar.h>
#include <strsafe.h>
#include <string>
#include <sstream>
#include <vector>
#include <fstream>

LRESULT CALLBACK WindowProcedure(HWND, UINT, WPARAM, LPARAM);

HWND hProfile, hSaveProfile, hDeleteProfile;
HWND hHost, hPort, hProtocol, hLogin, hPassword;
HWND hLocalList, hRemoteList, hLog;
HWND hConnect, hDisconnect, hUpload, hDownload;
HWND hLogLabel;
HWND hLocalTitle;

struct FtpProfile {
    std::basic_string<TCHAR> name;
    std::basic_string<TCHAR> host;
    std::basic_string<TCHAR> port;
    int protocol; // 0 = FTP, 1 = FTPS
    std::basic_string<TCHAR> user;
    std::basic_string<TCHAR> pass;
};

std::vector<FtpProfile> profiles;
bool isConnected = false;
std::basic_string<TCHAR> currentRemotePath = _T("/");
TCHAR currentLocalPath[MAX_PATH];
TCHAR szClassName[] = _T("FTPClientWindow");

// ID polecen menu kontekstowego
enum {
    ID_CTX_LOCAL_OPEN = 201,
    ID_CTX_LOCAL_NEWFILE = 202,
    ID_CTX_LOCAL_NEWDIR = 203,
    ID_CTX_LOCAL_DELETE = 204,
    ID_CTX_REMOTE_NEWDIR = 205,
    ID_CTX_REMOTE_DELETE = 206
};

// ==========================================
// DZIENNIK OPERACJI (LOG)
// ==========================================

void AddLog(const TCHAR* text)
{
    int len = GetWindowTextLength(hLog);
    SendMessage(hLog, EM_SETSEL, (WPARAM)len, (LPARAM)len);
    SendMessage(hLog, EM_REPLACESEL, 0, (LPARAM)text);
    SendMessage(hLog, EM_REPLACESEL, 0, (LPARAM)_T("\r\n"));
}

// ==========================================
// OKIENKO DIALOGOWE DO WPISANIA NAZWY
// ==========================================

struct InputBoxState {
    const TCHAR* prompt;
    TCHAR result[MAX_PATH];
    bool accepted;
};

LRESULT CALLBACK InputBoxProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    InputBoxState* state = (InputBoxState*)GetWindowLongPtr(hwnd, GWLP_USERDATA);

    switch (msg)
    {
    case WM_CREATE:
    {
        CREATESTRUCT* cs = (CREATESTRUCT*)lParam;
        state = (InputBoxState*)cs->lpCreateParams;
        SetWindowLongPtr(hwnd, GWLP_USERDATA, (LONG_PTR)state);

        HFONT font = (HFONT)GetStockObject(DEFAULT_GUI_FONT);

        HWND hLbl = CreateWindow(_T("STATIC"), state->prompt,
            WS_CHILD | WS_VISIBLE, 15, 12, 310, 20, hwnd, NULL, NULL, NULL);
        SendMessage(hLbl, WM_SETFONT, (WPARAM)font, TRUE);

        HWND hEdit = CreateWindow(_T("EDIT"), state->result,
            WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL,
            15, 36, 310, 24, hwnd, (HMENU)10, NULL, NULL);
        SendMessage(hEdit, WM_SETFONT, (WPARAM)font, TRUE);

        HWND hOk = CreateWindow(_T("BUTTON"), _T("OK"),
            WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON,
            155, 72, 80, 26, hwnd, (HMENU)IDOK, NULL, NULL);
        SendMessage(hOk, WM_SETFONT, (WPARAM)font, TRUE);

        HWND hCancel = CreateWindow(_T("BUTTON"), _T("Anuluj"),
            WS_CHILD | WS_VISIBLE,
            245, 72, 80, 26, hwnd, (HMENU)IDCANCEL, NULL, NULL);
        SendMessage(hCancel, WM_SETFONT, (WPARAM)font, TRUE);

        SetFocus(hEdit);
        SendMessage(hEdit, EM_SETSEL, 0, -1);
        break;
    }
    case WM_COMMAND:
        if (LOWORD(wParam) == IDOK && state)
        {
            GetDlgItemText(hwnd, 10, state->result, MAX_PATH);
            state->accepted = true;
            DestroyWindow(hwnd);
        }
        else if (LOWORD(wParam) == IDCANCEL)
        {
            DestroyWindow(hwnd);
        }
        break;
    case WM_CLOSE:
        DestroyWindow(hwnd);
        break;
    default:
        return DefWindowProc(hwnd, msg, wParam, lParam);
    }
    return 0;
}

bool PromptForName(HWND parent, const TCHAR* title, const TCHAR* prompt, TCHAR* outName, size_t maxLen)
{
    static bool registered = false;
    if (!registered)
    {
        WNDCLASSEX wc = {};
        wc.cbSize = sizeof(WNDCLASSEX);
        wc.lpfnWndProc = InputBoxProc;
        wc.hInstance = GetModuleHandle(NULL);
        wc.hCursor = LoadCursor(NULL, IDC_ARROW);
        wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
        wc.lpszClassName = _T("FTPInputBoxClass");
        RegisterClassEx(&wc);
        registered = true;
    }

    InputBoxState state = {};
    state.prompt = prompt;
    state.accepted = false;
    _tcscpy_s(state.result, outName);

    RECT rcParent;
    GetWindowRect(parent, &rcParent);
    int w = 355, h = 145;
    int x = rcParent.left + (rcParent.right - rcParent.left - w) / 2;
    int y = rcParent.top + (rcParent.bottom - rcParent.top - h) / 2;

    HWND hDlg = CreateWindowEx(
        WS_EX_DLGMODALFRAME, _T("FTPInputBoxClass"), title,
        WS_POPUP | WS_CAPTION | WS_SYSMENU,
        x, y, w, h, parent, NULL, GetModuleHandle(NULL), &state
    );

    EnableWindow(parent, FALSE);
    ShowWindow(hDlg, SW_SHOW);

    MSG msg;
    while (IsWindow(hDlg) && GetMessage(&msg, NULL, 0, 0))
    {
        if (msg.message == WM_KEYDOWN && msg.wParam == VK_RETURN)
            SendMessage(hDlg, WM_COMMAND, IDOK, 0);
        else if (msg.message == WM_KEYDOWN && msg.wParam == VK_ESCAPE)
            SendMessage(hDlg, WM_COMMAND, IDCANCEL, 0);
        else
        {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
    }

    EnableWindow(parent, TRUE);
    SetForegroundWindow(parent);

    if (state.accepted && _tcslen(state.result) > 0)
    {
        _tcscpy_s(outName, maxLen, state.result);
        return true;
    }
    return false;
}

// ==========================================
// ZARZADZANIE PROFILAMI (profiles.ini)
// ==========================================

std::basic_string<TCHAR> GetProfilesFilePath()
{
    TCHAR exePath[MAX_PATH];
    GetModuleFileName(NULL, exePath, MAX_PATH);
    TCHAR* lastSlash = _tcsrchr(exePath, _T('\\'));
    if (lastSlash) *(lastSlash + 1) = _T('\0');
    return std::basic_string<TCHAR>(exePath) + _T("profiles.ini");
}

std::basic_string<TCHAR> EncodeHex(const std::basic_string<TCHAR>& input)
{
    const TCHAR hexChars[] = _T("0123456789ABCDEF");
    std::basic_string<TCHAR> out;
    for (TCHAR c : input)
    {
        unsigned int val = (unsigned int)c ^ 0x5A;
        out += hexChars[(val >> 12) & 0xF];
        out += hexChars[(val >> 8) & 0xF];
        out += hexChars[(val >> 4) & 0xF];
        out += hexChars[val & 0xF];
    }
    return out;
}

std::basic_string<TCHAR> DecodeHex(const std::basic_string<TCHAR>& hex)
{
    std::basic_string<TCHAR> out;
    if (hex.length() % 4 != 0) return out;
    for (size_t i = 0; i < hex.length(); i += 4)
    {
        std::basic_string<TCHAR> part = hex.substr(i, 4);
        unsigned int val = (unsigned int)_tcstoul(part.c_str(), NULL, 16);
        out += (TCHAR)(val ^ 0x5A);
    }
    return out;
}

void RefreshProfileCombo(int selectIndex = -1)
{
    SendMessage(hProfile, CB_RESETCONTENT, 0, 0);
    for (const auto& p : profiles)
        SendMessage(hProfile, CB_ADDSTRING, 0, (LPARAM)p.name.c_str());
    if (selectIndex >= 0 && selectIndex < (int)profiles.size())
        SendMessage(hProfile, CB_SETCURSEL, selectIndex, 0);
}

void SaveProfilesToFile()
{
    std::basic_ofstream<TCHAR> file(GetProfilesFilePath().c_str());
    if (!file.is_open()) return;

    for (const auto& p : profiles)
    {
        file << p.name << _T("|")
             << p.host << _T("|")
             << p.port << _T("|")
             << p.protocol << _T("|")
             << p.user << _T("|")
             << EncodeHex(p.pass) << _T("\n");
    }
}

void LoadProfilesFromFile()
{
    profiles.clear();
    std::basic_ifstream<TCHAR> file(GetProfilesFilePath().c_str());
    if (!file.is_open()) return;

    std::basic_string<TCHAR> line;
    while (std::getline(file, line))
    {
        if (!line.empty() && line.back() == _T('\r')) line.pop_back();
        if (line.empty()) continue;

        std::vector<std::basic_string<TCHAR>> parts;
        std::basic_stringstream<TCHAR> ss(line);
        std::basic_string<TCHAR> item;
        while (std::getline(ss, item, _T('|')))
            parts.push_back(item);

        if (parts.size() >= 6)
        {
            FtpProfile p;
            p.name = parts[0];
            p.host = parts[1];
            p.port = parts[2];
            p.protocol = _ttoi(parts[3].c_str());
            p.user = parts[4];
            p.pass = DecodeHex(parts[5]);
            profiles.push_back(p);
        }
    }
    RefreshProfileCombo(profiles.empty() ? -1 : 0);
}

void ApplySelectedProfile()
{
    int idx = (int)SendMessage(hProfile, CB_GETCURSEL, 0, 0);
    if (idx < 0 || idx >= (int)profiles.size()) return;

    const auto& p = profiles[idx];
    SetWindowText(hHost, p.host.c_str());
    SetWindowText(hPort, p.port.c_str());
    SendMessage(hProtocol, CB_SETCURSEL, p.protocol, 0);
    SetWindowText(hLogin, p.user.c_str());
    SetWindowText(hPassword, p.pass.c_str());
}

void SaveCurrentProfile()
{
    TCHAR host[256], port[16], user[128], pass[128];
    GetWindowText(hHost, host, 256);
    GetWindowText(hPort, port, 16);
    GetWindowText(hLogin, user, 128);
    GetWindowText(hPassword, pass, 128);

    if (_tcslen(host) == 0)
    {
        AddLog(_T("Wpisz adres hosta przed zapisaniem profilu."));
        return;
    }

    int proto = (int)SendMessage(hProtocol, CB_GETCURSEL, 0, 0);
    std::basic_string<TCHAR> profName = (_tcslen(user) > 0)
        ? (std::basic_string<TCHAR>(user) + _T("@") + host)
        : std::basic_string<TCHAR>(host);

    FtpProfile newProf = { profName, host, port, proto, user, pass };

    int foundIdx = -1;
    for (size_t i = 0; i < profiles.size(); ++i)
    {
        if (profiles[i].name == profName)
        {
            profiles[i] = newProf;
            foundIdx = (int)i;
            break;
        }
    }

    if (foundIdx == -1)
    {
        profiles.push_back(newProf);
        foundIdx = (int)profiles.size() - 1;
    }

    SaveProfilesToFile();
    RefreshProfileCombo(foundIdx);
    AddLog((_T("Zapisano profil: ") + profName).c_str());
}

void DeleteSelectedProfile()
{
    int idx = (int)SendMessage(hProfile, CB_GETCURSEL, 0, 0);
    if (idx < 0 || idx >= (int)profiles.size())
    {
        AddLog(_T("Wybierz profil do usuniecia."));
        return;
    }

    std::basic_string<TCHAR> removedName = profiles[idx].name;
    profiles.erase(profiles.begin() + idx);
    SaveProfilesToFile();
    RefreshProfileCombo(profiles.empty() ? -1 : 0);
    AddLog((_T("Usunieto profil: ") + removedName).c_str());
}

// ==========================================
// URUCHAMIANIE WBUDOWANEGO CURL.EXE W TLE
// ==========================================

bool RunSystemCurl(const std::basic_string<TCHAR>& args, std::string& output)
{
    output.clear();

    SECURITY_ATTRIBUTES sa = {};
    sa.nLength = sizeof(SECURITY_ATTRIBUTES);
    sa.bInheritHandle = TRUE;

    HANDLE hReadPipe = NULL, hWritePipe = NULL;
    if (!CreatePipe(&hReadPipe, &hWritePipe, &sa, 0))
        return false;

    SetHandleInformation(hReadPipe, HANDLE_FLAG_INHERIT, 0);

    STARTUPINFO si = {};
    si.cb = sizeof(STARTUPINFO);
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    si.hStdOutput = hWritePipe;
    si.hStdError = hWritePipe;

    PROCESS_INFORMATION pi = {};

    std::basic_string<TCHAR> cmdLine = _T("curl.exe -s -S ") + args;
    std::vector<TCHAR> cmdBuf(cmdLine.begin(), cmdLine.end());
    cmdBuf.push_back(_T('\0'));

    BOOL success = CreateProcess(
        NULL, cmdBuf.data(), NULL, NULL, TRUE,
        CREATE_NO_WINDOW, NULL, NULL, &si, &pi
    );

    CloseHandle(hWritePipe);

    if (!success)
    {
        CloseHandle(hReadPipe);
        return false;
    }

    char buffer[4096];
    DWORD bytesRead = 0;
    while (ReadFile(hReadPipe, buffer, sizeof(buffer) - 1, &bytesRead, NULL) && bytesRead > 0)
    {
        buffer[bytesRead] = '\0';
        output.append(buffer, bytesRead);
    }

    WaitForSingleObject(pi.hProcess, INFINITE);

    DWORD exitCode = 1;
    GetExitCodeProcess(pi.hProcess, &exitCode);

    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    CloseHandle(hReadPipe);

    return (exitCode == 0);
}

std::basic_string<TCHAR> BuildCurlAuthAndUrl(const std::basic_string<TCHAR>& remoteSubPath)
{
    TCHAR host[256], port[16], user[128], pass[128];
    GetWindowText(hHost, host, 256);
    GetWindowText(hPort, port, 16);
    GetWindowText(hLogin, user, 128);
    GetWindowText(hPassword, pass, 128);

    int protoIdx = (int)SendMessage(hProtocol, CB_GETCURSEL, 0, 0);
    std::basic_string<TCHAR> args = _T("--connect-timeout 10 ");

    if (protoIdx == 1)
        args += _T("--ssl-reqd -k ");

    if (_tcslen(user) > 0)
    {
        args += _T("-u \"");
        args += user;
        args += _T(":");
        args += pass;
        args += _T("\" ");
    }

    std::basic_string<TCHAR> cleanPath = remoteSubPath;
    if (cleanPath.empty() || cleanPath[0] != _T('/'))
        cleanPath = _T("/") + cleanPath;

    std::basic_string<TCHAR> encodedPath;
    for (TCHAR c : cleanPath)
    {
        if (c == _T(' ')) encodedPath += _T("%20");
        else encodedPath += c;
    }

    std::basic_string<TCHAR> scheme = (_tcscmp(port, _T("990")) == 0 && protoIdx == 1)
        ? _T("ftps://") : _T("ftp://");

    args += _T("\"") + scheme + host + _T(":") + port + encodedPath + _T("\"");
    return args;
}

std::basic_string<TCHAR> AnsiToTChar(const std::string& str)
{
#ifdef UNICODE
    if (str.empty()) return L"";
    int size = MultiByteToWideChar(CP_UTF8, 0, str.c_str(), -1, NULL, 0);
    if (size <= 0) size = MultiByteToWideChar(CP_ACP, 0, str.c_str(), -1, NULL, 0);
    std::wstring res(size - 1, 0);
    MultiByteToWideChar(CP_UTF8, 0, str.c_str(), -1, &res[0], size);
    return res;
#else
    return str;
#endif
}

// ==========================================
// TWORZENIE KONTROLEK GUI
// ==========================================

void CreateControls(HWND hwnd)
{
    HFONT font = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
    auto add = [&](HWND h) { if (h) SendMessage(h, WM_SETFONT, (WPARAM)font, TRUE); };

    CreateWindow(_T("STATIC"), _T("Profil:"),
        WS_CHILD | WS_VISIBLE, 10, 14, 40, 22, hwnd, NULL, NULL, NULL);

    hProfile = CreateWindow(_T("COMBOBOX"), _T(""),
        WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL,
        52, 10, 260, 200, hwnd, (HMENU)6, NULL, NULL);

    hSaveProfile = CreateWindow(_T("BUTTON"), _T("Zapisz profil"),
        WS_CHILD | WS_VISIBLE, 320, 10, 95, 25, hwnd, (HMENU)7, NULL, NULL);

    hDeleteProfile = CreateWindow(_T("BUTTON"), _T("Usun profil"),
        WS_CHILD | WS_VISIBLE, 422, 10, 90, 25, hwnd, (HMENU)8, NULL, NULL);

    CreateWindow(_T("STATIC"), _T("Host:"),
        WS_CHILD | WS_VISIBLE, 10, 48, 35, 22, hwnd, NULL, NULL, NULL);

    hHost = CreateWindow(_T("EDIT"), _T("example.com"),
        WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL,
        45, 44, 155, 25, hwnd, NULL, NULL, NULL);

    CreateWindow(_T("STATIC"), _T("Port:"),
        WS_CHILD | WS_VISIBLE, 208, 48, 32, 22, hwnd, NULL, NULL, NULL);

    hPort = CreateWindow(_T("EDIT"), _T("21"),
        WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL,
        242, 44, 42, 25, hwnd, NULL, NULL, NULL);

    hProtocol = CreateWindow(_T("COMBOBOX"), _T(""),
        WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST,
        292, 44, 125, 100, hwnd, (HMENU)5, NULL, NULL);

    SendMessage(hProtocol, CB_ADDSTRING, 0, (LPARAM)_T("FTP (Zwykly)"));
    SendMessage(hProtocol, CB_ADDSTRING, 0, (LPARAM)_T("FTPS (SSL/TLS)"));
    SendMessage(hProtocol, CB_SETCURSEL, 1, 0);

    CreateWindow(_T("STATIC"), _T("Login:"),
        WS_CHILD | WS_VISIBLE, 425, 48, 38, 22, hwnd, NULL, NULL, NULL);

    hLogin = CreateWindow(_T("EDIT"), _T(""),
        WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL,
        465, 44, 105, 25, hwnd, NULL, NULL, NULL);

    CreateWindow(_T("STATIC"), _T("Haslo:"),
        WS_CHILD | WS_VISIBLE, 578, 48, 40, 22, hwnd, NULL, NULL, NULL);

    hPassword = CreateWindow(_T("EDIT"), _T(""),
        WS_CHILD | WS_VISIBLE | WS_BORDER | ES_PASSWORD | ES_AUTOHSCROLL,
        620, 44, 105, 25, hwnd, NULL, NULL, NULL);

    hConnect = CreateWindow(_T("BUTTON"), _T("Polacz"),
        WS_CHILD | WS_VISIBLE, 735, 44, 75, 27, hwnd, (HMENU)1, NULL, NULL);

    hDisconnect = CreateWindow(_T("BUTTON"), _T("Rozlacz"),
        WS_CHILD | WS_VISIBLE, 815, 44, 75, 27, hwnd, (HMENU)2, NULL, NULL);

    hLocalTitle = CreateWindow(_T("STATIC"), _T("Pliki lokalne"),
        WS_CHILD | WS_VISIBLE, 10, 88, 500, 22, hwnd, NULL, NULL, NULL);

    CreateWindow(_T("STATIC"), _T("Pliki na serwerze (PPM: Nowy folder / Usun)"),
        WS_CHILD | WS_VISIBLE, 550, 88, 400, 22, hwnd, NULL, NULL, NULL);

    hLocalList = CreateWindow(WC_LISTVIEW, _T(""),
        WS_CHILD | WS_VISIBLE | WS_BORDER | LVS_REPORT | LVS_SHOWSELALWAYS | LVS_SINGLESEL,
        10, 113, 490, 350, hwnd, (HMENU)101, NULL, NULL);

    hRemoteList = CreateWindow(WC_LISTVIEW, _T(""),
        WS_CHILD | WS_VISIBLE | WS_BORDER | LVS_REPORT | LVS_SHOWSELALWAYS | LVS_SINGLESEL,
        550, 113, 490, 350, hwnd, (HMENU)102, NULL, NULL);

    hUpload = CreateWindow(_T("BUTTON"), _T("Wyslij >>"),
        WS_CHILD | WS_VISIBLE, 420, 478, 100, 30, hwnd, (HMENU)3, NULL, NULL);

    hDownload = CreateWindow(_T("BUTTON"), _T("<< Pobierz"),
        WS_CHILD | WS_VISIBLE, 530, 478, 100, 30, hwnd, (HMENU)4, NULL, NULL);

    hLogLabel = CreateWindow(_T("STATIC"), _T("Dziennik operacji (Wskazowka: kliknij prawym przyciskiem myszy na liscie plikow)"),
        WS_CHILD | WS_VISIBLE, 10, 520, 600, 22, hwnd, NULL, NULL, NULL);

    hLog = CreateWindow(_T("EDIT"), _T("Klient FTP/FTPS uruchomiony.\r\n"),
        WS_CHILD | WS_VISIBLE | WS_BORDER | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL,
        10, 545, 1030, 115, hwnd, NULL, NULL, NULL);

    HWND controls[] = {
        hProfile, hSaveProfile, hDeleteProfile,
        hHost, hPort, hProtocol, hLogin, hPassword,
        hConnect, hDisconnect, hUpload, hDownload,
        hLocalList, hRemoteList, hLog, hLogLabel, hLocalTitle
    };
    for (HWND h : controls) add(h);
}

// ==========================================
// KOLUMNY LISTY PLIKOW
// ==========================================

void SetupFileColumns(HWND hList)
{
    ListView_SetExtendedListViewStyle(hList, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);

    LVCOLUMN col = {};
    col.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;

    TCHAR nameCol[] = _T("Nazwa");
    TCHAR sizeCol[] = _T("Rozmiar");
    TCHAR typeCol[] = _T("Typ");
    TCHAR dateCol[] = _T("Data modyfikacji");

    col.pszText = nameCol; col.cx = 200; ListView_InsertColumn(hList, 0, &col);
    col.pszText = sizeCol; col.cx = 80;  ListView_InsertColumn(hList, 1, &col);
    col.pszText = typeCol; col.cx = 80;  ListView_InsertColumn(hList, 2, &col);
    col.pszText = dateCol; col.cx = 125; ListView_InsertColumn(hList, 3, &col);
}

// ==========================================
// WCZYTYWANIE KATALOGU LOKALNEGO
// ==========================================

void LoadLocalDirectory()
{
    ListView_DeleteAllItems(hLocalList);

    TCHAR titleText[MAX_PATH + 30];
    StringCchPrintf(titleText, MAX_PATH + 30, _T("Pliki lokalne (%s)"), currentLocalPath);
    SetWindowText(hLocalTitle, titleText);

    LVITEM item = {};
    item.mask = LVIF_TEXT;
    item.iItem = 0;
    TCHAR parentName[] = _T("..");
    TCHAR directoryType[] = _T("Katalog");
    item.pszText = parentName;
    ListView_InsertItem(hLocalList, &item);
    ListView_SetItemText(hLocalList, 0, 2, directoryType);

    TCHAR searchPath[MAX_PATH];
    if (FAILED(StringCchPrintf(searchPath, MAX_PATH, _T("%s\\*"), currentLocalPath)))
        return;

    WIN32_FIND_DATA fd;
    HANDLE hFind = FindFirstFile(searchPath, &fd);
    if (hFind == INVALID_HANDLE_VALUE) return;

    int index = 1;
    do
    {
        if (_tcscmp(fd.cFileName, _T(".")) == 0 || _tcscmp(fd.cFileName, _T("..")) == 0)
            continue;

        bool isDirectory = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;

        LVITEM lv = {};
        lv.mask = LVIF_TEXT;
        lv.iItem = index;
        lv.pszText = fd.cFileName;
        ListView_InsertItem(hLocalList, &lv);

        TCHAR sizeText[40] = _T(""), typeText[40] = _T(""), dateText[40] = _T("");
        if (isDirectory)
        {
            _tcscpy_s(typeText, _T("Katalog"));
        }
        else
        {
            ULONGLONG size = ((ULONGLONG)fd.nFileSizeHigh << 32) | fd.nFileSizeLow;
            StringCchPrintf(sizeText, 40, _T("%llu B"), size);
            const TCHAR* ext = _tcsrchr(fd.cFileName, _T('.'));
            _tcscpy_s(typeText, 40, ext ? ext : _T("Plik"));
        }

        FILETIME localTime;
        SYSTEMTIME st;
        if (FileTimeToLocalFileTime(&fd.ftLastWriteTime, &localTime) && FileTimeToSystemTime(&localTime, &st))
        {
            StringCchPrintf(dateText, 40, _T("%02d.%02d.%04d %02d:%02d"),
                st.wDay, st.wMonth, st.wYear, st.wHour, st.wMinute);
        }

        ListView_SetItemText(hLocalList, index, 1, sizeText);
        ListView_SetItemText(hLocalList, index, 2, typeText);
        ListView_SetItemText(hLocalList, index, 3, dateText);
        index++;
    } while (FindNextFile(hFind, &fd));

    FindClose(hFind);
}

// ==========================================
// WCZYTYWANIE KATALOGU NA SERWERZE
// ==========================================

bool LoadRemoteDirectory()
{
    ListView_DeleteAllItems(hRemoteList);

    std::basic_string<TCHAR> dirPath = currentRemotePath;
    if (dirPath.back() != _T('/')) dirPath += _T("/");

    std::basic_string<TCHAR> args = BuildCurlAuthAndUrl(dirPath);
    std::string rawOutput;

    if (!RunSystemCurl(args, rawOutput))
    {
        AddLog(AnsiToTChar(rawOutput).c_str());
        return false;
    }

    LVITEM item = {};
    item.mask = LVIF_TEXT;
    item.iItem = 0;
    TCHAR parentName[] = _T("..");
    TCHAR directoryType[] = _T("Katalog");
    item.pszText = parentName;
    ListView_InsertItem(hRemoteList, &item);
    ListView_SetItemText(hRemoteList, 0, 2, directoryType);

    std::istringstream stream(rawOutput);
    std::string line;
    int index = 1;

    while (std::getline(stream, line))
    {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;

        std::istringstream ls(line);
        std::string perms, links, owner, group, sizeStr, month, day, timeOrYear;
        if (!(ls >> perms >> links >> owner >> group >> sizeStr >> month >> day >> timeOrYear))
            continue;

        std::string name;
        std::getline(ls, name);
        size_t firstChar = name.find_first_not_of(" \t");
        if (firstChar == std::string::npos) continue;
        name = name.substr(firstChar);

        if (name == "." || name == "..") continue;

        bool isDir = (!perms.empty() && perms[0] == 'd');
        std::basic_string<TCHAR> nameT = AnsiToTChar(name);

        LVITEM lv = {};
        lv.mask = LVIF_TEXT;
        lv.iItem = index;
        lv.pszText = (LPTSTR)nameT.c_str();
        ListView_InsertItem(hRemoteList, &lv);

        std::basic_string<TCHAR> sizeT = isDir ? _T("") : AnsiToTChar(sizeStr + " B");
        std::basic_string<TCHAR> typeT = _T("Plik");

        if (isDir)
        {
            typeT = _T("Katalog");
        }
        else
        {
            size_t dot = name.rfind('.');
            if (dot != std::string::npos)
                typeT = AnsiToTChar(name.substr(dot));
        }

        std::basic_string<TCHAR> dateT = AnsiToTChar(day + " " + month + " " + timeOrYear);

        ListView_SetItemText(hRemoteList, index, 1, (LPTSTR)sizeT.c_str());
        ListView_SetItemText(hRemoteList, index, 2, (LPTSTR)typeT.c_str());
        ListView_SetItemText(hRemoteList, index, 3, (LPTSTR)dateT.c_str());
        index++;
    }

    return true;
}

// ==========================================
// OPERACJE LOKALNE (OTWIERANIE, TWORZENIE, USUWANIE)
// ==========================================

std::basic_string<TCHAR> BuildLocalFullPath(const TCHAR* name)
{
    size_t len = _tcslen(currentLocalPath);
    if (len > 0 && currentLocalPath[len - 1] == _T('\\'))
        return std::basic_string<TCHAR>(currentLocalPath) + name;
    return std::basic_string<TCHAR>(currentLocalPath) + _T("\\") + name;
}

void OpenLocalItem(int index)
{
    if (index < 0) return;
    TCHAR name[MAX_PATH] = {};
    ListView_GetItemText(hLocalList, index, 0, name, MAX_PATH);

    TCHAR target[MAX_PATH];
    if (_tcscmp(name, _T("..")) == 0)
    {
        _tcscpy_s(target, currentLocalPath);
        TCHAR* lastSlash = _tcsrchr(target, _T('\\'));
        if (lastSlash != NULL)
        {
            if (lastSlash - target == 2 && target[1] == _T(':'))
                *(lastSlash + 1) = _T('\0');
            else
                *lastSlash = _T('\0');
        }
    }
    else
    {
        _tcscpy_s(target, BuildLocalFullPath(name).c_str());
    }

    DWORD attrs = GetFileAttributes(target);
    if (attrs == INVALID_FILE_ATTRIBUTES) return;

    if (attrs & FILE_ATTRIBUTE_DIRECTORY)
    {
        _tcscpy_s(currentLocalPath, target);
        LoadLocalDirectory();
    }
    else
    {
        // Otwarcie pliku lokalnego w domyslnym programie Windows
        HINSTANCE res = ShellExecute(NULL, _T("open"), target, NULL, currentLocalPath, SW_SHOWNORMAL);
        if ((INT_PTR)res <= 32)
            AddLog(_T("Nie udalo sie otworzyc pliku lokalnego."));
        else
            AddLog((std::basic_string<TCHAR>(_T("Otwarto plik: ")) + name).c_str());
    }
}

void CreateLocalFile(HWND hwnd)
{
    TCHAR fileName[MAX_PATH] = _T("nowy_plik.txt");
    if (!PromptForName(hwnd, _T("Nowy plik lokalny"), _T("Podaj nazwe nowego pliku:"), fileName, MAX_PATH))
        return;

    std::basic_string<TCHAR> fullPath = BuildLocalFullPath(fileName);
    HANDLE hFile = CreateFile(fullPath.c_str(), GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hFile != INVALID_HANDLE_VALUE)
    {
        CloseHandle(hFile);
        LoadLocalDirectory();
        AddLog((_T("Utworzono plik lokalny: ") + std::basic_string<TCHAR>(fileName)).c_str());
    }
    else
    {
        AddLog(_T("Nie udalo sie utworzyc pliku (moze juz istniec lub bledna nazwa)."));
    }
}

void CreateLocalFolder(HWND hwnd)
{
    TCHAR dirName[MAX_PATH] = _T("Nowy_folder");
    if (!PromptForName(hwnd, _T("Nowy folder lokalny"), _T("Podaj nazwe nowego folderu:"), dirName, MAX_PATH))
        return;

    std::basic_string<TCHAR> fullPath = BuildLocalFullPath(dirName);
    if (CreateDirectory(fullPath.c_str(), NULL))
    {
        LoadLocalDirectory();
        AddLog((_T("Utworzono folder lokalny: ") + std::basic_string<TCHAR>(dirName)).c_str());
    }
    else
    {
        AddLog(_T("Nie udalo sie utworzyc folderu lokalnego."));
    }
}

void DeleteLocalSelected(HWND hwnd)
{
    int sel = ListView_GetNextItem(hLocalList, -1, LVNI_SELECTED);
    if (sel <= 0)
    {
        AddLog(_T("Wybierz plik lub folder lokalny do usuniecia."));
        return;
    }

    TCHAR name[MAX_PATH], type[40];
    ListView_GetItemText(hLocalList, sel, 0, name, MAX_PATH);
    ListView_GetItemText(hLocalList, sel, 2, type, 40);

    std::basic_string<TCHAR> msg = _T("Czy na pewno usunac lokalnie:\n") + std::basic_string<TCHAR>(name) + _T("?");
    if (MessageBox(hwnd, msg.c_str(), _T("Potwierdzenie usuwania"), MB_YESNO | MB_ICONQUESTION) != IDYES)
        return;

    std::basic_string<TCHAR> fullPath = BuildLocalFullPath(name);
    BOOL ok = FALSE;
    if (_tcscmp(type, _T("Katalog")) == 0)
        ok = RemoveDirectory(fullPath.c_str());
    else
        ok = DeleteFile(fullPath.c_str());

    if (ok)
    {
        LoadLocalDirectory();
        AddLog((_T("Usunieto lokalnie: ") + std::basic_string<TCHAR>(name)).c_str());
    }
    else
    {
        AddLog(_T("Nie udalo sie usunac (folder musi byc pusty lub plik jest otwarty)."));
    }
}

// ==========================================
// OPERACJE NA SERWERZE (NAWIGACJA, TWORZENIE, USUWANIE)
// ==========================================

void OpenRemoteItem(int index)
{
    if (!isConnected || index < 0) return;

    TCHAR nameT[MAX_PATH] = {}, typeT[40] = {};
    ListView_GetItemText(hRemoteList, index, 0, nameT, MAX_PATH);
    ListView_GetItemText(hRemoteList, index, 2, typeT, 40);

    if (_tcscmp(typeT, _T("Katalog")) != 0) return;

    std::basic_string<TCHAR> oldPath = currentRemotePath;
    if (_tcscmp(nameT, _T("..")) == 0)
    {
        if (currentRemotePath.length() > 1)
        {
            size_t slash = currentRemotePath.rfind(_T('/'));
            if (slash == 0) currentRemotePath = _T("/");
            else if (slash != std::basic_string<TCHAR>::npos) currentRemotePath = currentRemotePath.substr(0, slash);
        }
    }
    else
    {
        if (currentRemotePath == _T("/")) currentRemotePath += nameT;
        else currentRemotePath += _T("/") + std::basic_string<TCHAR>(nameT);
    }

    if (!LoadRemoteDirectory())
    {
        currentRemotePath = oldPath;
        LoadRemoteDirectory();
    }
}

void CreateRemoteFolder(HWND hwnd)
{
    if (!isConnected) { AddLog(_T("Najpierw polacz sie z serwerem.")); return; }

    TCHAR dirName[MAX_PATH] = _T("Nowy_folder");
    if (!PromptForName(hwnd, _T("Nowy folder na serwerze"), _T("Podaj nazwe nowego folderu:"), dirName, MAX_PATH))
        return;

    std::basic_string<TCHAR> fullRemotePath = (currentRemotePath == _T("/") ? _T("/") : currentRemotePath + _T("/")) + dirName;
    std::basic_string<TCHAR> args = _T("-Q \"MKD ") + fullRemotePath + _T("\" ") + BuildCurlAuthAndUrl(_T("/"));
    std::string output;

    if (RunSystemCurl(args, output))
    {
        AddLog((_T("Utworzono folder na serwerze: ") + std::basic_string<TCHAR>(dirName)).c_str());
        LoadRemoteDirectory();
    }
    else
    {
        AddLog(_T("Blad tworzenia folderu na serwerze:"));
        AddLog(AnsiToTChar(output).c_str());
    }
}

void DeleteRemoteSelected(HWND hwnd)
{
    if (!isConnected) { AddLog(_T("Najpierw polacz sie z serwerem.")); return; }

    int sel = ListView_GetNextItem(hRemoteList, -1, LVNI_SELECTED);
    if (sel <= 0)
    {
        AddLog(_T("Wybierz plik lub folder z serwera do usuniecia."));
        return;
    }

    TCHAR name[MAX_PATH], type[40];
    ListView_GetItemText(hRemoteList, sel, 0, name, MAX_PATH);
    ListView_GetItemText(hRemoteList, sel, 2, type, 40);

    std::basic_string<TCHAR> msg = _T("Czy na pewno usunac z serwera:\n") + std::basic_string<TCHAR>(name) + _T("?");
    if (MessageBox(hwnd, msg.c_str(), _T("Potwierdzenie usuwania"), MB_YESNO | MB_ICONWARNING) != IDYES)
        return;

    std::basic_string<TCHAR> fullRemotePath = (currentRemotePath == _T("/") ? _T("/") : currentRemotePath + _T("/")) + name;
    bool isDir = (_tcscmp(type, _T("Katalog")) == 0);
    std::basic_string<TCHAR> ftpCmd = (isDir ? _T("RMD ") : _T("DELE ")) + fullRemotePath;

    std::basic_string<TCHAR> args = _T("-Q \"") + ftpCmd + _T("\" ") + BuildCurlAuthAndUrl(_T("/"));
    std::string output;

    if (RunSystemCurl(args, output))
    {
        AddLog((_T("Usunieto z serwera: ") + std::basic_string<TCHAR>(name)).c_str());
        LoadRemoteDirectory();
    }
    else
    {
        AddLog(_T("Blad usuwania z serwera (upewnij sie, ze katalog jest pusty i masz uprawnienia):"));
        AddLog(AnsiToTChar(output).c_str());
    }
}


// ==========================================
// OPERACJE FTP/FTPS (POLACZ, ROZLACZ, TRANSFER)
// ==========================================

void ConnectServer()
{
    if (isConnected)
    {
        AddLog(_T("Juz polaczono z serwerem."));
        return;
    }

    int protoIdx = (int)SendMessage(hProtocol, CB_GETCURSEL, 0, 0);
    AddLog(protoIdx == 1 ? _T("Laczenie szyfrowane (FTPS/TLS)...") : _T("Laczenie z serwerem (FTP)..."));

    currentRemotePath = _T("/");
    if (LoadRemoteDirectory())
    {
        isConnected = true;
        AddLog(_T("Polaczono pomyslnie!"));
    }
    else
    {
        AddLog(_T("Nie udalo sie polaczyc z serwerem."));
    }
}

void DisconnectServer()
{
    isConnected = false;
    currentRemotePath = _T("/");
    ListView_DeleteAllItems(hRemoteList);
    AddLog(_T("Rozlaczono z serwerem."));
}

void UploadFile()
{
    if (!isConnected) { AddLog(_T("Najpierw polacz sie z serwerem.")); return; }

    int sel = ListView_GetNextItem(hLocalList, -1, LVNI_SELECTED);
    if (sel <= 0) { AddLog(_T("Wybierz plik z listy lokalnej do wyslania.")); return; }

    TCHAR fileName[MAX_PATH], type[40];
    ListView_GetItemText(hLocalList, sel, 0, fileName, MAX_PATH);
    ListView_GetItemText(hLocalList, sel, 2, type, 40);

    if (_tcscmp(type, _T("Katalog")) == 0)
    {
        AddLog(_T("Wysylanie calych katalogow nie jest obslugiwane."));
        return;
    }

    std::basic_string<TCHAR> localFilePath = BuildLocalFullPath(fileName);
    std::basic_string<TCHAR> remoteFile = (currentRemotePath == _T("/") ? _T("/") : currentRemotePath + _T("/")) + fileName;
    std::basic_string<TCHAR> args = _T("-T \"") + localFilePath + _T("\" ") + BuildCurlAuthAndUrl(remoteFile);

    AddLog(_T("Wysylanie pliku..."));
    std::string output;
    if (RunSystemCurl(args, output))
    {
        AddLog(_T("Plik wyslany pomyslnie."));
        LoadRemoteDirectory();
    }
    else
    {
        AddLog(_T("Blad podczas wysylania pliku:"));
        AddLog(AnsiToTChar(output).c_str());
    }
}

void DownloadFile()
{
    if (!isConnected) { AddLog(_T("Najpierw polacz sie z serwerem.")); return; }

    int sel = ListView_GetNextItem(hRemoteList, -1, LVNI_SELECTED);
    if (sel <= 0) { AddLog(_T("Wybierz plik z serwera do pobrania.")); return; }

    TCHAR fileName[MAX_PATH], type[40];
    ListView_GetItemText(hRemoteList, sel, 0, fileName, MAX_PATH);
    ListView_GetItemText(hRemoteList, sel, 2, type, 40);

    if (_tcscmp(type, _T("Katalog")) == 0)
    {
        AddLog(_T("Pobieranie calych katalogow nie jest obslugiwane."));
        return;
    }

    std::basic_string<TCHAR> localFilePath = BuildLocalFullPath(fileName);
    std::basic_string<TCHAR> remoteFile = (currentRemotePath == _T("/") ? _T("/") : currentRemotePath + _T("/")) + fileName;
    std::basic_string<TCHAR> args = _T("-o \"") + localFilePath + _T("\" ") + BuildCurlAuthAndUrl(remoteFile);

    AddLog(_T("Pobieranie pliku..."));
    std::string output;
    if (RunSystemCurl(args, output))
    {
        AddLog(_T("Plik pobrany pomyslnie."));
        LoadLocalDirectory();
    }
    else
    {
        DeleteFile(localFilePath.c_str());
        AddLog(_T("Blad podczas pobierania pliku:"));
        AddLog(AnsiToTChar(output).c_str());
    }
}

// ==========================================
// PROCEDURA OKNA I PUNKT WEJSCIA
// ==========================================

LRESULT CALLBACK WindowProcedure(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    switch (message)
    {
    case WM_CREATE:
        CreateControls(hwnd);
        SetupFileColumns(hLocalList);
        SetupFileColumns(hRemoteList);
        GetCurrentDirectory(MAX_PATH, currentLocalPath);
        LoadLocalDirectory();
        LoadProfilesFromFile();
        ApplySelectedProfile();
        break;

    case WM_COMMAND:
        switch (LOWORD(wParam))
        {
        case 1: ConnectServer(); break;
        case 2: DisconnectServer(); break;
        case 3: UploadFile(); break;
        case 4: DownloadFile(); break;
        case 6:
            if (HIWORD(wParam) == CBN_SELCHANGE)
                ApplySelectedProfile();
            break;
        case 7: SaveCurrentProfile(); break;
        case 8: DeleteSelectedProfile(); break;

        // Polecenia menu kontekstowego
        case ID_CTX_LOCAL_OPEN:
            OpenLocalItem(ListView_GetNextItem(hLocalList, -1, LVNI_SELECTED));
            break;
        case ID_CTX_LOCAL_NEWFILE:
            CreateLocalFile(hwnd);
            break;
        case ID_CTX_LOCAL_NEWDIR:
            CreateLocalFolder(hwnd);
            break;
        case ID_CTX_LOCAL_DELETE:
            DeleteLocalSelected(hwnd);
            break;
        case ID_CTX_REMOTE_NEWDIR:
            CreateRemoteFolder(hwnd);
            break;
        case ID_CTX_REMOTE_DELETE:
            DeleteRemoteSelected(hwnd);
            break;
        }
        break;

    case WM_NOTIFY:
    {
        LPNMHDR nmhdr = (LPNMHDR)lParam;
        if (nmhdr->code == NM_DBLCLK)
        {
            LPNMITEMACTIVATE itemAct = (LPNMITEMACTIVATE)lParam;
            if (nmhdr->hwndFrom == hLocalList)
                OpenLocalItem(itemAct->iItem);
            else if (nmhdr->hwndFrom == hRemoteList)
                OpenRemoteItem(itemAct->iItem);
        }
        else if (nmhdr->code == NM_RCLICK)
        {
            POINT pt;
            GetCursorPos(&pt);
            HMENU hMenu = CreatePopupMenu();

            if (nmhdr->hwndFrom == hLocalList)
            {
                int sel = ListView_GetNextItem(hLocalList, -1, LVNI_SELECTED);
                if (sel > 0)
                    AppendMenu(hMenu, MF_STRING, ID_CTX_LOCAL_OPEN, _T("Otworz"));
                AppendMenu(hMenu, MF_STRING, ID_CTX_LOCAL_NEWFILE, _T("Nowy plik..."));
                AppendMenu(hMenu, MF_STRING, ID_CTX_LOCAL_NEWDIR, _T("Nowy folder..."));
                if (sel > 0)
                {
                    AppendMenu(hMenu, MF_SEPARATOR, 0, NULL);
                    AppendMenu(hMenu, MF_STRING, ID_CTX_LOCAL_DELETE, _T("Usun (Delete)"));
                }
                TrackPopupMenu(hMenu, TPM_RIGHTBUTTON, pt.x, pt.y, 0, hwnd, NULL);
            }
            else if (nmhdr->hwndFrom == hRemoteList && isConnected)
            {
                int sel = ListView_GetNextItem(hRemoteList, -1, LVNI_SELECTED);
                AppendMenu(hMenu, MF_STRING, ID_CTX_REMOTE_NEWDIR, _T("Nowy folder na serwerze..."));
                if (sel > 0)
                {
                    AppendMenu(hMenu, MF_SEPARATOR, 0, NULL);
                    AppendMenu(hMenu, MF_STRING, ID_CTX_REMOTE_DELETE, _T("Usun z serwera (Delete)"));
                }
                TrackPopupMenu(hMenu, TPM_RIGHTBUTTON, pt.x, pt.y, 0, hwnd, NULL);
            }
            DestroyMenu(hMenu);
        }
        else if (nmhdr->code == LVN_KEYDOWN)
        {
            LPNMLVKEYDOWN keyDown = (LPNMLVKEYDOWN)lParam;
            if (keyDown->wVKey == VK_DELETE)
            {
                if (nmhdr->hwndFrom == hLocalList)
                    DeleteLocalSelected(hwnd);
                else if (nmhdr->hwndFrom == hRemoteList)
                    DeleteRemoteSelected(hwnd);
            }
        }
        break;
    }

    case WM_DESTROY:
        DisconnectServer();
        PostQuitMessage(0);
        break;

    default:
        return DefWindowProc(hwnd, message, wParam, lParam);
    }
    return 0;
}

int WINAPI _tWinMain(HINSTANCE hInstance, HINSTANCE, LPTSTR, int nCmdShow)
{
    INITCOMMONCONTROLSEX icex = {};
    icex.dwSize = sizeof(INITCOMMONCONTROLSEX);
    icex.dwICC = ICC_LISTVIEW_CLASSES;
    InitCommonControlsEx(&icex);

    WNDCLASSEX wc = {};
    wc.cbSize = sizeof(WNDCLASSEX);
    wc.lpfnWndProc = WindowProcedure;
    wc.hInstance = hInstance;
    wc.hIcon = (HICON)LoadImage(hInstance, MAKEINTRESOURCE(101), IMAGE_ICON, 32, 32, LR_DEFAULTCOLOR);
    wc.hIconSm = (HICON)LoadImage(hInstance, MAKEINTRESOURCE(101), IMAGE_ICON, 16, 16, LR_DEFAULTCOLOR);
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wc.lpszClassName = szClassName;


    if (!RegisterClassEx(&wc))
        return 0;

    HWND hwnd = CreateWindowEx(
        0, szClassName, _T("Klient FTP / FTPS"),
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
        CW_USEDEFAULT, CW_USEDEFAULT, 1065, 715,
        NULL, NULL, hInstance, NULL
    );

    if (!hwnd)
        return 0;

    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    MSG msg;
    while (GetMessage(&msg, NULL, 0, 0))
    {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }

    return (int)msg.wParam;
}
