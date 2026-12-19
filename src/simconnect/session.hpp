#pragma once
#include "control.hpp"
#include <windows.h>
#include <SimConnect.h>
#include <functional>
#include <utility>

namespace ofb {
class Session final : public Camera {
    enum Event : DWORD { running = 1, pauseState, aircraft, loaded, pulse };
    static constexpr DWORD definition = 1, request = 1;
    HANDLE sim = nullptr;
    HANDLE wake;
    std::function<void(const std::string &)> sink;
    Control control;
    unsigned connectionId = 0, frames = 0;
    bool floorRequested = false;
    bool broken = false, flying = false, opened = false, haveStatus = false;
    double retry = 0, backoff = 1, heartbeat = 0, previous = 0, maximum = 0, period = 0;
    std::optional<Sample> newest;
    Sample current{};
    bool check(HRESULT, const char *);
    bool subscribe();
    void receive(SIMCONNECT_RECV *, DWORD, double);
    void close(double);
    void telemetry(double);

  public:
    Session(Settings c, HANDLE event, std::function<void(const std::string &)> log)
        : wake(event), sink(std::move(log)), control(*this, c) {}
    ~Session() override;
    void pump(double now, std::optional<Mode> cmd, bool closing);
    const Settings &settings() const { return control.settings(); }
    void setKeys(const Bindings &keys) { control.setKeys(keys); }
    void adjustGroundRange(int change) { control.adjustGroundRange(change); }
    void adjustRange(int change) { control.adjustRange(change); }
    bool busy() const { return control.busy(); }
    std::string state(double t) const { return control.state(t); }
    bool acquire() override;
    bool release() override;
    bool send(const Pose &) override;
    void log(const std::string &) override;
};
} // namespace ofb
