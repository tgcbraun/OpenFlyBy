#pragma once
#include "flight.hpp"
#include <filesystem>
#include <utility>

namespace ofb {
enum class Edit { shortcuts, distances };

// Keep the exact original bytes separate from temporary changes made in flight.
class Profile {
    std::filesystem::path path;
    std::string source;
    bool loaded = false;

  public:
    explicit Profile(std::filesystem::path file) : path(std::move(file)) {}
    Settings load();
    void save(Edit edit, const Settings &draft);
};
} // namespace ofb
