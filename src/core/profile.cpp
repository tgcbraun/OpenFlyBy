#include "profile.hpp"
#include <fstream>
#include <iomanip>
#include <map>
#include <sstream>
#include <stdexcept>
#include <cstdio>
#include <random>

namespace fs = std::filesystem;
namespace ofb {
static std::string readBytes(const fs::path &path) {
    std::ifstream in(path, std::ios::binary);
    if (!in)
        throw std::runtime_error("Cannot read the settings file. Check access and retry.");
    std::string data;
    char buffer[8192];
    while (in.read(buffer, sizeof buffer))
        data.append(buffer, sizeof buffer);
    if (!in.eof() || in.bad())
        throw std::runtime_error("Settings read failed.");
    data.append(buffer, static_cast<size_t>(in.gcount()));
    return data;
}
static Settings parse(const std::string &text) {
    std::istringstream input(text);
    return Settings::parse(input);
}
Settings Profile::load() {
    loaded = false;
    source = readBytes(path);
    auto settings = parse(source);
    loaded = true;
    return settings;
}
static std::string number(double v) {
    std::ostringstream s;
    s << std::setprecision(17) << v;
    return s.str();
}

// Only replace value spans. Preserve the BOM, whitespace, comments, mixed
// line endings and all keys outside the requested change.
static std::string patched(std::string text, const std::string &section,
                           std::map<std::string, std::string> values) {
    const std::string eol = text.find("\r\n") == text.npos ? "\r\n" : "\n";
    size_t pos = text.starts_with("\xEF\xBB\xBF") ? 3 : 0;
    size_t insert = text.npos;
    bool inside = false;
    while (pos < text.size()) {
        auto end = text.find('\n', pos);
        std::string line = text.substr(pos, end - pos);
        auto body = line.substr(0, line.find_first_of(";#"));
        auto first = body.find_first_not_of(" \t\r");
        if (first != body.npos) {
            body.erase(body.find_last_not_of(" \t\r") + 1);
            if (body[first] == '[') {
                inside = body.substr(first) == "[" + section + "]";
            } else if (inside) {
                auto eq = body.find('=');
                auto key = body.substr(first, body.find_last_not_of(" \t", eq - 1) + 1 - first);
                if (auto it = values.find(key); it != values.end()) {
                    auto start = body.find_first_not_of(" \t", eq + 1);
                    text.replace(pos + start, body.size() - start, it->second);
                    values.erase(it);
                    end = text.find('\n', pos);
                }
            }
        }
        pos = end == text.npos ? text.size() : end + 1;
        if (inside)
            insert = pos;
    }
    if (!values.empty()) {
        std::string extra;
        if (insert == text.npos) {
            insert = text.size();
            extra = "[" + section + "]" + eol;
        }
        if (insert && text[insert - 1] != '\n')
            extra = eol + extra;
        for (const auto &[key, value] : values)
            extra += key + "=" + value + eol;
        text.insert(insert, extra);
    }
    return text;
}

struct TempFile {
    fs::path file;
    TempFile(fs::path base, const std::string &bytes) : file(std::move(base)) {
        file += "." + std::to_string(std::random_device{}()) + ".tmp";
#ifdef _WIN32
        FILE *out = nullptr;
        _wfopen_s(&out, file.c_str(), L"wbx");
#else
        FILE *out = std::fopen(file.c_str(), "wbx");
#endif
        if (!out)
            throw std::runtime_error("Cannot create a temporary file. Check folder permissions.");
        bool ok = std::fwrite(bytes.data(), 1, bytes.size(), out) == bytes.size();
        if (std::fclose(out) || !ok) {
            cleanup();
            throw std::runtime_error("Write failed. Check free disk space and retry.");
        }
    }
    void cleanup() noexcept {
        std::error_code ec;
        if (!file.empty())
            fs::remove(file, ec);
    }
    ~TempFile() { cleanup(); }
    void replace(const fs::path &target, const std::string &reason) {
        std::error_code ec;
        fs::rename(file, target, ec);
        if (ec)
            throw std::runtime_error(reason + " Check read-only attributes and permissions (" +
                                     std::to_string(ec.value()) + ").");
        file.clear();
    }
};

void Profile::save(Edit edit, const Settings &draft) {
    if (!loaded)
        throw std::runtime_error("Fix the INI and restart before saving.");
    auto unchanged = [&] {
        if (readBytes(path) != source)
            throw std::runtime_error("INI changed outside OpenFlyBy. Restart to load it before saving.");
    };
    unchanged();
    std::string next;
    if (edit == Edit::shortcuts) {
        auto issue = shortcutError(draft.keys);
        if (!issue.empty())
            throw std::runtime_error(issue);
        next = patched(source, "hotkeys",
                       {{"flyby", draft.keys[0].text()},
                        {"orbit", draft.keys[1].text()},
                        {"exit", draft.keys[2].text()},
                        {"cinematic", draft.keys[3].text()}});
    } else {
        next = patched(source, "flyby",
                       {{"ground_distance_m", number(draft.groundDistance)},
                        {"airborne_range_m", number(draft.repeatDistance)}});
    }
    if (next == source)
        return;
    TempFile pending(path, next);
    const auto verified = readBytes(pending.file);
    if (verified != next)
        throw std::runtime_error("Could not verify the saved settings.");
    const auto check = parse(verified);
    if (edit == Edit::shortcuts
            ? check.keys != draft.keys
            : (check.groundDistance != draft.groundDistance || check.repeatDistance != draft.repeatDistance))
        throw std::runtime_error("The saved values did not match. Settings unchanged.");
    auto backup = path;
    backup += ".bak";
    TempFile previous(path, source);
    if (readBytes(previous.file) != source)
        throw std::runtime_error("Could not verify backup.");
    unchanged();
    previous.replace(backup, "Cannot save INI backup.");
    unchanged();
    pending.replace(path, "Cannot replace INI.");
    source.swap(next);
}
} // namespace ofb
