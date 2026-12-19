#pragma once
#include "flight.hpp"

namespace ofb {
enum class Owner { unknown, free, us, other, disabled };
struct Camera {
    virtual bool acquire() = 0;
    virtual bool release() = 0;
    virtual bool send(const Pose &) = 0;
    virtual void log(const std::string &) = 0;
    virtual ~Camera() = default;
};

// All wall times are monotonic seconds. Only Sample::time advances shot geometry.
class Control {
    Camera &io;
    Settings cfg;
    Mode desired = Mode::idle;
    Owner owner = Owner::unknown;
    bool online = false, live = false, paused = true, game = true, suspended = false;
    bool releasing = false, resetClock = true, sent = false, recovering = false;
    unsigned serial = 0, releases = 0, passNumber = 0;
    double received = 0, deadline = 0, simTime = 0, probeEnd = 0;
    std::optional<double> resumeStart;
    std::optional<Sample> last;
    std::optional<Shot> shot;
    void note(const std::string &);
    void interrupt();
    void relinquish(double);
    bool blocked() const { return paused || game; }

  public:
    Control(Camera &c, Settings s) : io(c), cfg(s) {}
    const Settings &settings() const { return cfg; }
    void setKeys(const Bindings &keys) { cfg.keys = keys; }
    void connection(bool up);
    void flight(bool running, double now);
    void pause(bool p);
    void status(Owner o, bool gameControlled, double now);
    void command(Mode m, double now);
    void adjustGroundRange(int change) {
        cfg.adjustGroundRange(change);
        note("Next ground range m=" + std::to_string(cfg.groundDistance));
    }
    void adjustRange(int change) {
        cfg.adjustRange(change);
        note("Next airborne range m=" + std::to_string(cfg.repeatDistance));
    }
    void stop(const std::string &why, double now);
    void sample(const Sample &, double now);
    void tick(double now);
    bool reconnect() const { return recovering; }
    bool busy() const { return desired != Mode::idle || releasing; }
    std::string state(double now) const;
};
} // namespace ofb
