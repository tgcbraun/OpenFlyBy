#include "session.hpp"
#include "version.h"
#include "profile.hpp"
#include "startup.hpp"
#pragma comment(                                                                                             \
    linker,                                                                                                  \
    "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")
#include <objbase.h>
#include <initguid.h>
#include <oleacc.h>
#include <shellapi.h>
#include <tlhelp32.h>
#include <winver.h>
#include <cwchar>
#include <chrono>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <vector>

namespace fs = std::filesystem;
using namespace ofb;
using std::to_string;

static double clockSeconds() {
    using namespace std::chrono;
    static const auto start = steady_clock::now();
    return duration<double>(steady_clock::now() - start).count();
}
static fs::path executableFolder() {
    wchar_t file[32768]{};
    if (!GetModuleFileNameW(nullptr, file, 32768))
        throw std::runtime_error("Cannot locate executable");
    return fs::path(file).parent_path();
}
static fs::path storage() {
    wchar_t base[32768]{};
    auto count = GetEnvironmentVariableW(L"LOCALAPPDATA", base, 32768);
    if (!count || count >= 32768)
        throw std::runtime_error("LOCALAPPDATA unavailable");
    auto dir = fs::path(base) / L"OpenFlyBy";
    fs::create_directories(dir);
    return dir;
}
class Log {
    fs::path file;
    std::ofstream out;
    void open() { out.open(file, std::ios::app); }

  public:
    bool available() const { return out.good(); }
    explicit Log(const fs::path &dir) : file(dir / L"OpenFlyBy.log") { open(); }
    void write(const std::string &msg) {
        if (!out)
            return;
        if (out.tellp() >= std::streampos(2 * 1024 * 1024)) {
            out.close();
            std::error_code ec;
            auto backup = file.parent_path() / L"OpenFlyBy.previous.log";
            fs::remove(backup, ec);
            fs::rename(file, backup, ec);
            out.open(file, std::ios::app);
        }
        auto t = std::time(nullptr);
        std::tm local{};
        localtime_s(&local, &t);
        out << std::put_time(&local, "%Y-%m-%d %H:%M:%S") << " +" << std::fixed << std::setprecision(3)
            << clockSeconds() << " " << msg << std::endl;
    }
};
static std::string version(const fs::path &path) {
    DWORD unused = 0;
    DWORD size = GetFileVersionInfoSizeW(path.c_str(), &unused);
    std::vector<BYTE> bytes(size);
    VS_FIXEDFILEINFO *info = nullptr;
    UINT len = 0;
    if (!size || !GetFileVersionInfoW(path.c_str(), 0, size, bytes.data()) ||
        !VerQueryValueW(bytes.data(), L"\\", reinterpret_cast<void **>(&info), &len) || len < sizeof(*info))
        return "unreported";
    return to_string(HIWORD(info->dwFileVersionMS)) + "." + to_string(LOWORD(info->dwFileVersionMS)) + "." +
           to_string(HIWORD(info->dwFileVersionLS)) + "." + to_string(LOWORD(info->dwFileVersionLS));
}
static void runtime(Log *log) {
    auto path = executableFolder() / L"SimConnect.dll";
    auto dll = LoadLibraryExW(path.c_str(), nullptr,
                              LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!dll)
        throw std::runtime_error("Cannot load x64 SimConnect.dll beside OpenFlyBy.exe. Rebuild with the MSFS "
                                 "2024 SDK. Windows error " +
                                 to_string(GetLastError()));
    if (log)
        log->write("Local SimConnect.dll " + version(path));
    for (auto entry : {"SimConnect_Open", "SimConnect_Close", "SimConnect_GetNextDispatch",
                       "SimConnect_CameraAcquire", "SimConnect_CameraRelease", "SimConnect_CameraSet",
                       "SimConnect_CameraGet", "SimConnect_CameraGetStatus",
                       "SimConnect_SubscribeToCameraStatusUpdate", "SimConnect_AddToDataDefinition",
                       "SimConnect_RequestDataOnSimObject", "SimConnect_SubscribeToSystemEvent"}) {
        if (!GetProcAddress(dll, entry))
            throw std::runtime_error(std::string("Incompatible SimConnect.dll. Missing ") + entry +
                                     ". Rebuild using a current MSFS 2024 SDK.");
    }
#ifdef OFB_CAMERA_FLOOR
    if (!GetProcAddress(dll, "SimConnect_CameraEnableFlag"))
        throw std::runtime_error("SDK mismatch. Rebuild with the matching SimConnect.dll.");
#endif
    // Keep this checked module loaded for all delay-loaded imports.
}
static std::string elevation(HANDLE process) {
    HANDLE token = nullptr;
    if (!process || !OpenProcessToken(process, TOKEN_QUERY, &token))
        return "unknown";
    TOKEN_ELEVATION info{};
    DWORD size = 0;
    BOOL ok = GetTokenInformation(token, TokenElevation, &info, sizeof(info), &size);
    CloseHandle(token);
    if (!ok)
        return "unknown";
    return info.TokenIsElevated ? "elevated" : "standard";
}

static bool msfsName(const wchar_t *base) {
    return _wcsicmp(base, L"FlightSimulator2024.exe") == 0;
}

// A foreground process can be visible in the process list even when the
// current account cannot read its full path. Match only the foreground PID.
static bool snapshotMatch(DWORD pid) {
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE)
        return false;
    PROCESSENTRY32W e{};
    e.dwSize = sizeof(e);
    bool match = false;
    for (BOOL ok = Process32FirstW(snapshot, &e); ok; ok = Process32NextW(snapshot, &e)) {
        if (e.th32ProcessID == pid) {
            match = msfsName(e.szExeFile);
            break;
        }
    }
    CloseHandle(snapshot);
    return match;
}

struct Panel {
    const Settings &cfg;
    Log &log;
    fs::path folder;
    Profile &profile;
    Session &sim;
    HWND hwnd = nullptr;
    bool closing = false, registered = false, focused = false;
    Commands commands{};
    KeyEdges keys{};
    HFONT heading = nullptr, emphasis = nullptr;
    std::string feedback;
    bool saveFailed = false;
    bool malformed = false;
    static constexpr Mode actions[] = {Mode::flyby, Mode::orbit, Mode::idle, Mode::probe};
    static constexpr COLORREF navy = RGB(9, 34, 60);
    static constexpr COLORREF cyan = RGB(112, 229, 242);
    Panel(Session &session, Log &logger, const fs::path &dir, Profile &ini, bool invalid)
        : cfg(session.settings()), log(logger), folder(dir), profile(ini), sim(session), malformed(invalid) {}
    ~Panel() {
        if (heading)
            DeleteObject(heading);
        if (emphasis)
            DeleteObject(emphasis);
    }
    void scale() {
        const auto dpi = GetDpiForWindow(hwnd);
        auto icon = [&](int metric) {
            auto side = GetSystemMetricsForDpi(metric, dpi);
            return LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDI_OPENFLYBY), IMAGE_ICON, side,
                              side, LR_SHARED);
        };
        SendMessageW(hwnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(icon(SM_CXSMICON)));
        SendMessageW(hwnd, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(icon(SM_CXICON)));
        auto font = CreateFontW(-MulDiv(13, dpi, 72), 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                                DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
        SendDlgItemMessageW(hwnd, 210, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
        if (heading)
            DeleteObject(heading);
        heading = font;
        auto bold = CreateFontW(-MulDiv(10, dpi, 72), 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                                DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
        SendDlgItemMessageW(hwnd, 303, WM_SETFONT, reinterpret_cast<WPARAM>(bold), TRUE);
        if (emphasis)
            DeleteObject(emphasis);
        emphasis = bold;
        InvalidateRect(hwnd, nullptr, TRUE);
    }
    void accessibleNames() {
        IAccPropServices *props = nullptr;
        if (FAILED(CoCreateInstance(CLSID_AccPropServices, nullptr, CLSCTX_INPROC_SERVER,
                                    IID_IAccPropServices, reinterpret_cast<void **>(&props))))
            return;
        auto label = [&](int id, const wchar_t *text) {
            props->SetHwndPropStr(GetDlgItem(hwnd, id), static_cast<DWORD>(OBJID_CLIENT), CHILDID_SELF,
                                  PROPID_ACC_NAME, text);
        };
        label(308, L"Decrease ground distance by 50 metres");
        label(309, L"Increase ground distance by 50 metres");
        label(306, L"Decrease airborne distance by 50 metres");
        label(307, L"Increase airborne distance by 50 metres");
        label(311, L"Record Flyby shortcut");
        label(312, L"Record Orbit shortcut");
        label(313, L"Record Release shortcut");
        label(321, L"Pick a Flyby function key");
        label(322, L"Pick an Orbit function key");
        label(323, L"Pick a Release function key");
        props->Release();
    }

    Bindings pending{};
    int recording = -1;
    int capturedKey = 0;
    static constexpr int pick = 321;

    // Modifiers have independent left and right states. Raw input can report
    // the generic key with the side encoded by an extended flag or scan code.
    struct ModifierState {
        std::array<bool, 8> down{};
        static constexpr int sides[] = {VK_LCONTROL, VK_RCONTROL, VK_LSHIFT, VK_RSHIFT,
                                        VK_LMENU,    VK_RMENU,    VK_LWIN,   VK_RWIN};
        void sample() {
            for (size_t i = 0; i < down.size(); ++i)
                down[i] = (GetAsyncKeyState(sides[i]) & 0x8000) != 0;
        }
        unsigned mask() const {
            unsigned result = 0;
            for (size_t i = 0; i < down.size(); ++i)
                if (down[i])
                    result |= 1u << (i / 2);
            return result;
        }
        bool update(int vk, bool pressed, bool extended, int scan) {
            if (vk == VK_CONTROL)
                vk = extended ? VK_RCONTROL : VK_LCONTROL;
            if (vk == VK_MENU)
                vk = extended ? VK_RMENU : VK_LMENU;
            if (vk == VK_SHIFT)
                vk = scan == 0x36 ? VK_RSHIFT : VK_LSHIFT;
            for (size_t i = 0; i < down.size(); ++i)
                if (vk == sides[i]) {
                    down[i] = pressed;
                    return true;
                }
            return false;
        }
    } rawMods, recorderMods;

    void labels() {
        for (int i = 0; i < 3; ++i) {
            auto key = cfg.keys[i].text();
            // The editor always shows the complete, canonical INI name.
            const auto num = key.find("Num");
            if (num != std::string::npos && key.size() > 18) {
                constexpr const char *names[] = {"Num*", "Num+", "NSep", "Num-", "Num.", "Num/"};
                int vk = cfg.keys[i].vk;
                if (vk >= VK_MULTIPLY && vk <= VK_DIVIDE)
                    key.replace(num, key.size() - num, names[vk - VK_MULTIPLY]);
            }
            auto label = std::string("&") + (i == 2 ? "Release" : name(actions[i])) + "\n" + key;
            SetDlgItemTextA(hwnd, 301 + i, label.c_str());
        }
    }
    void stage(Bindings values) {
        recording = -1;
        pending = values;
        for (int i = 0; i < 3; ++i) {
            SetDlgItemTextA(hwnd, 311 + i, pending[i].text().c_str());
            SendDlgItemMessageW(hwnd, pick + i, CB_SETCURSEL, 0, 0);
        }
        feedback.clear();
        saveFailed = false;
        validate();
    }
    void cancelCapture() {
        if (recording >= 0)
            stage(pending);
    }
    void arm(int index) {
        const bool same = recording == index;
        cancelCapture();
        if (same || malformed)
            return;
        recording = index;
        capturedKey = 0;
        recorderMods.sample();
        SetDlgItemTextW(hwnd, 311 + index, L"Press shortcut...");
        validate();
    }
    bool recordMessage(const MSG &m) {
        if (m.message != WM_KEYDOWN && m.message != WM_SYSKEYDOWN && m.message != WM_KEYUP &&
            m.message != WM_SYSKEYUP)
            return false;
        const bool make = m.message == WM_KEYDOWN || m.message == WM_SYSKEYDOWN;
        const int vk = static_cast<int>(m.wParam);
        if (capturedKey && vk == capturedKey) {
            if (!make || (m.lParam & (1L << 30))) {
                if (!make)
                    capturedKey = 0;
                return true;
            }
            capturedKey = 0;
        }
        if (recording < 0) {
            // Swallow the trailing Alt release from a recorded system key.
            if (!make && (vk == VK_MENU || vk == VK_LMENU || vk == VK_RMENU) && (recorderMods.mask() & alt)) {
                recorderMods.update(vk, false, (m.lParam & (1L << 24)) != 0, 0);
                return true;
            }
            return false;
        }
        if (recorderMods.update(vk, make, (m.lParam & (1L << 24)) != 0, (m.lParam >> 16) & 255))
            return true;
        if (!make || (m.lParam & (1L << 30)))
            return true;
        if (vk == VK_ESCAPE || vk == VK_TAB) {
            cancelCapture();
            return vk == VK_ESCAPE;
        }
        Shortcut value{vk, recorderMods.mask()};
        if (!value.valid()) {
            SetDlgItemTextW(hwnd, 311 + recording, L"Try another key...");
            return true;
        }
        capturedKey = vk;
        pending[recording] = value;
        stage(pending);
        return true;
    }
    void display(int id, const std::string &text) {
        char current[512]{};
        GetDlgItemTextA(hwnd, id, current, sizeof current);
        if (text != current)
            SetDlgItemTextA(hwnd, id, text.c_str());
    }
    bool validate() {
        const auto &selected = pending;
        const auto conflict = shortcutError(selected);
        bool busy = sim.busy() || commands.next.has_value();
        EnableWindow(GetDlgItem(hwnd, 317), !busy);
        bool changed = selected != cfg.keys;
        bool valid = !malformed && recording < 0 && !busy && changed && conflict.empty();
        EnableWindow(GetDlgItem(hwnd, 316), valid);
        EnableWindow(GetDlgItem(hwnd, 315), changed || recording >= 0);
        EnableWindow(GetDlgItem(hwnd, 310), !malformed);
        std::string hint = malformed ? "Invalid profile. Using defaults temporarily. Fix the INI and restart."
                           : recording >= 0 ? "Press a letter, digit, F-key or numpad key with optional "
                                              "Ctrl, Shift or Alt. Esc cancels recording."
                           : saveFailed        ? feedback
                           : !conflict.empty() ? conflict
                           : changed && busy   ? "Release the camera before applying changes."
                           : !feedback.empty() ? feedback
                           : changed
                               ? "Apply to save shortcuts. Check for duplicate bindings in MSFS."
                               : "Defaults: F3 / F4 / F1. Check MSFS bindings, especially F1 for throttle.";
        display(206, hint);
        return valid;
    }
    void save(Edit edit) {
        const bool keyboard = edit == Edit::shortcuts;
        if (malformed || (keyboard && !validate()))
            return;
        auto requested = cfg;
        if (keyboard)
            requested.keys = pending;
        try {
            profile.save(edit, requested);
            if (keyboard) {
                sim.setKeys(requested.keys);
                keys.rebind({pressed(0), pressed(1), pressed(2)}, commands);
                labels();
            }
            saveFailed = false;
            feedback = keyboard ? "Keyboard shortcuts saved. Focus MSFS to use them."
                                : "Flyby distances saved as defaults.";
        } catch (const std::exception &e) {
            saveFailed = true;
            feedback = e.what();
        }
        log.write(feedback);
        validate();
    }
    void adjust(int id) {
        if (id == 308 || id == 309)
            sim.adjustGroundRange(id == 308 ? -50 : 50);
        else
            sim.adjustRange(id == 306 ? -50 : 50);
        saveFailed = false;
        feedback = "Temporary distances. Save them to use them after restart.";
        showRange();
        validate();
    }
    void refresh(double now) {
        auto status = sim.state(now);
        display(201, status);
        display(202, !log.available() ? "Cannot write local logs. Check folder permissions."
                     : mismatch       ? "MSFS is elevated. Run both normally or use the camera buttons."
                     : lookupFailed && !status.starts_with("Waiting for MSFS")
                         ? "Cannot verify MSFS focus. Use the camera buttons."
                     : focused ? (registered ? "MSFS focused. Raw Input and polling active."
                                             : "MSFS focused. Polling only.")
                               : "Focus MSFS to use shortcuts. The camera buttons also work here.");
        validate();
    }
    DWORD lastPid = 0;
    double recheck = 0;
    bool mismatch = false, lookupFailed = false;
    std::string ownLevel = elevation(GetCurrentProcess());
    std::string lastDecision;

    void command(int i, const char *source = nullptr) {
        log.write((source ? "Key " + cfg.keys[i].text() + " via " + source : std::string("Button")) + " -> " +
                  (i == 2 ? "Release" : name(actions[i])));
        commands.push(actions[i]);
    }
    bool pressed(int i) const { return (GetAsyncKeyState(cfg.keys[i].vk) & 0x8000) != 0; }
    void focus(double now, int incoming = -1) {
        DWORD pid = 0;
        GetWindowThreadProcessId(GetForegroundWindow(), &pid);
        if (pid == lastPid && now < recheck)
            return;
        lastPid = pid;
        recheck = now + 2;
        bool active = false;
        lookupFailed = false;
        mismatch = false;
        std::string decision = "Focus outside MSFS";
        if (pid && pid != GetCurrentProcessId()) {
            HANDLE proc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
            wchar_t path[32768]{};
            DWORD count = 32768;
            bool readable = proc && QueryFullProcessImageNameW(proc, 0, path, &count);
            DWORD error = readable ? 0 : GetLastError();
            active = readable ? msfsName(fs::path(path).filename().c_str()) : snapshotMatch(pid);
            if (active) {
                auto simLevel = elevation(proc);
                mismatch = simLevel == "elevated" && ownLevel == "standard";
                decision = "MSFS focused via " + std::string(readable ? "process path" : "PID snapshot") +
                           ", MSFS=" + simLevel + ", OpenFlyBy=" + ownLevel;
            } else if (!readable) {
                lookupFailed = true;
                decision = "Cannot identify foreground process, error=" + to_string(error);
            }
            if (proc)
                CloseHandle(proc);
        }
        if (lastDecision != decision) {
            log.write(decision);
            lastDecision = decision;
        }
        if (active != focused) {
            focused = active;
            // Do not trigger an old press when returning from another window.
            if (focused)
                for (int i = 0; i < 3; ++i)
                    if (cfg.keys[i].vk != incoming && pressed(i))
                        keys.poll(i, true, false);
        }
    }

    void poll(double now) {
        focus(now);
        ModifierState sampled;
        sampled.sample();
        const auto mask = sampled.mask();
        // One sample per distinct base key, even with multiple combinations.
        std::array<bool, 3> held{};
        for (int i = 0; i < 3; ++i) {
            int j = 0;
            while (j < i && cfg.keys[j].vk != cfg.keys[i].vk)
                ++j;
            held[i] = j == i ? pressed(i) : held[j];
            if (keys.event(i, cfg.keys[i], held[i], mask, focused, true))
                command(i, "poll");
        }
    }
    void raw(HRAWINPUT input) {
        RAWINPUT event{};
        UINT size = sizeof(event);
        if (GetRawInputData(input, RID_INPUT, &event, &size, sizeof(RAWINPUTHEADER)) == UINT(-1) ||
            event.header.dwType != RIM_TYPEKEYBOARD)
            return;
        const auto &k = event.data.keyboard;
        bool make = (k.Flags & RI_KEY_BREAK) == 0;
        if (rawMods.update(k.VKey, make, (k.Flags & RI_KEY_E0) != 0, k.MakeCode))
            return;
        for (int i = 0; i < 3; ++i) {
            if (k.VKey != cfg.keys[i].vk)
                continue;
            focus(clockSeconds(), k.VKey);
            if (keys.event(i, cfg.keys[i], make, rawMods.mask(), focused, false))
                command(i, "raw");
        }
    }
    void showRange() {
        const std::string groundLabel = std::to_string(std::lround(cfg.groundDistance)) + " m";
        SetDlgItemTextA(hwnd, 205, groundLabel.c_str());
        EnableWindow(GetDlgItem(hwnd, 308), cfg.groundDistance > 100);
        EnableWindow(GetDlgItem(hwnd, 309), cfg.groundDistance < 10000);
        const double metres = cfg.repeatDistance;
        const std::string label = metres ? std::to_string(std::lround(metres)) + " m" : "Timed";
        SetDlgItemTextA(hwnd, 204, label.c_str());
        EnableWindow(GetDlgItem(hwnd, 306), metres > cfg.minimumRange());
        EnableWindow(GetDlgItem(hwnd, 307), metres > 0 && metres < 10000);
    }
    static INT_PTR CALLBACK dialog(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
        if (msg == WM_INITDIALOG) {
            SetWindowLongPtrW(w, GWLP_USERDATA, lp);
            return TRUE;
        }
        auto self = reinterpret_cast<Panel *>(GetWindowLongPtrW(w, GWLP_USERDATA));
        if (!self)
            return FALSE;
        if (msg == WM_INPUT_DEVICE_CHANGE) {
            self->cancelCapture();
            self->rawMods.sample();
            self->keys.rebind({self->pressed(0), self->pressed(1), self->pressed(2)}, self->commands);
            self->focused = false;
            self->recheck = 0;
            return TRUE;
        }
        if (msg == WM_ACTIVATE && LOWORD(wp) == WA_INACTIVE) {
            self->cancelCapture();
            self->capturedKey = 0;
            self->recorderMods = {};
        }
        if (msg == WM_COMMAND && LOWORD(wp) == IDCANCEL && self->pending != self->cfg.keys) {
            self->stage(self->cfg.keys);
            return TRUE;
        }
        if (msg == WM_CLOSE || (msg == WM_COMMAND && LOWORD(wp) == IDCANCEL)) {
            self->closing = true;
            return TRUE;
        }

        if (msg == WM_DPICHANGED) {
            PostMessageW(w, WM_APP + 1, 0, 0);
            return FALSE;
        }
        if (msg == WM_APP + 1) {
            self->scale();
            return TRUE;
        }
        if (msg == WM_DRAWITEM && wp == 200) {
            auto &item = *reinterpret_cast<DRAWITEMSTRUCT *>(lp);
            SetDCBrushColor(item.hDC, navy);
            FillRect(item.hDC, &item.rcItem, reinterpret_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
            int size = item.rcItem.bottom * 2 / 3;
            auto logo =
                static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDI_OPENFLYBY),
                                              IMAGE_ICON, size, size, LR_SHARED));
            DrawIconEx(item.hDC, item.rcItem.bottom / 4, item.rcItem.bottom / 6, logo, size, size, 0, nullptr,
                       DI_NORMAL);
            return TRUE;
        }
        if (msg == WM_CTLCOLORSTATIC) {
            int id = GetDlgCtrlID(reinterpret_cast<HWND>(lp));
            if (id == 201 || id == 210) {
                HDC dc = reinterpret_cast<HDC>(wp);
                SetTextColor(dc, id == 201 ? cyan : RGB(255, 255, 255));
                SetBkColor(dc, navy);
                SetDCBrushColor(dc, navy);
                return reinterpret_cast<INT_PTR>(GetStockObject(DC_BRUSH));
            }
        }
        if (msg == WM_COMMAND && HIWORD(wp) == CBN_SETFOCUS) {
            self->cancelCapture();
            return TRUE;
        }
        if (msg == WM_COMMAND && HIWORD(wp) == CBN_SELCHANGE) {
            int index = LOWORD(wp) - pick;
            if (index >= 0 && index < 3) {
                int n = static_cast<int>(SendDlgItemMessageW(w, pick + index, CB_GETCURSEL, 0, 0));
                if (n >= 1 && n <= 24)
                    self->pending[index] = functionKey(n);
                self->stage(self->pending);
            }
            return TRUE;
        }
        if (msg == WM_COMMAND && HIWORD(wp) == BN_CLICKED) {
            int id = LOWORD(wp);
            if (id >= 311 && id <= 313) {
                self->arm(id - 311);
                return TRUE;
            }
            self->cancelCapture();
            if (id >= 301 && id <= 304)
                self->command(id - 301);
            if (id >= 306 && id <= 309)
                self->adjust(id);
            if (id == 310)
                self->save(Edit::distances);
            if (id == 314)
                self->stage(Settings{}.keys);
            if (id == 315)
                self->stage(self->cfg.keys);
            if (id == 316)
                self->save(Edit::shortcuts);
            if (id == 317 && !self->sim.busy() && !self->commands.next)
                startup::manage(w);
            if (id == 305)
                ShellExecuteW(w, L"open", self->folder.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
            return TRUE;
        }
        return FALSE;
    }
    void show(HINSTANCE h, bool visible = true, bool minimized = false) {
        hwnd = CreateDialogParamW(h, MAKEINTRESOURCEW(101), nullptr, dialog, reinterpret_cast<LPARAM>(this));
        if (!hwnd)
            throw std::runtime_error("Could not create control panel");
        scale();
        labels();
        accessibleNames();
        rawMods.sample();
        if (malformed) {
            for (int i = 0; i < 3; ++i) {
                EnableWindow(GetDlgItem(hwnd, 311 + i), FALSE);
                EnableWindow(GetDlgItem(hwnd, pick + i), FALSE);
            }
            EnableWindow(GetDlgItem(hwnd, 314), FALSE);
        }
        for (int id = pick; id < pick + 3; ++id) {
            SendDlgItemMessageW(hwnd, id, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Pick F-key"));
            for (int key = 1; key <= 24; ++key) {
                auto value = "F" + to_string(key);
                SendDlgItemMessageA(hwnd, id, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(value.c_str()));
            }
        }
        stage(cfg.keys);
        auto dllVersion = version(executableFolder() / L"SimConnect.dll");
        auto runtimeLabel = dllVersion == "unreported" ? std::string("MSFS SDK " OFB_SDK_VERSION)
                                                       : "SimConnect " + dllVersion;
        SetDlgItemTextA(hwnd, 207, runtimeLabel.c_str());
        refresh(clockSeconds());
        RAWINPUTDEVICE keyboard{1, 6, RIDEV_INPUTSINK | RIDEV_DEVNOTIFY, hwnd};
        registered = RegisterRawInputDevices(&keyboard, 1, sizeof keyboard) != FALSE;
        DWORD rawError = registered ? 0 : GetLastError();
        log.write("OpenFlyBy=" + ownLevel + ", configured-key polling enabled");
        log.write(registered ? "Windows Raw Input ready"
                             : "Raw Input registration failed, using polling. Error " + to_string(rawError));
        showRange();
        if (visible) {
            ShowWindow(hwnd, minimized ? SW_SHOWMINNOACTIVE : SW_SHOWNORMAL);
            SendMessageW(hwnd, WM_NEXTDLGCTL, reinterpret_cast<WPARAM>(GetDlgItem(hwnd, 303)), TRUE);
        }
    }
    void run(HANDLE wake) {
        double nextRefresh = 0, shutdown = 0;
        while (true) {
            MSG m{};
            for (int i = 0; i < 128 && PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE); ++i) {
                if (m.message == WM_QUIT)
                    closing = true;
                else if (m.message == WM_INPUT && m.hwnd == hwnd) {
                    raw(reinterpret_cast<HRAWINPUT>(m.lParam));
                    DefWindowProcW(hwnd, m.message, m.wParam, m.lParam);
                } else if (recordMessage(m)) {
                    continue;
                } else if (!IsDialogMessageW(hwnd, &m)) {
                    TranslateMessage(&m);
                    DispatchMessageW(&m);
                }
            }
            double now = clockSeconds();
            if (!closing)
                poll(now);
            if (closing && !shutdown) {
                shutdown = now + 1.6;
                log.write("Closing");
            }
            sim.pump(now, commands.take(), closing);
            if (closing && (!sim.busy() || now >= shutdown))
                break;
            if (now >= nextRefresh) {
                this->refresh(now);
                nextRefresh = now + .2;
            }
            MsgWaitForMultipleObjectsEx(1, &wake, focused ? 10 : 50, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
        }
        DestroyWindow(hwnd);
    }
};
int WINAPI wWinMain(HINSTANCE h, HINSTANCE, PWSTR arguments, int) {
    if (arguments && std::wcscmp(arguments, L"--check-runtime") == 0) {
        try {
            runtime(nullptr);
            return 0;
        } catch (const std::exception &e) {
            std::fprintf(stderr, "%s\n", e.what());
            return 2;
        }
    }
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    const bool automatic = arguments && std::wcscmp(arguments, L"--autostart") == 0;
    HANDLE instance = CreateMutexW(nullptr, FALSE, L"Local\\OpenFlyBy-v01");
    if (!instance || GetLastError() == ERROR_ALREADY_EXISTS) {
        if (automatic && instance) { CloseHandle(instance); return 0; }
        MessageBoxW(nullptr, L"OpenFlyBy is already open or could not start.", L"OpenFlyBy", MB_OK);
        return 1;
    }
    const auto com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    try {
        auto dir = storage();
        Log log(dir);
        log.write(OFB_TITLE " / MSFS SDK " OFB_SDK_VERSION);
        runtime(&log);
        auto path = dir / L"OpenFlyBy.ini";
        Profile profile(path);
        Settings cfg;
        bool invalid = false;
        try {
            if (!fs::exists(path))
                fs::copy_file(executableFolder() / L"OpenFlyBy.ini", path);
            cfg = profile.load();
        } catch (const std::exception &e) {
            invalid = true;
            log.write(std::string("Using temporary defaults. ") + e.what());
        }
        log.write(cfg.summary());
        HANDLE wake = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        if (!wake)
            throw std::runtime_error("Cannot create SimConnect notification event");
        {
            Session sim(cfg, wake, [&](const std::string &s) { log.write(s); });
            Panel panel(sim, log, dir, profile, invalid);
            panel.show(h, true, automatic);
            panel.run(wake);
        }
        CloseHandle(wake);
        log.write("Closed");
    } catch (const std::exception &e) {
        MessageBoxA(nullptr, e.what(), OFB_TITLE, MB_ICONERROR);
        return 1;
    }
    if (SUCCEEDED(com))
        CoUninitialize();
    CloseHandle(instance);
    return 0;
}
