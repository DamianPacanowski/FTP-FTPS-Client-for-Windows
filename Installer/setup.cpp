#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <objbase.h>
#include <winver.h>
#include <tlhelp32.h>
#include <vector>
#include <string>
#include <map>
#include <sstream>
#include <cwchar>
#include "../ftp_version.h"

#define WIDEN_IMPL(x) L##x
#define WIDEN(x) WIDEN_IMPL(x)

namespace {
constexpr WORD RES_APP = 32001;
std::map<std::wstring, std::wstring> strings;

struct ResourceData {
    const BYTE* bytes = nullptr;
    DWORD size = 0;
};

bool ReadNamedResource(LPCWSTR name, ResourceData& out) {
    HMODULE module = GetModuleHandleW(nullptr);
    HRSRC res = FindResourceW(module, name, MAKEINTRESOURCEW(10)); // RT_RCDATA
    if (!res) return false;
    HGLOBAL data = LoadResource(module, res);
    if (!data) return false;
    out.size = SizeofResource(module, res);
    out.bytes = static_cast<const BYTE*>(LockResource(data));
    return out.bytes && out.size;
}

bool ReadResource(WORD id, ResourceData& out) {
    return ReadNamedResource(MAKEINTRESOURCEW(id), out);
}

// Resource names are matched case-insensitively, independently of windres casing.
struct LanguageLookup {
    std::wstring name;
    ResourceData resource;
};

BOOL CALLBACK FindLanguageResource(HMODULE, LPCWSTR, LPWSTR name, LONG_PTR parameter) {
    if (IS_INTRESOURCE(name)) return TRUE;
    LanguageLookup* lookup = reinterpret_cast<LanguageLookup*>(parameter);
    if (_wcsicmp(name, lookup->name.c_str()) != 0) return TRUE;
    return ReadNamedResource(name, lookup->resource) ? FALSE : TRUE;
}

bool ReadLanguageResource(const std::wstring& code, ResourceData& out) {
    LanguageLookup lookup;
    // Unquoted windres identifiers use underscores for BCP 47 hyphens.
    // Quoted adjacent resource names can be joined to file names by windres.
    lookup.name = L"FTP_LANG_" + code;
    for (wchar_t& ch : lookup.name) {
        if (ch == L'-') ch = L'_';
    }
    EnumResourceNamesW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(10),
        FindLanguageResource, reinterpret_cast<LONG_PTR>(&lookup));
    out = lookup.resource;
    return out.bytes && out.size;
}

std::wstring Unescape(const std::wstring& value) {
    std::wstring result;
    for (size_t i = 0; i < value.size(); ++i) {
        if (value[i] == L'\\' && i + 1 < value.size() && value[i + 1] == L'n') {
            result += L'\n'; ++i;
        } else result += value[i];
    }
    return result;
}

bool LoadLanguage(const std::wstring& code) {
    ResourceData r;
    if (!ReadLanguageResource(code, r)) return false;
    const char* data = reinterpret_cast<const char*>(r.bytes);
    int count = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, data, static_cast<int>(r.size), nullptr, 0);
    if (count <= 0) return false;
    std::wstring text(count, L'\0');
    if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, data, static_cast<int>(r.size), &text[0], count)) return false;
    if (!text.empty() && text[0] == 0xFEFF) text.erase(0, 1);
    std::map<std::wstring, std::wstring> parsed;
    std::wistringstream input(text);
    std::wstring line;
    while (std::getline(input, line)) {
        if (!line.empty() && line.back() == L'\r') line.pop_back();
        if (line.empty() || line[0] == L'#') continue;
        size_t pos = line.find(L'=');
        if (pos == std::wstring::npos || pos == 0) continue;
        parsed[line.substr(0, pos)] = Unescape(line.substr(pos + 1));
    }
    const wchar_t* required[] = {L"title", L"confirm", L"confirm_update", L"confirm_reinstall", L"confirm_downgrade", L"confirm_unknown", L"installed", L"updated", L"reinstalled", L"downgraded", L"error_running", L"error_version", L"error_changed", L"error_location", L"error_resource", L"error_directory", L"error_file", L"error_shortcut", L"shortcut_description", L"button_yes", L"button_no", L"button_ok"};
    for (const auto* key : required) {
        auto it = parsed.find(key);
        if (it == parsed.end() || it->second.empty()) return false;
    }
    strings.swap(parsed);
    return true;
}

// Prefer the actual first Windows display-language tag (including script/region).
// Do not use the regional format, keyboard language or geographical location.
std::wstring WindowsDisplayLanguage() {
    ULONG count = 0, size = 0;
    if (GetUserPreferredUILanguages(MUI_LANGUAGE_NAME, &count, nullptr, &size) && size > 1) {
        std::vector<wchar_t> buffer(size, L'\0');
        if (GetUserPreferredUILanguages(MUI_LANGUAGE_NAME, &count, buffer.data(), &size)
            && count && buffer[0]) return std::wstring(buffer.data());
    }
    wchar_t locale[LOCALE_NAME_MAX_LENGTH] = {};
    if (LCIDToLocaleName(MAKELCID(GetUserDefaultUILanguage(), SORT_DEFAULT),
        locale, LOCALE_NAME_MAX_LENGTH, 0) > 0) return locale;
    return L"";
}

std::vector<std::wstring> LanguageCandidates(std::wstring tag) {
    std::vector<std::wstring> result;
    while (!tag.empty()) {
        result.push_back(tag);
        const size_t split = tag.rfind(L'-');
        if (split == std::wstring::npos) break;
        tag.resize(split);
    }
    result.push_back(L"en");
    return result;
}

bool InitInstallerLanguage() {
    for (const auto& code : LanguageCandidates(WindowsDisplayLanguage())) {
        if (LoadLanguage(code)) return true;
    }
    return false;
}

std::wstring Tr(const wchar_t* key) { return strings.at(key); }
std::wstring Format(const wchar_t* key, const std::wstring& path = L"", const std::wstring& code = L"", const std::wstring& oldVersion = L"") {
    std::wstring s = Tr(key);
    const std::pair<std::wstring, std::wstring> fields[] = {{L"{version}", WIDEN(FTP_VERSION_STRING)}, {L"{path}", path}, {L"{code}", code}, {L"{installed}", oldVersion}};
    // Single pass: inserted paths are not interpreted as template syntax.
    std::wstring result;
    for (size_t i = 0; i < s.size();) {
        bool matched = false;
        for (const auto& f : fields) {
            if (s.compare(i, f.first.size(), f.first) == 0) {
                result += f.second; i += f.first.size(); matched = true; break;
            }
        }
        if (!matched) result += s[i++];
    }
    return result;
}

// Keep the original native MessageBox layout and icons. A thread-local CBT
// hook supplies the captions from the selected language resource, rather than
// from the Windows message-box language (which can differ from our fallback).
struct MessageBoxCaptions {
    const std::wstring& title;
    const std::wstring& yes;
    const std::wstring& no;
    const std::wstring& ok;
    bool question;
};

MessageBoxCaptions* activeCaptions = nullptr; // installer has one UI thread

LRESULT CALLBACK LocalizeMessageBox(int code, WPARAM wParam, LPARAM lParam) {
    if (code == HCBT_ACTIVATE && activeCaptions) {
        HWND hwnd = reinterpret_cast<HWND>(wParam);
        wchar_t className[32] = {};
        wchar_t title[512] = {};
        if (GetClassNameW(hwnd, className, 32) && std::wcscmp(className, L"#32770") == 0 &&
            GetWindowTextW(hwnd, title, 512) && activeCaptions->title == title) {
            if (activeCaptions->question && GetDlgItem(hwnd, IDYES) && GetDlgItem(hwnd, IDNO)) {
                SetDlgItemTextW(hwnd, IDYES, activeCaptions->yes.c_str());
                SetDlgItemTextW(hwnd, IDNO, activeCaptions->no.c_str());
            } else if (!activeCaptions->question && GetDlgItem(hwnd, IDOK)) {
                SetDlgItemTextW(hwnd, IDOK, activeCaptions->ok.c_str());
            }
        }
    }
    return CallNextHookEx(nullptr, code, wParam, lParam);
}

int Show(const wchar_t* key, UINT flags, const std::wstring& path = L"", const std::wstring& code = L"", const std::wstring& oldVersion = L"") {
    const std::wstring content = Format(key, path, code, oldVersion);
    const std::wstring title = Format(L"title");
    const std::wstring yes = Tr(L"button_yes");
    const std::wstring no = Tr(L"button_no");
    const std::wstring ok = Tr(L"button_ok");
    MessageBoxCaptions captions = {title, yes, no, ok, (flags & MB_TYPEMASK) == MB_YESNO};
    MessageBoxCaptions* previous = activeCaptions;
    activeCaptions = &captions;
    HHOOK hook = SetWindowsHookExW(WH_CBT, LocalizeMessageBox, nullptr, GetCurrentThreadId());
    // If the hook cannot be installed, retain a functional native dialog.
    const int result = MessageBoxW(nullptr, content.c_str(), title.c_str(), flags);
    activeCaptions = previous;
    if (hook) UnhookWindowsHookEx(hook);
    return result;
}

std::wstring HexCode(unsigned long code) {
    wchar_t text[32] = {};
    std::swprintf(text, 32, L"0x%08lX", code);
    return text;
}

bool GetFolder(int csidl, std::wstring& path) {
    wchar_t buffer[MAX_PATH] = {};
    if (FAILED(SHGetFolderPathW(nullptr, csidl | CSIDL_FLAG_CREATE, nullptr, SHGFP_TYPE_CURRENT, buffer))) return false;
    path = buffer;
    return !path.empty();
}

bool IsDirectory(const std::wstring& path) {
    DWORD a = GetFileAttributesW(path.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}

struct Version {
    DWORD ms = 0;
    DWORD ls = 0;
};

Version PackageVersion() {
    const DWORD parts[] = {FTP_VERSION_NUM};
    Version v;
    v.ms = MAKELONG(parts[1], parts[0]);
    v.ls = MAKELONG(parts[3], parts[2]);
    return v;
}

int CompareVersion(const Version& a, const Version& b) {
    if (a.ms != b.ms) return a.ms < b.ms ? -1 : 1;
    if (a.ls != b.ls) return a.ls < b.ls ? -1 : 1;
    return 0;
}

std::wstring VersionText(const Version& v) {
    std::wstring result = std::to_wstring(HIWORD(v.ms)) + L"." +
        std::to_wstring(LOWORD(v.ms)) + L"." + std::to_wstring(HIWORD(v.ls));
    if (LOWORD(v.ls)) result += L"." + std::to_wstring(LOWORD(v.ls));
    return result;
}

bool ReadExeVersion(const std::wstring& path, Version& v) {
    DWORD ignored = 0;
    DWORD size = GetFileVersionInfoSizeW(path.c_str(), &ignored);
    if (!size) return false;
    std::vector<BYTE> buffer(size);
    if (!GetFileVersionInfoW(path.c_str(), 0, size, buffer.data())) return false;
    void* value = nullptr;
    UINT length = 0;
    if (!VerQueryValueW(buffer.data(), L"\\", &value, &length) ||
        !value || length < sizeof(VS_FIXEDFILEINFO)) return false;
    const VS_FIXEDFILEINFO* info = static_cast<const VS_FIXEDFILEINFO*>(value);
    if (info->dwSignature != 0xFEEF04BD) return false;
    v.ms = info->dwFileVersionMS;
    v.ls = info->dwFileVersionLS;
    return true;
}

bool IsAppRunning(const std::wstring& path) {
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) return false;
    PROCESSENTRY32W entry = {};
    entry.dwSize = sizeof(entry);
    bool running = false;
    if (Process32FirstW(snapshot, &entry)) {
        do {
            if (_wcsicmp(entry.szExeFile, L"FTP.exe") != 0) continue;
            HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, entry.th32ProcessID);
            if (!process) continue;
            wchar_t image[32768] = {};
            DWORD length = sizeof(image) / sizeof(image[0]);
            if (QueryFullProcessImageNameW(process, 0, image, &length) &&
                _wcsicmp(image, path.c_str()) == 0) running = true;
            CloseHandle(process);
        } while (!running && Process32NextW(snapshot, &entry));
    }
    CloseHandle(snapshot);
    return running;
}

enum class InstallResult { Ok, FileError, Running, VersionMismatch, Changed };

// Stage in the destination directory; never truncate the installed executable.
InstallResult InstallExe(const std::wstring& directory, const std::wstring& destination,
    const ResourceData& resource, bool replace, bool knownVersion,
    const Version& oldVersion, DWORD& error) {
    wchar_t temp[MAX_PATH] = {};
    if (!GetTempFileNameW(directory.c_str(), L"FTP", 0, temp)) {
        error = GetLastError(); return InstallResult::FileError;
    }
    HANDLE file = CreateFileW(temp, GENERIC_WRITE, 0, nullptr, TRUNCATE_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) { error = GetLastError(); DeleteFileW(temp); return InstallResult::FileError; }
    DWORD offset = 0;
    bool ok = true;
    while (offset < resource.size) {
        DWORD remaining = resource.size - offset;
        DWORD chunk = remaining > 1048576u ? 1048576u : remaining;
        DWORD written = 0;
        if (!WriteFile(file, resource.bytes + offset, chunk, &written, nullptr)) { error = GetLastError(); ok = false; break; }
        if (!written) { error = ERROR_WRITE_FAULT; ok = false; break; }
        offset += written;
    }
    if (ok && !FlushFileBuffers(file)) { error = GetLastError(); ok = false; }
    if (!CloseHandle(file) && ok) { error = GetLastError(); ok = false; }
    if (!ok) { DeleteFileW(temp); return InstallResult::FileError; }

    Version payload;
    if (!ReadExeVersion(temp, payload) || CompareVersion(payload, PackageVersion()) != 0) {
        DeleteFileW(temp); return InstallResult::VersionMismatch;
    }
    if (replace) {
        if (IsAppRunning(destination)) { DeleteFileW(temp); return InstallResult::Running; }
        Version current;
        bool knownNow = ReadExeVersion(destination, current);
        if (knownNow != knownVersion || (knownNow && CompareVersion(current, oldVersion) != 0)) {
            DeleteFileW(temp); return InstallResult::Changed;
        }
        // Exclusive read/write access checks for a locked executable without changing its bytes.
        HANDLE check = CreateFileW(destination.c_str(), GENERIC_READ | GENERIC_WRITE, 0,
            nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (check == INVALID_HANDLE_VALUE) {
            error = GetLastError(); DeleteFileW(temp);
            return (error == ERROR_SHARING_VIOLATION || error == ERROR_LOCK_VIOLATION)
                ? InstallResult::Running : InstallResult::FileError;
        }
        CloseHandle(check);
    }
    DWORD flags = MOVEFILE_WRITE_THROUGH | (replace ? MOVEFILE_REPLACE_EXISTING : 0);
    if (!MoveFileExW(temp, destination.c_str(), flags)) {
        error = GetLastError(); DeleteFileW(temp);
        return (error == ERROR_SHARING_VIOLATION || error == ERROR_LOCK_VIOLATION)
            ? InstallResult::Running : InstallResult::FileError;
    }
    return InstallResult::Ok;
}

HRESULT CreateShortcut(const std::wstring& target, const std::wstring& directory, const std::wstring& shortcut) {
    HRESULT init = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (FAILED(init)) return init;
    IShellLinkW* link = nullptr;
    IPersistFile* persist = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_IShellLinkW, reinterpret_cast<void**>(&link));
    if (SUCCEEDED(hr)) hr = link->QueryInterface(IID_IPersistFile, reinterpret_cast<void**>(&persist));
    DWORD attr = GetFileAttributesW(shortcut.c_str());
    if (SUCCEEDED(hr) && attr != INVALID_FILE_ATTRIBUTES) {
        // Do not replace an unrelated user shortcut or a regular file.
        hr = persist->Load(shortcut.c_str(), STGM_READ);
        wchar_t existing[MAX_PATH] = {};
        if (SUCCEEDED(hr)) hr = link->GetPath(existing, MAX_PATH, nullptr, SLGP_RAWPATH);
        if (SUCCEEDED(hr) && _wcsicmp(existing, target.c_str()) != 0) hr = HRESULT_FROM_WIN32(ERROR_ALREADY_EXISTS);
    } else if (SUCCEEDED(hr)) {
        if (SUCCEEDED(hr)) hr = link->SetPath(target.c_str());
        if (SUCCEEDED(hr)) hr = link->SetWorkingDirectory(directory.c_str());
        if (SUCCEEDED(hr)) hr = link->SetIconLocation(target.c_str(), 0);
        if (SUCCEEDED(hr)) hr = link->SetDescription(Tr(L"shortcut_description").c_str());
        if (SUCCEEDED(hr)) hr = persist->Save(shortcut.c_str(), TRUE);
    }
    if (persist) persist->Release();
    if (link) link->Release();
    CoUninitialize();
    return hr;
}
} // namespace

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) {
    if (!InitInstallerLanguage()) {
        MessageBoxW(nullptr, L"Installer language resources are missing or invalid.", L"FTP Setup", MB_OK | MB_ICONERROR);
        return 1;
    }
    std::wstring local, desktop;
    if (!GetFolder(CSIDL_LOCAL_APPDATA, local) || !GetFolder(CSIDL_DESKTOPDIRECTORY, desktop)) {
        Show(L"error_location", MB_OK | MB_ICONERROR); return 1;
    }
    std::wstring directory = local + L"\\Programs\\FTP";
    std::wstring target = directory + L"\\FTP.exe";
    std::wstring shortcut = desktop + L"\\FTP.lnk";
    DWORD attr = GetFileAttributesW(target.c_str());
    bool exists = attr != INVALID_FILE_ATTRIBUTES;
    if (exists && (attr & FILE_ATTRIBUTE_DIRECTORY)) {
        Show(L"error_file", MB_OK | MB_ICONERROR, target, HexCode(ERROR_DIRECTORY)); return 1;
    }
    if (!exists) {
        DWORD e = GetLastError();
        if (e != ERROR_FILE_NOT_FOUND && e != ERROR_PATH_NOT_FOUND) {
            Show(L"error_file", MB_OK | MB_ICONERROR, target, HexCode(e)); return 1;
        }
    }
    Version oldVersion;
    bool knownVersion = exists && ReadExeVersion(target, oldVersion);
    int comparison = knownVersion ? CompareVersion(PackageVersion(), oldVersion) : 0;
    const wchar_t* prompt = !exists ? L"confirm" : !knownVersion ? L"confirm_unknown" :
        comparison > 0 ? L"confirm_update" : comparison < 0 ? L"confirm_downgrade" : L"confirm_reinstall";
    UINT promptFlags = MB_YESNO | (exists && (!knownVersion || comparison < 0) ? MB_ICONWARNING : MB_ICONQUESTION)
        | (exists ? MB_DEFBUTTON2 : MB_DEFBUTTON1);
    if (Show(prompt, promptFlags, directory, L"", knownVersion ? VersionText(oldVersion) : L"") != IDYES) return 0;

    ResourceData app;
    if (!ReadResource(RES_APP, app) || app.size < 2 || app.bytes[0] != 'M' || app.bytes[1] != 'Z') {
        Show(L"error_resource", MB_OK | MB_ICONERROR); return 1;
    }
    int result = SHCreateDirectoryExW(nullptr, directory.c_str(), nullptr);
    if (result != ERROR_SUCCESS && !IsDirectory(directory)) {
        Show(L"error_directory", MB_OK | MB_ICONERROR, directory, HexCode(result)); return 1;
    }
    DWORD error = ERROR_SUCCESS;
    InstallResult installed = InstallExe(directory, target, app, exists, knownVersion, oldVersion, error);
    if (installed != InstallResult::Ok) {
        const wchar_t* key = installed == InstallResult::Running ? L"error_running" :
            installed == InstallResult::VersionMismatch ? L"error_version" :
            installed == InstallResult::Changed ? L"error_changed" : L"error_file";
        Show(key, MB_OK | MB_ICONERROR, target, HexCode(error)); return 1;
    }
    HRESULT hr = CreateShortcut(target, directory, shortcut);
    if (FAILED(hr)) {
        Show(L"error_shortcut", MB_OK | MB_ICONWARNING, target, HexCode(static_cast<unsigned long>(hr))); return 2;
    }
    const wchar_t* success = !exists ? L"installed" : !knownVersion ? L"reinstalled" :
        comparison > 0 ? L"updated" : comparison < 0 ? L"downgraded" : L"reinstalled";
    Show(success, MB_OK | MB_ICONINFORMATION, directory);
    return 0;
}
