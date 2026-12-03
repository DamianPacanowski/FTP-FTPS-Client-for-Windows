#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#include <tchar.h>
#include <strsafe.h>
#include <string>
#include <sstream>
#include <vector>
#include <fstream>
#include <map>
#include <algorithm>
#include <cstdlib>
#include <initializer_list>
#include <array>
#include "ftp_version.h"

LRESULT CALLBACK WindowProcedure(HWND, UINT, WPARAM, LPARAM);

HWND hProfile, hSaveProfile, hDeleteProfile;
HWND hHost, hPort, hProtocol, hLogin, hPassword;
HWND hLocalList, hRemoteList, hLog;
HWND hConnect, hDisconnect, hUpload, hDownload;
HWND hLogLabel;
HWND hLocalTitle, hRemoteTitle;
HWND hConnectionLabel, hHostLabel, hPortLabel, hLoginLabel, hPasswordLabel;
HWND hLanguageLabel, hLanguage;

using Text = std::basic_string<TCHAR>;

// Internal file kinds; never compare translated text.
enum FileKind { KIND_FILE = 1, KIND_FOLDER = 2, KIND_EXTENSION = 3 };

FileKind GetItemKind(HWND list, int index)
{
    LVITEM item = {};
    item.mask = LVIF_PARAM;
    item.iItem = index;
    return ListView_GetItem(list, &item) ? static_cast<FileKind>(item.lParam) : KIND_FILE;
}

void SetListText(HWND list, int row, int column, const TCHAR* text)
{
    ListView_SetItemText(list, row, column, const_cast<LPTSTR>(text));
}

struct DisplayData { Text size; Text day; Text month; Text yearOrTime; Text clock; bool remote = false; bool validDate = false; };
std::vector<DisplayData> localDisplay, remoteDisplay;
const char* const MonthKeys[] = {"month.jan","month.feb","month.mar","month.apr","month.may","month.jun","month.jul","month.aug","month.sep","month.oct","month.nov","month.dec"};
const char* const MonthNames[] = {"Jan","Feb","Mar","Apr","May","Jun","Jul","Aug","Sep","Oct","Nov","Dec"};

void ApplyLanguage(HWND hwnd);
void ResizeControls(HWND hwnd);

struct FtpProfile {
    std::basic_string<TCHAR> name;
    std::basic_string<TCHAR> host;
    std::basic_string<TCHAR> port;
    int protocol; // 0 = FTP, 1 = FTPS
    std::basic_string<TCHAR> user;
    std::basic_string<TCHAR> pass;
    Text localPath; // Last local directory for this saved connection profile.
};

std::vector<FtpProfile> profiles;
bool isConnected = false;
int connectedProfileIndex = -1; // Set only after successful connection.
bool profilesWritable = true; // Do not overwrite an unreadable or malformed profile file.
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


// ==========================================
// EXTERNAL LANGUAGE FILES (UTF-8, key=value)
// ==========================================
using LanguageMap = std::map<std::string, Text>;
struct LanguageFile { Text filename; Text label; Text code; };
std::vector<LanguageFile> languageFiles;
LanguageMap activeLanguage;
const char* const RequiredLanguageKeys[] = {
    "column.date",
    "column.name",
    "column.size",
    "column.type",
    "curl.error.access",
    "curl.error.connect",
    "curl.error.dns",
    "curl.error.io",
    "curl.error.network",
    "curl.error.not_found",
    "curl.error.other",
    "curl.error.partial",
    "curl.error.timeout",
    "curl.error.tls",
    "default.file",
    "default.folder",
    "default.host",
    "default.port",
    "dialog.confirm_delete",
    "dialog.confirm_local",
    "dialog.confirm_remote",
    "dialog.new_file",
    "dialog.new_file_prompt",
    "dialog.new_folder",
    "dialog.new_folder_prompt",
    "dialog.overwrite",
    "dialog.overwrite_title",
    "dialog.remote_folder",
    "dialog.remote_folder_prompt",
    "edit.copy",
    "edit.cut",
    "edit.delete",
    "edit.paste",
    "edit.select_all",
    "edit.undo",
    "format.local_date",
    "format.remote_date",
    "format.size",
    "language.name",
    "log.already_connected",
    "log.connect_failed",
    "log.connect_first",
    "log.connect_ftp",
    "log.connect_ftps",
    "log.connected",
    "log.create_file_failed",
    "log.curl_failed",
    "log.disconnected",
    "log.download_failed",
    "log.download_folder",
    "log.download_ok",
    "log.downloading",
    "log.invalid_connection",
    "log.invalid_name",
    "log.lang_missing",
    "log.lang_save_failed",
    "log.language_changed",
    "log.local_delete_failed",
    "log.local_deleted",
    "log.local_file_created",
    "log.local_folder_created",
    "log.local_folder_failed",
    "log.move_failed",
    "log.open_failed",
    "log.opened",
    "log.profile_deleted",
    "log.profile_host",
    "log.profile_saved",
    "log.profile_select",
    "log.profile_write_failed",
    "log.profile_local_unavailable",
    "log.ready",
    "log.remote_delete_failed",
    "log.remote_deleted",
    "log.remote_folder_created",
    "log.remote_folder_failed",
    "log.select_download",
    "log.select_local_delete",
    "log.select_remote_delete",
    "log.select_upload",
    "log.temp_failed",
    "log.upload_failed",
    "log.upload_folder",
    "log.upload_ok",
    "log.uploading",
    "menu.delete",
    "menu.new_file",
    "menu.new_folder",
    "menu.open",
    "menu.remote_delete",
    "menu.remote_folder",
    "month.apr",
    "month.aug",
    "month.dec",
    "month.feb",
    "month.jan",
    "month.jul",
    "month.jun",
    "month.mar",
    "month.may",
    "month.nov",
    "month.oct",
    "month.sep",
    "protocol.ftp",
    "protocol.ftps",
    "system.close",
    "system.maximize",
    "system.minimize",
    "system.move",
    "system.restore",
    "system.size",
    "type.file",
    "type.folder",
    "type.parent",
    "ui.cancel",
    "ui.connect",
    "ui.connection",
    "ui.console",
    "ui.delete",
    "ui.disconnect",
    "ui.download",
    "ui.host",
    "ui.language",
    "ui.local",
    "ui.local_path",
    "ui.login",
    "ui.no",
    "ui.ok",
    "ui.password",
    "ui.port",
    "ui.remote",
    "ui.remote_path",
    "ui.save",
    "ui.upload",
    "ui.yes",
    "window.title",
    "language.code",
    "language.version",
    "language.schema",
    "window.version_title",
    "log.lang_created",
    "log.lang_updated",
    "log.lang_restored",
    "log.lang_builtin_fallback",
    "log.lang_incompatible",
    "log.lang_resource_missing",
};
const size_t RequiredLanguageKeyCount = sizeof(RequiredLanguageKeys)/sizeof(RequiredLanguageKeys[0]);
Text activeLanguageFile;

Text AppDirectory()
{
    TCHAR path[MAX_PATH] = {};
    DWORD n = GetModuleFileName(NULL, path, MAX_PATH);
    if (!n || n >= MAX_PATH) return _T(".\\");
    TCHAR* slash = _tcsrchr(path, _T('\\'));
    if (slash) *(slash + 1) = 0;
    return path;
}

Text FromBytes(const std::string& input)
{
    if (input.empty()) return Text();
    UINT cp = CP_UTF8;
    DWORD flags = MB_ERR_INVALID_CHARS;
    int n = MultiByteToWideChar(cp, flags, input.data(), static_cast<int>(input.size()), NULL, 0);
    if (!n) { cp = CP_ACP; flags = 0; n = MultiByteToWideChar(cp, flags, input.data(), static_cast<int>(input.size()), NULL, 0); }
    if (!n) return Text();
    std::wstring wide(n, L'\0');
    if (!MultiByteToWideChar(cp, flags, input.data(), static_cast<int>(input.size()), &wide[0], n)) return Text();
#ifdef UNICODE
    return wide;
#else
    int count = WideCharToMultiByte(CP_ACP, 0, wide.data(), n, NULL, 0, NULL, NULL);
    if (!count) return Text();
    Text result(count, '\0');
    WideCharToMultiByte(CP_ACP, 0, wide.data(), n, &result[0], count, NULL, NULL);
    return result;
#endif
}

std::string ToUtf8(const Text& input)
{
    if (input.empty()) return std::string();
#ifdef UNICODE
    const std::wstring& wide = input;
#else
    int n = MultiByteToWideChar(CP_ACP, 0, input.data(), static_cast<int>(input.size()), NULL, 0);
    if (!n) return std::string();
    std::wstring wide(n, L'\0');
    MultiByteToWideChar(CP_ACP, 0, input.data(), static_cast<int>(input.size()), &wide[0], n);
#endif
    int count = WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), NULL, 0, NULL, NULL);
    if (!count) return std::string();
    std::string result(count, '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), &result[0], count, NULL, NULL);
    return result;
}

bool ReadLanguageBytes(const Text& path, std::string& bytes)
{
    HANDLE file = CreateFile(path.c_str(), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) return false;
    DWORD size = GetFileSize(file, NULL), got = 0;
    if (size > 1024 * 1024) { CloseHandle(file); return false; }
    if (!size) { CloseHandle(file); bytes.clear(); return true; }
    bytes.assign(size, '\0');
    BOOL ok = ReadFile(file, &bytes[0], size, &got, NULL);
    CloseHandle(file);
    return ok && got == size;
}

bool ParseLanguageBytes(std::string bytes, LanguageMap& parsed)
{
    if (bytes.empty() || bytes.size() > 1024 * 1024 || bytes.find('\0') != std::string::npos) return false;
    if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes.data(), static_cast<int>(bytes.size()), NULL, 0)) return false;
    if (bytes.compare(0, 3, "\xEF\xBB\xBF") == 0) bytes.erase(0, 3);
    std::istringstream input(bytes);
    parsed.clear();
    std::string line;
    while (std::getline(input, line))
    {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#' || line[0] == ';') continue;
        size_t pos = line.find('=');
        if (pos == std::string::npos || pos == 0) continue;
        std::string value = line.substr(pos + 1);
        std::string decoded;
        for (size_t i = 0; i < value.size(); ++i)
        {
            if (value[i] == '\\' && i + 1 < value.size())
            {
                if (value[i+1] == 'n') { decoded += '\n'; ++i; continue; }
                if (value[i+1] == 'r') { decoded += '\r'; ++i; continue; }
                if (value[i+1] == '\\') { decoded += '\\'; ++i; continue; }
            }
            decoded += value[i];
        }
        if (!parsed.emplace(line.substr(0, pos), FromBytes(decoded)).second) return false;
    }
    return true;
}

bool ValidateLanguage(const LanguageMap& parsed)
{
    for (size_t i = 0; i < RequiredLanguageKeyCount; ++i)
    {
        auto it = parsed.find(RequiredLanguageKeys[i]);
        if (it == parsed.end() || it->second.empty()) return false;
    }
    // A translated template must retain its data placeholders.
    struct FormatRequirement { const char* key; const TCHAR* slots; };
    const FormatRequirement templates[] = {
        {"log.profile_saved", _T("0")},
        {"log.profile_deleted", _T("0")},
        {"log.profile_local_unavailable", _T("0")},
        {"log.opened", _T("0")},
        {"log.local_file_created", _T("0")},
        {"log.local_folder_created", _T("0")},
        {"dialog.confirm_local", _T("0")},
        {"log.local_deleted", _T("0")},
        {"log.remote_folder_created", _T("0")},
        {"dialog.confirm_remote", _T("0")},
        {"log.remote_deleted", _T("0")},
        {"dialog.overwrite", _T("0")},
        {"ui.local_path", _T("0")},
        {"ui.remote_path", _T("0")},
        {"format.size", _T("0")},
        {"format.local_date", _T("0123")},
        {"format.remote_date", _T("012")},
        {"window.version_title", _T("01")},
        {"log.lang_created", _T("0")},
        {"log.lang_updated", _T("0")},
        {"log.lang_restored", _T("0")},
        {"log.lang_builtin_fallback", _T("0")},
        {"log.lang_incompatible", _T("0")},
        {"log.lang_resource_missing", _T("0")},
        {"curl.error.other", _T("0")},
        {"curl.error.dns", _T("0")},
        {"curl.error.connect", _T("0")},
        {"curl.error.access", _T("0")},
        {"curl.error.partial", _T("0")},
        {"curl.error.io", _T("0")},
        {"curl.error.timeout", _T("0")},
        {"curl.error.tls", _T("0")},
        {"curl.error.network", _T("0")},
        {"curl.error.not_found", _T("0")},
    };
    for (const auto& requirement : templates)
    {
        const Text& value = parsed.at(requirement.key);
        for (const TCHAR* digit = requirement.slots; *digit; ++digit)
        {
            Text token; token += _T('{'); token += *digit; token += _T('}');
            if (value.find(token) == Text::npos) return false;
        }
        for (size_t i = 0; i + 2 < value.size(); ++i)
            if (value[i] == _T('{') && value[i+1] >= _T('0') && value[i+1] <= _T('9') && value[i+2] == _T('}') &&
                !_tcschr(requirement.slots, value[i+1])) return false;
    }
    return true;
}

// Built-in files are raw UTF-8 bytes compiled by windres into RCDATA.
using Version = std::array<unsigned int, 3>;
struct BuiltinLanguage { LanguageMap strings; bool preferBuiltin = false; };
struct LanguageFilenameLess {
    bool operator()(const Text& a, const Text& b) const { return _tcsicmp(a.c_str(), b.c_str()) < 0; }
};
std::map<Text, BuiltinLanguage, LanguageFilenameLess> builtinLanguages;
struct StartupNotice { const char* key; Text filename; };
std::vector<StartupNotice> startupNotices;

bool ParseVersion(const Text& text, Version& version)
{
    Version parsed = {{0, 0, 0}};
    size_t pos = 0;
    for (size_t part = 0; part < parsed.size(); ++part)
    {
        if (pos >= text.size() || text[pos] < _T('0') || text[pos] > _T('9')) return false;
        unsigned int value = 0;
        while (pos < text.size() && text[pos] >= _T('0') && text[pos] <= _T('9'))
        {
            value = value * 10 + static_cast<unsigned int>(text[pos++] - _T('0'));
            if (value > 65535) return false;
        }
        parsed[part] = value;
        if (part != 2 && (pos >= text.size() || text[pos++] != _T('.'))) return false;
    }
    if (pos != text.size()) return false;
    version = parsed;
    return true;
}

Text LanguageValue(const LanguageMap& lang, const char* key)
{
    auto found = lang.find(key);
    return found == lang.end() ? Text() : found->second;
}

bool CompatibleLanguage(const LanguageMap& lang)
{
    Version version;
    return ValidateLanguage(lang) &&
        LanguageValue(lang, "language.schema") == FromBytes(FTP_LANGUAGE_SCHEMA_STRING) &&
        ParseVersion(LanguageValue(lang, "language.version"), version);
}

// Resource identifiers are unquoted FTP_LANG_<tag>, with '-' encoded as '_'.
// windres may uppercase identifiers, so normalize ASCII case after enumeration.
std::wstring NormalizeLanguageCode(std::wstring tag)
{
    for (wchar_t& ch : tag)
    {
        if (ch >= L'A' && ch <= L'Z') ch += L'a' - L'A';
        if (ch == L'_') ch = L'-';
    }
    return tag;
}

bool ValidLanguageCode(const std::wstring& tag)
{
    if (tag.empty() || tag.size() > 63) return false;
    size_t segment = 0;
    bool first = true;
    for (wchar_t c : tag)
    {
        if (c == L'-')
        {
            if (!segment || (first && segment < 2)) return false;
            segment = 0; first = false; continue;
        }
        bool letter = (c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z');
        if (!letter && (first || c < L'0' || c > L'9')) return false;
        if (++segment > 8) return false;
    }
    return segment && (!first || segment >= 2);
}

Text LanguageCodeText(const std::wstring& code)
{
    // Language tags use ASCII only, including in an ANSI build.
    return Text(code.begin(), code.end());
}

bool SameLanguageCode(const Text& a, const Text& b)
{
    return _tcsicmp(a.c_str(), b.c_str()) == 0;
}

struct BuiltinLanguageSpec { std::wstring resource; Text filename; Text code; };
BOOL CALLBACK CollectLanguageResource(HMODULE, LPCWSTR, LPWSTR name, LONG_PTR parameter)
{
    if (IS_INTRESOURCE(name) || _wcsnicmp(name, L"FTP_LANG_", 9) != 0) return TRUE;
    std::wstring code = NormalizeLanguageCode(std::wstring(name + 9));
    if (!ValidLanguageCode(code)) return TRUE;
    auto* files = reinterpret_cast<std::vector<BuiltinLanguageSpec>*>(parameter);
    Text tag = LanguageCodeText(code);
    files->push_back({name, tag + _T(".lang"), tag});
    return TRUE;
}

bool ReadBuiltinBytes(const std::wstring& resource, std::string& bytes)
{
    HMODULE module = GetModuleHandleW(NULL);
    HRSRC res = FindResourceW(module, resource.c_str(), MAKEINTRESOURCEW(10)); // RT_RCDATA
    if (!res) return false;
    DWORD size = SizeofResource(module, res);
    if (!size || size > 1024 * 1024) return false;
    HGLOBAL loaded = LoadResource(module, res);
    const char* data = loaded ? static_cast<const char*>(LockResource(loaded)) : NULL;
    if (!data) return false;
    bytes.assign(data, size);
    return true;
}

std::wstring WindowsDisplayLanguage()
{
    ULONG count = 0, size = 0;
    if (GetUserPreferredUILanguages(MUI_LANGUAGE_NAME, &count, NULL, &size) && size > 1)
    {
        std::vector<wchar_t> buffer(size, L'\0');
        if (GetUserPreferredUILanguages(MUI_LANGUAGE_NAME, &count, buffer.data(), &size) && count && buffer[0])
            return buffer.data();
    }
    wchar_t locale[LOCALE_NAME_MAX_LENGTH] = {};
    if (LCIDToLocaleName(MAKELCID(GetUserDefaultUILanguage(), SORT_DEFAULT), locale, LOCALE_NAME_MAX_LENGTH, 0) > 0)
        return locale;
    return L"";
}

std::vector<std::wstring> LanguageCandidates(std::wstring tag)
{
    std::vector<std::wstring> result;
    tag = NormalizeLanguageCode(tag);
    while (ValidLanguageCode(tag))
    {
        result.push_back(tag);
        size_t split = tag.rfind(L'-');
        if (split == std::wstring::npos) break;
        tag.resize(split);
    }
    if (std::find(result.begin(), result.end(), L"en") == result.end()) result.push_back(L"en");
    return result;
}

// Keep every existing backup. Never replace a file if its backup fails.
bool BackupLanguage(const Text& path)
{
    for (unsigned int i = 0; i < 1000; ++i)
    {
        Text backup = path + _T(".bak");
        if (i) backup += _T(".") + FromBytes(std::to_string(i));
        if (CopyFile(path.c_str(), backup.c_str(), TRUE)) return true;
        DWORD error = GetLastError();
        if (error != ERROR_FILE_EXISTS && error != ERROR_ALREADY_EXISTS) return false;
    }
    return false;
}

// Write in the destination directory, then rename only after a complete write.
bool InstallLanguageBytes(const Text& directory, const Text& path, const std::string& bytes, bool replace)
{
    TCHAR temp[MAX_PATH] = {};
    if (!GetTempFileName(directory.c_str(), _T("lng"), 0, temp)) return false;
    HANDLE file = CreateFile(temp, GENERIC_WRITE, 0, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    bool ok = false;
    if (file != INVALID_HANDLE_VALUE)
    {
        DWORD written = 0;
        DWORD size = static_cast<DWORD>(bytes.size());
        ok = WriteFile(file, bytes.data(), size, &written, NULL) && written == size && FlushFileBuffers(file);
        if (!CloseHandle(file)) ok = false;
    }
    if (ok)
    {
        DWORD flags = MOVEFILE_WRITE_THROUGH | (replace ? MOVEFILE_REPLACE_EXISTING : 0);
        ok = MoveFileEx(temp, path.c_str(), flags) != FALSE;
    }
    if (!ok) DeleteFile(temp);
    return ok;
}

void PrepareBuiltinLanguages()
{
    Text directory = AppDirectory() + _T("languages");
    // If creation is denied, loading directly from RCDATA remains possible.
    CreateDirectory(directory.c_str(), NULL);
    DWORD directoryAttrs = GetFileAttributes(directory.c_str());
    bool writableDirectory = directoryAttrs != INVALID_FILE_ATTRIBUTES &&
        (directoryAttrs & FILE_ATTRIBUTE_DIRECTORY) && !(directoryAttrs & FILE_ATTRIBUTE_REPARSE_POINT);
    std::vector<BuiltinLanguageSpec> files;
    EnumResourceNamesW(GetModuleHandleW(NULL), MAKEINTRESOURCEW(10),
        CollectLanguageResource, reinterpret_cast<LONG_PTR>(&files));
    for (const auto& spec : files)
    {
        std::string bytes;
        LanguageMap embedded;
        if (!ReadBuiltinBytes(spec.resource, bytes) || !ParseLanguageBytes(bytes, embedded) ||
            !CompatibleLanguage(embedded) || !SameLanguageCode(LanguageValue(embedded, "language.code"), spec.code))
        {
            startupNotices.push_back({"log.lang_resource_missing", spec.filename});
            continue;
        }
        BuiltinLanguage& builtin = builtinLanguages[spec.filename];
        builtin.strings.swap(embedded);
        Version internalVersion;
        ParseVersion(LanguageValue(builtin.strings, "language.version"), internalVersion);
        Text path = directory + _T("\\") + spec.filename;
        DWORD attrs = GetFileAttributes(path.c_str());
        if (attrs == INVALID_FILE_ATTRIBUTES)
        {
            DWORD error = GetLastError();
            if (writableDirectory && (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND) &&
                InstallLanguageBytes(directory, path, bytes, false))
                startupNotices.push_back({"log.lang_created", spec.filename});
            else
            {
                builtin.preferBuiltin = true;
                startupNotices.push_back({"log.lang_builtin_fallback", spec.filename});
            }
            continue;
        }
        // Never replace a directory, symlink or other reparse point.
        if (attrs & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT))
        {
            builtin.preferBuiltin = true;
            startupNotices.push_back({"log.lang_builtin_fallback", spec.filename});
            continue;
        }
        std::string externalBytes;
        LanguageMap external;
        if (!ReadLanguageBytes(path, externalBytes))
        {
            builtin.preferBuiltin = true;
            startupNotices.push_back({"log.lang_builtin_fallback", spec.filename});
            continue;
        }
        bool parsed = ParseLanguageBytes(externalBytes, external);
        Version externalVersion = {{0, 0, 0}};
        bool versioned = parsed && ParseVersion(LanguageValue(external, "language.version"), externalVersion);
        bool valid = parsed && CompatibleLanguage(external) && SameLanguageCode(LanguageValue(external, "language.code"), spec.code);
        if (valid && externalVersion >= internalVersion) continue;
        // An explicitly different schema or a newer incompatible file might be
        // from a future application version. Preserve it; use the built-in copy.
        Text schema = parsed ? LanguageValue(external, "language.schema") : Text();
        if ((versioned && externalVersion > internalVersion) ||
            (!schema.empty() && schema != FromBytes(FTP_LANGUAGE_SCHEMA_STRING)))
        {
            builtin.preferBuiltin = true;
            startupNotices.push_back({"log.lang_incompatible", spec.filename});
            continue;
        }
        if (writableDirectory && BackupLanguage(path) && InstallLanguageBytes(directory, path, bytes, true))
            startupNotices.push_back({valid ? "log.lang_updated" : "log.lang_restored", spec.filename});
        else
        {
            builtin.preferBuiltin = true;
            startupNotices.push_back({"log.lang_builtin_fallback", spec.filename});
        }
    }
}

bool ReadLanguageFile(const Text& filename, LanguageMap& result)
{
    auto builtin = builtinLanguages.find(filename);
    if (builtin == builtinLanguages.end() || !builtin->second.preferBuiltin)
    {
        std::string bytes;
        LanguageMap parsed;
        if (ReadLanguageBytes(AppDirectory() + _T("languages\\") + filename, bytes) &&
            ParseLanguageBytes(bytes, parsed) && CompatibleLanguage(parsed) &&
            (builtin == builtinLanguages.end() || SameLanguageCode(LanguageValue(parsed, "language.code"), LanguageValue(builtin->second.strings, "language.code"))))
        {
            result.swap(parsed);
            return true;
        }
    }
    if (builtin != builtinLanguages.end())
    {
        result = builtin->second.strings;
        return true;
    }
    return false;
}

const TCHAR* Tr(const char* key)
{
    auto found = activeLanguage.find(key);
    // All keys are validated before a language is activated.
    return found == activeLanguage.end() ? _T("") : found->second.c_str();
}

Text Format(const char* key, std::initializer_list<Text> values)
{
    Text pattern = Tr(key), result;
    std::vector<Text> args(values);
    for (size_t i = 0; i < pattern.size(); ++i)
    {
        if (pattern[i] == _T('{') && i + 2 < pattern.size() &&
            pattern[i+1] >= _T('0') && pattern[i+1] <= _T('9') && pattern[i+2] == _T('}'))
        {
            size_t index = static_cast<size_t>(pattern[i+1] - _T('0'));
            if (index < args.size()) { result += args[index]; i += 2; continue; }
        }
        result += pattern[i];
    }
    return result;
}

void RenderFileData(HWND list, int row, const DisplayData& data)
{
    SetListText(list, row, 1, data.size.empty() ? _T("") : Format("format.size", {data.size}).c_str());
    Text date;
    if (data.validDate)
    {
        if (data.remote)
        {
            Text month = data.month;
            for (int i = 0; i < 12; ++i)
                if (month == FromBytes(MonthNames[i])) { month = Tr(MonthKeys[i]); break; }
            date = Format("format.remote_date", {data.day, month, data.yearOrTime});
        }
        else date = Format("format.local_date", {data.day, data.month, data.yearOrTime, data.clock});
    }
    SetListText(list, row, 3, date.c_str());
}

bool SelectStartupLanguage(const Text& saved, const std::wstring& windowsTag)
{
    // A previous explicit choice overrides the Windows UI language.
    for (const auto& lang : languageFiles)
        if (SameLanguageCode(lang.filename, saved) && ReadLanguageFile(lang.filename, activeLanguage))
        { activeLanguageFile = lang.filename; return true; }
    // Exact tag, progressively more general tags, then English. Prefer a
    // matching filename over a custom-named file with the same language.code.
    for (const auto& candidate : LanguageCandidates(windowsTag))
    {
        Text code = LanguageCodeText(candidate);
        Text filename = code + _T(".lang");
        for (const auto& lang : languageFiles)
            if (SameLanguageCode(lang.code, code) && SameLanguageCode(lang.filename, filename) && ReadLanguageFile(lang.filename, activeLanguage))
            { activeLanguageFile = lang.filename; return true; }
        for (const auto& lang : languageFiles)
            if (SameLanguageCode(lang.code, code) && ReadLanguageFile(lang.filename, activeLanguage))
            { activeLanguageFile = lang.filename; return true; }
    }
    // No suitable translation and no valid English: report startup failure.
    return false;
}

bool InitLanguages()
{
    PrepareBuiltinLanguages();
    Text pattern = AppDirectory() + _T("languages\\*.lang");
    WIN32_FIND_DATA fd = {};
    HANDLE find = FindFirstFile(pattern.c_str(), &fd);
    if (find != INVALID_HANDLE_VALUE)
    {
        do {
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
            if (builtinLanguages.count(fd.cFileName)) continue;
            LanguageMap lang;
            if (ReadLanguageFile(fd.cFileName, lang))
                languageFiles.push_back({fd.cFileName, lang["language.name"], lang["language.code"]});
        } while (FindNextFile(find, &fd));
        FindClose(find);
    }
    for (const auto& builtin : builtinLanguages)
    {
        LanguageMap lang;
        if (ReadLanguageFile(builtin.first, lang))
            languageFiles.push_back({builtin.first, lang["language.name"], lang["language.code"]});
    }
    if (languageFiles.empty()) return false;
    std::sort(languageFiles.begin(), languageFiles.end(), [](const LanguageFile& a, const LanguageFile& b) { return a.filename < b.filename; });
    TCHAR saved[MAX_PATH] = {};
    GetPrivateProfileString(_T("Interface"), _T("Language"), _T(""), saved, MAX_PATH, (AppDirectory() + _T("settings.ini")).c_str());
    return SelectStartupLanguage(saved, WindowsDisplayLanguage());
}

void FillLanguageCombo()
{
    SendMessage(hLanguage, CB_RESETCONTENT, 0, 0);
    for (size_t i = 0; i < languageFiles.size(); ++i)
    {
        LRESULT index = SendMessage(hLanguage, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(languageFiles[i].label.c_str()));
        if (index >= 0)
        {
            SendMessage(hLanguage, CB_SETITEMDATA, index, static_cast<LPARAM>(i));
            if (languageFiles[i].filename == activeLanguageFile) SendMessage(hLanguage, CB_SETCURSEL, index, 0);
        }
    }
}

void UpdatePanelTitles()
{
    if (hLocalTitle) SetWindowText(hLocalTitle, Format("ui.local_path", {currentLocalPath}).c_str());
    if (hRemoteTitle) SetWindowText(hRemoteTitle, isConnected ? Format("ui.remote_path", {currentRemotePath}).c_str() : Tr("ui.remote"));
}

struct LogEntry { std::string key; Text value; };
std::vector<LogEntry> logEntries;

void RenderLog()
{
    if (!hLog) return;
    Text text;
    for (const auto& entry : logEntries)
        text += Format(entry.key.c_str(), {entry.value}) + _T("\r\n");
    SetWindowText(hLog, text.c_str());
    int end = GetWindowTextLength(hLog);
    SendMessage(hLog, EM_SETSEL, end, end);
    SendMessage(hLog, EM_SCROLLCARET, 0, 0);
}

void AddLog(const char* key, const Text& value = Text())
{
    logEntries.push_back({key, value});
    RenderLog();
}

// ==========================================
// OKIENKO DIALOGOWE DO WPISANIA NAZWY
// ==========================================

void ApplySystemMenu(HWND hwnd)
{
    HMENU menu = GetSystemMenu(hwnd, FALSE);
    if (!menu) return;
    struct Item { UINT id; const char* key; };
    const Item items[] = {{SC_RESTORE,"system.restore"},{SC_MOVE,"system.move"},{SC_SIZE,"system.size"},
                          {SC_MINIMIZE,"system.minimize"},{SC_MAXIMIZE,"system.maximize"},{SC_CLOSE,"system.close"}};
    for (const auto& item : items)
    {
        MENUITEMINFO info = {}; info.cbSize = sizeof(info); info.fMask = MIIM_STRING;
        info.dwTypeData = const_cast<LPTSTR>(Tr(item.key));
        SetMenuItemInfo(menu, item.id, FALSE, &info);
    }
    DrawMenuBar(hwnd);
}

LRESULT CALLBACK LocalizedEditProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam, UINT_PTR id, DWORD_PTR)
{
    if (msg == WM_NCDESTROY) { RemoveWindowSubclass(hwnd, LocalizedEditProc, id); }
    if (msg != WM_CONTEXTMENU) return DefSubclassProc(hwnd, msg, wParam, lParam);
    DWORD start = 0, end = 0; SendMessage(hwnd, EM_GETSEL, (WPARAM)&start, (LPARAM)&end);
    LONG_PTR style = GetWindowLongPtr(hwnd, GWL_STYLE);
    bool editable = !(style & ES_READONLY), password = (style & ES_PASSWORD) != 0, selection = end > start;
    HMENU menu = CreatePopupMenu(); if (!menu) return 0;
    auto add = [&](UINT cmd, const char* key, bool enabled) { AppendMenu(menu, MF_STRING | (enabled ? MF_ENABLED : MF_GRAYED), cmd, Tr(key)); };
    add(1, "edit.undo", editable && SendMessage(hwnd, EM_CANUNDO, 0, 0));
    AppendMenu(menu, MF_SEPARATOR, 0, NULL);
    add(2, "edit.cut", editable && selection && !password);
    add(3, "edit.copy", selection && !password);
    add(4, "edit.paste", editable && (IsClipboardFormatAvailable(CF_UNICODETEXT) || IsClipboardFormatAvailable(CF_TEXT)));
    add(5, "edit.delete", editable && selection);
    AppendMenu(menu, MF_SEPARATOR, 0, NULL);
    add(6, "edit.select_all", GetWindowTextLength(hwnd) > 0);
    POINT p = {static_cast<short>(LOWORD(lParam)), static_cast<short>(HIWORD(lParam))};
    if (p.x == -1 && p.y == -1) { p.x = 4; p.y = 4; ClientToScreen(hwnd, &p); }
    UINT cmd = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, p.x, p.y, 0, hwnd, NULL);
    DestroyMenu(menu);
    switch (cmd)
    {
        case 1: SendMessage(hwnd, EM_UNDO, 0, 0); break;
        case 2: SendMessage(hwnd, WM_CUT, 0, 0); break;
        case 3: SendMessage(hwnd, WM_COPY, 0, 0); break;
        case 4: SendMessage(hwnd, WM_PASTE, 0, 0); break;
        case 5: SendMessage(hwnd, WM_CLEAR, 0, 0); break;
        case 6: SendMessage(hwnd, EM_SETSEL, 0, -1); break;
    }
    return 0;
}

void LocalizeEdit(HWND edit) { if (edit) SetWindowSubclass(edit, LocalizedEditProc, 1, 0); }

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
            WS_CHILD | WS_VISIBLE | SS_NOPREFIX, 15, 12, 420, 36, hwnd, NULL, NULL, NULL);
        SendMessage(hLbl, WM_SETFONT, (WPARAM)font, TRUE);

        HWND hEdit = CreateWindow(_T("EDIT"), state->result,
            WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL,
            15, 52, 420, 24, hwnd, (HMENU)10, NULL, NULL);
        SendMessage(hEdit, WM_SETFONT, (WPARAM)font, TRUE);
        LocalizeEdit(hEdit);
        ApplySystemMenu(hwnd);

        HWND hOk = CreateWindow(_T("BUTTON"), Tr("ui.ok"),
            WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON,
            235, 88, 95, 26, hwnd, (HMENU)IDOK, NULL, NULL);
        SendMessage(hOk, WM_SETFONT, (WPARAM)font, TRUE);

        HWND hCancel = CreateWindow(_T("BUTTON"), Tr("ui.cancel"),
            WS_CHILD | WS_VISIBLE,
            340, 88, 95, 26, hwnd, (HMENU)IDCANCEL, NULL, NULL);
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
        if (!RegisterClassEx(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) return false;
        registered = true;
    }

    InputBoxState state = {};
    state.prompt = prompt;
    state.accepted = false;
    _tcscpy_s(state.result, outName);

    RECT rcParent;
    GetWindowRect(parent, &rcParent);
    int w = 465, h = 175;
    int x = rcParent.left + (rcParent.right - rcParent.left - w) / 2;
    int y = rcParent.top + (rcParent.bottom - rcParent.top - h) / 2;

    HWND hDlg = CreateWindowEx(
        WS_EX_DLGMODALFRAME, _T("FTPInputBoxClass"), title,
        WS_POPUP | WS_CAPTION | WS_SYSMENU,
        x, y, w, h, parent, NULL, GetModuleHandle(NULL), &state
    );

    if (!hDlg) return false;
    EnableWindow(parent, FALSE);
    ShowWindow(hDlg, SW_SHOW);

    MSG msg = {};
    BOOL messageResult = 1;
    while (IsWindow(hDlg) && (messageResult = GetMessage(&msg, NULL, 0, 0)) > 0)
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

    if (messageResult == 0) PostQuitMessage(static_cast<int>(msg.wParam));
    if (IsWindow(hDlg)) DestroyWindow(hDlg);
    EnableWindow(parent, TRUE);
    SetForegroundWindow(parent);

    if (state.accepted && _tcslen(state.result) > 0)
    {
        _tcscpy_s(outName, maxLen, state.result);
        return true;
    }
    return false;
}

struct ConfirmState { Text title, prompt; };

INT_PTR CALLBACK ConfirmProc(HWND dlg, UINT msg, WPARAM wParam, LPARAM lParam)
{
    if (msg == WM_INITDIALOG)
    {
        const ConfirmState* state = reinterpret_cast<const ConfirmState*>(lParam);
        SetWindowText(dlg, state->title.c_str());
        ApplySystemMenu(dlg);
        RECT r = {}; GetClientRect(dlg, &r);
        HFONT font = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
        HWND label = CreateWindow(_T("STATIC"), state->prompt.c_str(), WS_CHILD | WS_VISIBLE | SS_NOPREFIX,
                                  12, 12, r.right - 24, r.bottom - 60, dlg, NULL, NULL, NULL);
        HWND yes = CreateWindow(_T("BUTTON"), Tr("ui.yes"), WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
                                r.right - 218, r.bottom - 38, 100, 26, dlg, (HMENU)IDYES, NULL, NULL);
        HWND no = CreateWindow(_T("BUTTON"), Tr("ui.no"), WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON,
                               r.right - 112, r.bottom - 38, 100, 26, dlg, (HMENU)IDNO, NULL, NULL);
        for (HWND h : {label, yes, no}) SendMessage(h, WM_SETFONT, (WPARAM)font, TRUE);
        SendMessage(dlg, DM_SETDEFID, IDNO, 0);
        SetFocus(no);
        return FALSE;
    }
    if (msg == WM_COMMAND)
    {
        int id = LOWORD(wParam);
        if (id == IDYES || id == IDNO || id == IDCANCEL || id == IDOK)
        { EndDialog(dlg, id == IDYES ? IDYES : IDNO); return TRUE; }
    }
    if (msg == WM_CLOSE) { EndDialog(dlg, IDNO); return TRUE; }
    return FALSE;
}

bool Confirm(HWND parent, const char* titleKey, const char* promptKey, const Text& value)
{
    // Empty native dialog template, with custom localized controls added at WM_INITDIALOG.
    alignas(DWORD) WORD buffer[32] = {};
    DLGTEMPLATE* t = reinterpret_cast<DLGTEMPLATE*>(buffer);
    t->style = WS_POPUP | WS_CAPTION | WS_SYSMENU | DS_MODALFRAME | DS_CENTER;
    t->cdit = 0; t->x = 0; t->y = 0; t->cx = 300; t->cy = 106;
    ConfirmState state = {Tr(titleKey), Format(promptKey, {value})};
    return DialogBoxIndirectParam(GetModuleHandle(NULL), t, parent, ConfirmProc,
                                  reinterpret_cast<LPARAM>(&state)) == IDYES;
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

// The old six-field format remains readable; field seven is optional.
// A normal Windows directory cannot contain the pipe or newline separators.
void WriteProfileRecord(std::basic_ostream<TCHAR>& file, const FtpProfile& p)
{
    file << p.name << _T("|")
         << p.host << _T("|")
         << p.port << _T("|")
         << p.protocol << _T("|")
         << p.user << _T("|")
         << EncodeHex(p.pass) << _T("|")
         << p.localPath << _T("\n");
}

bool ParseProfileRecord(Text line, FtpProfile& p)
{
    if (!line.empty() && line.back() == _T('\r')) line.pop_back();
    std::vector<Text> parts;
    std::basic_stringstream<TCHAR> ss(line);
    Text item;
    while (std::getline(ss, item, _T('|'))) parts.push_back(item);
    if (!line.empty() && line.back() == _T('|')) parts.push_back(Text());
    if (parts.size() != 6 && parts.size() != 7) return false;
    if (parts[3] != _T("0") && parts[3] != _T("1")) return false;
    if (parts[5].size() % 4 != 0 ||
        parts[5].find_first_not_of(_T("0123456789abcdefABCDEF")) != Text::npos) return false;
    p.name = parts[0];
    p.host = parts[1];
    p.port = parts[2];
    p.protocol = _ttoi(parts[3].c_str());
    p.user = parts[4];
    p.pass = DecodeHex(parts[5]);
    p.localPath = parts.size() == 7 ? parts[6] : Text();
    return true;
}

bool SaveProfilesToFile()
{
    if (!profilesWritable) return false;
    const Text path = GetProfilesFilePath();
    DWORD attrs = GetFileAttributes(path.c_str());
    if (attrs != INVALID_FILE_ATTRIBUTES &&
        (attrs & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT))) return false;
    // Never truncate the original while writing a directory change.
    TCHAR temp[MAX_PATH] = {};
    if (!GetTempFileName(AppDirectory().c_str(), _T("prf"), 0, temp)) return false;
    std::basic_ofstream<TCHAR> file(temp);
    bool ok = file.is_open();
    if (ok)
    {
        for (const auto& p : profiles) WriteProfileRecord(file, p);
        file.close();
        ok = !file.fail();
    }
    if (ok) ok = MoveFileEx(temp, path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != FALSE;
    if (!ok) DeleteFile(temp);
    return ok;
}

void LoadProfilesFromFile()
{
    profiles.clear();
    profilesWritable = true;
    const Text path = GetProfilesFilePath();
    std::basic_ifstream<TCHAR> file(path.c_str());
    if (!file.is_open())
    {
        DWORD attrs = GetFileAttributes(path.c_str());
        DWORD error = attrs == INVALID_FILE_ATTRIBUTES ? GetLastError() : ERROR_SUCCESS;
        profilesWritable = attrs == INVALID_FILE_ATTRIBUTES &&
            (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND);
        if (!profilesWritable) AddLog("log.profile_write_failed");
        return;
    }
    Text line;
    while (std::getline(file, line))
    {
        if (line.empty() || line == _T("\r")) continue;
        FtpProfile p = {};
        if (ParseProfileRecord(line, p)) profiles.push_back(p);
        else profilesWritable = false;
    }
    if (file.bad() || !file.eof()) profilesWritable = false;
    if (!profilesWritable) AddLog("log.profile_write_failed");
    RefreshProfileCombo(profiles.empty() ? -1 : 0);
}

bool SameProfileEndpoint(const FtpProfile& p, const Text& host, const Text& port,
                         int protocol, const Text& user)
{
    return p.host == host && p.port == port && p.protocol == protocol && p.user == user;
}

// Track the selected saved profile only if its endpoint still matches the fields.
// An edited password does not change the identity of the connection.
int FindConnectingProfile(const Text& host, const Text& port, int protocol)
{
    int idx = (int)SendMessage(hProfile, CB_GETCURSEL, 0, 0);
    TCHAR user[128] = {};
    GetWindowText(hLogin, user, 128);
    if (idx < 0 || idx >= (int)profiles.size()) return -1;
    return SameProfileEndpoint(profiles[idx], host, port, protocol, user) ? idx : -1;
}

bool IsUsableProfileLocalPath(const Text& path)
{
    if (path.empty() || path.size() >= MAX_PATH - 2 ||
        path.find_first_of(_T("|\r\n")) != Text::npos) return false;
    // Restore only absolute drive or UNC paths, not relative paths.
    bool drive = path.size() >= 3 && path[1] == _T(':') && path[2] == _T('\\');
    bool unc = path.size() >= 3 && path[0] == _T('\\') && path[1] == _T('\\');
    if (!drive && !unc) return false;
    DWORD attrs = GetFileAttributes(path.c_str());
    return attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY);
}

void RememberConnectedLocalPath()
{
    if (!isConnected || connectedProfileIndex < 0 ||
        connectedProfileIndex >= (int)profiles.size()) return;
    FtpProfile& p = profiles[connectedProfileIndex];
    Text path(currentLocalPath);
    if (p.localPath == path || !IsUsableProfileLocalPath(path)) return;
    Text previous = p.localPath;
    p.localPath = path;
    if (!SaveProfilesToFile())
    {
        p.localPath = previous;
        AddLog("log.profile_write_failed");
    }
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
        AddLog("log.profile_host");
        return;
    }

    if (Text(host).find_first_of(_T("|\r\n")) != Text::npos ||
        Text(port).find_first_of(_T("|\r\n")) != Text::npos ||
        Text(user).find_first_of(_T("|\r\n")) != Text::npos)
    { AddLog("log.invalid_connection"); return; }
    int proto = (int)SendMessage(hProtocol, CB_GETCURSEL, 0, 0);
    std::basic_string<TCHAR> profName = (_tcslen(user) > 0)
        ? (std::basic_string<TCHAR>(user) + _T("@") + host)
        : std::basic_string<TCHAR>(host);

    FtpProfile newProf = { profName, host, port, proto, user, pass,
        IsUsableProfileLocalPath(currentLocalPath) ? Text(currentLocalPath) : Text() };

    int foundIdx = -1;
    for (size_t i = 0; i < profiles.size(); ++i)
    {
        if (profiles[i].name == profName)
        {
            // Saving credentials for an existing endpoint must not reset its folder.
            if (SameProfileEndpoint(profiles[i], host, port, proto, user))
                newProf.localPath = profiles[i].localPath.empty() ? newProf.localPath : profiles[i].localPath;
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

    bool saved = SaveProfilesToFile();
    RefreshProfileCombo(foundIdx);
    if (saved) AddLog("log.profile_saved", profName); else AddLog("log.profile_write_failed");
}

void DeleteSelectedProfile()
{
    int idx = (int)SendMessage(hProfile, CB_GETCURSEL, 0, 0);
    if (idx < 0 || idx >= (int)profiles.size())
    {
        AddLog("log.profile_select");
        return;
    }

    std::basic_string<TCHAR> removedName = profiles[idx].name;
    profiles.erase(profiles.begin() + idx);
    bool saved = SaveProfilesToFile();
    RefreshProfileCombo(profiles.empty() ? -1 : 0);
    ApplySelectedProfile();
    if (saved) AddLog("log.profile_deleted", removedName); else AddLog("log.profile_write_failed");
}

// ==========================================
// URUCHAMIANIE WBUDOWANEGO CURL.EXE W TLE
// ==========================================


Text QuoteArg(const Text& arg)
{
    Text result = _T("\"");
    size_t slashes = 0;
    for (TCHAR c : arg)
    {
        if (c == _T('\\')) { ++slashes; continue; }
        if (c == _T('"')) { result.append(slashes * 2 + 1, _T('\\')); result += c; }
        else { result.append(slashes, _T('\\')); result += c; }
        slashes = 0;
    }
    result.append(slashes * 2, _T('\\'));
    result += _T('"');
    return result;
}

bool RunSystemCurl(const std::basic_string<TCHAR>& args, std::string& output)
{
    output.clear();

    SECURITY_ATTRIBUTES sa = {};
    sa.nLength = sizeof(SECURITY_ATTRIBUTES);
    sa.bInheritHandle = TRUE;

    HANDLE hReadPipe = NULL, hWritePipe = NULL;
    if (!CreatePipe(&hReadPipe, &hWritePipe, &sa, 0))
    { AddLog("log.curl_failed"); return false; }

    SetHandleInformation(hReadPipe, HANDLE_FLAG_INHERIT, 0);

    STARTUPINFO si = {};
    si.cb = sizeof(STARTUPINFO);
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    si.hStdOutput = hWritePipe;
    si.hStdError = hWritePipe;

    PROCESS_INFORMATION pi = {};

    TCHAR systemDir[MAX_PATH] = {};
    UINT length = GetSystemDirectory(systemDir, MAX_PATH);
    if (!length || length >= MAX_PATH) { CloseHandle(hReadPipe); CloseHandle(hWritePipe); AddLog("log.curl_failed"); return false; }
    Text curlPath = Text(systemDir) + _T("\\curl.exe");
    if (GetFileAttributes(curlPath.c_str()) == INVALID_FILE_ATTRIBUTES)
    {
        BOOL wow64 = FALSE;
        TCHAR windowsDir[MAX_PATH] = {};
        if (IsWow64Process(GetCurrentProcess(), &wow64) && wow64 &&
            GetWindowsDirectory(windowsDir, MAX_PATH) > 0)
        {
            Text nativeCurl = Text(windowsDir) + _T("\\Sysnative\\curl.exe");
            if (GetFileAttributes(nativeCurl.c_str()) != INVALID_FILE_ATTRIBUTES) curlPath = nativeCurl;
        }
    }
    HANDLE hInput = CreateFile(_T("NUL"), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hInput == INVALID_HANDLE_VALUE) { CloseHandle(hReadPipe); CloseHandle(hWritePipe); AddLog("log.curl_failed"); return false; }
    si.hStdInput = hInput;
    Text cmdLine = QuoteArg(curlPath) + _T(" -q -s -S --globoff ") + args;
    std::vector<TCHAR> cmdBuf(cmdLine.begin(), cmdLine.end());
    cmdBuf.push_back(_T('\0'));

    BOOL success = CreateProcess(
        curlPath.c_str(), cmdBuf.data(), NULL, NULL, TRUE,
        CREATE_NO_WINDOW, NULL, NULL, &si, &pi
    );

    CloseHandle(hWritePipe);
    CloseHandle(hInput);

    if (!success)
    {
        CloseHandle(hReadPipe);
        AddLog("log.curl_failed");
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

    if (exitCode != 0)
    {
        const char* key = "curl.error.other";
        switch (exitCode)
        {
            case 5: case 6: key = "curl.error.dns"; break;
            case 7: key = "curl.error.connect"; break;
            case 9: case 67: key = "curl.error.access"; break;
            case 18: key = "curl.error.partial"; break;
            case 23: case 26: key = "curl.error.io"; break;
            case 28: key = "curl.error.timeout"; break;
            case 35: case 60: case 77: key = "curl.error.tls"; break;
            case 55: case 56: key = "curl.error.network"; break;
            case 78: key = "curl.error.not_found"; break;
        }
        AddLog(key, FromBytes(std::to_string(exitCode)));
    }
    return exitCode == 0;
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
        args += _T("--ssl-reqd ");

    if (_tcslen(user) > 0)
    {
        args += _T("-u ") + QuoteArg(Text(user) + _T(":") + pass) + _T(" ");
    }

    std::basic_string<TCHAR> cleanPath = remoteSubPath;
    if (cleanPath.empty() || cleanPath[0] != _T('/'))
        cleanPath = _T("/") + cleanPath;

    Text encodedPath;
    const TCHAR hex[] = _T("0123456789ABCDEF");
    for (unsigned char c : ToUtf8(cleanPath))
    {
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
            (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~' || c == '/')
            encodedPath += static_cast<TCHAR>(c);
        else { encodedPath += _T('%'); encodedPath += hex[c >> 4]; encodedPath += hex[c & 15]; }
    }

    std::basic_string<TCHAR> scheme = (_tcscmp(port, _T("990")) == 0 && protoIdx == 1)
        ? _T("ftps://") : _T("ftp://");

    args += QuoteArg(scheme + host + _T(":") + port + encodedPath);
    return args;
}

Text AnsiToTChar(const std::string& str)
{
    return FromBytes(str);
}

// ==========================================
// TWORZENIE KONTROLEK GUI
// ==========================================

void CreateControls(HWND hwnd)
{
    HFONT font = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
    auto add = [&](HWND h) { if (h) SendMessage(h, WM_SETFONT, (WPARAM)font, TRUE); };

    hConnectionLabel = CreateWindow(_T("STATIC"), Tr("ui.connection"),
        WS_CHILD | WS_VISIBLE, 10, 14, 75, 22, hwnd, NULL, NULL, NULL);

    hProfile = CreateWindow(_T("COMBOBOX"), _T(""),
        WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL,
        90, 10, 300, 200, hwnd, (HMENU)6, NULL, NULL);

    hSaveProfile = CreateWindow(_T("BUTTON"), Tr("ui.save"),
        WS_CHILD | WS_VISIBLE, 390, 10, 95, 25, hwnd, (HMENU)7, NULL, NULL);

    hDeleteProfile = CreateWindow(_T("BUTTON"), Tr("ui.delete"),
        WS_CHILD | WS_VISIBLE, 490, 10, 90, 25, hwnd, (HMENU)8, NULL, NULL);

    hHostLabel = CreateWindow(_T("STATIC"), Tr("ui.host"),
        WS_CHILD | WS_VISIBLE, 10, 48, 35, 22, hwnd, NULL, NULL, NULL);

    hHost = CreateWindow(_T("EDIT"), Tr("default.host"),
        WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL,
        45, 44, 155, 25, hwnd, NULL, NULL, NULL);

    hPortLabel = CreateWindow(_T("STATIC"), Tr("ui.port"),
        WS_CHILD | WS_VISIBLE, 208, 48, 32, 22, hwnd, NULL, NULL, NULL);

    hPort = CreateWindow(_T("EDIT"), Tr("default.port"),
        WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL,
        242, 44, 42, 25, hwnd, NULL, NULL, NULL);

    hProtocol = CreateWindow(_T("COMBOBOX"), _T(""),
        WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST,
        292, 44, 125, 100, hwnd, (HMENU)5, NULL, NULL);

    SendMessage(hProtocol, CB_ADDSTRING, 0, (LPARAM)Tr("protocol.ftp"));
    SendMessage(hProtocol, CB_ADDSTRING, 0, (LPARAM)Tr("protocol.ftps"));
    SendMessage(hProtocol, CB_SETCURSEL, 1, 0);

    hLoginLabel = CreateWindow(_T("STATIC"), Tr("ui.login"),
        WS_CHILD | WS_VISIBLE, 425, 48, 38, 22, hwnd, NULL, NULL, NULL);

    hLogin = CreateWindow(_T("EDIT"), _T(""),
        WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL,
        465, 44, 150, 25, hwnd, NULL, NULL, NULL);

    hPasswordLabel = CreateWindow(_T("STATIC"), Tr("ui.password"),
        WS_CHILD | WS_VISIBLE, 620, 48, 80, 22, hwnd, NULL, NULL, NULL);

    hPassword = CreateWindow(_T("EDIT"), _T(""),
        WS_CHILD | WS_VISIBLE | WS_BORDER | ES_PASSWORD | ES_AUTOHSCROLL,
        691, 44, 150, 25, hwnd, NULL, NULL, NULL);

    hConnect = CreateWindow(_T("BUTTON"), Tr("ui.connect"),
        WS_CHILD | WS_VISIBLE, 845, 44, 75, 27, hwnd, (HMENU)1, NULL, NULL);

    hDisconnect = CreateWindow(_T("BUTTON"), Tr("ui.disconnect"),
        WS_CHILD | WS_VISIBLE, 925, 44, 75, 27, hwnd, (HMENU)2, NULL, NULL);

    hLocalTitle = CreateWindow(_T("STATIC"), Tr("ui.local"),
        WS_CHILD | WS_VISIBLE | SS_NOPREFIX, 10, 88, 500, 22, hwnd, NULL, NULL, NULL);

    hRemoteTitle = CreateWindow(_T("STATIC"), Tr("ui.remote"),
        WS_CHILD | WS_VISIBLE | SS_NOPREFIX, 550, 88, 400, 22, hwnd, NULL, NULL, NULL);

    hLocalList = CreateWindow(WC_LISTVIEW, _T(""),
        WS_CHILD | WS_VISIBLE | WS_BORDER | LVS_REPORT | LVS_SHOWSELALWAYS | LVS_SINGLESEL,
        10, 113, 490, 350, hwnd, (HMENU)101, NULL, NULL);

    hRemoteList = CreateWindow(WC_LISTVIEW, _T(""),
        WS_CHILD | WS_VISIBLE | WS_BORDER | LVS_REPORT | LVS_SHOWSELALWAYS | LVS_SINGLESEL,
        550, 113, 490, 350, hwnd, (HMENU)102, NULL, NULL);

    hUpload = CreateWindow(_T("BUTTON"), Tr("ui.upload"),
        WS_CHILD | WS_VISIBLE, 420, 478, 100, 30, hwnd, (HMENU)3, NULL, NULL);

    hDownload = CreateWindow(_T("BUTTON"), Tr("ui.download"),
        WS_CHILD | WS_VISIBLE, 530, 478, 100, 30, hwnd, (HMENU)4, NULL, NULL);

    hLogLabel = CreateWindow(_T("STATIC"), Tr("ui.console"),
        WS_CHILD | WS_VISIBLE, 10, 520, 600, 22, hwnd, NULL, NULL, NULL);

    hLog = CreateWindow(_T("EDIT"), _T(""),
        WS_CHILD | WS_VISIBLE | WS_BORDER | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL,
        10, 545, 1030, 115, hwnd, NULL, NULL, NULL);

    hLanguageLabel = CreateWindow(_T("STATIC"), Tr("ui.language"),
        WS_CHILD | WS_VISIBLE, 600, 14, 80, 22, hwnd, NULL, NULL, NULL);
    hLanguage = CreateWindow(_T("COMBOBOX"), _T(""),
        WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL,
        685, 10, 300, 240, hwnd, (HMENU)9, NULL, NULL);

    HWND controls[] = {
        hProfile, hSaveProfile, hDeleteProfile,
        hHost, hPort, hProtocol, hLogin, hPassword,
        hConnect, hDisconnect, hUpload, hDownload,
        hLocalList, hRemoteList, hLog, hLogLabel, hLocalTitle, hRemoteTitle,
        hConnectionLabel, hHostLabel, hPortLabel, hLoginLabel, hPasswordLabel, hLanguageLabel, hLanguage
    };
    for (HWND h : controls) add(h);
    for (HWND h : {hHost,hPort,hLogin,hPassword,hLog}) LocalizeEdit(h);
}

// ==========================================
// KOLUMNY LISTY PLIKOW
// ==========================================

void SetupFileColumns(HWND hList)
{
    ListView_SetExtendedListViewStyle(hList, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);

    LVCOLUMN col = {};
    col.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;

    const TCHAR* nameCol = Tr("column.name");
    const TCHAR* sizeCol = Tr("column.size");
    const TCHAR* typeCol = Tr("column.type");
    const TCHAR* dateCol = Tr("column.date");

    col.pszText = const_cast<LPTSTR>(nameCol); col.cx = 200; ListView_InsertColumn(hList, 0, &col);
    col.pszText = const_cast<LPTSTR>(sizeCol); col.cx = 80;  ListView_InsertColumn(hList, 1, &col);
    col.pszText = const_cast<LPTSTR>(typeCol); col.cx = 80;  ListView_InsertColumn(hList, 2, &col);
    col.pszText = const_cast<LPTSTR>(dateCol); col.cx = 125; ListView_InsertColumn(hList, 3, &col);
}


void ApplyLanguage(HWND hwnd)
{
    SetWindowText(hwnd, Format("window.version_title", {Tr("window.title"), FromBytes(FTP_VERSION_STRING)}).c_str());
    ApplySystemMenu(hwnd);
    int protocol = static_cast<int>(SendMessage(hProtocol, CB_GETCURSEL, 0, 0));
    SendMessage(hProtocol, CB_RESETCONTENT, 0, 0);
    SendMessage(hProtocol, CB_ADDSTRING, 0, (LPARAM)Tr("protocol.ftp"));
    SendMessage(hProtocol, CB_ADDSTRING, 0, (LPARAM)Tr("protocol.ftps"));
    SendMessage(hProtocol, CB_SETCURSEL, protocol < 0 ? 1 : protocol, 0);
    struct Caption { HWND control; const char* key; };
    const Caption captions[] = {
        {hConnectionLabel,"ui.connection"},{hSaveProfile,"ui.save"},{hDeleteProfile,"ui.delete"},
        {hHostLabel,"ui.host"},{hPortLabel,"ui.port"},{hLoginLabel,"ui.login"},{hPasswordLabel,"ui.password"},
        {hConnect,"ui.connect"},{hDisconnect,"ui.disconnect"},{hUpload,"ui.upload"},{hDownload,"ui.download"},
        {hLogLabel,"ui.console"},{hLanguageLabel,"ui.language"}
    };
    for (const auto& caption : captions) SetWindowText(caption.control, Tr(caption.key));
    const char* keys[] = {"column.name","column.size","column.type","column.date"};
    HWND lists[] = {hLocalList, hRemoteList};
    for (HWND list : lists)
    {
        for (int i = 0; i < 4; ++i)
        {
            LVCOLUMN column = {};
            column.mask = LVCF_TEXT;
            column.pszText = const_cast<LPTSTR>(Tr(keys[i]));
            ListView_SetColumn(list, i, &column);
        }
        for (int i = 0; i < ListView_GetItemCount(list); ++i)
        {
            if (i == 0) SetListText(list, i, 0, Tr("type.parent"));
            FileKind kind = GetItemKind(list, i);
            if (kind == KIND_FOLDER) SetListText(list, i, 2, Tr("type.folder"));
            else if (kind == KIND_FILE) SetListText(list, i, 2, Tr("type.file"));
            const auto& data = list == hLocalList ? localDisplay : remoteDisplay;
            if (static_cast<size_t>(i) < data.size()) RenderFileData(list, i, data[i]);
        }
    }
    UpdatePanelTitles();
    RenderLog();
    ResizeControls(hwnd);
}

void ChangeLanguage(HWND hwnd)
{
    LRESULT selected = SendMessage(hLanguage, CB_GETCURSEL, 0, 0);
    if (selected == CB_ERR) return;
    LRESULT index = SendMessage(hLanguage, CB_GETITEMDATA, selected, 0);
    if (index < 0 || static_cast<size_t>(index) >= languageFiles.size()) return;
    LanguageMap next;
    if (!ReadLanguageFile(languageFiles[index].filename, next))
    {
        AddLog("log.lang_missing");
        FillLanguageCombo();
        return;
    }
    activeLanguage.swap(next);
    activeLanguageFile = languageFiles[index].filename;
    ApplyLanguage(hwnd);
    if (!WritePrivateProfileString(_T("Interface"), _T("Language"), activeLanguageFile.c_str(), (AppDirectory() + _T("settings.ini")).c_str()))
        AddLog("log.lang_save_failed");
    AddLog("log.language_changed");
}

void ResizeControls(HWND hwnd)
{
    if (!hLocalList || !hLanguage) return;
    RECT rc = {};
    GetClientRect(hwnd, &rc);
    int w = rc.right, h = rc.bottom;
    if (w < 100 || h < 100) return;
    const int m = 10, gap = 10;
    auto move = [](HWND control, int x, int y, int width, int height) {
        if (control) MoveWindow(control, x, y, (std::max)(1, width), (std::max)(1, height), TRUE);
    };
    // First row: connection profiles and external language selector.
    int profileWidth = (std::max)(120, (w - 680) / 2 + 190);
    int x = m;
    move(hConnectionLabel,x,14,92,22); x += 94;
    move(hProfile,x,10,profileWidth,200); x += profileWidth + 5;
    move(hSaveProfile,x,10,88,26); x += 93;
    move(hDeleteProfile,x,10,88,26); x += 100;
    move(hLanguageLabel,x,14,76,22); x += 78;
    move(hLanguage,x,10,w-m-x,220);
    // Second row: host, port, protocol, login, password and connection buttons.
    int extra = (std::max)(0, w - 990), hostWidth = 135 + extra/3;
    int loginWidth = 116 + extra/3, passWidth = 116 + extra - 2*(extra/3);
    x = m;
    move(hHostLabel,x,48,40,22); x += 40;
    move(hHost,x,44,hostWidth,25); x += hostWidth+6;
    move(hPortLabel,x,48,35,22); x += 35;
    move(hPort,x,44,48,25); x += 54;
    move(hProtocol,x,44,126,150); x += 132;
    move(hLoginLabel,x,48,43,22); x += 43;
    move(hLogin,x,44,loginWidth,25); x += loginWidth+6;
    move(hPasswordLabel,x,48,67,22); x += 67;
    move(hPassword,x,44,passWidth,25); x += passWidth+6;
    move(hConnect,x,44,86,27); x += 91;
    move(hDisconnect,x,44,w-m-x,27);
    int left = (w-2*m-gap)/2, right = w-2*m-gap-left;
    int rightX = m+left+gap;
    int logHeight = (std::max)(100, (std::min)(220, h/5));
    int logTop = h-m-logHeight;
    int logLabelY = logTop-24;
    int buttonY = logLabelY-40;
    int listHeight = (std::max)(1, buttonY-10-113);
    move(hLocalTitle,m,88,left,22);
    move(hRemoteTitle,rightX,88,right,22);
    move(hLocalList,m,113,left,listHeight);
    move(hRemoteList,rightX,113,right,listHeight);
    move(hUpload,w/2-145,buttonY,140,30);
    move(hDownload,w/2+5,buttonY,140,30);
    move(hLogLabel,m,logLabelY,w-2*m,22);
    move(hLog,m,logTop,w-2*m,logHeight);
    HWND lists[] = {hLocalList,hRemoteList};
    for (HWND list : lists)
    {
        RECT lr = {};
        GetClientRect(list, &lr);
        int available = lr.right - GetSystemMetrics(SM_CXVSCROLL);
        ListView_SetColumnWidth(list, 0, (std::max)(100,available-285));
        ListView_SetColumnWidth(list, 1, 80);
        ListView_SetColumnWidth(list, 2, 80);
        ListView_SetColumnWidth(list, 3, 125);
    }
}

// ==========================================
// WCZYTYWANIE KATALOGU LOKALNEGO
// ==========================================

void LoadLocalDirectory()
{
    ListView_DeleteAllItems(hLocalList);
    localDisplay.clear();
    localDisplay.emplace_back();
    UpdatePanelTitles();

    LVITEM item = {};
    item.mask = LVIF_TEXT | LVIF_PARAM;
    item.lParam = KIND_FOLDER;
    item.iItem = 0;
    const TCHAR* parentName = Tr("type.parent");
    const TCHAR* directoryType = Tr("type.folder");
    item.pszText = const_cast<LPTSTR>(parentName);
    ListView_InsertItem(hLocalList, &item);
    SetListText(hLocalList, 0, 2, directoryType);

    TCHAR searchPath[MAX_PATH];
    Text pattern = Text(currentLocalPath);
    if (!pattern.empty() && pattern.back() != _T('\\')) pattern += _T("\\");
    pattern += _T("*");
    if (FAILED(StringCchCopy(searchPath, MAX_PATH, pattern.c_str())))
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
        lv.mask = LVIF_TEXT | LVIF_PARAM;
        lv.lParam = isDirectory ? KIND_FOLDER : (_tcsrchr(fd.cFileName, _T('.')) ? KIND_EXTENSION : KIND_FILE);
        lv.iItem = index;
        lv.pszText = fd.cFileName;
        ListView_InsertItem(hLocalList, &lv);

        DisplayData data;
        if (!isDirectory)
        {
            ULONGLONG size = ((ULONGLONG)fd.nFileSizeHigh << 32) | fd.nFileSizeLow;
            data.size = FromBytes(std::to_string(size));
        }
        FILETIME localTime;
        SYSTEMTIME st;
        if (FileTimeToLocalFileTime(&fd.ftLastWriteTime, &localTime) && FileTimeToSystemTime(&localTime, &st))
        {
            TCHAR day[8], month[8], year[8], clock[12];
            StringCchPrintf(day, 8, _T("%02d"), st.wDay);
            StringCchPrintf(month, 8, _T("%02d"), st.wMonth);
            StringCchPrintf(year, 8, _T("%04d"), st.wYear);
            StringCchPrintf(clock, 12, _T("%02d:%02d"), st.wHour, st.wMinute);
            data.day = day; data.month = month; data.yearOrTime = year; data.clock = clock; data.validDate = true;
        }
        const TCHAR* ext = _tcsrchr(fd.cFileName, _T('.'));
        SetListText(hLocalList, index, 2, isDirectory ? Tr("type.folder") : (ext ? ext : Tr("type.file")));
        localDisplay.push_back(data);
        RenderFileData(hLocalList, index, data);

        index++;
    } while (FindNextFile(hFind, &fd));

    FindClose(hFind);
}

// ==========================================
// WCZYTYWANIE KATALOGU NA SERWERZE
// ==========================================

bool LoadRemoteDirectory()
{
    std::basic_string<TCHAR> dirPath = currentRemotePath;
    if (dirPath.empty()) dirPath = _T("/");
    if (dirPath.back() != _T('/')) dirPath += _T("/");

    std::basic_string<TCHAR> args = BuildCurlAuthAndUrl(dirPath);
    std::string rawOutput;

    if (!RunSystemCurl(args, rawOutput))
    {

        return false;
    }

    ListView_DeleteAllItems(hRemoteList);
    remoteDisplay.clear();
    remoteDisplay.emplace_back();

    LVITEM item = {};
    item.mask = LVIF_TEXT | LVIF_PARAM;
    item.lParam = KIND_FOLDER;
    item.iItem = 0;
    const TCHAR* parentName = Tr("type.parent");
    const TCHAR* directoryType = Tr("type.folder");
    item.pszText = const_cast<LPTSTR>(parentName);
    ListView_InsertItem(hRemoteList, &item);
    SetListText(hRemoteList, 0, 2, directoryType);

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
        if (nameT.empty() || nameT.size() >= MAX_PATH) continue;

        LVITEM lv = {};
        lv.mask = LVIF_TEXT | LVIF_PARAM;
        lv.lParam = isDir ? KIND_FOLDER : (name.rfind('.') != std::string::npos ? KIND_EXTENSION : KIND_FILE);
        lv.iItem = index;
        lv.pszText = (LPTSTR)nameT.c_str();
        ListView_InsertItem(hRemoteList, &lv);

        DisplayData data;
        data.size = isDir ? Text() : AnsiToTChar(sizeStr);
        data.remote = true; data.validDate = true;
        data.day = AnsiToTChar(day); data.month = AnsiToTChar(month); data.yearOrTime = AnsiToTChar(timeOrYear);
        std::basic_string<TCHAR> typeT = Tr("type.file");

        if (isDir)
        {
            typeT = Tr("type.folder");
        }
        else
        {
            size_t dot = name.rfind('.');
            if (dot != std::string::npos)
                typeT = AnsiToTChar(name.substr(dot));
        }

        SetListText(hRemoteList, index, 2, typeT.c_str());
        remoteDisplay.push_back(data);
        RenderFileData(hRemoteList, index, data);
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
    if (index == 0)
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
        if (FAILED(StringCchCopy(target, MAX_PATH, BuildLocalFullPath(name).c_str()))) { AddLog("log.invalid_name"); return; }
    }

    DWORD attrs = GetFileAttributes(target);
    if (attrs == INVALID_FILE_ATTRIBUTES) return;

    if (attrs & FILE_ATTRIBUTE_DIRECTORY)
    {
        _tcscpy_s(currentLocalPath, target);
        LoadLocalDirectory();
        RememberConnectedLocalPath();
    }
    else
    {
        // Otwarcie pliku lokalnego w domyslnym programie Windows
        HINSTANCE res = ShellExecute(NULL, _T("open"), target, NULL, currentLocalPath, SW_SHOWNORMAL);
        if ((INT_PTR)res <= 32)
            AddLog("log.open_failed");
        else
            AddLog("log.opened", name);
    }
}


bool IsSafeLocalName(const Text& name)
{
    if (name.empty() || name == _T(".") || name == _T("..") ||
        name.back() == _T('.') || name.back() == _T(' ') ||
        name.find_first_of(_T("\\/:*?\"<>|")) != Text::npos) return false;
    for (TCHAR c : name) if (static_cast<unsigned int>(c) < 32) return false;
    Text stem = name.substr(0, name.find(_T('.')));
    while (!stem.empty() && stem.back() == _T(' ')) stem.pop_back();
    for (TCHAR& c : stem) c = static_cast<TCHAR>(_totupper(c));
    if (stem == _T("CON") || stem == _T("PRN") || stem == _T("AUX") || stem == _T("NUL")) return false;
    if (stem.size() == 4 && (stem.substr(0,3) == _T("COM") || stem.substr(0,3) == _T("LPT")) &&
        stem[3] >= _T('1') && stem[3] <= _T('9')) return false;
    return true;
}

bool IsSafeRemoteName(const Text& name)
{
    if (name.empty() || name == _T(".") || name == _T("..") ||
        name.find_first_of(_T("/\\\r\n")) != Text::npos) return false;
    for (TCHAR c : name) if (static_cast<unsigned int>(c) < 32) return false;
    return true;
}

void CreateLocalFile(HWND hwnd)
{
    TCHAR fileName[MAX_PATH] = {};
    StringCchCopy(fileName, MAX_PATH, Tr("default.file"));
    if (!PromptForName(hwnd, Tr("dialog.new_file"), Tr("dialog.new_file_prompt"), fileName, MAX_PATH))
        return;

    if (!IsSafeLocalName(fileName)) { AddLog("log.invalid_name"); return; }
    std::basic_string<TCHAR> fullPath = BuildLocalFullPath(fileName);
    HANDLE hFile = CreateFile(fullPath.c_str(), GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hFile != INVALID_HANDLE_VALUE)
    {
        CloseHandle(hFile);
        LoadLocalDirectory();
        AddLog("log.local_file_created", fileName);
    }
    else
    {
        AddLog("log.create_file_failed");
    }
}

void CreateLocalFolder(HWND hwnd)
{
    TCHAR dirName[MAX_PATH] = {};
    StringCchCopy(dirName, MAX_PATH, Tr("default.folder"));
    if (!PromptForName(hwnd, Tr("dialog.new_folder"), Tr("dialog.new_folder_prompt"), dirName, MAX_PATH))
        return;

    if (!IsSafeLocalName(dirName)) { AddLog("log.invalid_name"); return; }
    std::basic_string<TCHAR> fullPath = BuildLocalFullPath(dirName);
    if (CreateDirectory(fullPath.c_str(), NULL))
    {
        LoadLocalDirectory();
        AddLog("log.local_folder_created", dirName);
    }
    else
    {
        AddLog("log.local_folder_failed");
    }
}

void DeleteLocalSelected(HWND hwnd)
{
    int sel = ListView_GetNextItem(hLocalList, -1, LVNI_SELECTED);
    if (sel <= 0)
    {
        AddLog("log.select_local_delete");
        return;
    }

    TCHAR name[MAX_PATH];
    ListView_GetItemText(hLocalList, sel, 0, name, MAX_PATH);

    if (!Confirm(hwnd, "dialog.confirm_delete", "dialog.confirm_local", name))
        return;

    std::basic_string<TCHAR> fullPath = BuildLocalFullPath(name);
    BOOL ok = FALSE;
    if (GetItemKind(hLocalList, sel) == KIND_FOLDER)
        ok = RemoveDirectory(fullPath.c_str());
    else
        ok = DeleteFile(fullPath.c_str());

    if (ok)
    {
        LoadLocalDirectory();
        AddLog("log.local_deleted", name);
    }
    else
    {
        AddLog("log.local_delete_failed");
    }
}

// ==========================================
// OPERACJE NA SERWERZE (NAWIGACJA, TWORZENIE, USUWANIE)
// ==========================================

void OpenRemoteItem(int index)
{
    if (!isConnected || index < 0) return;

    TCHAR nameT[MAX_PATH] = {};
    ListView_GetItemText(hRemoteList, index, 0, nameT, MAX_PATH);

    if (GetItemKind(hRemoteList, index) != KIND_FOLDER) return;

    if (index != 0 && !IsSafeRemoteName(nameT)) { AddLog("log.invalid_name"); return; }
    std::basic_string<TCHAR> oldPath = currentRemotePath;
    if (index == 0)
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
    }
    UpdatePanelTitles();
}

void CreateRemoteFolder(HWND hwnd)
{
    if (!isConnected) { AddLog("log.connect_first"); return; }

    TCHAR dirName[MAX_PATH] = {};
    StringCchCopy(dirName, MAX_PATH, Tr("default.folder"));
    if (!PromptForName(hwnd, Tr("dialog.remote_folder"), Tr("dialog.remote_folder_prompt"), dirName, MAX_PATH))
        return;

    if (!IsSafeRemoteName(dirName)) { AddLog("log.invalid_name"); return; }
    std::basic_string<TCHAR> fullRemotePath = (currentRemotePath == _T("/") ? _T("/") : currentRemotePath + _T("/")) + dirName;
    std::basic_string<TCHAR> args = _T("-Q ") + QuoteArg(Text(_T("MKD ")) + fullRemotePath.substr(1)) + _T(" ") + BuildCurlAuthAndUrl(_T("/"));
    std::string output;

    if (RunSystemCurl(args, output))
    {
        AddLog("log.remote_folder_created", dirName);
        LoadRemoteDirectory();
    }
    else
    {
        AddLog("log.remote_folder_failed");

    }
}

void DeleteRemoteSelected(HWND hwnd)
{
    if (!isConnected) { AddLog("log.connect_first"); return; }

    int sel = ListView_GetNextItem(hRemoteList, -1, LVNI_SELECTED);
    if (sel <= 0)
    {
        AddLog("log.select_remote_delete");
        return;
    }

    TCHAR name[MAX_PATH];
    ListView_GetItemText(hRemoteList, sel, 0, name, MAX_PATH);

    if (!Confirm(hwnd, "dialog.confirm_delete", "dialog.confirm_remote", name))
        return;

    if (!IsSafeRemoteName(name)) { AddLog("log.invalid_name"); return; }
    std::basic_string<TCHAR> fullRemotePath = (currentRemotePath == _T("/") ? _T("/") : currentRemotePath + _T("/")) + name;
    bool isDir = (GetItemKind(hRemoteList, sel) == KIND_FOLDER);
    std::basic_string<TCHAR> ftpCmd = (isDir ? _T("RMD ") : _T("DELE ")) + fullRemotePath.substr(1);

    std::basic_string<TCHAR> args = _T("-Q ") + QuoteArg(ftpCmd) + _T(" ") + BuildCurlAuthAndUrl(_T("/"));
    std::string output;

    if (RunSystemCurl(args, output))
    {
        AddLog("log.remote_deleted", name);
        LoadRemoteDirectory();
    }
    else
    {
        AddLog("log.remote_delete_failed");

    }
}


// ==========================================
// OPERACJE FTP/FTPS (POLACZ, ROZLACZ, TRANSFER)
// ==========================================

void UpdateConnectionControls()
{
    HWND inputs[] = {hHost, hPort, hProtocol, hLogin, hPassword, hProfile, hSaveProfile, hDeleteProfile};
    for (HWND h : inputs) EnableWindow(h, !isConnected);
    EnableWindow(hConnect, !isConnected);
    EnableWindow(hDisconnect, isConnected);
    EnableWindow(hUpload, isConnected);
    EnableWindow(hDownload, isConnected);
}

void ConnectServer()
{
    if (isConnected)
    {
        AddLog("log.already_connected");
        return;
    }

    TCHAR host[256] = {}, port[16] = {};
    GetWindowText(hHost, host, 256);
    GetWindowText(hPort, port, 16);
    TCHAR* end = NULL;
    long portNumber = _tcstol(port, &end, 10);
    Text hostText(host);
    if (hostText.empty() || hostText.find_first_of(_T(" /\\?&#@\r\n\t%")) != Text::npos ||
        !end || *end || portNumber < 1 || portNumber > 65535)
    { AddLog("log.invalid_connection"); return; }
    int protoIdx = (int)SendMessage(hProtocol, CB_GETCURSEL, 0, 0);
    AddLog(protoIdx == 1 ? "log.connect_ftps" : "log.connect_ftp");

    connectedProfileIndex = -1;
    int profileIndex = FindConnectingProfile(host, port, protoIdx);
    currentRemotePath = _T("/");
    if (LoadRemoteDirectory())
    {
        isConnected = true;
        connectedProfileIndex = profileIndex;
        if (connectedProfileIndex >= 0)
        {
            const Text savedPath = profiles[connectedProfileIndex].localPath;
            if (savedPath.empty()) RememberConnectedLocalPath();
            else if (IsUsableProfileLocalPath(savedPath))
            {
                StringCchCopy(currentLocalPath, MAX_PATH, savedPath.c_str());
                LoadLocalDirectory();
            }
            else AddLog("log.profile_local_unavailable", savedPath);
        }
        UpdateConnectionControls();
        UpdatePanelTitles();
        AddLog("log.connected");
    }
    else
    {
        AddLog("log.connect_failed");
    }
}

void DisconnectServer()
{
    connectedProfileIndex = -1;
    isConnected = false;
    currentRemotePath = _T("/");
    ListView_DeleteAllItems(hRemoteList);
    remoteDisplay.clear();
    UpdateConnectionControls();
    UpdatePanelTitles();
    AddLog("log.disconnected");
}

void UploadFile()
{
    if (!isConnected) { AddLog("log.connect_first"); return; }

    int sel = ListView_GetNextItem(hLocalList, -1, LVNI_SELECTED);
    if (sel <= 0) { AddLog("log.select_upload"); return; }

    TCHAR fileName[MAX_PATH];
    ListView_GetItemText(hLocalList, sel, 0, fileName, MAX_PATH);

    if (GetItemKind(hLocalList, sel) == KIND_FOLDER)
    {
        AddLog("log.upload_folder");
        return;
    }

    if (!IsSafeLocalName(fileName) || !IsSafeRemoteName(fileName)) { AddLog("log.invalid_name"); return; }
    std::basic_string<TCHAR> localFilePath = BuildLocalFullPath(fileName);
    DWORD attrs = GetFileAttributes(localFilePath.c_str());
    if (attrs == INVALID_FILE_ATTRIBUTES || (attrs & FILE_ATTRIBUTE_DIRECTORY)) { AddLog("log.invalid_name"); return; }
    std::basic_string<TCHAR> remoteFile = (currentRemotePath == _T("/") ? _T("/") : currentRemotePath + _T("/")) + fileName;
    std::basic_string<TCHAR> args = _T("-T ") + QuoteArg(localFilePath) + _T(" ") + BuildCurlAuthAndUrl(remoteFile);

    AddLog("log.uploading");
    std::string output;
    UpdateWindow(GetParent(hLog));
    if (RunSystemCurl(args, output))
    {
        AddLog("log.upload_ok");
        LoadRemoteDirectory();
    }
    else
    {
        AddLog("log.upload_failed");

    }
}

void DownloadFile()
{
    if (!isConnected) { AddLog("log.connect_first"); return; }

    int sel = ListView_GetNextItem(hRemoteList, -1, LVNI_SELECTED);
    if (sel <= 0) { AddLog("log.select_download"); return; }

    TCHAR fileName[MAX_PATH];
    ListView_GetItemText(hRemoteList, sel, 0, fileName, MAX_PATH);

    if (GetItemKind(hRemoteList, sel) == KIND_FOLDER)
    {
        AddLog("log.download_folder");
        return;
    }

    if (!IsSafeLocalName(fileName)) { AddLog("log.invalid_name"); return; }
    Text localFilePath = BuildLocalFullPath(fileName);
    DWORD attrs = GetFileAttributes(localFilePath.c_str());
    bool overwrite = false;
    if (attrs != INVALID_FILE_ATTRIBUTES)
    {
        if (attrs & FILE_ATTRIBUTE_DIRECTORY) { AddLog("log.invalid_name"); return; }
        if (!Confirm(GetParent(hLocalList), "dialog.overwrite_title", "dialog.overwrite", fileName)) return;
        overwrite = true;
    }
    TCHAR tempFile[MAX_PATH] = {};
    if (!GetTempFileName(currentLocalPath, _T("ftp"), 0, tempFile))
    {
        AddLog("log.temp_failed");
        return;
    }
    Text remoteFile = (currentRemotePath == _T("/") ? _T("/") : currentRemotePath + _T("/")) + fileName;
    Text args = _T("-o ") + QuoteArg(tempFile) + _T(" ") + BuildCurlAuthAndUrl(remoteFile);
    AddLog("log.downloading");
    std::string output;
    UpdateWindow(GetParent(hLog));
    if (RunSystemCurl(args, output))
    {
        DWORD flags = overwrite ? MOVEFILE_REPLACE_EXISTING : 0;
        if (MoveFileEx(tempFile, localFilePath.c_str(), flags))
            AddLog("log.download_ok");
        else
        {
            DeleteFile(tempFile);
            AddLog("log.move_failed");
        }
        LoadLocalDirectory();
    }
    else
    {
        DeleteFile(tempFile);
        AddLog("log.download_failed");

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
        AddLog("log.ready");
        for (const auto& notice : startupNotices) AddLog(notice.key, notice.filename);
        SetupFileColumns(hLocalList);
        SetupFileColumns(hRemoteList);
        GetCurrentDirectory(MAX_PATH, currentLocalPath);
        LoadLocalDirectory();
        LoadProfilesFromFile();
        ApplySelectedProfile();
        FillLanguageCombo();
        ApplyLanguage(hwnd);
        UpdateConnectionControls();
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
        case 9: if (HIWORD(wParam) == CBN_SELCHANGE) ChangeLanguage(hwnd); break;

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
            LPNMITEMACTIVATE clicked = reinterpret_cast<LPNMITEMACTIVATE>(lParam);
            HWND list = nmhdr->hwndFrom;
            if (list == hLocalList || list == hRemoteList)
            {
                ListView_SetItemState(list, -1, 0, LVIS_SELECTED | LVIS_FOCUSED);
                if (clicked->iItem >= 0) ListView_SetItemState(list, clicked->iItem, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
            }
            POINT pt;
            GetCursorPos(&pt);
            HMENU hMenu = CreatePopupMenu();

            if (nmhdr->hwndFrom == hLocalList)
            {
                int sel = ListView_GetNextItem(hLocalList, -1, LVNI_SELECTED);
                if (sel > 0)
                    AppendMenu(hMenu, MF_STRING, ID_CTX_LOCAL_OPEN, Tr("menu.open"));
                AppendMenu(hMenu, MF_STRING, ID_CTX_LOCAL_NEWFILE, Tr("menu.new_file"));
                AppendMenu(hMenu, MF_STRING, ID_CTX_LOCAL_NEWDIR, Tr("menu.new_folder"));
                if (sel > 0)
                {
                    AppendMenu(hMenu, MF_SEPARATOR, 0, NULL);
                    AppendMenu(hMenu, MF_STRING, ID_CTX_LOCAL_DELETE, Tr("menu.delete"));
                }
                TrackPopupMenu(hMenu, TPM_RIGHTBUTTON, pt.x, pt.y, 0, hwnd, NULL);
            }
            else if (nmhdr->hwndFrom == hRemoteList && isConnected)
            {
                int sel = ListView_GetNextItem(hRemoteList, -1, LVNI_SELECTED);
                AppendMenu(hMenu, MF_STRING, ID_CTX_REMOTE_NEWDIR, Tr("menu.remote_folder"));
                if (sel > 0)
                {
                    AppendMenu(hMenu, MF_SEPARATOR, 0, NULL);
                    AppendMenu(hMenu, MF_STRING, ID_CTX_REMOTE_DELETE, Tr("menu.remote_delete"));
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

    case WM_SIZE:
        if (wParam != SIZE_MINIMIZED) ResizeControls(hwnd);
        break;

    case WM_GETMINMAXINFO:
    {
        MINMAXINFO* info = reinterpret_cast<MINMAXINFO*>(lParam);
        RECT minimum = {0, 0, 990, 400};
        AdjustWindowRectEx(&minimum, WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, FALSE, 0);
        info->ptMinTrackSize.x = minimum.right - minimum.left;
        info->ptMinTrackSize.y = minimum.bottom - minimum.top;
        break;
    }

    case WM_DESTROY:
        connectedProfileIndex = -1;
        isConnected = false;
        PostQuitMessage(0);
        break;

    default:
        return DefWindowProc(hwnd, message, wParam, lParam);
    }
    return 0;
}

int WINAPI _tWinMain(HINSTANCE hInstance, HINSTANCE, LPTSTR, int nCmdShow)
{
    if (!InitLanguages())
    {
        // Last-resort diagnostic: no readable language source exists at all.
        // Use the OS language; normal interface strings are never hard-coded.
        MessageBoxW(NULL, L"No valid language files or RCDATA resources. Check the ftp_version.rc build and the languages directory.", L"FTP / FTPS", MB_OK | MB_ICONERROR);
        return 1;
    }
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
        0, szClassName, Format("window.version_title", {Tr("window.title"), FromBytes(FTP_VERSION_STRING)}).c_str(),
        WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
        CW_USEDEFAULT, CW_USEDEFAULT, 1120, 735,
        NULL, NULL, hInstance, NULL
    );

    if (!hwnd)
        return 0;

    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    MSG msg = {};
    while (GetMessage(&msg, NULL, 0, 0) > 0)
    {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }

    return (int)msg.wParam;
}
