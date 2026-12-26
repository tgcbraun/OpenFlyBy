#include "control.hpp"
#include <chrono>

namespace ofb {
static std::string label(Owner o) {
    switch (o) {
    case Owner::free:
        return "Free";
    case Owner::us:
        return "Owned";
    case Owner::other:
        return "Other client";
    case Owner::disabled:
        return "Disabled in MSFS";
    default:
        return "Awaiting status";
    }
}
void Control::note(const std::string &s) {
    io.log("shot=" + std::to_string(serial) + " " + s);
}
std::string Control::state(double now) const {
    if (!online)
        return "Waiting for MSFS 2024";
    if (releasing) return "Releasing camera";
    if (owner == Owner::disabled) return "Camera disabled in MSFS";
    if (owner == Owner::other) return "Camera in use by another application";
    if (!live) return "Connected  /  Load a flight";
    if (suspended) return "Camera suspended  /  Release available";
    if (paused) return "Flight paused";
    if (game) return "Simulator controls the camera";
    if (owner == Owner::unknown) return "Checking camera access";
    if (!last || now - received > 1) return "Waiting for aircraft data";
    if (desired != Mode::idle && owner != Owner::us) return "Acquiring camera";
    std::string phase = desired == Mode::idle ? "Ready" : std::string(name(desired)) + " active";
    return phase + (last->ground ? "  /  On ground" : "  /  Airborne");
}
void Control::connection(bool up) {
    online = up;
    owner = Owner::unknown;
    live = false;
    paused = game = true;
    suspended = releasing = recovering = sent = false;
    desired = Mode::idle;
    last.reset();
    shot.reset();
    releases = 0;
    note(up ? "Connected, waiting for flight and camera status" : "Disconnected, cleared all requests");
}
void Control::flight(bool running, double now) {
    live = running;
    last.reset();
    if (!running)
        stop("Flight stopped or changed", now);
}
void Control::interrupt() {
    resumeStart.reset();
    if (desired == Mode::idle || suspended)
        return;
    suspended = resetClock = true;
    note("Suspended by simulator");
}
void Control::pause(bool p) {
    paused = p;
    if (p)
        interrupt();
}
void Control::relinquish(double now) {
    if (!releasing) {
        deadline = now + 1.5;
        releases = 0;
    }
    releasing = true;
    ++releases;
    note("Release requested");
    if (!io.release())
        recovering = true;
}
void Control::stop(const std::string &why, double now) {
    if (desired == Mode::idle)
        return;
    note(why);
    desired = Mode::idle;
    shot.reset();
    suspended = sent = false;
    // Drop queued claims too, even if an acquisition is still in flight.
    if (online && owner != Owner::disabled)
        relinquish(now);
}
void Control::status(Owner o, bool g, double now) {
    if (owner != o || game != g)
        note("Camera " + label(o) + (g ? ", simulator controls view" : ""));
    bool wasOurs = owner == Owner::us;
    owner = o;
    game = g;
    if (desired == Mode::idle) {
        if (owner == Owner::us) {
            if (!releasing || releases < 2)
                relinquish(now);
        } else if (releasing && o != Owner::unknown) {
            releasing = false;
            note("Release confirmed");
        }
        return;
    }
    if (o != Owner::us) {
        if (o == Owner::free && !wasOurs && !sent && !shot)
            return;
        if (o == Owner::free || o == Owner::disabled) {
            desired = Mode::idle;
            shot.reset();
            suspended = sent = false;
            note("Ownership revoked, request cancelled");
        } else
            stop("Lost camera, cancelling request", now);
        return;
    }
    if (blocked())
        interrupt();
}
void Control::command(Mode m, double now) {
    if (m == Mode::idle) {
        if (desired == Mode::idle)
            note("Release while idle");
        stop("Release command", now);
        return;
    }
    auto reject = [&](const std::string &s) { note(std::string(name(m)) + " rejected - " + s); };
    if (!online || recovering || releasing || !live)
        return reject("no ready flight or releasing");
    if (owner != Owner::free && owner != Owner::us)
        return reject(label(owner));
    if (blocked())
        return reject("paused or simulator controls view");
    if (!last || now - received > 1)
        return reject("missing or stale telemetry");
    if (last->ground && m == Mode::probe)
        return reject("camera test requires airborne flight");
    if (m == Mode::flyby && !last->ground && last->speed < cfg.minSpeed)
        return reject("ground speed below minimum");
    if (m == Mode::orbit && m == desired)
        return note("Orbit already requested");
    bool acquire = desired == Mode::idle;
    desired = m;
    ++serial;
    passNumber = 0;
    note(std::string(name(m)) + " accepted, sample age " + std::to_string(now - received) + "s");
    shot.reset();
    sent = suspended = false;
    resetClock = true;
    if (acquire || owner == Owner::us)
        deadline = now + 3;
    if (acquire) {
        note("Acquisition requested");
        if (!io.acquire())
            stop("Acquisition failed", now);
    }
}
void Control::tick(double now) {
    if (releasing && now >= deadline && !recovering) {
        note("Release acknowledgement timed out, resetting connection");
        recovering = true;
    }
    if (desired == Mode::idle)
        return;
    if (desired == Mode::probe && sent && now >= probeEnd)
        return stop("Camera test complete", now);
    if (!sent && now >= deadline)
        return stop("Acquisition timed out", now);
    if (blocked())
        return;
    // The simulator can unpause before it delivers the first new frame.
    if (suspended && !resumeStart)
        resumeStart = now;
    if (suspended ? now - *resumeStart > 1 : (!last || now - received > 1))
        stop("Stale telemetry", now);
}
void Control::sample(const Sample &a, double now) {
    if (!online || !live)
        return;
    if (!a.valid()) {
        last.reset();
        stop("Invalid telemetry", now);
        return;
    }
    if (a.ground && desired == Mode::probe)
        stop("Camera test requires airborne flight", now);
    if (last && desired != Mode::idle) {
        auto d = delta(last->p, a.p);
        double dt = a.time - last->time;
        double maxStep = 300 + std::max(a.speed, last->speed) * std::clamp(dt, 0., 5.) * 2;
        if (dt < -.001 || (!suspended && dt > 5) || std::hypot(d.east, d.north, d.up) > maxStep)
            stop("Position or clock discontinuity", now);
    }
    if (last && last->ground != a.ground && desired == Mode::flyby) {
        note(a.ground ? "Touchdown, next pass uses ground range"
                      : "Liftoff, next pass uses airborne range");
        // On landing do not leave a distant airborne camera active if
        // the aircraft brakes to a stop before reaching its exit range.
        if (a.ground && shot && !shot->onGroundPass()) {
            shot.reset();
            sent = false;
            resetClock = true;
            deadline = now + 3;
        }
    }
    last = a;
    received = now;
    tick(now);
    if (desired == Mode::idle || owner != Owner::us || blocked() || releasing || recovering)
        return;
    if (suspended) {
        note("Resuming on fresh sample");
        suspended = false;
        resumeStart.reset();
    }
    if (desired == Mode::probe && sent)
        return;
    if (!shot) {
        if (desired == Mode::flyby && !a.ground && a.speed < cfg.minSpeed)
            return stop("Too slow to start flyby", now);
        // Vary even a cold start at the same parked position. Motion itself
        // uses only sim time and the per-activation random stream.
        unsigned seed = desired == Mode::cinematic
            ? static_cast<unsigned>(std::chrono::steady_clock::now().time_since_epoch().count()) ^ serial
            : 0;
        shot.emplace(desired, cfg, a, seed);
    }
    double dt = resetClock ? 0 : std::max(0., a.time - simTime);
    resetClock = false;
    simTime = a.time;
    auto pose = shot->frame(a, dt);
    const bool repeat = !pose && shot->readyForNextPass();
    if (repeat) {
        if (!a.ground && a.speed < cfg.minSpeed)
            return stop("Too slow for another flyby", now);
        // Same acquisition and same output frame. Recompute the observer
        // from the latest position, track, climb and next-pass setting.
        shot.emplace(Mode::flyby, cfg, a);
        pose = shot->frame(a, 0);
    }
    if (!pose)
        return stop("Pass complete or no progress before time limit", now);
    if (!io.send(*pose))
        return stop("Camera write failed", now);
    if (!sent || repeat) {
        sent = true;
        probeEnd = now + 2;
        if (desired == Mode::flyby) {
            ENU d = delta(a.p, pose->eye);
            ++passNumber;
            note("First pose sent, Flyby pass=" + std::to_string(passNumber) +
                 (pose->groundPass ? " ground" : " airborne") +
                 (pose->frame == Frame::fixedTracking ? " target=aircraft" : " target=world") +
                 " speed m/s=" + std::to_string(a.speed) +
                 " lead m=" + std::to_string(pose->lead) +
                 " range m=" + std::to_string(std::hypot(d.east, d.north, d.up)) +
                 (a.speed >= 1.0 ? " pass in sim s=" + std::to_string(pose->lead / a.speed)
                                 : " holding or slow taxi"));
        } else if (desired == Mode::orbit) {
            note(pose->frame == Frame::attached ? "First pose sent, Orbit aircraft-relative"
                                                : "First pose sent, Orbit world");
        } else if (desired == Mode::cinematic) {
            note("First pose sent, Cinematic aircraft-relative");
        } else note("First pose sent");
    }
}
} // namespace ofb
