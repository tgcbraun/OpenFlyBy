#include "profile.hpp"
#include <random>
#include "control.hpp"
#include <iostream>
#include <limits>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <vector>

using namespace ofb;
#define CHECK(expr)                                                                                          \
    do {                                                                                                     \
        if (!(expr))                                                                                         \
            throw std::runtime_error(std::string(#expr) + " at line " + std::to_string(__LINE__));           \
    } while (false)
static void near(double a, double b, double epsilon = .015) {
    CHECK(std::abs(a - b) < epsilon);
}
static Sample plane() {
    return {{52, 10, 2000}, 0, 80, 0, 45, 100, 1700, 0};
}
static void settings(const char *path) {
    std::ifstream f(path);
    CHECK(f.good());
    CHECK(Settings::parse(f).summary() == Settings{}.summary());
    for (auto line :
         {"[flyby]\nairborne_range_m=99", "[flyby]\nground_distance_m=50","[flyby]\nground_height_m=-1","[flyby]\nairborne_distance_m=80","[orbit]\naircraft_relative=2", "[flyby]\nvisibility_limit_m=-1", "[orbit]\nradius_m=0", "[orbit]\nradius_m=nan", "[orbit]\nfov_deg=90deg",
          "[flyby]\nlead_seconds=inf", "[flyby]\nmin_lead_m=2200", "[hotkeys]\nexit=F4",
          "[hotkeys]\nexit=F25", "[flyby]\nrepeat_distance_m=0\nmax_duration_seconds=6", "[flyby]\nrepeat_distance_m=90", "[flyby]\nrepeat_distance_m=600\nlateral_offset_m=601", "[orbit]\nspeed_deg_per_second=0",
          "[orbit]\nradius_m=300\nradius_m=100", "[typo]\nx=5", "[flyby]\nlateral_offset_m=0"}) {
        std::istringstream bad(line);
        bool failed = false;
        try {
            Settings::parse(bad);
        } catch (const std::runtime_error &) {
            failed = true;
        }
        CHECK(failed);
    }
    std::istringstream ok("[hotkeys]\r\nexit = F10 ; test\r\n[flyby]\nlateral_offset_m=-50");
    auto c = Settings::parse(ok);
    CHECK(c.keys[2] == functionKey(10) && c.side == -50);
}
static void passes() {
    auto a = plane();
    for (double dir : {0., 90., 180., 270., 360., -90.})
        for (double side : {40., -40.}) {
            a.track = dir;
            a.climb = 3;
            Settings cfg;
            cfg.repeatDistance = 0;
            cfg.side = side;
            Shot s(Mode::flyby, cfg, a);
            auto p = s.frame(a, 0).value();
            auto d = delta(a.p, p.eye);
            near(d.east, 400 * std::sin(dir * rad) + side * std::cos(dir * rad));
            near(d.north, 400 * std::cos(dir * rad) - side * std::sin(dir * rad));
            near(d.up, 25);
            auto b = a;
            b.p = move(a.p, {401 * std::sin(dir * rad), 401 * std::cos(dir * rad), 15});
            auto next = s.frame(b, 5).value();
            CHECK(next.eye.lat == p.eye.lat && next.eye.lon == p.eye.lon && next.eye.alt == p.eye.alt);
            CHECK(next.target.lat == b.p.lat && next.target.lon == b.p.lon);
            CHECK(s.frame(b, 7.99));
            CHECK(!s.frame(b, .02));
        }
    a = plane();
    a.p.lon = 179.9999;
    a.track = 90;
    for (auto v : {5., 80., 600.}) {
        a.speed = v;
        Settings single;
        single.repeatDistance = 0;
        Shot s(Mode::flyby, single, a);
        auto p = s.frame(a, 0).value();
        CHECK(p.eye.lon < 0);
        near(delta(a.p, p.eye).east, std::clamp(5 * v, 100., 400.));
        near(p.eye.alt - a.p.alt, 10);
        CHECK(!s.frame(a, 30));
    }
    a.speed = 0;
    bool caught = false;
    try {
        Shot s(Mode::flyby, {}, a);
    } catch (const std::invalid_argument &) {
        caught = true;
    }
    CHECK(caught);
}
static void circles() {
    for (int fps : {30, 60, 144}) {
        auto a = plane();
        a.track = 359;
        Shot s(Mode::orbit, {}, a);
        for (int i = 0; i <= 36 * fps; ++i) {
            a.p = move(a.p, {1, 2, .05});
            a.track = std::fmod(a.track + 1, 360.);
            auto d = delta(a.p, s.frame(a, i ? 1. / fps : 0)->eye);
            near(std::hypot(d.east, d.north), 100);
            near(d.up, 15);
            near(d.east, 100 * std::sin((539 + i * 10. / fps) * rad));
            near(d.north, 100 * std::cos((539 + i * 10. / fps) * rad));
        }
    }
    auto a = plane();
    Shot s(Mode::orbit, {}, a);
    for (double dt : {.01, .04, .5, .75, 3., 4.7})
        s.frame(a, dt);
    near(delta(a.p, s.frame(a, 0)->eye).east, -100);
}
static void cruise() {
    Sample a = plane();
    a.speed = 250;
    a.climb = 5;
    std::istringstream legacy("[flyby]\nmax_lead_m=2000\n[orbit]\nradius_m=100");
    Settings c = Settings::parse(legacy);
    CHECK(c.attachedOrbit && c.repeatDistance == 500);
    c.repeatDistance = 0;
    Shot pass(Mode::flyby, c, a);
    auto p = pass.frame(a, 0).value();
    CHECK(p.frame == Frame::fixedTracking);
    auto moving = a;
    for (double offset : {390., 400., 410., 450.}) {
        moving.p = move(a.p, {offset * std::sin(a.track * rad), offset * std::cos(a.track * rad), 0});
        auto next = pass.frame(moving, .05).value();
        CHECK(next.frame == Frame::fixedTracking);
        CHECK(next.eye.lat == p.eye.lat && next.eye.lon == p.eye.lon && next.eye.alt == p.eye.alt);
    }
    std::istringstream old("[flyby]\ntrack_aircraft=0");
    CHECK(Shot(Mode::flyby, Settings::parse(old), a).frame(a, 0)->frame == Frame::world);
    moving.ground = 1;
    CHECK(Shot(Mode::flyby, c, moving).frame(moving, 0)->frame == Frame::fixedTracking);
    near(p.lead, 400);
    near(delta(a.p, p.eye).up, 18);
    c.visibilityLimit = 0;
    Shot previous(Mode::flyby, c, a);
    near(previous.frame(a, 0)->lead, 1250);
    c.visibilityLimit = 200;
    Shot shorter(Mode::flyby, c, a);
    near(shorter.frame(a, 0)->lead, 200);
    c.attachedOrbit = false;
    Shot fallback(Mode::orbit, c, a);
    CHECK(fallback.frame(a, 0)->frame == Frame::world);
}
static void attached() {
    Sample a = plane();
    a.heading = 0;
    a.speed = 250;
    a.pitch = -10;
    auto f = bodyOffset({0, 100 * std::cos(10 * rad), 100 * std::sin(10 * rad)}, a);
    near(f.forward, 100); near(f.up, 0);
    a.pitch = 0;
    a.bank = -30;
    auto r = bodyOffset({100 * std::cos(30 * rad), 0, -50}, a);
    near(r.right, 100); near(r.up, 0);
    a.bank = 0;
    a.heading = 90;
    auto east = bodyOffset({20, -8, 2}, a);
    near(east.forward, 20); near(east.right, 8); near(east.up, 2);
    a.heading = 0;
    Shot orbit(Mode::orbit, {}, a);
    auto start = orbit.frame(a, 0).value();
    CHECK(start.frame == Frame::attached);
    near(start.offset.forward, -100);
    near(start.offset.up, 15);
    double t = 0;
    // Moving and stationary aircraft send identical offsets despite delivery gaps.
    Sample parked = a;
    Shot reference(Mode::orbit, {}, parked);
    for (int i = 0; i < 3600; ++i) {
        double dt = i % 23 == 0 ? .077 : .018;
        t += dt;
        a.p = move(a.p, {0, 250 * dt, dt});
        auto b = orbit.frame(a, dt)->offset;
        auto fixed = reference.frame(parked, dt)->offset;
        near(b.forward, fixed.forward, 1e-10);
        near(b.right, fixed.right, 1e-10);
        near(b.up, fixed.up, 1e-10);
        near(b.forward, -100 * std::cos(10 * t * rad));
        near(b.right, -100 * std::sin(10 * t * rad));
    }
    // A heading crossing north must not cause a revolution or radius jump.
    a.heading = 359.999; auto before = orbit.frame(a, 0)->offset;
    a.heading = .001; auto after = orbit.frame(a, 0)->offset;
    near(before.forward, after.forward);
    near(before.right, after.right);
    a.bank = std::numeric_limits<double>::quiet_NaN();
    CHECK(!a.valid());
}
struct Fake : Camera {
    bool allow = false, fail = false;
    int claims = 0, drops = 0;
    std::vector<Pose> poses;
    bool acquire() override {
        ++claims;
        return true;
    }
    bool release() override {
        ++drops;
        return true;
    }
    bool send(const Pose &p) override {
        CHECK(allow);
        poses.push_back(p);
        return !fail;
    }
    void log(const std::string &) override {}
};
struct Rig {
    Fake io;
    Control c{io, {}};
    Sample a = plane();
    double now = 0;
    Rig() { ready(); }
    void ready() {
        c.connection(true);
        c.flight(true, now);
        c.pause(false);
        status(Owner::free);
        frame();
    }
    void status(Owner o, bool game = false) {
        io.allow = o == Owner::us && !game;
        c.status(o, game, now);
    }
    void frame(double dt = .05) {
        now += dt;
        a.time += dt;
        c.sample(a, now);
    }
    void start(Mode m = Mode::orbit) {
        c.command(m, now);
        status(Owner::us);
        frame();
    }
    void cancel() { c.command(Mode::idle, now); }
};
static double rangeTo(Geo aircraft, Geo eye) {
    auto d = delta(aircraft, eye);
    return std::hypot(d.east, d.north, d.up);
}
static void cinematic() {
    std::istringstream legacy("[hotkeys]\nflyby=F5\norbit=F6\nexit=F7");
    CHECK(Settings::parse(legacy).keys == functions(5,6,7,8));
    CHECK(!shortcutError(functions(3,4,1,1)).empty());
    std::istringstream bad("[hotkeys]\nexit=F5\ncinematic=F5");
    bool rejected = false;
    try { Settings::parse(bad); } catch (const std::runtime_error &) { rejected = true; }
    CHECK(rejected);
    auto a = plane();
    a.span = 36;
    Shot fast(Mode::cinematic, {}, a, 17), slow = fast;
    auto first = fast.frame(a, 0).value();
    auto other = Shot(Mode::cinematic, {}, a, 8951).frame(a, 0).value();
    CHECK(rangeTo(first.eye, other.eye) > 1);
    // Compare 16 and 64 Hz through a half-hour cruise including every cut.
    int cuts = 0;
    bool below = false;
    auto previous = first;
    for (int i = 0; i < 1800 * 16; ++i) {
        for (int j = 0; j < 4; ++j) fast.frame(a, 1./64);
        auto p = slow.frame(a, 1./16).value();
        auto q = fast.frame(a, 0).value();
        near(rangeTo(p.eye, q.eye), 0);
        near(p.fov, q.fov);
        CHECK(p.frame == Frame::attached && p.fov > 30 && p.fov < 50);
        CHECK(rangeTo(p.eye,a.p) > 1.7*a.span && rangeTo(p.eye,a.p) < 4*a.span);
        CHECK(rangeTo(p.target,a.p) == 0);
        below |= p.eye.alt < a.p.alt;
        if (rangeTo(p.eye,previous.eye) > 1) ++cuts;
        previous = p;
    }
    CHECK(cuts >= 44 && cuts <= 59 && below);
    a.ground = 1;
    a.speed = a.agl = 0;
    Shot gate(Mode::cinematic, {}, a);
    auto parked = gate.frame(a, 0).value();
    CHECK(rangeTo(parked.eye, gate.frame(a, 8)->eye) > .5);
    a.speed = 8;
    Shot taxi(Mode::cinematic, {}, a);
    auto rolling = taxi.frame(a, 0).value();
    CHECK(rolling.eye.alt < parked.eye.alt && rolling.eye.alt >= a.p.alt + 2);
    a.span *= 2;
    Shot large(Mode::cinematic, {}, a);
    near(rangeTo(a.p,large.frame(a, 0)->eye), 2*rangeTo(a.p,rolling.eye));
    a.ground = 0;
    a.agl = 25;
    a.span = std::numeric_limits<double>::quiet_NaN();
    for (int i = 0; i < 600; ++i)
        CHECK(taxi.frame(a, .5)->eye.alt > a.p.alt);
    // Taxi through rotation and climb without an unscheduled cut or an
    // angle discontinuity at north. Then return to pavement at speed.
    a.span = 36;
    a.heading = 359;
    a.ground = 1;
    a.agl = 0;
    Shot transition(Mode::cinematic, {}, a, 81);
    previous = transition.frame(a, 0).value();
    for (int i = 1; i <= 900; ++i) {
        a.heading = std::fmod(359 + i * .02, 360.);
        a.speed = 8 + .1 * i;
        a.agl = std::max(0., 350 - std::abs(i - 450) * 1.);
        a.ground = a.agl == 0;
        auto p = transition.frame(a, 1./60).value();
        CHECK(rangeTo(p.eye, previous.eye) < 1.);
        CHECK(p.eye.alt + a.agl >= a.p.alt + 1.99);
        previous = p;
    }
    Rig r;
    r.a.ground = 1;
    r.a.speed = 0;
    r.start(Mode::cinematic);
    CHECK(r.io.poses.size() == 1);
    r.c.command(Mode::cinematic, r.now);
    r.frame();
    CHECK(r.io.claims == 1 && r.io.poses.size() == 2);
    r.c.pause(true);
    r.frame();
    r.cancel();
    CHECK(r.io.drops == 1 && r.io.poses.size() == 2);
}
static void repeatGeometry() {
    std::istringstream old("[flyby]\nvisibility_limit_m=400\nlead_seconds=5");
    auto cfg = Settings::parse(old);
    CHECK(cfg.repeatDistance == 500);
    std::istringstream saved("[flyby]\nrepeat_distance_m=600");
    CHECK(Settings::parse(saved).repeatDistance == 500);
    cfg.adjustRange(50);
    CHECK(cfg.repeatDistance == 550);
    cfg.adjustRange(-50);
    CHECK(cfg.repeatDistance == 500);
    cfg.adjustRange(-50);
    CHECK(cfg.repeatDistance == 450);
    cfg.adjustRange(50);
    for (double climb : {-12., 0., 12.}) for (double speed : {25., 80., 250.})
        for (double track : {0., 90., 225., 359.}) {
            Sample a = plane();
            a.p.lon = 179.999;
            a.track = track;
            a.speed = speed;
            a.climb = climb;
            Shot shot(Mode::flyby, cfg, a);
            const auto eye = shot.frame(a, 0).value().eye;
            near(rangeTo(a.p, eye), 500, .001);
            auto first = a.p;
            double prior = 500;
            bool reset = false;
            for (int i = 1; i < 4000; ++i) {
                double time = i / 60.;
                a.p = move(first, {std::sin(track * rad)*speed*time, std::cos(track * rad)*speed*time, climb*time});
                auto pose = shot.frame(a, 1./60);
                double range = rangeTo(eye, a.p);
                if (!pose) {
                    CHECK(shot.readyForNextPass());
                    CHECK(prior < 500 && range >= 500 && range < 500 + std::hypot(speed, climb)/60 + .01);
                    reset = true;
                    break;
                }
                CHECK(pose->eye.lat == eye.lat && pose->eye.lon == eye.lon && pose->eye.alt == eye.alt);
                prior = range;
            }
            CHECK(reset);
        }
    Shot stuck(Mode::flyby, cfg, plane());
    CHECK(!stuck.frame(plane(), 30) && !stuck.readyForNextPass());
}
static void continuous() {
    Rig r;
    r.a.speed = 250;
    r.start(Mode::flyby);
    Geo eye = r.io.poses.back().eye;
    int passes = 1;
    for (int i = 0; i < 2400; ++i) {
        if (i == 45) r.c.adjustRange(-50);
        if (i == 450) r.a.speed = 80;
        auto previous = r.a.p;
        r.a.p = move(r.a.p,{0,r.a.speed/60,0});
        r.frame(1./60);
        auto p = r.io.poses.back();
        if (p.eye.lat != eye.lat) {
            double threshold = passes == 1 ? 500 : 450;
            CHECK(rangeTo(eye, previous) < threshold && rangeTo(eye,r.a.p) >= threshold);
            near(rangeTo(r.a.p,p.eye),450);
            ++passes;
            eye = p.eye;
        }
    }
    CHECK(passes >= 4 && r.io.claims == 1 && r.io.drops == 0 && r.io.poses.size() == 2401);
    r.c.command(Mode::orbit,r.now);
    r.frame();
    CHECK(r.io.poses.back().frame == Frame::attached && r.io.claims == 1);
    r.cancel();
    CHECK(r.io.drops == 1);

    Rig exit;
    exit.start(Mode::flyby);
    for (int i=0;i<124;++i) {
        exit.a.p=move(exit.a.p,{0,8,0});
        exit.frame(.1);
    }
    auto count=exit.io.poses.size();
    exit.cancel();
    exit.a.p=move(exit.a.p,{0,8,0});
    exit.frame(.1);
    CHECK(exit.io.poses.size()==count && exit.io.drops==1);
    Rig turn;
    turn.start(Mode::flyby);
    for (int i=0;i<124;++i) {
        turn.a.p=move(turn.a.p,{0,8,0});
        turn.frame(.1);
    }
    turn.a.track=90;
    turn.a.p=move(turn.a.p,{0,8,0});
    turn.frame(.1);
    CHECK(delta(turn.a.p,turn.io.poses.back().eye).east > 490 && turn.io.claims==1);
}
static void groundSettings() {
    std::istringstream legacy("[flyby]\nrepeat_distance_m=500\n[hotkeys]\nexit=F10");
    auto c=Settings::parse(legacy);
    CHECK(c.repeatDistance==500 && c.groundDistance==150 && c.keys[2]==functionKey(10));
    std::istringstream v015("[flyby]\nairborne_distance_m=600\nground_distance_m=200\n[hotkeys]\norbit=F9");
    c = Settings::parse(v015);
    CHECK(c.repeatDistance == 500 && c.groundDistance == 200 && c.keys[1] == functionKey(9));
    std::istringstream overrideAir("[flyby]\nairborne_range_m=600\nairborne_distance_m=550\nrepeat_distance_m=750");
    CHECK(Settings::parse(overrideAir).repeatDistance == 600);
    std::istringstream timed("[flyby]\nairborne_distance_m=0\nrepeat_distance_m=600");
    CHECK(Settings::parse(timed).repeatDistance == 0);
    std::istringstream wide("[flyby]\nairborne_distance_m=600\nlateral_offset_m=525");
    CHECK(Settings::parse(wide).repeatDistance == 600);
    std::istringstream custom("[flyby]\nrepeat_distance_m=750");
    CHECK(Settings::parse(custom).repeatDistance==750);
    std::istringstream explicitAir("[flyby]\nrepeat_distance_m=500\nairborne_distance_m=500\nground_distance_m=200\nground_height_m=5");
    c=Settings::parse(explicitAir);
    CHECK(c.repeatDistance==500 && c.groundDistance==200 && c.groundHeight==5);
    c.adjustGroundRange(-50);
    CHECK(c.groundDistance==150 && c.repeatDistance==500);
    c.adjustRange(50);
    CHECK(c.groundDistance==150 && c.repeatDistance==550);
    c.adjustGroundRange(-500);
    CHECK(c.groundDistance==100);
}
static void groundOrbit() {
    Rig r;
    r.a.ground = 1;
    r.a.speed = 0;
    r.a.agl = 3;
    r.a.heading = 0;
    r.a.track = 90; // Track can be stale while parked.
    r.frame();
    r.start(Mode::orbit);
    CHECK(r.io.claims == 1 && r.io.poses.size() == 1);
    const auto first = r.io.poses.back();
    CHECK(first.frame == Frame::attached);
    near(first.offset.forward, -100);
    near(first.offset.right, 0);
    near(first.offset.up, 15);
    // One uninterrupted orbit. Check the phase at every transition.
    for (int i = 1; i <= 72; ++i) {
        if (i == 19) {
            r.a.speed = 3;
            r.a.track = 0;
        }
        if (i == 28) r.a.speed = 65;
        if (i == 32) r.a.ground = 0;
        if (i == 56) r.a.ground = 1;
        if (i == 68) r.a.speed = 0;
        r.a.p = move(r.a.p, {0, r.a.speed * .5, 0});
        r.frame(.5);
        CHECK(r.io.poses.size() == static_cast<size_t>(i + 1));
        const auto &p = r.io.poses.back();
        CHECK(p.frame == Frame::attached && p.target.lat == r.a.p.lat);
        near(p.offset.right, -100 * std::sin(i * 5 * rad));
        near(p.offset.forward, -100 * std::cos(i * 5 * rad));
        near(p.offset.up, 15);
    }
    r.c.command(Mode::flyby, r.now);
    r.frame();
    CHECK(r.io.poses.back().groundPass);
    near(rangeTo(r.a.p, r.io.poses.back().eye), 150);
    r.a.speed = 3;
    r.c.command(Mode::orbit, r.now);
    r.frame();
    CHECK(r.io.poses.back().frame == Frame::attached && r.io.claims == 1 && r.io.drops == 0);
    r.cancel();
    r.status(Owner::free);
    CHECK(r.io.drops == 1 && !r.c.busy());

    Rig probe;
    probe.start(Mode::probe);
    probe.a.ground = 1;
    probe.frame();
    CHECK(probe.io.drops == 1);
}
static void taxi() {
    Rig r;
    r.a.ground=1; r.a.speed=0; r.a.p.alt=104; r.a.agl=4;
    r.a.heading=90; r.a.track=0; r.a.climb=5;
    r.frame();
    r.c.command(Mode::probe,r.now);
    CHECK(!r.c.busy() && r.io.claims==0);
    r.start(Mode::flyby);
    CHECK(r.io.poses.size()==1 && r.io.poses.back().groundPass);
    auto eye=r.io.poses.back().eye;
    near(rangeTo(r.a.p,eye),150);
    near(eye.alt,103);
    near(delta(r.a.p,eye).north,-40);
    CHECK(delta(r.a.p,eye).east>144);
    for(int i=0;i<180;++i) r.frame(.5);
    CHECK(r.io.drops==0 && r.io.poses.back().eye.lon==eye.lon);
    r.c.adjustGroundRange(50);
    r.a.speed=2; r.a.track=90;
    for(int i=0;i<145;++i) {
        r.a.p=move(r.a.p,{2,0,0});
        r.frame(1.);
    }
    CHECK(r.io.drops==0 && r.io.claims==1);
    near(rangeTo(r.a.p,r.io.poses.back().eye),200);
    CHECK(r.io.poses.back().groundPass);
    r.cancel(); CHECK(r.io.drops==1);
    // F3 at a slow taxi uses track once reliable, even if heading differs.
    r.status(Owner::free); r.a.track=180; r.start(Mode::flyby);
    CHECK(delta(r.a.p,r.io.poses.back().eye).north < -190);
    // A turn away from the original approach should schedule another pass.
    r.a.track=0;
    for (int i=0;i<7;++i) {
        r.a.p=move(r.a.p,{0,2,0});
        r.frame(1.);
    }
    CHECK(delta(r.a.p,r.io.poses.back().eye).north>190);
    r.c.pause(true);
    r.cancel(); r.c.pause(false); r.status(Owner::free); r.frame();
    CHECK(!r.c.busy() && r.io.drops==2);
}
static void takeoff() {
    Rig r;
    r.a.ground=1; r.a.speed=0; r.a.agl=2; r.a.heading=0; r.a.track=0;
    r.frame(); r.start(Mode::flyby);
    auto runway=r.io.poses.back().eye;
    for(int i=1;i<=180;++i) {
        r.a.speed=i*.4;
        r.a.p=move(r.a.p,{0,r.a.speed*.1,0});
        r.frame(.1);
        CHECK(r.io.poses.back().groundPass);
    }
    CHECK(r.io.poses.back().eye.lat!=runway.lat);
    auto rotation=r.io.poses.back().eye;
    r.a.ground=0; r.a.climb=8;
    r.frame();
    CHECK(r.io.poses.back().eye.lat==rotation.lat);
    r.a.ground=1; r.frame(); // A one-frame bounce should not move the camera.
    CHECK(r.io.poses.back().eye.lat==rotation.lat);
    r.a.ground=0;
    for(int i=0;i<70 && r.io.poses.back().groundPass;++i) {
        r.a.p=move(r.a.p,{0,r.a.speed*.1,.8});
        r.a.agl+=.8;
        r.frame(.1);
    }
    CHECK(!r.io.poses.back().groundPass && r.io.claims==1 && r.io.drops==0);
    near(rangeTo(r.a.p,r.io.poses.back().eye),500);
    r.a.ground=1; r.a.agl=2; r.a.climb=0;
    r.frame();
    CHECK(r.io.poses.back().groundPass && r.io.drops==0);
    near(rangeTo(r.a.p,r.io.poses.back().eye),150);
    r.cancel(); r.status(Owner::free); r.frame();
    CHECK(r.io.drops==1 && !r.c.busy());
}
static void input() {
    KeyEdges k;
    CHECK(k.update(0, true, true));
    CHECK(!k.update(0, true, true));
    CHECK(!k.update(0, false, false));
    CHECK(!k.update(0, true, false));
    CHECK(!k.update(0, true, true));
    CHECK(!k.update(0, false, true));
    CHECK(k.update(0, true, true));
    // Raw and polling can arrive in either order. Never double fire.
    KeyEdges both;
    CHECK(both.poll(0, true, true));
    CHECK(!both.update(0, true, true));
    CHECK(!both.poll(0, false, true));
    CHECK(!both.update(0, false, true));
    CHECK(both.update(0, true, true));
    CHECK(!both.poll(0, true, true));
    CHECK(!both.update(0, false, true));
    CHECK(both.poll(0, true, true));
    CHECK(!both.poll(0, true, true));
    CHECK(!both.poll(0, false, true));
    CHECK(both.update(1, true, true));
    for (int i = 0; i < 10; ++i) {
        CHECK(!both.poll(1, false, true)); // polling blocked while raw still works
        CHECK(!both.update(1, true, true));
    }
    CHECK(!both.update(1, false, true));
    CHECK(!both.poll(2, true, false));
    CHECK(!both.poll(2, true, true));
    CHECK(!both.poll(2, false, true));
    CHECK(both.poll(2, true, true));
    Commands q;
    q.push(Mode::flyby);
    q.push(Mode::orbit);
    CHECK(q.take() == Mode::orbit);
    q.push(Mode::orbit);
    q.push(Mode::idle);
    q.push(Mode::flyby);
    CHECK(q.take() == Mode::idle && !q.take());
}
static void acquisition() {
    Rig r;
    r.cancel();
    CHECK(r.io.drops == 0);
    r.c.command(Mode::flyby, r.now);
    r.frame();
    CHECK(r.io.poses.empty());
    r.cancel();
    CHECK(r.io.drops == 1);
    r.status(Owner::us);
    r.frame();
    CHECK(r.io.drops == 2 && r.io.poses.empty());
    r.status(Owner::free);
    CHECK(!r.c.busy());
    r.start(Mode::probe);
    r.frame(.8);
    r.frame(.8);
    r.frame(.5);
    CHECK(r.io.poses.size() == 1 && r.io.poses[0].frame == Frame::probe && r.io.poses[0].offset.forward == -100 && r.io.drops == 3);
    r.c.tick(r.now + 2);
    CHECK(r.c.reconnect());
    r.ready();
    r.c.command(Mode::orbit, r.now);
    for (int i = 0; i < 70; ++i)
        r.frame();
    CHECK(r.io.drops == 4 && r.io.poses.size() == 1);
    r.status(Owner::free);
    r.c.command(Mode::orbit, r.now);
    r.status(Owner::us);
    r.status(Owner::free);
    r.frame();
    CHECK(!r.c.busy());
}
static void ownership() {
    Rig r;
    r.start();
    auto before = r.io.poses.back();
    r.c.command(Mode::orbit, r.now);
    r.frame(.5);
    CHECK(r.io.poses.back().eye.lon != before.eye.lon && r.io.claims == 1);
    r.status(Owner::us, true);
    r.frame(100);
    r.c.tick(r.now + 3);
    CHECK(r.io.poses.size() == 2);
    r.status(Owner::us);
    r.frame();
    CHECK(r.io.poses.size() == 3 && r.io.poses[1].eye.lon == r.io.poses[2].eye.lon);
    r.c.pause(true);
    r.frame(20);
    r.cancel();
    r.c.pause(false);
    r.frame();
    CHECK(r.io.poses.size() == 3 && r.io.drops == 1);
    r.status(Owner::free);
    r.start();
    r.status(Owner::other);
    r.frame();
    CHECK(r.io.drops == 2);
    r.status(Owner::other);
    r.c.command(Mode::flyby, r.now);
    CHECK(r.io.claims == 2);
    r.status(Owner::us);
    r.frame();
    CHECK(r.io.drops == 3 && r.io.poses.size() == 4);
    r.status(Owner::free);
    r.start();
    r.status(Owner::disabled);
    r.frame();
    r.c.command(Mode::orbit, r.now);
    r.status(Owner::free);
    r.frame();
    CHECK(!r.c.busy() && r.io.claims == 3);
}
static void pauseGap() {
    Rig r;
    r.start();
    r.c.pause(true);
    r.now += 120;
    r.c.tick(r.now);
    r.c.pause(false);
    r.c.tick(r.now);
    r.frame();
    CHECK(r.io.poses.size() == 2 && r.io.drops == 0);
    r.c.pause(true);
    r.now += 60;
    r.c.pause(false);
    r.c.tick(r.now);
    r.c.tick(r.now + 1.1);
    CHECK(r.io.drops == 1);
}
static void recovery() {
    Rig r;
    r.c.command(Mode::flyby, r.now + 2);
    CHECK(!r.c.busy());
    r.a.speed = 0;
    r.frame();
    r.c.command(Mode::flyby, r.now);
    CHECK(!r.c.busy());
    r.start();
    r.c.command(Mode::flyby, r.now);
    r.frame();
    CHECK(r.io.poses.size() == 2);
    r.a.speed = 100;
    r.frame();
    r.c.command(Mode::flyby, r.now);
    r.frame();
    CHECK(r.io.claims == 1 && r.io.poses.back().fov == 50);
    r.c.command(Mode::orbit, r.now);
    r.frame();
    CHECK(r.io.claims == 1);
    r.c.connection(false);
    r.ready();
    CHECK(!r.c.busy());
    r.start();
    r.c.flight(false, r.now);
    r.frame();
    CHECK(r.io.drops == 1);
    r.ready();
    r.start();
    r.c.tick(r.now + 1.1);
    CHECK(r.io.drops == 2);
    r.ready();
    r.start();
    r.a.p.lat += 5;
    r.frame();
    CHECK(r.io.drops == 3);
    r.ready();
    r.start();
    r.a.speed = std::numeric_limits<double>::quiet_NaN();
    r.frame();
    CHECK(r.io.drops == 4);
    r.a = plane();
    r.ready();
    r.io.fail = true;
    r.start();
    CHECK(r.io.drops == 5);
}
static void soak() {
    Rig r;
    for (int second = 0; second <= 1800; ++second) {
        for (int frame = 0; frame < 60; ++frame) {
            r.a.p = move(r.a.p, {0, 80. / 60, 0});
            if (second % 60 == 0 && frame == 0)
                r.start(second % 120 ? Mode::flyby : Mode::orbit);
            r.frame(1. / 60);
            if (second % 60 == 0 && frame == 59) {
                r.cancel();
                r.status(Owner::free);
            }
        }
    }
    CHECK(r.io.claims == 31 && r.io.drops == 31 && !r.c.busy() && !r.c.reconnect());
}

static void remap() {
    CHECK(shortcutError(functions(6,7,8)).empty());
    CHECK(shortcutError(functions(24,1,13)).empty());
    CHECK(!shortcutError(functions(0,1,2)).empty());
    CHECK(!shortcutError(functions(1,25,2)).empty());
    const auto conflict = shortcutError(functions(4,4,1));
    CHECK(conflict.find("Flyby") != std::string::npos && conflict.find("Orbit") != std::string::npos);
    KeyEdges keys;
    Commands q;
    q.push(Mode::orbit);
    keys.rebind({true,false,true}, q);
    CHECK(!q.take());
    CHECK(!keys.update(0, true, true));
    CHECK(!keys.poll(0, true, true));
    CHECK(!keys.poll(0, false, false));
    CHECK(keys.update(0, true, true));
    CHECK(!keys.poll(0, true, true));
    CHECK(!keys.update(2, true, true));
    CHECK(!keys.update(2, false, false));
    CHECK(keys.poll(2, true, true));
    q.push(Mode::idle);
    keys.rebind({},q);
    CHECK(q.take() == Mode::idle);
}

namespace fs = std::filesystem;
struct Scratch {
    fs::path root = fs::temp_directory_path() / ("ofb tests " + std::to_string(std::random_device{}()));
    fs::path file = root / "OpenFlyBy.ini";
    fs::path backup = root / "OpenFlyBy.ini.bak";
    Scratch() { CHECK(fs::create_directory(root)); }
    ~Scratch() { std::error_code ec; fs::remove_all(root,ec); }
    void write(const std::string &text) { std::ofstream(file,std::ios::binary) << text; }
    std::string read(bool bak = false) {
        std::ifstream in(bak ? backup : file,std::ios::binary);
        return {std::istreambuf_iterator<char>(in), {}};
    }
};
template<class F> void mustFail(F run) {
    try { run(); } catch (const std::exception &) { return; }
    throw std::runtime_error("Expected failure");
}
static void roundTrip() {
    Scratch d;
    const std::string ini = "\xEF\xBB\xBF[hotkeys] ; user\r\nflyby = F3  # keep\r\norbit=F4\r\nexit=F1\r\n"
                            "[flyby]\r\nairborne_distance_m=600\r\n[orbit]\r\nradius_m=42.75";
    d.write(ini);
    Profile profile(d.file);
    auto cfg = profile.load();
    CHECK(cfg.repeatDistance == 500);
    cfg.keys = functions(6,7,8);
    cfg.adjustGroundRange(50);
    cfg.adjustRange(100);
    profile.save(Edit::shortcuts,cfg);
    CHECK(d.read(true) == ini);
    auto saved = d.read();
    CHECK(saved.find("flyby = F6  # keep\r\n") != std::string::npos);
    CHECK(saved.substr(saved.find("[flyby]")) == ini.substr(ini.find("[flyby]")));
    auto loaded = Profile(d.file).load();
    CHECK(loaded.keys == cfg.keys && loaded.repeatDistance == 500 && loaded.groundDistance == 150);
    cfg.keys = functions(7,6,8);
    profile.save(Edit::distances,cfg);
    CHECK(d.read(true) == saved);
    loaded = Profile(d.file).load();
    CHECK(loaded.keys == functions(6,7,8) && loaded.groundDistance == 200 && loaded.repeatDistance == 600);
    CHECK(loaded.radius == 42.75);
    profile.save(Edit::shortcuts,cfg);
    CHECK(Profile(d.file).load().keys == cfg.keys);
    d.write("[flyby]\nrepeat_distance_m=0");
    cfg = profile.load();
    CHECK(cfg.repeatDistance == 0);
    cfg.adjustGroundRange(-50);
    profile.save(Edit::distances,cfg);
    cfg.keys = functions(24,23,22);
    profile.save(Edit::shortcuts,cfg);
    auto timed = Profile(d.file).load();
    CHECK(timed.keys == cfg.keys && timed.groundDistance == 100 && timed.repeatDistance == 0);
}
static void failedSave() {
    Scratch d;
    const std::string original = "[hotkeys]\nflyby=F5\n";
    d.write(original);
    Profile profile(d.file);
    auto cfg = profile.load();
    cfg.keys = functions(6,6,8);
    mustFail([&]{profile.save(Edit::shortcuts,cfg);});
    CHECK(d.read() == original);
    cfg.keys = functions(6,7,8);
    CHECK(fs::create_directory(d.backup));
    mustFail([&]{profile.save(Edit::shortcuts,cfg);});
    CHECK(d.read() == original);
    CHECK(fs::remove(d.backup));
    d.write(original+"; external edit\n");
    mustFail([&]{profile.save(Edit::shortcuts,cfg);});
    CHECK(d.read() == original+"; external edit\n");
    d.write(original);
    profile.save(Edit::shortcuts,cfg);
    CHECK(Profile(d.file).load().keys == cfg.keys);
    CHECK(d.read(true) == original);
    d.write("broken\n");
    mustFail([&]{profile.load();});
    mustFail([&]{profile.save(Edit::shortcuts,cfg);});
    CHECK(d.read()=="broken\n");
    d.write(d.read(true));
    CHECK(profile.load().keys[0]==functionKey(5));
}

static void shortcutSyntax() {
    int valid = 0;
    for (int vk=0;vk<256;++vk) {
        for (unsigned modifiers=0;modifiers<8;++modifiers) {
            Shortcut key{vk,modifiers};
            if (!key.valid()) continue;
            CHECK(Shortcut::parse(key.text()) == key);
            ++valid;
        }
    }
    CHECK(valid == (26 + 10 + 24 + 16)*8 - 4);
    CHECK(Shortcut::parse(" ctrl + 1 ")->text()=="Ctrl+1");
    CHECK(Shortcut::parse("AlT+SHIFT+2")->text()=="Shift+Alt+2");
    CHECK(Shortcut::parse("Ctrl+Shift+alt+f24")->text()=="Ctrl+Shift+Alt+F24");
    CHECK(Shortcut::parse("numpad3") == Shortcut::parse("Num3"));
    CHECK(Shortcut::parse("3") != Shortcut::parse("Num3"));
    for (auto bad : {"Ctrl", "+F2", "F2+", "Ctrl++3", "Ctrl+CONTROL+A", "X+1", "F25",
                     "alt+F4", "Ctrl+Alt+F4", "Shift+Shift+7", "Win+Q", "Num10", "F01", "Alt+Tab",
                     "Ctrl+Space", "Ctrl+Z+B", "LeftShift", "A B", "Ctrl+Num", "Ctrl+!", ""})
        CHECK(!Shortcut::parse(bad));
    std::istringstream duplicate("[hotkeys]\nflyby=shift+ctrl+A\nexit=Ctrl + Shift + a");
    mustFail([&]{Settings::parse(duplicate);});
}
static void comboProfile() {
    Scratch d;
    const std::string ini = "[hotkeys]\nflyby=ctrl+1 ; keep\norbit=shift+alt+2\nexit=Ctrl+3\n[flyby]\nground_distance_m=300\n";
    d.write(ini);
    Profile profile(d.file);
    auto cfg = profile.load();
    CHECK(cfg.keys[0].text()=="Ctrl+1" && cfg.keys[1].text()=="Shift+Alt+2" && cfg.keys[2].text()=="Ctrl+3");
    CHECK(cfg.summary().find("Shift+Alt+2 Orbit")!=std::string::npos);
    cfg.keys = {Shortcut{'A',ctrl|shift}, Shortcut{'A',alt}, Shortcut{0x61,0}, Shortcut{'4',ctrl}};
    profile.save(Edit::shortcuts,cfg);
    CHECK(d.read(true)==ini && d.read().find("flyby=Ctrl+Shift+A ; keep")!=std::string::npos);
    CHECK(Profile(d.file).load().keys==cfg.keys);
    cfg.keys = functions(3,4,1);
    profile.save(Edit::shortcuts,cfg);
    CHECK(Profile(d.file).load().keys == Settings{}.keys);
}
static void comboEvents() {
    const Bindings bindings{Shortcut{'1',0},Shortcut{'1',ctrl},Shortcut{'1',alt|shift},Shortcut{'1',shift}};
    KeyEdges k;
    auto event = [&](bool held, unsigned mask, bool focused, bool polling) {
        int fired = -1;
        for (size_t i=0;i<bindings.size();++i)
            if (k.event(i,bindings[i],held,mask,focused,polling)) {
                CHECK(fired==-1);
                fired=static_cast<int>(i);
            }
        return fired;
    };
    for (bool pollFirst : {true,false}) {
        for (unsigned mask=0;mask<=8;++mask) {
            int expected = mask==0 ? 0 : mask==ctrl ? 1 : mask==(alt|shift) ? 2 : mask==shift ? 3 : -1;
            CHECK(event(true,mask,true,pollFirst)==expected);
            CHECK(event(true,mask,true,!pollFirst)==-1);
            CHECK(event(true,ctrl,true,false)==-1);
            CHECK(event(true,0,true,true)==-1);
            CHECK(event(false,0,false,false)==-1);
        }
    }
    CHECK(event(true,ctrl,false,false)==-1);
    CHECK(event(true,ctrl,true,true)==-1);
    CHECK(event(false,0,true,false)==-1);
    CHECK(event(true,ctrl,true,false)==1);
    CHECK(event(false,ctrl,true,false)==-1);
    CHECK(event(true,ctrl,true,true)==1);
}
int main(int argc, char **argv) {
    try {
        CHECK(argc == 2);
        cinematic();
        std::cout << "PASS Cinematic geometry, cadence, variation, migration and release\n";
        settings(argv[1]);
        std::cout << "PASS settings\n";
        shortcutSyntax();
        std::cout << "PASS 604 shortcut round trips and invalid syntax\n";
        comboProfile();
        std::cout << "PASS combination profiles and legacy restore\n";
        comboEvents();
        std::cout << "PASS exact modifiers, shared keys, focus, raw and polling\n";
        remap();
        std::cout << "PASS shortcut conflicts, rebind, focus and release priority\n";
        roundTrip();
        std::cout << "PASS INI round trip, independent saves, swap, migration and timed mode\n";
        failedSave();
        std::cout << "PASS failed backup, external change, retry, malformed INI and rollback\n";
        passes();
        std::cout << "PASS flyby\n";
        cruise();
        std::cout << "PASS cruise visibility and legacy settings\n";
        groundSettings();
        std::cout << "PASS ground and air profile migration\n";
        groundOrbit();
        std::cout << "PASS parked orbit, taxi, liftoff, touchdown and ground mode changes\n";
        taxi();
        std::cout << "PASS lineup, holding, slow taxi, turning and F1\n";
        takeoff();
        std::cout << "PASS takeoff roll, rotation, bounce, climb and touchdown\n";
        repeatGeometry();
        std::cout << "PASS 36 repeat ranges, climbs, headings and slow passes\n";
        continuous();
        std::cout << "PASS continuous reset, adjustment, speed change and cancel\n";
        attached();
        std::cout << "PASS aircraft-relative offsets and irregular timing\n";
        circles();
        std::cout << "PASS orbit\n";
        input();
        std::cout << "PASS input\n";
        acquisition();
        std::cout << "PASS acquisition and probe\n";
        pauseGap();
        ownership();
        std::cout << "PASS interruptions and cancellation\n";
        recovery();
        std::cout << "PASS recovery\n";
        soak();
        std::cout << "PASS 30 simulated minutes and 31 cycles\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
