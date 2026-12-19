#include "startup.hpp"
#include <fstream>
#include <iostream>
#include <vector>
#include <objbase.h>
using namespace startup;
namespace fs = std::filesystem;
static void check(bool result) {
    if (!result) throw std::runtime_error("Startup test failed");
}
template<class F> void rejects(F f) {
    try { f(); } catch (const std::runtime_error &) { return; }
    throw std::runtime_error("Expected refusal");
}
static std::string read(const Path &p) {
    std::ifstream in(p, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}
int wmain(int argc, wchar_t **argv) {
    CoInitialize(nullptr);
    auto dir = fs::current_path() / (L"test-profile-" + std::to_wstring(GetCurrentProcessId()));
    try {
        check(fs::create_directory(dir));
        auto exe = dir / L"A & B \u00fc \u65e5" / L"OpenFlyBy.exe";
        auto xml = dir / "exe.xml";
        rejects([&]{preview(dir, exe);});
        std::ofstream(dir / "UserCfg.opt") << "test";
        auto fresh = preview(dir, exe);
        check(!fs::exists(xml) && !fresh.before && fresh.action == Action::enable);
        check(commit(fresh).empty());
        auto other = dir / "OpenFlyBy.exe";
        auto update = preview(dir, other);
        check(update.action == Action::update);
        check(read(commit(update)) == fresh.after);
        check(preview(dir, other).action == Action::disable);
        rejects([&]{commit(update);});
        auto write = [&](const std::string &v){std::ofstream(xml, std::ios::binary) << v;};
        std::string head = "<SimBase.Document Type=\"Launch\">";
        std::string end = "</SimBase.Document>";
        std::string third = "<Launch.Addon><Name>Existing</Name><Path>C:\\a.exe</Path></Launch.Addon>";
        std::vector<std::string> fixtures{head + third + end,
            "\xef\xbb\xbf" + head + "\r\n<!-- Original -->\r\n" + third + end,
            "<?xml version=\"1.0\" encoding=\"Windows-1252\"?>\n" + head + "<!-- \xfc -->" + end};
        if (argc == 2) fixtures.push_back(read(argv[1]));
        for (auto &before : fixtures) {
            write(before);
            auto add = preview(dir, exe);
            check(add.action == Action::enable && read(xml) == before);
            check(read(commit(add)) == before && read(xml) == add.after);
            auto remove = preview(dir, exe);
            check(remove.action == Action::disable && remove.after == before);
            check(read(commit(remove)) == add.after && read(xml) == before);
        }
        for (const auto &bad : std::vector<std::string>{"", head, "<Other/>", "<!DOCTYPE x>" + head + end,
             head + "<Disabled>True</Disabled>" + end,
             head + "<Launch.Addon><Name>OpenFlyBy</Name></Launch.Addon>" + end,
             head + "<Launch.Addon><Path>C:\\OpenFlyBy.exe</Path></Launch.Addon>" + end,
             head + "<Launch.Addon><Name>OpenFlyBy</Name></Launch.Addon><Launch.Addon><Name>OpenFlyBy</Name></Launch.Addon>" + end}) {
            write(bad);
            rejects([&]{preview(dir, exe);});
            check(read(xml) == bad);
        }
        fs::remove_all(dir);
        std::cout << fixtures.size() << " round trips passed, including original byte and backup checks\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << "\n";
        return 1;
    }
    CoUninitialize();
}
