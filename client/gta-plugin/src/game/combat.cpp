#include "game/combat.h"
#include <windows.h>
#include <cmath>
#include <cstdio>
#include <string>
#include "common/log.h"
#include "engine/gta.h"
#include "engine/shv.h"
#include "game/net_client.h"
#include "game/remote.h"
#include "game/session.h"

namespace combat {

using namespace proto;

static unsigned long long g_lastShotSent = 0;
static uint16_t g_lastAttacker = 0;
static uint32_t g_lastAttackerWeapon = 0;
static unsigned long long g_lastAttackedAt = 0;
static uint16_t g_lastVehAttacker = 0;
static unsigned long long g_lastVehAttackedAt = 0;
static std::string g_killedBy;
static uint32_t g_lastFired = 0;
static unsigned long long g_lastFiredAt = 0;

Vec3 AimPoint() {
    NVec3 c = N<NVec3>(N_GET_FINAL_RENDERED_CAM_COORD);
    NVec3 r = N<NVec3>(N_GET_FINAL_RENDERED_CAM_ROT, 2);
    float pitch = r.x * 3.14159265f / 180.f, yaw = r.z * 3.14159265f / 180.f;
    float dx = -std::sin(yaw) * std::cos(pitch), dy = std::cos(yaw) * std::cos(pitch), dz = std::sin(pitch);
    const float range = 80.f;
    return {c.x + dx * range, c.y + dy * range, c.z + dz * range};
}

static void SendShot(int me) {
    unsigned long long now = GetTickCount64();
    if (now - g_lastShotSent < 66) return;   // <= 15 shot events/s: enough for tracers and sound
    g_lastShotSent = now;
    ShotMsg m;
    m.weapon = N<uint32_t>(N_GET_SELECTED_PED_WEAPON, me);
    int wobj = N<int>(N_GET_CURRENT_PED_WEAPON_ENTITY_INDEX, me, 0);
    gta::Vec3 o = gta::Exists(wobj) ? gta::Pos(wobj) : gta::Pos(me);
    m.origin = {o.x, o.y, o.z};
    NVec3 hit{};
    if (NB(N<int>(N_GET_PED_LAST_WEAPON_IMPACT_COORD, me, &hit))) m.target = {hit.x, hit.y, hit.z};
    else m.target = AimPoint();
    wire::Writer w;
    Put(w, m);
    net::SendEvent(w);
}

void Frame(int me) {
    if (!gta::Dead(me) && NB(N<int>(N_IS_PED_SHOOTING, me))) {
        g_lastFired = N<uint32_t>(N_GET_SELECTED_PED_WEAPON, me);
        g_lastFiredAt = GetTickCount64();
        SendShot(me);
    }
}

uint32_t AttackWeapon(int me) {
    if (g_lastFired && GetTickCount64() - g_lastFiredAt < 3000) return g_lastFired;
    return N<uint32_t>(N_GET_SELECTED_PED_WEAPON, me);
}

void OnDamageApply(const DamageApplyMsg &m) {
    int me = gta::PlayerPed();
    if (gta::Dead(me)) return;
    // armour first, like a normal hit; the weapon hash keeps the death cause meaningful
    N(N_APPLY_DAMAGE_TO_PED, me, (int)m.amount, 1, 0, m.weapon);
    g_lastAttacker = m.attacker;
    g_lastAttackerWeapon = m.weapon;
    g_lastAttackedAt = GetTickCount64();
    LOGI("combat", "-", "hit by %s for %u (weapon 0x%08X) -> health %d", remote::NameOf(m.attacker).c_str(), m.amount, m.weapon, gta::Health(me));
}

// Vehicle damage sync (2026-11-13). Each game simulates its own car, so crashes need nothing; weapons do: a shot at
// another player's car hits only its puppet here. The shooter's game measures what its weapons took off the puppet
// (remote.cpp VehicleDamage) and tells the driver, whose game takes it off the real car. A big explosion blows it up.
void OnVehicleDamage(uint16_t from, const std::string &text) {
    int body = 0, engine = 0, explosion = 0; unsigned weapon = 0;
    if (sscanf(text.c_str(), "%d|%d|%u|%d", &body, &engine, &weapon, &explosion) < 2) return;
    int me = gta::PlayerPed();
    if (gta::Dead(me) || !gta::InVehicle(me)) return;
    int veh = N<int>(N_GET_VEHICLE_PED_IS_IN, me, 0);
    if (!gta::Exists(veh) || gta::Dead(veh) || N<int>(N_GET_PED_IN_VEHICLE_SEAT, veh, -1, 0) != me) return;   // only the car we drive
    body = body < 0 ? 0 : body > 2000 ? 2000 : body;
    engine = engine < 0 ? 0 : engine > 2000 ? 2000 : engine;
    float b = N<float>(N_GET_VEHICLE_BODY_HEALTH, veh) - (float)body, e = N<float>(N_GET_VEHICLE_ENGINE_HEALTH, veh) - (float)engine;
    N(N_SET_VEHICLE_BODY_HEALTH, veh, b < 0.f ? 0.f : b);
    N(N_SET_VEHICLE_ENGINE_HEALTH, veh, e < -3900.f ? -3900.f : e);
    g_lastAttacker = from; g_lastAttackerWeapon = weapon; g_lastAttackedAt = GetTickCount64();   // a death in the wreck is theirs
    g_lastVehAttacker = from; g_lastVehAttackedAt = g_lastAttackedAt;
    bool boom = explosion && (body >= 800 || e < -1000.f);
    if (boom) N(N_EXPLODE_VEHICLE, veh, 1, 0);
    LOGI("combat", "-", "our vehicle hit by %s: body -%d engine -%d (weapon 0x%08X%s) -> body %.0f engine %.0f%s", remote::NameOf(from).c_str(), body, engine, weapon,
         explosion ? ", explosion" : "", b, e, boom ? ", blown up" : "");
}
uint16_t LastVehicleAttacker(int withinMs) {
    return g_lastVehAttacker && GetTickCount64() - g_lastVehAttackedAt < (unsigned long long)(withinMs > 0 ? withinMs : 0) ? g_lastVehAttacker : 0;
}

std::string KilledBy() { return g_killedBy; }
void OnLocalDeath() {
    DeathMsg d;
    g_killedBy = g_lastAttacker && GetTickCount64() - g_lastAttackedAt < 10000 ? remote::NameOf(g_lastAttacker) : "";
    if (g_lastAttacker && GetTickCount64() - g_lastAttackedAt < 10000) { d.killer = g_lastAttacker; d.weapon = g_lastAttackerWeapon; }
    else d.weapon = N<uint32_t>(N_GET_PED_CAUSE_OF_DEATH, gta::PlayerPed());
    wire::Writer w;
    Put(w, d);
    net::SendEvent(w);
    g_lastAttacker = 0;
}

void OnKillFeed(const KillFeedMsg &m) {
    uint16_t self = net::SelfNetId();
    auto name = [&](uint16_t id) { std::string n = id == self ? session::DisplayName() : remote::NameOf(id); return n.empty() ? std::string("You") : n; };
    if (!m.killer || m.killer == m.victim) gta::NotifyPlayers("TICK_DIED", "~a~ died.", name(m.victim));
    else gta::NotifyPlayers("TICK_KILL", "~a~ killed ~a~", name(m.killer), name(m.victim));
    LOGI("combat", "-", "kill feed: victim %u killer %u weapon 0x%08X", m.victim, m.killer, m.weapon);
}

void Reset() { g_lastAttacker = 0; g_lastVehAttacker = 0; }

}  // namespace combat
