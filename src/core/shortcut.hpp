#pragma once
#include <array>
#include <optional>
#include <string>

namespace ofb {
// Virtual-key numbers kept independent of windows.h for portable tests.
enum Modifier : unsigned { ctrl = 1, shift = 2, alt = 4, windowsKey = 8 };
struct Shortcut {
    int vk = 0;
    unsigned modifiers = 0;
    bool operator==(const Shortcut &) const = default;
    bool valid() const;
    std::string text() const;
    static std::optional<Shortcut> parse(const std::string &text);
};
constexpr Shortcut functionKey(int n) {
    return n >= 1 && n <= 24 ? Shortcut{0x70 + n - 1, 0} : Shortcut{};
}
using Bindings = std::array<Shortcut, 4>;
constexpr Bindings functions(int a, int b, int c, int cinematic = 5) {
    return {functionKey(a), functionKey(b), functionKey(c), functionKey(cinematic)};
}
std::string shortcutError(const Bindings &keys);
} // namespace ofb
