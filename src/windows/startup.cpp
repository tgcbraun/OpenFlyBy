#include "startup.hpp"
#include <shlobj.h>
#include <shlwapi.h>
#include <tlhelp32.h>
#include <wrl/client.h>
#include <xmllite.h>
#include <fstream>
#include <stdexcept>
#include <vector>
#pragma comment(lib, "xmllite.lib")

namespace startup {
namespace fs = std::filesystem;
using Microsoft::WRL::ComPtr;
using std::string;
using std::wstring;
static void require(bool ok, const char *why = "Invalid or unsupported exe.xml. No change made.") {
    if (!ok) throw std::runtime_error(why);
}
bool detected(const Path &dir) {
    return fs::is_regular_file(dir / L"UserCfg.opt");
}
static Bytes readFile(const Path &p) {
    if (!fs::exists(p)) return {};
    auto attr = GetFileAttributesW(p.c_str());
    require(!(attr & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_READONLY | FILE_ATTRIBUTE_DIRECTORY))
            && fs::hard_link_count(p) == 1, "Linked or read-only exe.xml. No change made.");
    auto size = fs::file_size(p);
    require(size && size <= 2 * 1024 * 1024);
    string bytes(static_cast<size_t>(size), '\0');
    std::ifstream in(p, std::ios::binary);
    require(in.read(bytes.data(), bytes.size()) && in.peek() == EOF, "Cannot read exe.xml.");
    return bytes;
}

// Parse the actual bytes, including the original encoding declaration.
// Only splice our own block. Never serialize or normalize other add-ons.
struct State {
    int names = 0, paths = 0, managed = 0;
    wstring path;
    bool disabled = false;
};
static State inspect(const string &xml) {
    require(xml.find('\0') == string::npos);
    ComPtr<IStream> stream;
    stream.Attach(SHCreateMemStream(reinterpret_cast<const BYTE*>(xml.data()), static_cast<UINT>(xml.size())));
    ComPtr<IXmlReader> reader;
    require(stream && SUCCEEDED(CreateXmlReader(__uuidof(IXmlReader),
        reinterpret_cast<void**>(reader.GetAddressOf()), nullptr)));
    require(SUCCEEDED(reader->SetProperty(XmlReaderProperty_DtdProcessing, DtdProcessing_Prohibit)));
    require(SUCCEEDED(reader->SetInput(stream.Get())));
    auto value = [&]() {
        const wchar_t *v = nullptr;
        require(SUCCEEDED(reader->GetValue(&v, nullptr)) && v);
        return wstring(v);
    };
    State s;
    XmlNodeType type;
    HRESULT hr;
    bool root = false;
    std::vector<wstring> tags;
    wstring content;
    while ((hr = reader->Read(&type)) == S_OK) {
        if (type == XmlNodeType_Element) {
            const wchar_t *name = nullptr, *uri = nullptr;
            require(SUCCEEDED(reader->GetQualifiedName(&name, nullptr)) && name);
            tags.emplace_back(name);
            require(SUCCEEDED(reader->GetNamespaceUri(&uri, nullptr)) && (!uri || !*uri));
            if (tags.size() == 1) {
                require(tags.front() == L"SimBase.Document" && !root);
                require(reader->MoveToAttributeByName(L"Type", nullptr) == S_OK && value() == L"Launch");
                require(reader->MoveToElement() == S_OK);
                root = true;
            }
            content.clear();
            if (reader->IsEmptyElement()) tags.pop_back();
        } else if (type == XmlNodeType_Text || type == XmlNodeType_CDATA || type == XmlNodeType_Whitespace) {
            content += value();
        } else if (type == XmlNodeType_EndElement) {
            require(!tags.empty());
            auto first = content.find_first_not_of(L" \t\r\n");
            auto v = first == wstring::npos ? L"" :
                content.substr(first, content.find_last_not_of(L" \t\r\n") - first + 1);
            if (tags.size() == 2 && (tags.back() == L"Disabled" || tags.back() == L"Launch.ManualLoad"))
                s.disabled |= _wcsicmp(v.c_str(), L"False") != 0 && v != L"0";
            if (tags.size() == 3 && tags[1] == L"Launch.Addon") {
                if (tags.back() == L"Name" && !_wcsicmp(v.c_str(), L"OpenFlyBy")) ++s.names;
                if (tags.back() == L"Path" && !_wcsicmp(Path(v).filename().c_str(), L"OpenFlyBy.exe")) {
                    ++s.paths;
                    s.path = v;
                }
                if (tags.back() == L"CommandLine" && v == L"--autostart") ++s.managed;
            }
            tags.pop_back();
            content.clear();
        }
    }
    require(hr == S_FALSE && root && tags.empty());
    return s;
}

static string block(const Path &exe, const string &nl) {
    // Numeric references also preserve Unicode paths in Windows-1252 files.
    string encoded;
    const auto &path = exe.native();
    for (size_t i = 0; i < path.size(); ++i) {
        unsigned c = path[i];
        if (c >= 0xd800 && c <= 0xdbff) {
            require(i + 1 < path.size() && path[i+1] >= 0xdc00 && path[i+1] <= 0xdfff);
            c = 0x10000 + (c - 0xd800) * 1024 + path[++i] - 0xdc00;
        }
        if (c == '&') encoded += "&amp;";
        else if (c < 32 || c >= 127 || c == '<' || c == '>') encoded += "&#" + std::to_string(c) + ";";
        else encoded += static_cast<char>(c);
    }
    return "  <Launch.Addon>" + nl + "    <Name>OpenFlyBy</Name>" + nl +
        "    <Disabled>False</Disabled>" + nl + "    <ManualLoad>False</ManualLoad>" + nl +
        "    <Path>" + encoded + "</Path>" + nl + "    <CommandLine>--autostart</CommandLine>" + nl +
        "  </Launch.Addon>" + nl;
}
Plan preview(const Path &dir, const Path &exe) {
    require(detected(dir), "No MSFS 2024 user profile found.");
    require(exe.is_absolute() && !_wcsicmp(exe.filename().c_str(), L"OpenFlyBy.exe"),
            "Keep the original OpenFlyBy.exe filename.");
    Path file = dir / L"exe.xml";
    auto before = readFile(file);
    string xml = before.value_or("<?xml version=\"1.0\" encoding=\"utf-8\"?>\r\n"
        "<SimBase.Document Type=\"Launch\" version=\"1,0\">\r\n"
        "  <Descr>Launch</Descr>\r\n  <Filename>exe.xml</Filename>\r\n"
        "  <Disabled>False</Disabled>\r\n  <Launch.ManualLoad>False</Launch.ManualLoad>\r\n"
        "</SimBase.Document>\r\n");
    const auto state = inspect(xml);
    string nl = xml.find("\r\n") != string::npos ? "\r\n" : "\n";
    Action action = Action::enable;
    if (state.names || state.paths) {
        auto old = block(state.path, nl);
        auto pos = xml.find(old);
        require(state.names == 1 && state.paths == 1 && state.managed >= 1 &&
                pos != string::npos && pos == xml.rfind(old),
                "Existing OpenFlyBy entry is duplicated or customized. No change made.");
        action = !_wcsicmp(state.path.c_str(), exe.c_str()) ? Action::disable : Action::update;
        xml.erase(pos, old.size());
        auto cleared = inspect(xml);
        require(!cleared.names && !cleared.paths);
    }
    if (action != Action::disable) {
        require(!state.disabled, "Automatic launch is disabled in this profile. Global settings were left alone.");
        auto pos = xml.rfind("</SimBase.Document>");
        require(pos != string::npos);
        xml.insert(pos, block(exe, nl));
        auto check = inspect(xml);
        require(check.names == 1 && check.paths == 1 && check.path == exe.native());
    }
    return {file, before, xml, action};
}

Path commit(const Plan &plan) {
    GUID id{};
    wchar_t token[40]{};
    require(SUCCEEDED(CoCreateGuid(&id)) && StringFromGUID2(id, token, 40));
    Path prefix = plan.file.wstring() + L".OpenFlyBy-" + token;
    Path temp = prefix.wstring() + L".tmp", backup = prefix.wstring() + L".bak";
    HANDLE h = CreateFileW(temp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    require(h != INVALID_HANDLE_VALUE, "Cannot stage exe.xml. Check folder permissions.");
    try {
        DWORD n = 0;
        bool written = WriteFile(h, plan.after.data(), static_cast<DWORD>(plan.after.size()), &n, nullptr)
                       && n == plan.after.size() && FlushFileBuffers(h);
        CloseHandle(h);
        require(written && readFile(temp) == plan.after, "Staging verification failed.");
        inspect(plan.after);
        require(detected(plan.file.parent_path()) && readFile(plan.file) == plan.before,
                "The profile changed during confirmation. Reopen startup settings.");
        if (plan.before) {
            require(ReplaceFileW(plan.file.c_str(), temp.c_str(), backup.c_str(), 0, nullptr, nullptr),
                    "Windows could not replace exe.xml. Check the profile and any OpenFlyBy backup.");
            return backup;
        }
        require(MoveFileExW(temp.c_str(), plan.file.c_str(), MOVEFILE_WRITE_THROUGH),
                "Cannot create exe.xml. Check permissions or reopen startup settings.");
        return {};
    } catch (...) {
        DeleteFileW(temp.c_str());
        throw;
    }
}
static Path known(REFKNOWNFOLDERID id) {
    PWSTR p = nullptr;
    require(SUCCEEDED(SHGetKnownFolderPath(id, 0, nullptr, &p)), "Cannot locate Windows profile.");
    Path result(p);
    CoTaskMemFree(p);
    return result;
}
static void checkClosed() {
    HANDLE h = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    require(h != INVALID_HANDLE_VALUE, "Could not check whether MSFS is closed.");
    PROCESSENTRY32W e{};
    e.dwSize = sizeof(e);
    BOOL more = Process32FirstW(h, &e);
    while (more && _wcsicmp(e.szExeFile, L"FlightSimulator2024.exe")) more = Process32NextW(h, &e);
    bool closed = !more && GetLastError() == ERROR_NO_MORE_FILES;
    CloseHandle(h);
    require(closed, "Close MSFS 2024 before changing startup settings.");
}
void manage(HWND owner) {
    constexpr auto title = L"Start with MSFS 2024";
    try {
        checkClosed();
        auto steam = known(FOLDERID_RoamingAppData) / L"Microsoft Flight Simulator 2024";
        auto store = known(FOLDERID_LocalAppData) / L"Packages\\Microsoft.Limitless_8wekyb3d8bbwe\\LocalCache";
        bool a = detected(steam), b = detected(store);
        require(a || b, "No MSFS 2024 profile found. Run the simulator once, then close it.");
        if (a && b) {
            int choice = MessageBoxW(owner, L"Two profiles found. Choose which to manage.\n\nYes = Steam\nNo = Microsoft Store / Xbox app",
                                     title, MB_YESNOCANCEL | MB_DEFBUTTON3);
            if (choice != IDYES && choice != IDNO) return;
            a = choice == IDYES;
        }
        wchar_t exe[32768]{};
        auto length = GetModuleFileNameW(nullptr, exe, 32768);
        require(length && length < 32768);
        auto plan = preview(a ? steam : store, exe);
        wstring msg = a ? L"Steam\n" : L"Microsoft Store / Xbox app\n";
        msg += plan.action == Action::disable ? L"Remove OpenFlyBy from automatic startup?" :
               plan.action == Action::update ? L"Update automatic startup to this copy of OpenFlyBy?" :
                                                L"Start OpenFlyBy minimized with MSFS 2024?";
        msg += L"\n\n" + wstring(exe) + L"\n\n" + (plan.before ? L"Back up and edit:\n" : L"Create:\n") + plan.file.wstring();
        if (MessageBoxW(owner, msg.c_str(), title, MB_YESNO | MB_DEFBUTTON2 | MB_ICONQUESTION) != IDYES) return;
        checkClosed();
        auto backup = commit(plan);
        msg = plan.action == Action::disable ? L"Automatic startup removed." : L"Automatic startup enabled.";
        if (!backup.empty()) msg += L"\n\nBackup:\n" + backup.wstring();
        MessageBoxW(owner, msg.c_str(), title, MB_OK | MB_ICONINFORMATION);
    } catch (const std::exception &e) {
        MessageBoxA(owner, e.what(), "OpenFlyBy startup", MB_ICONWARNING);
    }
}
}
