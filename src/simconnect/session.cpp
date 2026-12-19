#include "session.hpp"
#include <cstring>
#include <sstream>
#include <iomanip>
#include <type_traits>

namespace ofb {
using std::to_string;
void Session::log(const std::string &text) {
    sink("link=" + to_string(connectionId) + " " + text);
}

bool Session::check(HRESULT result, const char *op) {
    if (SUCCEEDED(result))
        return true;
    std::ostringstream s;
    s << op << " failed, HRESULT 0x" << std::hex << static_cast<unsigned long>(result);
    log(s.str());
    return false;
}
bool Session::acquire() {
    floorRequested = false;
    return check(SimConnect_CameraAcquire(sim, "OpenFlyBy"), "CameraAcquire");
}
bool Session::release() {
    if (!check(SimConnect_CameraRelease(sim, ""), "CameraRelease"))
        return false;
    return check(SimConnect_CameraGetStatus(sim), "CameraGetStatus after release");
}

// SDK revisions have used both Pos and Position for the camera vector.
template <class T> static auto &position(T &data) {
    if constexpr (requires { data.Position; })
        return data.Position;
    else
        return data.Pos;
}
static void world(SIMCONNECT_DATA_XYZ &xyz, Geo p) {
    xyz.x = p.lat;
    xyz.y = p.lon;
    xyz.z = p.alt;
}
bool Session::send(const Pose &p) {
    if (!floorRequested && (p.groundPass || current.ground != 0)) {
        floorRequested = true;
#ifdef OFB_CAMERA_FLOOR
        if (check(SimConnect_CameraEnableFlag(sim, SIMCONNECT_CAMERA_FLAG_ABOVE_GROUND),
                  "CameraEnableFlag ABOVE_GROUND"))
            log("Ground camera requested MSFS terrain floor");
        else
            log("Terrain floor unavailable, using configured camera offsets");
#else
        log("SDK lacks terrain floor flag, using configured camera offsets");
#endif
    }
    SIMCONNECT_DATA_CAMERA data{};
    // Zero initialization selects the user aircraft for both reference object IDs.
    data.Fov = p.fov * rad;
    auto &xyz = position(data);
    if (p.frame == Frame::fixedTracking) {
        // Keep the eye on the ground/in world space. A zero SimObject target
        // lets MSFS aim at its current aircraft instead of last frame's LLA.
        data.PositionReferential = SIMCONNECT_POSITION_REFERENTIAL_WORLD;
        world(xyz, p.eye);
        data.RotationReferential = OFB_RELATIVE;
        data.RotationReferentialObjectId = SIMCONNECT_OBJECT_ID_USER;
    } else if (p.frame != Frame::world) {
        data.PositionReferential = OFB_RELATIVE;
        data.RotationReferential = OFB_RELATIVE;
        xyz.x = p.offset.right;
        xyz.y = p.offset.up;
        xyz.z = p.offset.forward;
        // The zero target is the user aircraft in the same frame.
    } else {
        data.PositionReferential = SIMCONNECT_POSITION_REFERENTIAL_WORLD;
        data.RotationReferential = SIMCONNECT_POSITION_REFERENTIAL_WORLD;
        world(xyz, p.eye);
        world(data.TargetedPos, p.target);
    }
    if (!check(SimConnect_CameraSet(sim, data, SIMCONNECT_CAMERA_DATA_MASK_ALL_TARGETED), "CameraSet"))
        return false;
    if (p.frame == Frame::probe) {
        log("Probe xyz=0,15,-100 m, FOV=50 deg. Requesting WORLD readback");
        check(SimConnect_CameraGet(sim, SIMCONNECT_POSITION_REFERENTIAL_WORLD), "CameraGet");
    }
    return true;
}

bool Session::subscribe() {
    if (!check(SimConnect_SubscribeToCameraStatusUpdate(sim), "SubscribeToCameraStatusUpdate") ||
        !check(SimConnect_CameraGetStatus(sim), "CameraGetStatus"))
        return false;
    const std::pair<Event, const char *> events[] = {{running, "Sim"},
                                                     {pauseState, "Pause_EX1"},
                                                     {aircraft, "AircraftLoaded"},
                                                     {loaded, "FlightLoaded"},
                                                     {pulse, "1sec"}};
    for (auto [id, event] : events)
        if (!check(SimConnect_SubscribeToSystemEvent(sim, id, event), event))
            return false;
    // In the same order as the all-double Sample. Units are explicitly requested.
    const std::pair<const char *, const char *> fields[] = {{"PLANE LATITUDE", "degrees"},
                                                            {"PLANE LONGITUDE", "degrees"},
                                                            {"PLANE ALTITUDE", "meters"},
                                                            {"GPS GROUND TRUE TRACK", "degrees"},
                                                            {"GROUND VELOCITY", "meters per second"},
                                                            {"VERTICAL SPEED", "meters per second"},
                                                            {"PLANE HEADING DEGREES TRUE", "degrees"},
                                                            {"SIMULATION TIME", "seconds"},
                                                            {"PLANE ALT ABOVE GROUND", "meters"},
                                                            {"SIM ON GROUND", "bool"},
                                                            {"PLANE PITCH DEGREES", "degrees"},
                                                            {"PLANE BANK DEGREES", "degrees"}};
    static_assert(std::is_trivially_copyable_v<Sample> &&
                  sizeof(Sample) == std::size(fields) * sizeof(double));
    for (auto [key, unit] : fields)
        if (!check(SimConnect_AddToDataDefinition(sim, definition, key, unit, SIMCONNECT_DATATYPE_FLOAT64),
                   key))
            return false;
    return check(SimConnect_RequestDataOnSimObject(sim, request, definition, SIMCONNECT_OBJECT_ID_USER,
                                                   SIMCONNECT_PERIOD_VISUAL_FRAME),
                 "RequestDataOnSimObject");
}

void Session::receive(SIMCONNECT_RECV *msg, DWORD bytes, double now) {
    switch (msg->dwID) {
    case SIMCONNECT_RECV_ID_OPEN: {
        auto &m = *static_cast<SIMCONNECT_RECV_OPEN *>(msg);
        log("MSFS build " + to_string(m.dwApplicationVersionMajor) + "." +
            to_string(m.dwApplicationVersionMinor) + "." + to_string(m.dwApplicationBuildMajor) + "." +
            to_string(m.dwApplicationBuildMinor) + " SimConnect " + to_string(m.dwSimConnectVersionMajor) +
            "." + to_string(m.dwSimConnectVersionMinor) + "." + to_string(m.dwSimConnectBuildMajor) + "." +
            to_string(m.dwSimConnectBuildMinor));
        opened = true;
        control.connection(true);
        if (!subscribe())
            broken = true;
        break;
    }
    case SIMCONNECT_RECV_ID_QUIT:
        log("MSFS quit");
        broken = true;
        break;
    case SIMCONNECT_RECV_ID_EXCEPTION: {
        auto &m = *static_cast<SIMCONNECT_RECV_EXCEPTION *>(msg);
        log("SimConnect exception " + to_string(m.dwException) + " packet=" + to_string(m.dwSendID) +
            " index=" + to_string(m.dwIndex) +
            (m.dwException == SIMCONNECT_EXCEPTION_CAMERA_API
                 ? " Camera API - check permissions, ownership and simulator version"
                 : ""));
        control.stop("Simulator exception", now);
        if (m.dwException != SIMCONNECT_EXCEPTION_CAMERA_API)
            broken = true;
        break;
    }
    case SIMCONNECT_RECV_ID_CAMERA_STATUS: {
        auto &m = *static_cast<SIMCONNECT_RECV_CAMERA_STATUS *>(msg);
        Owner o = Owner::unknown;
        switch (m.acquiredState) {
        case SIMCONNECT_CAMERA_ACQUIRED:
            o = Owner::us;
            break;
        case SIMCONNECT_CAMERA_NOT_ACQUIRED:
            o = Owner::free;
            break;
        case SIMCONNECT_CAMERA_USER_DISABLED:
            o = Owner::disabled;
            break;
        case SIMCONNECT_CAMERA_ACQUIRED_BY_OTHER:
            o = Owner::other;
            break;
        default:
            log("Unknown camera status " + to_string(m.acquiredState));
            break;
        }
        haveStatus = true;
        control.status(o, m.bGameControlled != FALSE, now);
        break;
    }
    case SIMCONNECT_RECV_ID_CAMERA_DATA: {
        auto &d = static_cast<SIMCONNECT_RECV_CAMERA_DATA *>(msg)->CameraData;
        auto &v = position(d);
        std::ostringstream s;
        s << std::setprecision(12) << "WORLD readback xyz=" << v.x << "," << v.y << "," << v.z
          << " FOV rad=" << d.Fov << " aircraft deg/deg/m=" << current.p.lat << "," << current.p.lon << ","
          << current.p.alt << " AGL m=" << current.agl;
        log(s.str());
        break;
    }
    case SIMCONNECT_RECV_ID_EVENT_FILENAME:
    case SIMCONNECT_RECV_ID_EVENT: {
        auto &m = *static_cast<SIMCONNECT_RECV_EVENT *>(msg);
        switch (m.uEventID) {
        case running:
            flying = m.dwData != 0;
            newest.reset();
            control.flight(flying, now);
            log(flying ? "Flight running" : "Flight stopped");
            break;
        case aircraft:
        case loaded:
            newest.reset();
            control.flight(false, now);
            control.flight(flying, now);
            log("Aircraft or flight changed, awaiting fresh data");
            break;
        case pauseState:
            newest.reset();
            control.pause(m.dwData != 0);
            log("Pause flags=" + to_string(m.dwData));
            break;
        case pulse:
            heartbeat = now;
            break;
        }
        break;
    }
    case SIMCONNECT_RECV_ID_SIMOBJECT_DATA: {
        auto &m = *static_cast<SIMCONNECT_RECV_SIMOBJECT_DATA *>(msg);
        if (m.dwRequestID != request || !flying)
            break;
        auto offset = reinterpret_cast<const char *>(&m.dwData) - reinterpret_cast<const char *>(msg);
        if (m.dwDefineCount != sizeof(Sample) / sizeof(double) || bytes < offset + sizeof(Sample)) {
            log("Telemetry layout mismatch");
            broken = true;
            break;
        }
        Sample a{};
        std::memcpy(&a, &m.dwData, sizeof a);
        if (a.ground == -1) a.ground = 1; // Alternate simulator BOOL true.
        newest = a;
        break;
    }
    }
}

void Session::telemetry(double now) {
    current = *newest;
    newest.reset();
    if (previous > 0)
        maximum = std::max(maximum, now - previous);
    previous = now;
    ++frames;
    if (now - period >= 30) {
        log("Telemetry " + to_string(frames / (now - period)) + " Hz, maximum gap " +
            to_string(maximum * 1000) + " ms");
        period = now;
        maximum = 0;
        frames = 0;
    }
    control.sample(current, now);
}
void Session::close(double now) {
    if (sim) {
        if (control.busy())
            control.stop("Connection closing", now);
        SimConnect_Close(sim);
    }
    sim = nullptr;
    newest.reset();
    flying = broken = opened = haveStatus = false;
    control.connection(false);
    retry = now + backoff;
    backoff = std::min(15., backoff * 2);
}
Session::~Session() {
    if (sim)
        SimConnect_Close(sim);
}

void Session::pump(double now, std::optional<Mode> cmd, bool closing) {
    if (!sim && now >= retry && !closing) {
        ++connectionId;
        HANDLE handle = nullptr;
        if (!check(SimConnect_Open(&handle, "OpenFlyBy", nullptr, 0, wake, 0), "SimConnect_Open")) {
            close(now);
            return;
        }
        sim = handle;
        heartbeat = period = now;
        frames = 0;
        previous = maximum = 0;
        log("Opening local SimConnect connection");
    }
    if (!sim) {
        if (cmd) control.command(*cmd, now);
        return;
    }
    if (closing)
        control.stop("Closing utility", now);
    else if (cmd == Mode::idle)
        control.command(Mode::idle, now);
    bool drained = false;
    for (int i = 0; i < 256 && !broken; ++i) {
        SIMCONNECT_RECV *msg = nullptr;
        DWORD bytes = 0;
        HRESULT hr = SimConnect_GetNextDispatch(sim, &msg, &bytes);
        if (FAILED(hr) || !msg || msg->dwID == SIMCONNECT_RECV_ID_NULL) {
            if (FAILED(hr) && hr != E_FAIL) {
                check(hr, "GetNextDispatch");
                broken = true;
            }
            drained = true;
            break;
        }
        receive(msg, bytes, now);
    }
    if (!drained && !broken)
        SetEvent(wake);
    if (now - heartbeat > 12 || (!haveStatus && now - period > 10)) {
        log("Missing heartbeat or camera status, reconnecting");
        broken = true;
    }
    if (!broken && opened && haveStatus && now - period > 5)
        backoff = 1;
    if (broken || control.reconnect())
        return close(now);
    control.tick(now);
    if (drained && newest)
        telemetry(now);
    if (!closing && cmd && *cmd != Mode::idle) {
        if (drained)
            control.command(*cmd, now);
        else
            log("Start rejected during dispatch backlog");
    }
    if (control.reconnect())
        close(now);
}
} // namespace ofb
