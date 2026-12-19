#pragma once
#include <windows.h>
#include <filesystem>
#include <optional>
#include <string>

namespace startup {
using Path = std::filesystem::path;
using Bytes = std::optional<std::string>;
enum class Action { enable, disable, update };
struct Plan {
    Path file;
    Bytes before;
    std::string after;
    Action action;
};
bool detected(const Path &dir);
Plan preview(const Path &dir, const Path &exe);
Path commit(const Plan &plan);
void manage(HWND owner);
}
