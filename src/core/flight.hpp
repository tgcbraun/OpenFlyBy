#pragma once
#include "shortcut.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <istream>
#include <numbers>
#include <optional>
#include <string>

namespace ofb {
constexpr double rad = std::numbers::pi / 180;
struct Settings {
    Bindings keys = functions(3, 4, 1);
    double lead = 5, minLead = 100, maxLead = 2000, side = 40, height = 10, minSpeed = 5;
    double departure = 8, limit = 30, flyFov = 50;
    double visibilityLimit = 400; // Timed, one-shot mode only.
    double repeatDistance = 500, groundDistance = 150, groundHeight = 3;
    void adjustGroundRange(int change) {
        groundDistance = std::clamp(groundDistance + change, 100., 10000.);
    }
    double minimumRange() const { return std::max(100., std::ceil(std::hypot(side, height)) + 10.); }
    void adjustRange(int change) {
        if (repeatDistance > 0)
            repeatDistance = std::clamp(repeatDistance + change, minimumRange(), 10000.);
    }
    bool trackAircraft = true;
    bool attachedOrbit = true;
    double radius = 100, orbitHeight = 15, rate = 10, orbitFov = 45;
    static Settings parse(std::istream &);
    std::string summary() const;
};

enum class Mode { idle, flyby, orbit, cinematic, probe };
inline const char *name(Mode m) {
    switch (m) {
    case Mode::flyby:
        return "Flyby";
    case Mode::orbit:
        return "Orbit";
    case Mode::cinematic:
        return "Cinematic";
    case Mode::probe:
        return "Camera test";
    default:
        return "Idle";
    }
}

// One command slot per pump. Release wins even when ordered before a start.
struct Commands {
    std::optional<Mode> next;
    void push(Mode m) {
        if (next != Mode::idle)
            next = m;
    }
    std::optional<Mode> take() {
        auto m = next;
        next.reset();
        return m;
    }
};
struct KeyEdges {
    std::array<bool, 4> down{}, seenByPoll{};
    void rebind(std::array<bool, 4> held, Commands &commands) {
        down = seenByPoll = held;
        if (commands.next != Mode::idle) commands.next.reset();
    }
    // Feed the base-key state to every binding with this key, even if its
    // modifiers differ. A change of modifiers alone cannot start a second action.
    bool event(size_t i, Shortcut binding, bool held, unsigned modifiers, bool focused, bool polling) {
        const bool eligible = focused && binding.modifiers == modifiers;
        return polling ? poll(i, held, eligible) : update(i, held, eligible);
    }
    // A blocked GetAsyncKeyState may return zero for every sample. Only
    // use its up state to clear a key that it actually saw pressed.
    bool poll(size_t i, bool pressed, bool eligible) {
        if (!pressed && !seenByPoll.at(i)) return false;
        seenByPoll[i] = pressed;
        return update(i, pressed, eligible);
    }
    bool update(size_t i, bool pressed, bool eligible) {
        bool fire = eligible && pressed && !down.at(i);
        down[i] = pressed;
        if (!pressed) seenByPoll[i] = false;
        return fire;
    }
};

struct Geo {
    double lat, lon, alt;
}; // degrees, degrees, metres MSL
struct Sample {
    Geo p;
    double track, speed, climb, heading, time, agl, ground;
    double pitch = 0, bank = 0; // MSFS angles in degrees, nose down and left positive.
    double span = 0; // Wing span in metres, optional for framing.
    bool valid() const;
};
struct ENU {
    double east, north, up;
};
Geo move(Geo origin, ENU offset);
ENU delta(Geo origin, Geo p);

struct BodyOffset {
    double right, up, forward;
};
BodyOffset bodyOffset(ENU world, const Sample &aircraft);
enum class Frame { world, fixedTracking, attached, probe };

struct Pose {
    Geo eye, target;
    double fov;
    Frame frame = Frame::world;
    BodyOffset offset{};
    double lead = 0;
    bool groundPass = false;
};

class Shot {
    Mode mode;
    Settings cfg;
    double bearing, elapsed = 0;
    struct Sequence {
        static constexpr int viewCount = 5;
        unsigned seed = 0;
        int view = -1;
        double side = 1, duration = 0, angle = 0, scale = 1;
        double taxi = 0, airborne = 0, cruise = 0, pace = 0;
        double draw();
        void next();
        void adapt(const Sample &, double weight);
    } sequence;
    Pose cinematic(const Sample &, double dt);
    Geo observer{};
    double lead = 0;
    std::optional<double> passed;
    double lastProgress = 0, nearest = 0, farthest = 0;
    bool outbound = false, repeatReady = false, groundPass = false;

  public:
    bool onGroundPass() const { return groundPass; }
    bool readyForNextPass() const { return repeatReady; }
    Shot(Mode, const Settings &, const Sample &, unsigned seed = 1);
    std::optional<Pose> frame(const Sample &, double dt);
};
} // namespace ofb
