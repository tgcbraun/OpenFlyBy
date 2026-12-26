#include "flight.hpp"
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include <iomanip>

namespace ofb {
static std::string trim(const std::string &s) {
    auto i = s.find_first_not_of(" \t\r");
    return i == s.npos ? "" : s.substr(i, s.find_last_not_of(" \t\r") - i + 1);
}
Settings Settings::parse(std::istream &in) {
    Settings c;
    double legacyDistance = c.repeatDistance, previousAirborne = c.repeatDistance;
    struct Rule {
        double &value;
        double lo, hi;
    };
    const std::map<std::string, Rule> rules{{"flyby.lead_seconds", {c.lead, .1, 60}},
                                            {"flyby.min_lead_m", {c.minLead, 1, 10000}},
                                            {"flyby.repeat_distance_m", {legacyDistance, 0, 10000}},
                                            {"flyby.airborne_distance_m", {previousAirborne, 0, 10000}},
                                            {"flyby.airborne_range_m", {c.repeatDistance, 0, 10000}},
                                            {"flyby.ground_distance_m", {c.groundDistance, 100, 10000}},
                                            {"flyby.ground_height_m", {c.groundHeight, 1, 30}},
                                            {"flyby.visibility_limit_m", {c.visibilityLimit, 0, 10000}},
                                            {"flyby.max_lead_m", {c.maxLead, 1, 10000}},
                                            {"flyby.lateral_offset_m", {c.side, -2000, 2000}},
                                            {"flyby.height_offset_m", {c.height, -1000, 1000}},
                                            {"flyby.min_ground_speed_mps", {c.minSpeed, .1, 500}},
                                            {"flyby.departure_seconds", {c.departure, 0, 120}},
                                            {"flyby.max_duration_seconds", {c.limit, 1, 300}},
                                            {"flyby.fov_deg", {c.flyFov, 5, 150}},
                                            {"orbit.radius_m", {c.radius, 1, 5000}},
                                            {"orbit.height_m", {c.orbitHeight, -1000, 2000}},
                                            {"orbit.speed_deg_per_second", {c.rate, -180, 180}},
                                            {"orbit.fov_deg", {c.orbitFov, 5, 150}}};
    const std::map<std::string, int> bindings{
        {"hotkeys.flyby", 0}, {"hotkeys.orbit", 1}, {"hotkeys.exit", 2}, {"hotkeys.cinematic", 3}};
    std::set<std::string> seen;
    std::string line, section;
    int n = 0;
    while (std::getline(in, line)) {
        if (++n == 1 && line.starts_with("\xEF\xBB\xBF"))
            line.erase(0, 3);
        line = trim(line.substr(0, line.find_first_of("#;")));
        if (line.empty())
            continue;
        auto fail = [&] {
            throw std::runtime_error("Invalid or duplicate setting, line " + std::to_string(n));
        };
        if (line.front() == '[' && line.back() == ']') {
            section = line.substr(1, line.size() - 2);
            if (section != "hotkeys" && section != "flyby" && section != "orbit")
                fail();
            continue;
        }
        auto eq = line.find('=');
        if (eq == line.npos)
            fail();
        auto key = section + "." + trim(line.substr(0, eq)), val = trim(line.substr(eq + 1));
        if (val.empty() || !seen.insert(key).second)
            fail();
        if (key == "orbit.aircraft_relative" || key == "flyby.track_aircraft") {
            if (val != "0" && val != "1") fail();
            (key == "flyby.track_aircraft" ? c.trackAircraft : c.attachedOrbit) = val == "1";
        } else if (auto it = bindings.find(key); it != bindings.end()) {
            const auto shortcut = Shortcut::parse(val);
            if (!shortcut) fail();
            c.keys[it->second] = *shortcut;
        } else {
            auto rule = rules.find(key);
            if (rule == rules.end())
                fail();
            double v = 0;
            std::istringstream parser(val);
            if (!(parser >> v) || !parser.eof() || !std::isfinite(v) || v < rule->second.lo ||
                v > rule->second.hi)
                fail();
            rule->second.value = v;
        }
    }
    if (in.bad())
        throw std::runtime_error("Settings read failed");
    // A pre-Cinematic profile may already use F5. Preserve every old binding.
    if (!seen.contains("hotkeys.cinematic")) {
        for (int key = 5; key <= 8; ++key) {
            c.keys[3] = functionKey(key);
            if (std::find(c.keys.begin(), c.keys.begin() + 3, c.keys[3]) == c.keys.begin() + 3)
                break;
        }
    }
    if (auto conflict = shortcutError(c.keys); !conflict.empty())
        throw std::runtime_error(conflict);
    // Both 0.1.3 and 0.1.5 shipped 600 m. Keep other saved ranges and
    // timed mode. The current key allows an explicit 600 m override.
    if (!seen.count("flyby.airborne_range_m")) {
        const double saved = seen.count("flyby.airborne_distance_m") ? previousAirborne : legacyDistance;
        if (saved != 600 || c.minimumRange() > c.repeatDistance)
            c.repeatDistance = saved;
    }
    if (c.repeatDistance != 0 && c.repeatDistance < c.minimumRange())
        throw std::runtime_error("Flyby repeat distance is too short for the camera offsets");
    if (c.minLead > c.maxLead || std::abs(c.side) < 1 || c.rate == 0 ||
        (c.repeatDistance == 0 && c.limit <= std::max(c.lead, c.minLead / c.minSpeed) + c.departure))
        throw std::runtime_error("Check lead, minimum speed, duration, lateral offset and orbit rate");
    return c;
}
std::string Settings::summary() const {
    std::ostringstream s;
    s << keys[0].text() << " Flyby, " << keys[1].text() << " Orbit, " << keys[2].text() << " Release, " << keys[3].text() << " Cinematic"
      << " | ground " << groundDistance << "m at " << groundHeight << "m, airborne " << repeatDistance << "m | timed lead " << lead << "s [" << minLead << "," << maxLead << "]m, side " << side << "m, height "
      << height << "m, min " << minSpeed << "m/s, departure " << departure << "s, limit " << limit
      << "s, visibility limit " << visibilityLimit << "m, FOV " << flyFov << " | orbit " << radius << "m, height " << orbitHeight << "m, rate " << rate
      << " deg/s, FOV " << orbitFov << (attachedOrbit ? " aircraft-relative" : " world");
    return s.str();
}

bool Sample::valid() const {
    for (double v : {p.lat, p.lon, p.alt, track, speed, climb, heading, time, agl, ground, pitch, bank})
        if (!std::isfinite(v))
            return false;
    return std::abs(p.lat) < 89.8 && std::abs(p.lon) <= 180 && std::abs(p.alt) < 100000 &&
           std::abs(pitch) <= 360 && std::abs(bank) <= 360 && std::abs(track) <= 720 && std::abs(heading) <= 720 && speed >= 0 && speed < 3000 &&
           std::abs(climb) < 2000 && time >= 0 && (ground == 0 || ground == 1);
}

// Local WGS84 radii of curvature. Use the midpoint latitude for the parallel.
static ENU scales(double lat, double alt) {
    constexpr double a = 6378137, e2 = 0.0066943799901413165;
    double s = std::sin(lat * rad), q = 1 - e2 * s * s, n = a / std::sqrt(q);
    return {(n + alt) * std::cos(lat * rad) * rad, (n * (1 - e2) / q + alt) * rad, 1};
}
Geo move(Geo p, ENU d) {
    double lat = p.lat + d.north / scales(p.lat, p.alt).north;
    double lon = p.lon + d.east / scales((p.lat + lat) * .5, p.alt).east;
    return {lat, std::remainder(lon, 360.), p.alt + d.up};
}
ENU delta(Geo p, Geo q) {
    return {std::remainder(q.lon - p.lon, 360.) * scales((p.lat + q.lat) * .5, p.alt).east,
            (q.lat - p.lat) * scales(p.lat, p.alt).north, q.alt - p.alt};
}

// Invert heading, pitch, then bank. MSFS supplies translation at render time.
// Camera axes are +X right, +Y up, +Z forward. Do not feed stale world
// position back into the camera or interpolate the moving aircraft centre.
BodyOffset bodyOffset(ENU d, const Sample &a) {
    double h = a.heading * rad, p = a.pitch * rad, b = a.bank * rad;
    double right = d.east * std::cos(h) - d.north * std::sin(h);
    double ahead = d.east * std::sin(h) + d.north * std::cos(h);
    double forward = ahead * std::cos(p) - d.up * std::sin(p);
    double up = d.up * std::cos(p) + ahead * std::sin(p);
    return {right * std::cos(b) + up * std::sin(b),
            up * std::cos(b) - right * std::sin(b), forward};
}

Shot::Shot(Mode m, const Settings &c, const Sample &a, unsigned seed)
    : mode(m), cfg(c), bearing((a.speed >= c.minSpeed ? a.track : a.heading) * rad) {
    if (mode == Mode::cinematic) {
        sequence.seed = seed;
        sequence.adapt(a, 1);
        sequence.next();
    }
    if (mode == Mode::flyby) {
        groundPass = a.ground != 0;
        if (groundPass) {
            // At rest true track is unreliable. Do not extrapolate climb from
            // wheel motion, runway slope or the vertical speed during rotation.
            bearing = (a.speed < 1.0 ? a.heading : a.track) * rad;
            cfg.repeatDistance = c.groundDistance;
            nearest = cfg.repeatDistance;
            // AGL is local to the aircraft. MSFS supplies the remote terrain floor.
            double dz = c.groundHeight - std::clamp(a.agl, 0., 30.);
            double side = std::clamp(c.side, -0.8 * c.groundDistance, 0.8 * c.groundDistance);
            lead = std::sqrt(c.groundDistance * c.groundDistance - side * side - dz * dz);
            double e = std::sin(bearing), n = std::cos(bearing);
            observer = move(a.p, {e * lead + n * side, n * lead - e * side, dz});
            return;
        }
        if (a.speed < c.minSpeed)
            throw std::invalid_argument("Airborne flyby needs ground speed");
        if (c.repeatDistance > 0) {
            // Solve lead^2 + side^2 + (height + slope * lead)^2 = range^2.
            // The validated range is greater than the combined offsets.
            double slope = a.climb / a.speed;
            double scale = 1 + slope * slope;
            double cross = c.height * slope;
            double remaining = c.repeatDistance * c.repeatDistance - c.side * c.side - c.height * c.height;
            lead = (std::sqrt(cross * cross + scale * remaining) - cross) / scale;
            nearest = c.repeatDistance;
        } else {
            lead = std::clamp(a.speed * c.lead, c.minLead, c.maxLead);
            if (c.visibilityLimit > 0)
                lead = std::min(lead, std::max(c.minLead, c.visibilityLimit));
        }
        double e = std::sin(bearing), n = std::cos(bearing);
        observer =
            move(a.p, {e * lead + n * c.side, n * lead - e * c.side, c.height + a.climb * lead / a.speed});
    }
}
// Only draw at cuts. A seeded stream keeps the same edit at any render rate.
double Shot::Sequence::draw() {
    seed = seed * 1664525u + 1013904223u;
    return static_cast<double>(seed) / 4294967296.;
}

void Shot::Sequence::adapt(const Sample &a, double weight) {
    auto smooth = [](double x) {
        x = std::clamp(x, 0., 1.);
        return x * x * (3 - 2 * x);
    };
    // Continuous weights avoid toggling views during stops, bumps and rotation.
    const double agl = a.ground ? 0. : a.agl;
    taxi = std::lerp(taxi, smooth((a.speed - .4) / 5.), weight);
    airborne = std::lerp(airborne, smooth((agl - 3) / 70.), weight);
    cruise = std::lerp(cruise, smooth((agl - 120) / 780.), weight);
    pace = std::lerp(pace, smooth(a.speed / 125.), weight);
}

void Shot::Sequence::next() {
    constexpr int count = viewCount;
    // Sample without repeating the previous composition. Mirror most cuts.
    if (view < 0) {
        view = static_cast<int>(draw() * count);
        side = draw() < .5 ? -1 : 1;
    } else {
        view = (view + 1 + static_cast<int>(draw() * (count - 1))) % count;
        if (draw() < .7) side = -side;
    }
    angle = 12 * draw() - 6;
    scale = .96 + .08 * draw();
    duration = 21 + 9 * draw() - 4 * taxi * (1 - airborne) + 10 * cruise;
}

Pose Shot::cinematic(const Sample &a, double dt) {
    auto &s = sequence;
    s.adapt(a, -std::expm1(-dt / 2.5));
    if (elapsed >= s.duration) {
        elapsed -= s.duration; // Control rejects clock jumps over five seconds.
        s.next();
    }
    // Azimuth from the nose, elevation, horizontal distance in wingspans,
    // and lens angle. Endpoints share a side so the path never crosses the fuselage.
    struct Move {
        double from, to, gate, taxi, startElevation, endElevation, startRange, endRange, lens, zoom;
    };
    static constexpr Move views[] = {
        { 32,  63,  35,  53,  4, 17, 2.35, 1.94, 43, -2}, // front quarter push-in
        {118,  72,  85,  90,  7,  4, 2.08, 2.12, 42,  2}, // parallel overtake
        {162, 137, 151, 139,  5, 23, 1.95, 2.65, 44, -3}, // climbing pullback
        { 76,  49,  60,  72, 26,  6, 2.48, 2.10, 40, -2}, // descending reveal
        {125, 151, 120, 111, 15,  6, 2.35, 2.05, 41,  2}, // settle into trail
    };
    static_assert(std::size(views) == Sequence::viewCount);
    const auto &v = views[s.view];
    const double t = std::clamp(elapsed / s.duration, 0., 1.);
    const double u = t * t * t * (10 + t * (6 * t - 15)); // zero velocity and acceleration at cuts
    const double drift = 4 * u * (1 - u);
    const double air = s.airborne;
    // A parked crane favours the front quarter. On the taxiway the camera
    // tracks beside the wing, with shorter sweeps through turns.
    const double centre = std::lerp(v.gate, v.taxi, s.taxi);
    const double groundAngle = centre + (v.to - v.from) * (.48 + .27 * s.taxi) * (u - .5);
    const double azimuth = s.side * (s.angle + std::lerp(groundAngle, std::lerp(v.from, v.to, u), air)) * rad;
    const double elevation = std::lerp(v.startElevation, v.endElevation, u);
    // Keep taxi moves low and parallel. Only high cruise can look up at the belly.
    const double ramp = std::lerp(.62 * elevation + 3 + 4 * drift, .32 * elevation + 2, s.taxi);
    const double sky = elevation + s.cruise * (s.view == 1 ? -14 : 6 * drift);
    const double span = std::isfinite(a.span) && a.span >= 4 && a.span <= 120 ? a.span : 32.;
    const double range = span * s.scale * (std::lerp(v.startRange, v.endRange, u)
                         - .10 * drift + .14 * s.taxi + .24 * s.pace + .18 * s.cruise);
    const double height = range * std::tan(std::lerp(ramp, sky, air) * rad);
    const double floor = 2. - (a.ground ? 0. : std::max(0., a.agl) * .25);
    ENU offset{range * std::sin(a.heading * rad + azimuth),
               range * std::cos(a.heading * rad + azimuth), std::max(floor, height)};
    const double fov = v.lens + v.zoom * u - 3 * s.pace - 1.5 * s.cruise;
    return Pose{move(a.p, offset), a.p, fov, Frame::attached, bodyOffset(offset, a)};
}

std::optional<Pose> Shot::frame(const Sample &a, double dt) {
    elapsed += dt;
    if (mode == Mode::cinematic)
        return cinematic(a, dt);
    if (mode == Mode::probe)
        return Pose{{}, a.p, 50, Frame::probe, {0, 15, -100}};
    if (mode == Mode::orbit) {
        double angle = std::remainder(bearing + std::numbers::pi + elapsed * cfg.rate * rad, 360 * rad);
        ENU offset{cfg.radius * std::sin(angle), cfg.radius * std::cos(angle), cfg.orbitHeight};
        return Pose{move(a.p, offset), a.p, cfg.orbitFov,
                    cfg.attachedOrbit ? Frame::attached : Frame::world, bodyOffset(offset, a)};
    }
    auto d = delta(observer, a.p);
    double along = d.east * std::sin(bearing) + d.north * std::cos(bearing);
    if (cfg.repeatDistance > 0) {
        // Keep the eye fixed. Arm only after approach, then change cameras
        // on the first outbound sample at the requested slant range.
        double range = std::hypot(d.east, d.north, d.up);
        if (range < nearest - .1) {
            nearest = range;
            lastProgress = elapsed;
        }
        // A curved track may pass the nearest point without crossing
        // the original perpendicular. A range reversal covers that case.
        if (!outbound && (along >= 0 ||
            (nearest < cfg.repeatDistance - 2 && range > nearest + 1))) {
            outbound = true;
            farthest = range;
            lastProgress = elapsed;
        }
        if (outbound && range > farthest + .1) {
            farthest = range;
            lastProgress = elapsed;
        }
        // A right-angle taxi turn or reversing away from a stand can miss
        // the intended pass entirely. Reframe after a small distance margin.
        bool missed = groundPass && range > cfg.repeatDistance + 10;
        if ((outbound && range >= cfg.repeatDistance) || missed) {
            repeatReady = true;
            return {};
        }
        // Slow passes can legitimately last far longer than 30 s.
        // Keep the observer stationary during stops at a holding point.
        if (groundPass && a.ground && a.speed < 1.0)
            lastProgress = elapsed;
        if (elapsed - lastProgress >= cfg.limit)
            return {};
    } else {
        if (!passed && along >= -1e-5)
            passed = elapsed;
        if (elapsed >= cfg.limit || (passed && elapsed - *passed >= cfg.departure))
            return {};
    }
    return Pose{observer, a.p, cfg.flyFov,
                cfg.trackAircraft ? Frame::fixedTracking : Frame::world, {}, lead, groundPass};
}
} // namespace ofb
