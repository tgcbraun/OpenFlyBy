#include "shortcut.hpp"
#include <algorithm>
#include <cctype>

namespace ofb {
namespace {
constexpr const char *operators[] = {"Multiply", "Add", "Separator", "Subtract", "Decimal", "Divide"};

std::string baseName(int vk) {
    if ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9'))
        return std::string(1, static_cast<char>(vk));
    if (vk >= 0x70 && vk <= 0x87)
        return std::string("F") + std::to_string(vk - 0x70 + 1);
    if (vk >= 0x60 && vk <= 0x69)
        return std::string("Num") + std::to_string(vk - 0x60);
    if (vk >= 0x6a && vk <= 0x6f)
        return std::string("Num") + operators[vk - 0x6a];
    return {};
}
std::string upper(std::string s) {
    for (auto &ch : s)
        ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
    return s;
}
} // namespace
bool Shortcut::valid() const {
    // Alt+F4 belongs to Windows. It must remain available to close the panel.
    return modifiers <= (ctrl | shift | alt) && !(vk == functionKey(4).vk && (modifiers & alt)) &&
           !baseName(vk).empty();
}
std::string Shortcut::text() const {
    std::string label;
    if (modifiers & ctrl)
        label += "Ctrl+";
    if (modifiers & shift)
        label += "Shift+";
    if (modifiers & alt)
        label += "Alt+";
    return label + baseName(vk);
}
std::optional<Shortcut> Shortcut::parse(const std::string &text) {
    unsigned mask = 0;
    size_t start = 0;
    for (;;) {
        auto sep = text.find('+', start);
        auto part = upper(text.substr(start, sep - start));
        part.erase(0, part.find_first_not_of(" \t"));
        if (part.empty())
            return {};
        part.erase(part.find_last_not_of(" \t") + 1);
        if (sep == text.npos) {
            if (part.starts_with("NUMPAD"))
                part.erase(3, 3);
            for (int vk = '0'; vk <= 0x87; ++vk) {
                Shortcut result{vk, mask};
                if (upper(baseName(vk)) == part && result.valid())
                    return result;
            }
            return {};
        }
        unsigned bit = 0;
        if (part == "CTRL" || part == "CONTROL")
            bit = ctrl;
        else if (part == "SHIFT")
            bit = shift;
        else if (part == "ALT")
            bit = alt;
        if (!bit || (mask & bit))
            return {};
        mask |= bit;
        start = sep + 1;
    }
}

std::string shortcutError(const Bindings &keys) {
    constexpr const char *names[] = {"Flyby", "Orbit", "Release", "Cinematic"};
    for (size_t i = 0; i < keys.size(); ++i) {
        if (!keys[i].valid())
            return "Choose a letter, digit, F1-F24 or numpad key. Avoid Alt+F4.";
        for (size_t j = 0; j < i; ++j)
            if (keys[j] == keys[i])
                return std::string(names[j]) + " and " + names[i] + " both use " + keys[i].text() +
                       ". Choose different shortcuts.";
    }
    return {};
}
} // namespace ofb
