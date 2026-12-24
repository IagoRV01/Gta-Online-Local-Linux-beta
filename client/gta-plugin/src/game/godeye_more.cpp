#include "game/godeye_more.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include "common/log.h"
#include "engine/shv.h"

namespace godeye {

using namespace proto;
using namespace shared;
using gta::Vec3;

namespace {

int Now() { return gta::GameTimeMs(); }
int Span(const GodEyeActionMsg &m, int fallbackS) { return m.durationMs ? (int)m.durationMs : fallbackS * 1000; }
int CarOf(int me) { return gta::InVehicle(me) ? N<int>(N_GET_VEHICLE_PED_IS_IN, me, 0) : 0; }
void Sound(const char *name, const char *set) { N(N_PLAY_SOUND_FRONTEND, -1, name, set, 1); }

// ---- the police helicopter: it finds the player, stays over them with its light on, and keeps the stars alive while it sees them
struct Heli { int veh = 0, blip = 0, until = 0, retask = 0, look = 0, fight = 0; std::vector<int> crew; bool leaving = false; };
Heli g_heli;
void HeliGone(bool now) {
    if (!g_heli.veh) return;
    if (g_heli.blip) N(N_REMOVE_BLIP, &g_heli.blip);
    for (int &p : g_heli.crew) if (gta::Exists(p)) { if (now) N(N_DELETE_ENTITY, &p); else N(N_SET_ENTITY_AS_NO_LONGER_NEEDED, &p); }
    if (gta::Exists(g_heli.veh)) { if (now) N(N_DELETE_ENTITY, &g_heli.veh); else N(N_SET_ENTITY_AS_NO_LONGER_NEEDED, &g_heli.veh); }
    g_heli = Heli{};
}
void HeliStart(int me, int span) {
    if (g_heli.veh && !g_heli.leaving) { g_heli.until = Now() + span; return; }   // one at a time: it stays longer
    HeliGone(true);
    uint32_t m = gta::Joaat("polmav"), pilot = gta::Joaat("s_m_y_pilot_01"), cop = gta::Joaat("s_m_y_swat_01");
    if (!gta::LoadModel(m) || !gta::LoadModel(pilot) || !gta::LoadModel(cop)) { LOGW("godeye", "-", "police helicopter: a model did not load"); return; }
    Vec3 p = gta::Pos(me);
    float a = (float)(Now() % 6283) / 1000.f;
    Vec3 at{p.x + std::cos(a) * 260.f, p.y + std::sin(a) * 260.f, p.z + 110.f};
    int v = Car(m, at, std::atan2(-(p.x - at.x), p.y - at.y) * 57.2958f);
    if (!v) return;
    N(N_SET_ENTITY_COORDS_NO_OFFSET, v, at.x, at.y, at.z, 0, 0, 0);   // (a car is put on the ground)
    N(N_SET_VEHICLE_ENGINE_ON, v, 1, 1, 0);
    N(N_SET_HELI_BLADES_FULL_SPEED, v);
    g_heli.veh = v;
    for (int seat : {-1, 1, 2}) { int c = Cop(seat == -1 ? pilot : cop, v, seat, at, 0.f); if (c) g_heli.crew.push_back(c); }
    if (!g_heli.crew.empty()) N(N_SET_BLOCKING_OF_NON_TEMPORARY_EVENTS, g_heli.crew[0], 1);
    g_heli.blip = Blip(v, 3);
    N(N_SET_BLIP_SPRITE, g_heli.blip, 15);
    N(N_SET_VEHICLE_SEARCHLIGHT, v, 1, 1);
    g_heli.until = Now() + span;
    for (uint32_t x : {m, pilot, cop}) gta::ReleaseModel(x);
    gta::Notify("~b~LSPD~s~  A police helicopter is on its way to you.");
    LOGI("godeye", "-", "police helicopter for %d s", span / 1000);
}
void HeliTick(int me) {
    if (!g_heli.veh) return;
    const int now = Now();
    Vec3 p = gta::Pos(me);
    if (!gta::Exists(g_heli.veh) || gta::Dead(g_heli.veh) || g_heli.crew.empty() || gta::Dead(g_heli.crew[0])) {
        gta::Notify("~g~The police helicopter is down.~s~");
        LOGI("godeye", "-", "police helicopter shot down");
        HeliGone(false);
        return;
    }
    const float far_ = Dist(gta::Pos(g_heli.veh), p);
    // the two at the doors shoot only at somebody wanted, and never on the way out
    const bool hunt = !g_heli.leaving && N<int>(N_GET_PLAYER_WANTED_LEVEL, gta::PlayerId()) > 0;
    for (size_t i = 1; i < g_heli.crew.size(); ++i) {
        if (!hunt) Calm(g_heli.crew[i], me);
        else if (now >= g_heli.fight) Fight(g_heli.crew[i], me);
    }
    if (hunt && now >= g_heli.fight) g_heli.fight = now + 6000;
    if (g_heli.leaving) { if (now > g_heli.until + 25000 || far_ > 450.f) HeliGone(true); return; }
    if (now > g_heli.until) {
        g_heli.leaving = true;
        N(N_SET_VEHICLE_SEARCHLIGHT, g_heli.veh, 0, 0);
        Vec3 h = gta::Pos(g_heli.veh);
        N(N_TASK_HELI_MISSION, g_heli.crew[0], g_heli.veh, 0, 0, h.x + (h.x - p.x) * 20.f + 600.f, h.y + (h.y - p.y) * 20.f, p.z + 220.f, 4, 60.f, 20.f, -1.f, 250, 120, -1.f, 0);
        LOGI("godeye", "-", "police helicopter leaves");
        return;
    }
    if (now >= g_heli.retask) {   // over the player, a little to the side, wherever they are now
        g_heli.retask = now + 2500;
        Vec3 v = gta::Velocity(CarOf(me) ? CarOf(me) : me);
        N(N_TASK_HELI_MISSION, g_heli.crew[0], g_heli.veh, 0, 0, p.x + v.x * 2.5f + 14.f, p.y + v.y * 2.5f + 14.f, p.z + 42.f, 4, far_ > 160.f ? 65.f : 45.f, 12.f, -1.f, 60, 32, -1.f, 0);
    }
    if (now >= g_heli.look) {
        g_heli.look = now + 1500;
        if (far_ < 170.f && N<int>(N_GET_PLAYER_WANTED_LEVEL, gta::PlayerId()) > 0 && NB(N<int>(N_HAS_ENTITY_CLEAR_LOS_TO_ENTITY, g_heli.veh, me, 17))) N(N_REPORT_POLICE_SPOTTED_PLAYER, gta::PlayerId());
    }
}

// ---- a spike strip on the road ahead
struct Strip { int obj = 0, until = 0; Vec3 at, across; bool hit = false; };
std::vector<Strip> g_strips;
void Spikes(int me) {
    Vec3 node, away;
    float h = 0;
    float v = N<float>(N_GET_ENTITY_SPEED, CarOf(me) ? CarOf(me) : me);
    if (!RoadAhead(me, 55.f + v * 2.2f, node, h, away)) { LOGW("godeye", "-", "spikes: no road ahead"); return; }
    uint32_t m = gta::Joaat("p_ld_stinger_s");
    if (!gta::LoadModel(m, 3000)) return;
    const float r = h * 0.0174533f;
    const Vec3 across{std::cos(r), std::sin(r), 0};
    for (float off : {-1.9f, 1.9f}) {   // two strips: both lanes
        Vec3 at{node.x + across.x * off, node.y + across.y * off, node.z};
        int o = N<int>(N_CREATE_OBJECT, m, at.x, at.y, at.z + 0.2f, 0, 1, 0);
        if (!o) continue;
        gta::MakeMission(o);
        gta::SetHeading(o, h);
        N<int>(N_PLACE_OBJECT_ON_GROUND_PROPERLY, o);
        gta::Freeze(o, true);
        g_strips.push_back({o, Now() + 60000, at, across, false});
    }
    gta::ReleaseModel(m);
    gta::Notify("~b~LSPD~s~  Spike strips have been laid on your road.");
    LOGI("godeye", "-", "spikes at %.0f,%.0f", node.x, node.y);
}
void SpikesTick(int me) {
    const int now = Now();
    int veh = CarOf(me);
    for (size_t i = 0; i < g_strips.size();) {
        Strip &s = g_strips[i];
        if (veh && !s.hit) {
            Vec3 c = gta::Pos(veh);
            float dx = c.x - s.at.x, dy = c.y - s.at.y, along = dx * s.across.x + dy * s.across.y, through = std::fabs(dx * s.across.y - dy * s.across.x);
            if (std::fabs(along) < 3.2f && through < 2.4f && std::fabs(c.z - s.at.z) < 2.5f) {
                s.hit = true;
                for (int w = 0; w < 8; ++w) N(N_SET_VEHICLE_TYRE_BURST, veh, w, 0, 1000.f);
                LOGI("godeye", "-", "spikes hit");
            }
        }
        if (now > s.until || !gta::Exists(s.obj)) { if (gta::Exists(s.obj)) N(N_DELETE_ENTITY, &s.obj); g_strips.erase(g_strips.begin() + i); continue; }
        ++i;
    }
}

// ---- hacks on the car, on foot too
int g_empCar = 0, g_empUntil = 0, g_brakesUntil = 0, g_jamUntil = 0;
void Emp(int me, int span) {
    int veh = CarOf(me);
    N(N_SHAKE_GAMEPLAY_CAM, "SMALL_EXPLOSION_SHAKE", 0.25f);
    Sound("Power_Down", "DLC_HEIST_HACKING_SNAKE_SOUNDS");
    if (!veh) {   // no engine to stop: their phone and radar go down instead
        g_jamUntil = std::max(g_jamUntil, Now() + span);
        N(N_SET_PED_TO_RAGDOLL, me, 1200, 1500, 0, 0, 0, 0);
        gta::Notify("~r~EMP~s~  Your electronics are dead.");
    } else {
        g_empCar = veh;
        g_empUntil = Now() + span;
        N(N_SET_VEHICLE_ENGINE_ON, veh, 0, 1, 1);
        N(N_SET_VEHICLE_UNDRIVEABLE, veh, 1);
        N(N_SET_VEHICLE_LIGHTS, veh, 1);
        gta::Notify("~r~EMP~s~  Your car has been switched off from GodEye.");
    }
    LOGI("godeye", "-", "emp %s for %d s", veh ? "on the car" : "on foot", span / 1000);
}
void EmpEnd() {
    if (gta::Exists(g_empCar)) {
        N(N_SET_VEHICLE_UNDRIVEABLE, g_empCar, 0);
        N(N_SET_VEHICLE_LIGHTS, g_empCar, 0);
        N(N_SET_VEHICLE_ENGINE_ON, g_empCar, 1, 0, 0);
    }
    g_empCar = g_empUntil = 0;
}
void CarTick(int me) {
    const int now = Now();
    if (g_empUntil) {
        if (now > g_empUntil || !gta::Exists(g_empCar)) EmpEnd();
        else if ((now / 90) % 7 == 0) N(N_SET_VEHICLE_LIGHTS, g_empCar, 2); else N(N_SET_VEHICLE_LIGHTS, g_empCar, 1);   // the lights die flickering
    }
    if (g_brakesUntil) {
        if (now > g_brakesUntil) { g_brakesUntil = 0; gta::Notify("~g~Your brakes work again.~s~"); }
        else {
            int veh = CarOf(me);
            gta::DisableControl(76);                                                              // the handbrake
            if (veh && N<float>(N_GET_ENTITY_SPEED, veh) > 1.5f) gta::DisableControl(72);        // brake; standing still it may still reverse
        }
    }
    if (g_jamUntil) {
        if (now > g_jamUntil) { g_jamUntil = 0; N(N_DISPLAY_RADAR, 1); gta::Notify("~g~Your radar is back.~s~"); }
        else N(N_DISPLAY_RADAR, (now / 60) % 23 == 0 ? 1 : 0);   // a flicker now and then
    }
}

// ---- the traffic round the player goes mad: the cars near them come at them, then drive on as before
struct Mad { int veh, driver; };
std::vector<Mad> g_mad;
int g_madUntil = 0, g_madNext = 0;
void SwarmTick(int me) {
    if (!g_madUntil) return;
    const int now = Now();
    if (now > g_madUntil) {
        for (Mad &c : g_mad)
            if (gta::Exists(c.veh) && gta::Exists(c.driver) && !gta::Dead(c.driver)) {
                N(N_SET_VEHICLE_CHEAT_POWER_INCREASE, c.veh, 1.f);
                N(N_TASK_VEHICLE_DRIVE_WANDER, c.driver, c.veh, 14.f, 786603);
            }
        LOGI("godeye", "-", "the traffic is itself again (%d cars)", (int)g_mad.size());
        g_mad.clear();
        g_madUntil = 0;
        return;
    }
    if (now < g_madNext) return;
    g_madNext = now + 1500;
    if (g_mad.size() >= 8) return;
    const Vec3 p = gta::Pos(me);
    const int mine = CarOf(me);
    for (int v : Vehicles()) {
        if (g_mad.size() >= 8) break;
        if (v == mine || Dist(gta::Pos(v), p) > 95.f || std::any_of(g_mad.begin(), g_mad.end(), [v](const Mad &c) { return c.veh == v; })) continue;
        int d = N<int>(N_GET_PED_IN_VEHICLE_SEAT, v, -1, 0);
        if (!d || NB(N<int>(N_IS_PED_A_PLAYER, d)) || NB(N<int>(N_IS_ENTITY_A_MISSION_ENTITY, d)) || NB(N<int>(N_IS_ENTITY_A_MISSION_ENTITY, v))) continue;   // only this game's own passers-by
        N(N_SET_VEHICLE_CHEAT_POWER_INCREASE, v, 1.6f);
        N(N_TASK_VEHICLE_MISSION_PED_TARGET, d, v, me, 2, 24.f, 786469, 1.f, 0.f, 1);
        N(N_START_VEHICLE_HORN, v, 2500, gta::Joaat("HELDDOWN"), 0);
        g_mad.push_back({v, d});
    }
}

// ---- a crate of supplies from the sky, one for each player at the same place
struct Crate { int obj = 0, chute = 0, blip = 0, land = 0, until = 0; Vec3 at; bool ground = false; };
std::vector<Crate> g_crates;
void CrateGone(Crate &c) {
    if (c.blip) N(N_REMOVE_BLIP, &c.blip);
    if (gta::Exists(c.obj)) N(N_DELETE_ENTITY, &c.obj);
    if (gta::Exists(c.chute)) N(N_DELETE_ENTITY, &c.chute);
}
void Named(int blip, const std::string &name) {
    N(N_BEGIN_TEXT_COMMAND_SET_BLIP_NAME, "STRING");
    N(N_ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME, name.c_str());
    N(N_END_TEXT_COMMAND_SET_BLIP_NAME, blip);
}
void Drop(const std::string &where) {
    Crate c;
    if (std::sscanf(where.c_str(), "%f %f", &c.at.x, &c.at.y) != 2) return;
    if (g_crates.size() >= 4) { CrateGone(g_crates.front()); g_crates.erase(g_crates.begin()); }
    c.land = Now() + 22000;
    c.until = Now() + 8 * 60000;
    c.blip = N<int>(N_ADD_BLIP_FOR_COORD, c.at.x, c.at.y, 30.f);
    N(N_SET_BLIP_SPRITE, c.blip, 478);
    N(N_SET_BLIP_COLOUR, c.blip, 2);
    N(N_SET_BLIP_FLASHES, c.blip, 1);
    Named(c.blip, "Supply Crate");
    g_crates.push_back(c);
    gta::Notify("~p~GodEye~s~  A ~g~supply crate~s~ is coming down. It is on your map.");
    LOGI("godeye", "-", "crate at %.0f,%.0f", c.at.x, c.at.y);
}
void CrateTick(int me) {
    const int now = Now();
    const Vec3 p = gta::Pos(me);
    for (size_t i = 0; i < g_crates.size();) {
        Crate &c = g_crates[i];
        const float dx = p.x - c.at.x, dy = p.y - c.at.y, flat = std::sqrt(dx * dx + dy * dy);
        bool taken = false;
        if (flat < 260.f) {   // near enough for the game to have the place in memory
            if (!c.ground) { float z = gta::GroundZ(c.at.x, c.at.y, 900.f, -999.f); if (z > -900.f) { c.at.z = z; c.ground = true; } }
            if (c.ground && !gta::Exists(c.obj)) {
                uint32_t box = gta::Joaat("ex_prop_adv_case_sm"), chute = gta::Joaat("p_cargo_chute_s");
                if (gta::LoadModel(box, 2000)) { c.obj = N<int>(N_CREATE_OBJECT, box, c.at.x, c.at.y, c.at.z + 1.f, 0, 1, 0); gta::MakeMission(c.obj); gta::Freeze(c.obj, true); gta::ReleaseModel(box); }
                if (now < c.land && gta::LoadModel(chute, 2000)) { c.chute = N<int>(N_CREATE_OBJECT, chute, c.at.x, c.at.y, c.at.z + 1.f, 0, 1, 0); gta::MakeMission(c.chute); gta::Freeze(c.chute, true); gta::SetCollision(c.chute, false); gta::ReleaseModel(chute); }
            }
            if (gta::Exists(c.obj)) {
                const float left = c.land > now ? (float)(c.land - now) / 1000.f : 0.f, z = c.at.z + 0.25f + left * 6.5f;
                if (left > 0.f || c.chute) N(N_SET_ENTITY_COORDS_NO_OFFSET, c.obj, c.at.x, c.at.y, z, 0, 0, 0);
                if (c.chute && gta::Exists(c.chute)) { if (left > 0.f) N(N_SET_ENTITY_COORDS_NO_OFFSET, c.chute, c.at.x, c.at.y, z + 0.4f, 0, 0, 0); else { N(N_DELETE_ENTITY, &c.chute); c.chute = 0; N<int>(N_PLACE_OBJECT_ON_GROUND_PROPERLY, c.obj); } }
                N(N_DRAW_LIGHT_WITH_RANGE, c.at.x, c.at.y, z + 1.2f, 90, 255, 140, 14.f, 3.f);
                if (left <= 0.f && Dist(p, c.at) < 3.2f && !gta::Dead(me)) {
                    taken = true;
                    N(N_SET_ENTITY_HEALTH, me, N<int>(N_GET_ENTITY_MAX_HEALTH, me), 0, 0);
                    N(N_SET_PED_ARMOUR, me, 100);
                    uint32_t w = N<uint32_t>(N_GET_SELECTED_PED_WEAPON, me);
                    if (w != gta::Joaat("weapon_unarmed")) N(N_ADD_AMMO_TO_PED, me, w, 200);
                    Sound("PICK_UP", "HUD_FRONTEND_DEFAULT_SOUNDSET");
                    gta::Notify("~g~Supplies collected:~s~ full health, body armour and ammo.");
                    LOGI("godeye", "-", "crate collected");
                }
            }
        } else if (gta::Exists(c.obj) && flat > 320.f) { N(N_DELETE_ENTITY, &c.obj); c.obj = 0; if (c.chute) { N(N_DELETE_ENTITY, &c.chute); c.chute = 0; } }
        if (taken || now > c.until) { CrateGone(c); g_crates.erase(g_crates.begin() + i); continue; }
        ++i;
    }
}

// ---- places marked from GodEye's map
struct Mark { int blip, until; };
std::vector<Mark> g_marks;
void MarksClear() { for (Mark &m : g_marks) N(N_REMOVE_BLIP, &m.blip); g_marks.clear(); }
void AddMark(const std::string &text, int span) {   // "x y name"; "" takes them all away
    float x = 0, y = 0;
    int at = 0;
    if (std::sscanf(text.c_str(), "%f %f %n", &x, &y, &at) < 2) { MarksClear(); return; }
    std::string name = at > 0 && at <= (int)text.size() ? text.substr((size_t)at) : "";
    if (name.empty()) name = "GodEye Mark";
    if (g_marks.size() >= 8) { N(N_REMOVE_BLIP, &g_marks.front().blip); g_marks.erase(g_marks.begin()); }
    int b = N<int>(N_ADD_BLIP_FOR_COORD, x, y, 30.f);
    N(N_SET_BLIP_SPRITE, b, 162);
    N(N_SET_BLIP_COLOUR, b, 27);
    N(N_SET_BLIP_SCALE, b, 1.1f);
    N(N_SET_BLIP_AS_SHORT_RANGE, b, 0);
    Named(b, name);
    g_marks.push_back({b, Now() + span});
    gta::Notify("~p~GodEye~s~  Marked on your map: ~y~" + name + "~s~.");
    LOGI("godeye", "-", "mark at %.0f,%.0f: %s", x, y, name.c_str());
}

void Heal(int me) {
    N(N_SET_ENTITY_HEALTH, me, N<int>(N_GET_ENTITY_MAX_HEALTH, me), 0, 0);
    N(N_SET_PED_ARMOUR, me, 100);
    N(N_CLEAR_PED_BLOOD_DAMAGE, me);
    if (int v = CarOf(me)) N(N_SET_VEHICLE_FIXED, v);
    gta::Notify("~p~GodEye~s~  The host patched you up.");
    LOGI("godeye", "-", "healed");
}
void MoveTo(int me, const std::string &text) {
    Vec3 p;
    const int got = std::sscanf(text.c_str(), "%f %f %f", &p.x, &p.y, &p.z);
    if (gta::Dead(me) || got < 2) return;
    gta::FadeOut(300);
    if (got == 2) {   // a spot picked on the map: up there first, until the game knows its ground
        N(N_FREEZE_ENTITY_POSITION, me, 1);
        float z = -999.f;
        for (int i = 0; i < 40 && z < -900.f; ++i) {
            const float up = 100.f + (float)(i % 8) * 110.f;
            N(N_SET_ENTITY_COORDS_NO_OFFSET, me, p.x, p.y, up, 0, 0, 0);
            N(N_REQUEST_COLLISION_AT_COORD, p.x, p.y, up);
            gta::Wait(100);
            z = gta::GroundZ(p.x, p.y, 900.f, -999.f);
        }
        N(N_FREEZE_ENTITY_POSITION, me, 0);
        p.z = z < -900.f ? 1.f : z + 1.f;
    }
    gta::Teleport(p, gta::Heading(me));
    gta::FadeIn(600);
    gta::Notify("~p~GodEye~s~  The host moved you.");
    LOGI("godeye", "-", "moved to %.0f,%.0f,%.0f", p.x, p.y, p.z);
}

}  // namespace

bool MoreAction(const GodEyeActionMsg &m, int me) {
    switch (m.kind) {
        case kGeHeli: HeliStart(me, Span(m, 90)); return true;
        case kGeSpikes: Spikes(me); return true;
        case kGeEmp: Emp(me, Span(m, 8)); return true;
        case kGeBrakes:
            g_brakesUntil = Now() + Span(m, 12);
            Sound("Hack_Failed", "DLC_HEIST_BIOLAB_PREP_HACKING_SOUNDS");
            gta::Notify("~r~HACKED~s~  Someone on GodEye has cut your brakes!");
            LOGI("godeye", "-", "brakes cut for %d s", Span(m, 12) / 1000);
            return true;
        case kGeJam:
            g_jamUntil = Now() + Span(m, 30);
            Sound("Hack_Failed", "DLC_HEIST_BIOLAB_PREP_HACKING_SOUNDS");
            gta::Notify("~r~HACKED~s~  Your radar has been jammed.");
            LOGI("godeye", "-", "radar jammed for %d s", Span(m, 30) / 1000);
            return true;
        case kGeSwarm:
            g_madUntil = Now() + Span(m, 20);
            g_madNext = 0;
            gta::Notify("~r~HACKED~s~  The cars around you have been turned against you!");
            LOGI("godeye", "-", "traffic turned on the player for %d s", Span(m, 20) / 1000);
            return true;
        case kGeDrop: Drop(m.text); return true;
        case kGeMark: AddMark(m.text, Span(m, 600)); return true;
        case kGeMove: MoveTo(me, m.text); return true;
        case kGeHeal: Heal(me); return true;
        default: return false;
    }
}
void MoreFrame(int me) {
    const int now = Now();
    HeliTick(me);
    SpikesTick(me);
    CarTick(me);
    SwarmTick(me);
    CrateTick(me);
    for (size_t i = 0; i < g_marks.size();) { if (now > g_marks[i].until) { N(N_REMOVE_BLIP, &g_marks[i].blip); g_marks.erase(g_marks.begin() + i); } else ++i; }
}
void MoreEnd() {
    HeliGone(true);
    for (Strip &s : g_strips) if (gta::Exists(s.obj)) N(N_DELETE_ENTITY, &s.obj);
    g_strips.clear();
    if (g_empUntil) EmpEnd();
    g_brakesUntil = 0;
    if (g_jamUntil) { g_jamUntil = 0; N(N_DISPLAY_RADAR, 1); }
    if (g_madUntil) { g_madUntil = 1; SwarmTick(gta::PlayerPed()); }
    for (Crate &c : g_crates) CrateGone(c);
    g_crates.clear();
    MarksClear();
}

}  // namespace godeye
