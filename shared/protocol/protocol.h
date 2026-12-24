// GTA Local Online wire protocol, version 1 — GTA client <-> Windows game server.
// Transport: ENet (UDP with optional reliability), see docs/protocol.md for the rationale.
//
// Every ENet packet carries exactly one message:
//   u8  magic  = 0x4C ('L')
//   u8  version = kProtocolVersion
//   u16 type   (MsgType)
//   ... payload (little endian, layout per message below)
// Channels:
//   0 kChanControl   reliable, ordered   handshake, auth, profile, join/leave, commands
//   1 kChanState     unreliable, sequenced   player state 20 Hz up, snapshots 20 Hz down
//   2 kChanEvents    reliable, ordered   gameplay events (shots, damage, deaths...) — Phase 6+
// The server is the authority: clients send *requests* and *their own* state; everything that
// matters (profile, money, ownership, world) is decided and stored by the server.
#pragma once
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>
#include "protocol/wire.h"

namespace proto {

constexpr uint8_t kMagic = 0x4C;
constexpr uint8_t kProtocolVersion = 18;  // v2 vehicle; v3 aim+combat; v4 wanted+world; v5 economy; v6 vehicles; v7 bank; v8 ledger; v9 co-op jobs; v10 races; v11 player info + sessions; v12 GodEye actions; v13 camera clients; v14 player messages; v15 shared population (NPCs + traffic); v16 per-entity population owners; v17 shared trains; v18 NPCs like Online (exact scenarios, melee, aiming, fires, speech, doors, tyres, windows, mods, trailers)
constexpr uint8_t kChanControl = 0, kChanState = 1, kChanEvents = 2, kNumChannels = 3;
constexpr size_t kMaxPacket = 64 * 1024;       // anything bigger is dropped before parsing
constexpr size_t kMaxProfileJson = 48 * 1024;
constexpr size_t kMaxName = 24, kMaxToken = 128, kMaxReason = 200;

enum class MsgType : uint16_t {
    // control (C = client -> server, S = server -> client)
    Hello = 1,           // C  {u32 gameBuild, str clientVersion}
    Welcome = 2,         // S  {u16 tickRate, u32 serverTimeMs, str serverName}
    Reject = 3,          // S  {u8 code, str reason}   followed by a disconnect
    Auth = 4,            // C  {str playerName, str token, u8 role}   role: 0 player, 1 camera client (v13)
    AuthResult = 5,      // S  {u8 ok, u16 netId, str playerUuid, str newToken, str reason}  newToken only on first registration
    ProfileRequest = 6,  // C  {}
    Profile = 7,         // S  {u8 exists, u32 revision, str json}   exists=0 -> go to the character creator
    ProfileSave = 8,     // C  {u32 baseRevision, str json}
    ProfileSaved = 9,    // S  {u8 ok, u32 revision, str reason}
    PlayerJoined = 10,   // S  {u16 netId, str name, str appearanceJson}
    PlayerLeft = 11,     // S  {u16 netId, u8 reason}
    AppearanceUpdate = 12,   // C  {str json}   own look (character JSON without state); server validates + relays
    PlayerAppearance = 13,   // S  {u16 netId, str json}
    PlayerInfo = 14,         // C  {u16 rank, u8 flags}                      own rank and InfoFlags (Gori sets them)
    PlayerInfoRelay = 15,    // S  {u16 netId, u16 rank, u8 flags, u32 session}  to everyone, the player itself included
    // combat (channel 2, reliable) — Phase 6
    Shot = 30,           // C  {u32 weapon, vec3 origin, vec3 target}          visual only
    ShotRelay = 31,      // S  {u16 shooter, u32 weapon, vec3 origin, vec3 target}
    Damage = 32,         // C  {u16 target, u16 amount, u32 weapon, u16 bone}   "I hit this player"
    DamageApply = 33,    // S  {u16 attacker, u16 amount, u32 weapon, u16 bone}  to the victim only
    Death = 34,          // C  {u16 killer, u32 weapon}                         0 = not killed by a player
    KillFeed = 35,       // S  {u16 victim, u16 killer, u32 weapon}
    // world (channel 0) — Phase 7
    WorldState = 40,     // S  {u8 h, u8 m, u8 s, u8 flags, str weather, str nextWeather, f32 transition}
    GodEyeAction = 41,   // S  {u8 kind, u8 value, u32 durationMs, str text}   v12: GodEye's actions on one player (or the traffic mode for all)
    CameraSet = 42,      // S  {u8 mode, u16 target, str cameraId, vec3 pos, vec3 rot, f32 fov, str label}   v13: what a camera client shows
    // GodEye users drive their hacks (2026-11-17; added inside v14: an older client files them away unread)
    GodEyeSteer = 43,    // S  {u8 kind, i8 x, i8 y, i8 z, u8 buttons}   to the hacked player, ~10 Hz, unreliable
    GadgetState = 44,    // C  {u8 count, count x GadgetPose}             the hacks on this player, ~10 Hz, unreliable
    GadgetRelay = 45,    // S  {u16 owner, u8 count, count x GadgetPose}  to camera clients: they draw copies
    // v15 shared population (2026-11-18): one game per group of nearby players runs the NPCs and the traffic
    PopRole = 46,        // S  {u8 mode, u8 flags, u16 host, u8 viewers, u8 n, n x u16 peers, u16 trains}   our population role (v16 peers, v17 trains)
    PopState = 47,       // C  {u32 seq, u8 count, count x PopEntity}           the NPCs and vehicles we own, ~8 Hz, unreliable
    PopRelay = 48,       // S  {u16 authority, u32 serverMs, u32 seq, u8 count, count x PopEntity}  to the owner's peers and cameras
    // economy (channel 2) — Phase 8: the server owns every balance
    MoneyChange = 50,    // C  {u32 requestId, u8 account, i64 delta, str reason}   account: 0 wallet, 1 bank, 2 deposit (wallet->bank; negative = withdraw)
    MoneyResult = 51,    // S  {u32 requestId, u8 ok, i64 wallet, i64 bank, str reason}
    LedgerRequest = 52,  // C  {u32 requestId}                                   the Maze Bank transaction log
    Ledger = 53,         // S  {u32 requestId, u8 count, count x {i64 delta, u8 account, str reason, str at}}  newest first
    // personal vehicles (channel 0) — Phase 8
    VehicleListRequest = 60,   // C  {}
    VehicleList = 61,          // S  {u8 count, count x str json}         (vehicle::ToJson)
    VehicleRegister = 62,      // C  {u32 requestId, str json}            the car we are in becomes ours (active)
    VehicleUpdate = 63,        // C  {u32 requestId, str uuid, u8 state, vec3 pos, f32 heading, f32 engine, f32 body}
    VehicleResult = 64,        // S  {u32 requestId, u8 ok, str uuid, str reason}
    // co-op jobs (channel 2) — a host runs the mission, the members follow its objective and are paid by the server
    JobOpen = 70,        // C  {str title, vec3 start, u32 payout, u8 kind}                          host opens (replaces) its job
    JobList = 71,        // S  {u8 count, count x JobInfo (+ u8 kind)}                                to everyone, on any change
    JobJoin = 72,        // C  {u32 jobId}                                                            0 = leave
    JobUpdate = 73,      // C  {u8 status, u16 step, vec3 objective, str text}                        host only
    JobState = 74,       // S  {u32 jobId, u16 host, u8 status, u16 step, vec3 objective, str text, u32 payout, u8 count, count x u16, u8 kind, u32 startAt}  to host + members
    RaceProgress = 75,   // C  {u16 checkpoints, u32 finishMs}                                        a racer's progress in its race job
    RaceStandings = 76,  // S  {u32 jobId, u8 count, count x {u16 netId, u16 checkpoints, u32 finishMs}} in race order, to host + members
    // player messages (channel 2) — v14: a small typed message from one player's mod to another's (the apartment buzzer...)
    PlayerMessage = 80,       // C  {u16 to, str kind, str text}        to 0 = everyone in our session
    // the Creator (channel 2; 2026-12-22, inside v18: unknown to an older side, which files it away): jobs made by the players. The
    // server keeps them and hands them to everyone; the data is the client mod's own XML, never read by the server.
    CreationPublish = 90,     // C  {str id, str kind, str title, str data}   a new one or a new version of your own
    CreationDelete = 91,      // C  {str id}                                  your own
    CreationResult = 92,      // S  {u8 ok, str id, str reason}
    CreationListRequest = 93, // C  {}
    CreationList = 94,        // S  {u16 count, count x CreationInfo}         also to everyone when something changes
    CreationRequest = 95,     // C  {str id}
    CreationData = 96,        // S  {str id, u32 rev, str data}
    PlayerMessageRelay = 81,  // S  {u16 from, str kind, str text}      only between players of the same session
    // state (channel 1)
    PlayerState = 20,    // C  PlayerStateMsg
    Snapshot = 21,       // S  {u32 tick, u32 serverTimeMs, u8 count, count x RemoteState}
};

enum class RejectCode : uint8_t { BadVersion = 1, ServerFull = 2, BadAuth = 3, AlreadyConnected = 4, Malformed = 5, Banned = 6, Kicked = 7 };

// Movement flags in PlayerState / RemoteState.
enum StateFlags : uint16_t {
    kFlagInVehicle = 1 << 0,   // Phase 5
    kFlagAiming = 1 << 1,
    kFlagShooting = 1 << 2,
    kFlagDead = 1 << 3,
    kFlagRagdoll = 1 << 4,
    kFlagJumping = 1 << 5,
    kFlagCrouch = 1 << 6,
    kFlagActMask = 15 << 7,   // v18: what it is doing (PopAct: a blow, a ladder, cover, reloading, climbing, parachute...), see ActOf
    kFlagActLeft = 1 << 11,   // v18: in cover facing left / going down the ladder
};
inline uint8_t ActOf(uint16_t flags) { return (uint8_t)((flags & kFlagActMask) >> 7); }
// Locomotion as GTA reports it (IS_PED_WALKING / RUNNING / SPRINTING / STILL) -> remote anim choice.
enum class Move : uint8_t { Still = 0, Walk = 1, Run = 2, Sprint = 3, Air = 4 };

struct Vec3 { float x = 0, y = 0, z = 0; };
struct Quat { float x = 0, y = 0, z = 0, w = 1; };

// Vehicle flags (VehicleBlock::vflags).
// Bits 5-7 (2026-11-13, vehicle damage sync; the same byte, so still protocol v14): the damage state as its driver's game
// has it: smoking (engine under 400), burning (engine under 0, or on fire), wrecked.
enum VehicleFlags : uint8_t { kVehEngine = 1 << 0, kVehLights = 1 << 1, kVehHighBeams = 1 << 2, kVehSiren = 1 << 3, kVehHorn = 1 << 4,
                              kVehSmoking = 1 << 5, kVehBurning = 1 << 6, kVehWrecked = 1 << 7 };
// Player messages (v14) whose kind starts with "lo." are the client's own and never reach a mod:
//   "lo.vd", to a vehicle's driver: "body|engine|weapon|explosion", the damage our weapons did to its puppet on our game
constexpr const char *kMsgClientPrefix = "lo.";
constexpr const char *kMsgVehicleDamage = "lo.vd";

// Present in PlayerState/RemoteState only when flags has kFlagInVehicle.
// The driver owns the vehicle: its pos/rot/vel are authoritative from the driver's client only;
// passengers send the block too (seat + driverNetId) so others can seat them correctly.
struct VehicleBlock {
    uint32_t model = 0;
    int8_t seat = -1;             // -1 driver, 0.. passengers
    uint16_t driverNetId = 0;     // 0 = no player driving (NPC/empty)
    Vec3 pos, vel, angVel;
    Quat rot;
    uint8_t color1 = 0, color2 = 0;
    uint8_t vflags = 0;
};

struct PlayerStateMsg {             // client's own ped, ~20 Hz, channel 1
    uint32_t seq = 0;               // monotonically increasing per client; server drops older ones
    uint32_t clientTimeMs = 0;
    Vec3 pos, vel;
    float heading = 0;              // degrees 0..360
    Move move = Move::Still;
    uint16_t flags = 0;
    uint8_t health = 0, armour = 0; // health = GET_ENTITY_HEALTH - 100 (0..100), armour 0..100
    uint8_t wanted = 0;             // GTA wanted level 0..5 (police stay local to each client)
    uint32_t weapon = 0;            // current weapon hash
    VehicleBlock veh;               // valid when flags & kFlagInVehicle
    Vec3 aim;                       // valid when flags & (kFlagAiming | kFlagShooting): world point aimed at
};

struct RemoteState {                // one player inside a Snapshot
    uint16_t netId = 0;
    uint32_t seq = 0;               // the owner's seq this was built from
    Vec3 pos, vel;
    float heading = 0;
    Move move = Move::Still;
    uint16_t flags = 0;
    uint8_t health = 0, armour = 0;
    uint8_t wanted = 0;
    uint32_t weapon = 0;
    VehicleBlock veh;
    Vec3 aim;
};

struct Header { uint8_t magic = 0, version = 0; MsgType type{}; };

// ---- encoding helpers (header + payload) ---------------------------------------------------

inline void PutHeader(wire::Writer &w, MsgType t) { w.U8(kMagic); w.U8(kProtocolVersion); w.U16((uint16_t)t); }

// Reads and checks the header; false for wrong magic/version or a truncated header.
inline bool GetHeader(wire::Reader &r, Header &h) {
    h.magic = r.U8(); h.version = r.U8(); h.type = (MsgType)r.U16();
    return r.ok() && h.magic == kMagic && h.version == kProtocolVersion;
}

inline void PutVec(wire::Writer &w, const Vec3 &v) { w.F32(v.x); w.F32(v.y); w.F32(v.z); }
inline Vec3 GetVec(wire::Reader &r) { Vec3 v; v.x = r.F32(); v.y = r.F32(); v.z = r.F32(); return v; }

inline void PutVehicle(wire::Writer &w, const VehicleBlock &v) {
    w.U32(v.model); w.U8((uint8_t)v.seat); w.U16(v.driverNetId);
    PutVec(w, v.pos); w.F32(v.rot.x); w.F32(v.rot.y); w.F32(v.rot.z); w.F32(v.rot.w);
    PutVec(w, v.vel); PutVec(w, v.angVel);
    w.U8(v.color1); w.U8(v.color2); w.U8(v.vflags);
}
// Rejects nonsense: unknown seat, zero model, non-unit quaternion, absurd speeds.
inline bool GetVehicle(wire::Reader &r, VehicleBlock &v) {
    v.model = r.U32(); v.seat = (int8_t)r.U8(); v.driverNetId = r.U16();
    v.pos = GetVec(r); v.rot.x = r.F32(); v.rot.y = r.F32(); v.rot.z = r.F32(); v.rot.w = r.F32();
    v.vel = GetVec(r); v.angVel = GetVec(r);
    v.color1 = r.U8(); v.color2 = r.U8(); v.vflags = r.U8();
    if (!r.ok()) return false;
    float qn = v.rot.x * v.rot.x + v.rot.y * v.rot.y + v.rot.z * v.rot.z + v.rot.w * v.rot.w;
    float sp = v.vel.x * v.vel.x + v.vel.y * v.vel.y + v.vel.z * v.vel.z;
    return v.model != 0 && v.seat >= -1 && v.seat <= 15 && qn > 0.8f && qn < 1.2f && sp < 250.f * 250.f;
}

// Heading is quantised to u16 (0.0055 deg steps) — plenty, and halves the bytes.
inline uint16_t PackHeading(float deg) {
    float d = deg - 360.f * (float)(long)(deg / 360.f);
    if (d < 0) d += 360.f;
    return (uint16_t)(d / 360.f * 65536.f);
}
inline float UnpackHeading(uint16_t q) { return (float)q * 360.f / 65536.f; }

inline void PutPlayerState(wire::Writer &w, const PlayerStateMsg &s) {
    PutHeader(w, MsgType::PlayerState);
    w.U32(s.seq); w.U32(s.clientTimeMs);
    PutVec(w, s.pos); PutVec(w, s.vel);
    w.U16(PackHeading(s.heading)); w.U8((uint8_t)s.move); w.U16(s.flags);
    w.U8(s.health); w.U8(s.armour); w.U8(s.wanted); w.U32(s.weapon);
    if (s.flags & kFlagInVehicle) PutVehicle(w, s.veh);
    if (s.flags & (kFlagAiming | kFlagShooting)) PutVec(w, s.aim);
}
inline bool GetPlayerState(wire::Reader &r, PlayerStateMsg &s) {   // after GetHeader
    s.seq = r.U32(); s.clientTimeMs = r.U32();
    s.pos = GetVec(r); s.vel = GetVec(r);
    s.heading = UnpackHeading(r.U16()); s.move = (Move)r.U8(); s.flags = r.U16();
    s.health = r.U8(); s.armour = r.U8(); s.wanted = r.U8(); s.weapon = r.U32();
    if ((s.flags & kFlagInVehicle) && !GetVehicle(r, s.veh)) return false;
    if (s.flags & (kFlagAiming | kFlagShooting)) s.aim = GetVec(r);
    return r.Done() && (uint8_t)s.move <= (uint8_t)Move::Air && s.wanted <= 5;
}

inline void PutRemote(wire::Writer &w, const RemoteState &s) {
    w.U16(s.netId); w.U32(s.seq);
    PutVec(w, s.pos); PutVec(w, s.vel);
    w.U16(PackHeading(s.heading)); w.U8((uint8_t)s.move); w.U16(s.flags);
    w.U8(s.health); w.U8(s.armour); w.U8(s.wanted); w.U32(s.weapon);
    if (s.flags & kFlagInVehicle) PutVehicle(w, s.veh);
    if (s.flags & (kFlagAiming | kFlagShooting)) PutVec(w, s.aim);
}
inline bool GetRemote(wire::Reader &r, RemoteState &s) {
    s.netId = r.U16(); s.seq = r.U32();
    s.pos = GetVec(r); s.vel = GetVec(r);
    s.heading = UnpackHeading(r.U16()); s.move = (Move)r.U8(); s.flags = r.U16();
    s.health = r.U8(); s.armour = r.U8(); s.wanted = r.U8(); s.weapon = r.U32();
    if ((s.flags & kFlagInVehicle) && !GetVehicle(r, s.veh)) return false;
    if (s.flags & (kFlagAiming | kFlagShooting)) s.aim = GetVec(r);
    return r.ok() && (uint8_t)s.move <= (uint8_t)Move::Air && s.wanted <= 5;
}

constexpr size_t kMaxSnapshotPlayers = 32;

inline void PutSnapshot(wire::Writer &w, uint32_t tick, uint32_t serverTimeMs, const std::vector<RemoteState> &players) {
    PutHeader(w, MsgType::Snapshot);
    w.U32(tick); w.U32(serverTimeMs);
    size_t n = players.size() < kMaxSnapshotPlayers ? players.size() : kMaxSnapshotPlayers;
    w.U8((uint8_t)n);
    for (size_t i = 0; i < n; ++i) PutRemote(w, players[i]);
}
inline bool GetSnapshot(wire::Reader &r, uint32_t &tick, uint32_t &serverTimeMs, std::vector<RemoteState> &players) {
    tick = r.U32(); serverTimeMs = r.U32();
    uint8_t n = r.U8();
    if (!r.ok() || n > kMaxSnapshotPlayers) return false;
    players.resize(n);
    for (auto &p : players)
        if (!GetRemote(r, p)) return false;
    return r.Done();
}

// ---- control messages --------------------------------------------------------------------------

struct HelloMsg { uint32_t gameBuild = 0; std::string clientVersion; };
struct WelcomeMsg { uint16_t tickRate = 0; uint32_t serverTimeMs = 0; std::string serverName; };
struct RejectMsg { RejectCode code{}; std::string reason; };
enum ClientRole : uint8_t { kRolePlayer = 0, kRoleCamera = 1 };
struct AuthMsg { std::string name, token; uint8_t role = kRolePlayer; };
struct AuthResultMsg { bool ok = false; uint16_t netId = 0; std::string playerUuid, newToken, reason; };
struct ProfileMsg { bool exists = false; uint32_t revision = 0; std::string json; };
struct ProfileSaveMsg { uint32_t baseRevision = 0; std::string json; };
struct ProfileSavedMsg { bool ok = false; uint32_t revision = 0; std::string reason; };

inline void Put(wire::Writer &w, const HelloMsg &m) { PutHeader(w, MsgType::Hello); w.U32(m.gameBuild); w.Str(m.clientVersion, 32); }
inline bool Get(wire::Reader &r, HelloMsg &m) { m.gameBuild = r.U32(); m.clientVersion = r.Str(32); return r.Done(); }
inline void Put(wire::Writer &w, const WelcomeMsg &m) { PutHeader(w, MsgType::Welcome); w.U16(m.tickRate); w.U32(m.serverTimeMs); w.Str(m.serverName, 64); }
inline bool Get(wire::Reader &r, WelcomeMsg &m) { m.tickRate = r.U16(); m.serverTimeMs = r.U32(); m.serverName = r.Str(64); return r.Done(); }
inline void Put(wire::Writer &w, const RejectMsg &m) { PutHeader(w, MsgType::Reject); w.U8((uint8_t)m.code); w.Str(m.reason, kMaxReason); }
inline bool Get(wire::Reader &r, RejectMsg &m) { m.code = (RejectCode)r.U8(); m.reason = r.Str(kMaxReason); return r.Done(); }
inline void Put(wire::Writer &w, const AuthMsg &m) { PutHeader(w, MsgType::Auth); w.Str(m.name, kMaxName); w.Str(m.token, kMaxToken); w.U8(m.role); }
inline bool Get(wire::Reader &r, AuthMsg &m) { m.name = r.Str(kMaxName); m.token = r.Str(kMaxToken); m.role = r.U8(); return r.Done() && m.role <= kRoleCamera; }
inline void Put(wire::Writer &w, const AuthResultMsg &m) {
    PutHeader(w, MsgType::AuthResult); w.U8(m.ok); w.U16(m.netId); w.Str(m.playerUuid, 36); w.Str(m.newToken, kMaxToken); w.Str(m.reason, kMaxReason);
}
inline bool Get(wire::Reader &r, AuthResultMsg &m) {
    m.ok = r.U8() != 0; m.netId = r.U16(); m.playerUuid = r.Str(36); m.newToken = r.Str(kMaxToken); m.reason = r.Str(kMaxReason); return r.Done();
}
inline void PutProfileRequest(wire::Writer &w) { PutHeader(w, MsgType::ProfileRequest); }
inline void Put(wire::Writer &w, const ProfileMsg &m) { PutHeader(w, MsgType::Profile); w.U8(m.exists); w.U32(m.revision); w.Str(m.json, kMaxProfileJson); }
inline bool Get(wire::Reader &r, ProfileMsg &m) { m.exists = r.U8() != 0; m.revision = r.U32(); m.json = r.Str(kMaxProfileJson); return r.Done(); }
inline void Put(wire::Writer &w, const ProfileSaveMsg &m) { PutHeader(w, MsgType::ProfileSave); w.U32(m.baseRevision); w.Str(m.json, kMaxProfileJson); }
inline bool Get(wire::Reader &r, ProfileSaveMsg &m) { m.baseRevision = r.U32(); m.json = r.Str(kMaxProfileJson); return r.Done(); }
inline void Put(wire::Writer &w, const ProfileSavedMsg &m) { PutHeader(w, MsgType::ProfileSaved); w.U8(m.ok); w.U32(m.revision); w.Str(m.reason, kMaxReason); }
inline bool Get(wire::Reader &r, ProfileSavedMsg &m) { m.ok = r.U8() != 0; m.revision = r.U32(); m.reason = r.Str(kMaxReason); return r.Done(); }

// Player info (v11). The session is the server's: the id of the running job the player is in, a private one
// (0x80000000 | netId) for a solo activity, 0 for freemode. Players only see, shoot and hurt their own session.
enum InfoFlags : uint8_t { kInfoPassive = 1 << 0, kInfoActivity = 1 << 1 };
constexpr uint16_t kMaxRank = 8000;
constexpr uint32_t kPrivateSession = 0x80000000u;
struct PlayerInfoMsg { uint16_t rank = 0; uint8_t flags = 0; };
struct PlayerInfoRelayMsg { uint16_t netId = 0, rank = 0; uint8_t flags = 0; uint32_t session = 0; };
inline void Put(wire::Writer &w, const PlayerInfoMsg &m) { PutHeader(w, MsgType::PlayerInfo); w.U16(m.rank); w.U8(m.flags); }
inline bool Get(wire::Reader &r, PlayerInfoMsg &m) { m.rank = r.U16(); m.flags = r.U8(); return r.Done() && m.rank <= kMaxRank && m.flags < 4; }
inline void Put(wire::Writer &w, const PlayerInfoRelayMsg &m) { PutHeader(w, MsgType::PlayerInfoRelay); w.U16(m.netId); w.U16(m.rank); w.U8(m.flags); w.U32(m.session); }
inline bool Get(wire::Reader &r, PlayerInfoRelayMsg &m) { m.netId = r.U16(); m.rank = r.U16(); m.flags = r.U8(); m.session = r.U32(); return r.Done(); }

struct AppearanceUpdateMsg { std::string json; };
struct PlayerAppearanceMsg { uint16_t netId = 0; std::string json; };
struct PlayerJoinedMsg { uint16_t netId = 0; std::string name; };
struct PlayerLeftMsg { uint16_t netId = 0; uint8_t reason = 0; };
inline void Put(wire::Writer &w, const AppearanceUpdateMsg &m) { PutHeader(w, MsgType::AppearanceUpdate); w.Str(m.json, kMaxProfileJson); }
inline bool Get(wire::Reader &r, AppearanceUpdateMsg &m) { m.json = r.Str(kMaxProfileJson); return r.Done(); }
inline void Put(wire::Writer &w, const PlayerAppearanceMsg &m) { PutHeader(w, MsgType::PlayerAppearance); w.U16(m.netId); w.Str(m.json, kMaxProfileJson); }
inline bool Get(wire::Reader &r, PlayerAppearanceMsg &m) { m.netId = r.U16(); m.json = r.Str(kMaxProfileJson); return r.Done(); }
// PlayerJoined keeps its v1 layout {netId, name, appearanceJson(always empty now)}.
inline void Put(wire::Writer &w, const PlayerJoinedMsg &m) { PutHeader(w, MsgType::PlayerJoined); w.U16(m.netId); w.Str(m.name, kMaxName); w.Str(""); }
inline bool Get(wire::Reader &r, PlayerJoinedMsg &m) { m.netId = r.U16(); m.name = r.Str(kMaxName); r.Str(); return r.Done(); }
inline void Put(wire::Writer &w, const PlayerLeftMsg &m) { PutHeader(w, MsgType::PlayerLeft); w.U16(m.netId); w.U8(m.reason); }
inline bool Get(wire::Reader &r, PlayerLeftMsg &m) { m.netId = r.U16(); m.reason = r.U8(); return r.Done(); }

// ---- combat ------------------------------------------------------------------------------------
constexpr uint16_t kMaxDamagePerHit = 300;   // more than any single GTA weapon hit on a 200 hp ped

struct ShotMsg { uint32_t weapon = 0; Vec3 origin, target; };
struct ShotRelayMsg { uint16_t shooter = 0; uint32_t weapon = 0; Vec3 origin, target; };
struct DamageMsg { uint16_t target = 0, amount = 0; uint32_t weapon = 0; uint16_t bone = 0; };        // bone = GTA bone id (31086 head)
struct DamageApplyMsg { uint16_t attacker = 0, amount = 0; uint32_t weapon = 0; uint16_t bone = 0; };
struct DeathMsg { uint16_t killer = 0; uint32_t weapon = 0; };
struct KillFeedMsg { uint16_t victim = 0, killer = 0; uint32_t weapon = 0; };

inline void Put(wire::Writer &w, const ShotMsg &m) { PutHeader(w, MsgType::Shot); w.U32(m.weapon); PutVec(w, m.origin); PutVec(w, m.target); }
inline bool Get(wire::Reader &r, ShotMsg &m) { m.weapon = r.U32(); m.origin = GetVec(r); m.target = GetVec(r); return r.Done(); }
inline void Put(wire::Writer &w, const ShotRelayMsg &m) { PutHeader(w, MsgType::ShotRelay); w.U16(m.shooter); w.U32(m.weapon); PutVec(w, m.origin); PutVec(w, m.target); }
inline bool Get(wire::Reader &r, ShotRelayMsg &m) { m.shooter = r.U16(); m.weapon = r.U32(); m.origin = GetVec(r); m.target = GetVec(r); return r.Done(); }
inline void Put(wire::Writer &w, const DamageMsg &m) { PutHeader(w, MsgType::Damage); w.U16(m.target); w.U16(m.amount); w.U32(m.weapon); w.U16(m.bone); }
inline bool Get(wire::Reader &r, DamageMsg &m) { m.target = r.U16(); m.amount = r.U16(); m.weapon = r.U32(); m.bone = r.U16(); return r.Done() && m.amount > 0 && m.amount <= kMaxDamagePerHit; }
inline void Put(wire::Writer &w, const DamageApplyMsg &m) { PutHeader(w, MsgType::DamageApply); w.U16(m.attacker); w.U16(m.amount); w.U32(m.weapon); w.U16(m.bone); }
inline bool Get(wire::Reader &r, DamageApplyMsg &m) { m.attacker = r.U16(); m.amount = r.U16(); m.weapon = r.U32(); m.bone = r.U16(); return r.Done() && m.amount <= kMaxDamagePerHit; }

// PvP damage of one hit: the weapon's base damage scaled by where it landed. The health a puppet
// loses locally is NOT used as the amount: story mode scales player-vs-ped damage up a lot
// (a pistol round measured 208 on a ped), which would make PvP one-shot.
inline uint16_t PvpDamage(float weaponBase, uint16_t bone, int measured) {
    float mult = 1.f;
    if (bone == 31086 || bone == 39317 || bone == 12844) mult = 2.5f;          // head, neck, head (FB_)
    else if (bone == 45509 || bone == 61163 || bone == 18905 || bone == 40269 || bone == 28252 || bone == 57005 ||
             bone == 58271 || bone == 63931 || bone == 14201 || bone == 51826 || bone == 36864 || bone == 52301) mult = 0.8f;   // arms/legs
    float d = weaponBase > 0.f ? weaponBase * mult : (float)(measured < 50 ? measured : 50);    // no base: vehicles, melee...
    if (d < 1.f) d = 1.f;
    if (d > kMaxDamagePerHit) d = kMaxDamagePerHit;
    return (uint16_t)(d + 0.5f);
}
inline void Put(wire::Writer &w, const DeathMsg &m) { PutHeader(w, MsgType::Death); w.U16(m.killer); w.U32(m.weapon); }
inline bool Get(wire::Reader &r, DeathMsg &m) { m.killer = r.U16(); m.weapon = r.U32(); return r.Done(); }
inline void Put(wire::Writer &w, const KillFeedMsg &m) { PutHeader(w, MsgType::KillFeed); w.U16(m.victim); w.U16(m.killer); w.U32(m.weapon); }
inline bool Get(wire::Reader &r, KillFeedMsg &m) { m.victim = r.U16(); m.killer = r.U16(); m.weapon = r.U32(); return r.Done(); }

// ---- world (Phase 7) -------------------------------------------------------------------------------
enum WorldFlags : uint8_t { kWorldClockFrozen = 1 << 0, kWorldBlackout = 1 << 1 };
struct WorldStateMsg {
    uint8_t hour = 12, minute = 0, second = 0, flags = 0;
    std::string weather = "CLEAR", nextWeather = "CLEAR";
    float transition = 0.f;   // 0 = weather, 1 = nextWeather
};
inline void Put(wire::Writer &w, const WorldStateMsg &m) {
    PutHeader(w, MsgType::WorldState); w.U8(m.hour); w.U8(m.minute); w.U8(m.second); w.U8(m.flags);
    w.Str(m.weather, 16); w.Str(m.nextWeather, 16); w.F32(m.transition);
}
inline bool Get(wire::Reader &r, WorldStateMsg &m) {
    m.hour = r.U8(); m.minute = r.U8(); m.second = r.U8(); m.flags = r.U8();
    m.weather = r.Str(16); m.nextWeather = r.Str(16); m.transition = r.F32();
    return r.Done() && m.hour < 24 && m.minute < 60 && m.second < 60 && m.transition >= 0.f && m.transition <= 1.f;
}

// ---- GodEye actions (Phase 10) -------------------------------------------------------------------------
// The server sends them to the target player's client (traffic: to everyone, and again on login while it lasts).
// They are fiction inside the game: wanted stars, police units and traffic lights in that player's world.
enum GodEyeKind : uint8_t {
    kGeWanted = 1,       // value = the wanted level to set, 0..5
    kGePoliceAlert = 2,  // a police unit is sent to the player; text = the dispatch line
    kGeRoadblock = 3,    // police cars across the road ahead of the player
    kGeTraffic = 4,      // value = TrafficMode, for durationMs (0 = until changed)
    kGeNotice = 5,       // text shown as a notification
    kGeDrone = 6,        // GodEye's hacks (2026-11-16): a drone with a taser flies to the player
    kGeRcBomb = 7,       // an RC Bandito packed with C4 drives at the player
    kGeTaxis = 8,        // hacked self-driving taxis ram the player
    // GodEye 2 (2026-12-23), godeye_more.cpp. An older client drops the kinds it does not know.
    kGeHeli = 9,         // a police helicopter stays over the player for durationMs
    kGeSpikes = 10,      // spike strips on the road ahead
    kGeEmp = 11,         // the player's car is switched off for durationMs
    kGeBrakes = 12,      // no brakes for durationMs
    kGeJam = 13,         // no radar for durationMs
    kGeSwarm = 14,       // the traffic round the player turns on them for durationMs
    kGeDrop = 15,        // text = "x y": a supply crate comes down there
    kGeMark = 16,        // text = "x y name": a mark on the player's map for durationMs; "" takes the marks away
    kGeMove = 17,        // text = "x y z" ("x y" = on the ground there): the host moves the player
    kGeHeal = 18,        // full health and armour, the car repaired
};
enum TrafficMode : uint8_t { kTrafficNormal = 0, kTrafficAllRed = 1, kTrafficAllGreen = 2, kTrafficRandom = 3 };
constexpr size_t kMaxGodEyeText = 120;
struct GodEyeActionMsg { uint8_t kind = 0, value = 0; uint32_t durationMs = 0; std::string text; };
inline void Put(wire::Writer &w, const GodEyeActionMsg &m) {
    PutHeader(w, MsgType::GodEyeAction); w.U8(m.kind); w.U8(m.value); w.U32(m.durationMs); w.Str(m.text, kMaxGodEyeText);
}
inline bool Get(wire::Reader &r, GodEyeActionMsg &m) {
    m.kind = r.U8(); m.value = r.U8(); m.durationMs = r.U32(); m.text = r.Str(kMaxGodEyeText);
    if (!r.Done() || m.kind < kGeWanted || m.kind > kGeHeal) return false;
    if (m.kind == kGeWanted) return m.value <= 5;
    if (m.kind == kGeTraffic) return m.value <= kTrafficRandom;
    return true;
}

// ---- camera clients (Phase 12) --------------------------------------------------------------------------
// A camera client is a GTA instance with no character of its own: it sees every player and shows one camera, chosen
// by GodEye through the server. CCTV cameras are fixed (their pos/rot/fov come from the server's cameras.json); the
// other modes frame the target player.
enum CameraMode : uint8_t {
    kCamCctv = 0, kCamFollow = 1, kCamHeli = 2, kCamDrone = 3, kCamCinematic = 4, kCamThird = 5, kCamChase = 6, kCamFree = 7,
    kCamGadget = 8,   // 2026-11-17: behind the hack (drone, RC car, taxi) on the target player
};
constexpr const char *kCameraModeNames[] = {"cctv", "follow", "heli", "drone", "cinematic", "third", "chase", "free", "gadget"};
struct CameraSetMsg {
    uint8_t mode = kCamCctv;
    uint16_t target = 0;          // a player's netId (not CCTV / free)
    std::string cameraId;         // CCTV: "CAM_001"
    Vec3 pos, rot;                // CCTV / free: where, and pitch/roll/yaw in degrees
    float fov = 50.f;
    std::string label;            // shown on the picture: "CAM_001 Legion Square", "FOLLOW Alex"
};
inline void Put(wire::Writer &w, const CameraSetMsg &m) {
    PutHeader(w, MsgType::CameraSet); w.U8(m.mode); w.U16(m.target); w.Str(m.cameraId, 16);
    PutVec(w, m.pos); PutVec(w, m.rot); w.F32(m.fov); w.Str(m.label, 64);
}
inline bool Get(wire::Reader &r, CameraSetMsg &m) {
    m.mode = r.U8(); m.target = r.U16(); m.cameraId = r.Str(16); m.pos = GetVec(r); m.rot = GetVec(r); m.fov = r.F32(); m.label = r.Str(64);
    return r.Done() && m.mode <= kCamGadget && m.fov >= 5.f && m.fov <= 130.f;
}

// ---- GodEye users drive their hacks (2026-11-17) ------------------------------------------------------
// Whoever bought a drone / RC Bandito / taxi hack on the web drives it for up to two minutes: GodEye sends the stick
// (x right, y forward, z up, -100..100) and the buttons; the hacked player's game flies or drives the gadget with it and
// falls back to its own AI when no input came for a moment. That game reports where its gadgets are (GodEye's map) and
// the server passes it on to the camera clients, which draw copies so the video can follow them.
enum SteerButtons : uint8_t { kSteerAction = 1, kSteerBoost = 2 };   // action: zap / detonate / horn; boost: taxi
struct GodEyeSteerMsg { uint8_t kind = 0; int8_t x = 0, y = 0, z = 0; uint8_t buttons = 0; };
inline void Put(wire::Writer &w, const GodEyeSteerMsg &m) {
    PutHeader(w, MsgType::GodEyeSteer); w.U8(m.kind); w.U8((uint8_t)m.x); w.U8((uint8_t)m.y); w.U8((uint8_t)m.z); w.U8(m.buttons);
}
inline bool Get(wire::Reader &r, GodEyeSteerMsg &m) {
    m.kind = r.U8(); m.x = (int8_t)r.U8(); m.y = (int8_t)r.U8(); m.z = (int8_t)r.U8(); m.buttons = r.U8();
    auto ok = [](int8_t v) { return v >= -100 && v <= 100; };
    return r.Done() && m.kind >= kGeDrone && m.kind <= kGeTaxis && ok(m.x) && ok(m.y) && ok(m.z);
}
// driven: a GodEye user has it; in range: the taser reaches; knoway: the car is a Knoway self-driving car (knowayest)
enum GadgetFlags : uint8_t { kGadgetDriven = 1, kGadgetInRange = 2, kGadgetKnoway = 4 };
constexpr size_t kMaxGadgets = 4;
struct GadgetPose { uint8_t kind = 0, flags = 0; Vec3 pos; float heading = 0; uint16_t secondsLeft = 0; };
struct GadgetStateMsg { std::vector<GadgetPose> g; };
struct GadgetRelayMsg { uint16_t owner = 0; std::vector<GadgetPose> g; };
inline void PutPoses(wire::Writer &w, const std::vector<GadgetPose> &g) {
    size_t n = g.size() < kMaxGadgets ? g.size() : kMaxGadgets;
    w.U8((uint8_t)n);
    for (size_t i = 0; i < n; ++i) { w.U8(g[i].kind); w.U8(g[i].flags); PutVec(w, g[i].pos); w.F32(g[i].heading); w.U16(g[i].secondsLeft); }
}
inline bool GetPoses(wire::Reader &r, std::vector<GadgetPose> &g) {
    size_t n = r.U8();
    if (n > kMaxGadgets) return false;
    g.resize(n);
    for (auto &p : g) {
        p.kind = r.U8(); p.flags = r.U8(); p.pos = GetVec(r); p.heading = r.F32(); p.secondsLeft = r.U16();
        if (p.kind < kGeDrone || p.kind > kGeTaxis || !std::isfinite(p.pos.x) || !std::isfinite(p.pos.y) || !std::isfinite(p.pos.z) ||
            !std::isfinite(p.heading) || std::fabs(p.pos.x) > 20000.f || std::fabs(p.pos.y) > 20000.f || std::fabs(p.pos.z) > 5000.f) return false;
    }
    return true;
}
inline void Put(wire::Writer &w, const GadgetStateMsg &m) { PutHeader(w, MsgType::GadgetState); PutPoses(w, m.g); }
inline bool Get(wire::Reader &r, GadgetStateMsg &m) { return GetPoses(r, m.g) && r.Done(); }
inline void Put(wire::Writer &w, const GadgetRelayMsg &m) { PutHeader(w, MsgType::GadgetRelay); w.U16(m.owner); PutPoses(w, m.g); }
inline bool Get(wire::Reader &r, GadgetRelayMsg &m) { m.owner = r.U16(); return GetPoses(r, m.g) && r.Done(); }

// ---- shared population (v15 2026-11-18, v16 per-entity owners 2026-11-18) --------------------------------------
// Like GTA Online: every NPC and vehicle has ONE owner game, the one whose player it is nearest to. The server groups the
// players who are near each other (a co-op mission or survival: its host and crew) and tells each game its peers
// (PopRole). Every game of a group keeps GTA's own population around its player and streams what it owns (PopState); the
// other games of the group draw puppets of it (PopRelay). An entity that ends up nearer another player is handed over to
// that player's game ("lo.pm"): its puppet there becomes the real one and the old real one becomes a puppet, with no pop.
// A mission's host owns the mission's entities (enemies, targets) for its whole crew. Police are streamed by the game
// whose wanted level brought them, never handed over. Camera clients only draw (kPopViewer).
enum PopMode : uint8_t { kPopOwn = 0, kPopShared = 1, kPopViewer = 2 };
enum PopRoleFlags : uint8_t { kPopRoleMission = 1 };   // a co-op mission / survival runs: `host` owns its entities
constexpr size_t kMaxPopPeers = 16;
struct PopRoleMsg {
    uint8_t mode = kPopOwn, flags = 0;
    uint16_t host = 0;                 // kPopRoleMission: the game that owns the mission's entities
    uint8_t viewers = 0;               // games that draw our stream (peers + cameras)
    std::vector<uint16_t> peers;       // the other games of our group (a camera: the games it draws)
    uint16_t trains = 0;               // v17: the game of the group that runs GTA's trains for all (0: each game its own)
};
inline void Put(wire::Writer &w, const PopRoleMsg &m) {
    PutHeader(w, MsgType::PopRole); w.U8(m.mode); w.U8(m.flags); w.U16(m.host); w.U8(m.viewers);
    size_t n = m.peers.size() < kMaxPopPeers ? m.peers.size() : kMaxPopPeers;
    w.U8((uint8_t)n);
    for (size_t i = 0; i < n; ++i) w.U16(m.peers[i]);
    w.U16(m.trains);
}
inline bool Get(wire::Reader &r, PopRoleMsg &m) {
    m.mode = r.U8(); m.flags = r.U8(); m.host = r.U16(); m.viewers = r.U8();
    size_t n = r.U8();
    if (!r.ok() || n > kMaxPopPeers) return false;
    m.peers.resize(n);
    for (auto &p : m.peers) p = r.U16();
    m.trains = r.U16();
    return r.Done() && m.mode <= kPopViewer;
}

// v17 kPopTrain: a whole train (its engine): the others run the same train config on the same track
enum PopKind : uint8_t { kPopPed = 1, kPopVehicle = 2, kPopTrain = 3 };
constexpr uint8_t kTrainConfigs = 29;   // trains.xml (build 3889): freight_config0..27, metro_config0 = 28
enum PopFlags : uint16_t {
    kPopHasDesc = 1 << 0,     // the look follows (ped clothes / vehicle colours and plate): sent now and then, needed to spawn
    kPopDead = 1 << 1,        // ped dead / vehicle wrecked
    kPopRagdoll = 1 << 2,
    kPopScenario = 1 << 3,    // a ped in a scenario (bench, smoking...): the viewer takes the nearest scenario point
    kPopInVehicle = 1 << 4,   // ped: vehId + seat follow
    kPopShooting = 1 << 5,    // ped: weapon + aim follow
    kPopMissionEnt = 1 << 6,  // a mission's entity (not ambient)
    kPopHostile = 1 << 7,     // ped hates the players (a mission's enemy): red blip
    kPopArmed = 1 << 8,       // ped: weapon follows (also without shooting)
    kPopAction = 1 << 9,      // v16 ped: act + actArg follow (cover, crouch, reload, climb...)
    kPopEntering = 1 << 10,   // v16 ped: getting into a vehicle, vehId + seat follow
    kPopPolice = 1 << 11,     // v16 police (never handed over)
    kPopMigrated = 1 << 12,   // v16 just handed over to this owner: fromOwner + fromId follow (the others re-key their puppet)
    kPopAiming = 1 << 13,     // v18 ped: gun up without firing, aim follows (also from a car: drive-by)
    kPopBurning = 1 << 14,    // v18 on fire
    kPopExtra = 1 << 15,      // v18 ped: say follows / vehicle: its state follows (doors, tyres, windows, roof, trailer); absent: all as new
};
// v16 what a ped is doing, for the puppets' animations (PopEntity::act)
enum PopAct : uint8_t { kActNone = 0, kActCover = 1, kActCrouch = 2, kActReload = 3, kActClimb = 4, kActJump = 5, kActHandsUp = 6, kActCower = 7,
                        kActLadder = 8,
                        kActMelee = 9, kActFight = 10, kActPhone = 11, kActFlee = 12, kActParachute = 13, kActMax = 13 };   // v18: a blow, the fists up, on the phone, fleeing
enum PopActArg : uint8_t { kActCoverLeft = 1, kActCoverAiming = 2, kActLadderDown = 1 };
enum PopSay : uint8_t { kSayNone = 0, kSayChat = 1, kSayScared = 2, kSayFight = 3, kSayCop = 4, kSayMax = 4 };   // v18 what kind of thing a ped is saying
enum PopVehState : uint8_t { kVsRoofDown = 1, kVsAlarm = 2 };   // PopEntity::vstate
constexpr size_t kMaxPopPerPacket = 40;   // keeps a PopState under ~1.4 KB: one UDP datagram, never an ENet reliable fragment
constexpr size_t kPopComps = 12, kPopProps = 2;
struct PopEntity {
    uint16_t id = 0;
    uint8_t kind = 1;          // PopKind
    uint16_t flags = 0;
    uint32_t model = 0;
    Vec3 pos, vel;
    uint16_t fromOwner = 0, fromId = 0;   // kPopMigrated
    // ped
    float heading = 0;
    uint8_t move = 0;          // proto::Move
    uint8_t health = 0;        // GET_ENTITY_HEALTH clamped to 0..255
    uint16_t vehId = 0;        // kPopInVehicle / kPopEntering
    int8_t seat = -1;
    uint32_t weapon = 0;       // kPopArmed / kPopShooting
    Vec3 aim;                  // kPopShooting
    uint8_t act = 0, actArg = 0;       // kPopAction
    uint8_t comp[kPopComps][2] = {};   // kPopHasDesc: drawable, texture
    uint8_t prop[kPopProps][2] = {};   // kPopHasDesc: drawable (255 none), texture
    // vehicle
    Quat rot;
    float angZ = 0;            // yaw rate, rad/s (cosmetic wheel angle)
    uint8_t vflags = 0;        // proto::VehicleFlags (engine, lights, siren, horn...)
    uint8_t body = 250, engine = 250;   // health / 4
    float speed = 0;           // train: signed, along its engine's forward (m/s)
    uint8_t config = 0;        // train: trains.xml config index (CREATE_MISSION_TRAIN variation)
    uint8_t color1 = 0, color2 = 0, pearl = 0, wheel = 0, livery = 255;   // kPopHasDesc
    std::string plate;                                                      // kPopHasDesc
    // v18
    uint8_t scen = 0;          // kPopScenario: scenarios::kNames index (0 unknown)
    uint8_t say = 0;           // kPopExtra, ped: PopSay
    uint8_t money = 0;         // kPopHasDesc, ped: what it carries (the killer's game drops it)
    uint8_t doorsOpen = 0, doorsOff = 0, tyres = 0, windows = 0, vstate = 0;   // kPopExtra, vehicle: bit masks (tyres 0-5, 45, 47)
    uint16_t trailer = 0;      // kPopExtra, vehicle: the id of the trailer it pulls
    uint8_t tint = 0, dirt = 0, wheelType = 0; uint16_t extras = 0;        // kPopHasDesc, vehicle (extras 1-14 on: bit n)
    std::vector<std::array<uint8_t, 2>> mods;                               // kPopHasDesc, vehicle: mod type, index
};
constexpr size_t kMaxPopMods = 24;
struct PopStateMsg { uint32_t seq = 0; std::vector<PopEntity> e; };
struct PopRelayMsg { uint16_t authority = 0; uint32_t serverMs = 0, seq = 0; std::vector<PopEntity> e; };   // authority = the owner

inline int16_t PopQ(float v, float scale) { float q = v * scale; return (int16_t)(q > 32767.f ? 32767.f : q < -32767.f ? -32767.f : q); }
inline void PutPopEntity(wire::Writer &w, const PopEntity &e) {
    w.U16(e.id); w.U8(e.kind); w.U16(e.flags); w.U32(e.model);
    PutVec(w, e.pos);
    w.I16(PopQ(e.vel.x, 100.f)); w.I16(PopQ(e.vel.y, 100.f)); w.I16(PopQ(e.vel.z, 100.f));
    if (e.flags & kPopMigrated) { w.U16(e.fromOwner); w.U16(e.fromId); }
    if (e.kind == kPopPed) {
        w.U16(PackHeading(e.heading)); w.U8(e.move); w.U8(e.health);
        if (e.flags & (kPopInVehicle | kPopEntering)) { w.U16(e.vehId); w.U8((uint8_t)e.seat); }
        if (e.flags & (kPopArmed | kPopShooting)) w.U32(e.weapon);
        if (e.flags & (kPopShooting | kPopAiming)) PutVec(w, e.aim);
        if (e.flags & kPopAction) { w.U8(e.act); w.U8(e.actArg); }
        if (e.flags & kPopScenario) w.U8(e.scen);
        if (e.flags & kPopExtra) w.U8(e.say);
        if (e.flags & kPopHasDesc) { for (auto &c : e.comp) { w.U8(c[0]); w.U8(c[1]); } for (auto &p : e.prop) { w.U8(p[0]); w.U8(p[1]); } w.U8(e.money); }
    } else if (e.kind == kPopTrain) {
        w.I16(PopQ(e.rot.x, 32767.f)); w.I16(PopQ(e.rot.y, 32767.f)); w.I16(PopQ(e.rot.z, 32767.f)); w.I16(PopQ(e.rot.w, 32767.f));
        w.I16(PopQ(e.speed, 100.f)); w.U8(e.config);
    } else {
        w.I16(PopQ(e.rot.x, 32767.f)); w.I16(PopQ(e.rot.y, 32767.f)); w.I16(PopQ(e.rot.z, 32767.f)); w.I16(PopQ(e.rot.w, 32767.f));
        w.I16(PopQ(e.angZ, 1000.f)); w.U8(e.vflags); w.U8(e.body); w.U8(e.engine);
        if (e.flags & kPopExtra) { w.U8(e.doorsOpen); w.U8(e.doorsOff); w.U8(e.tyres); w.U8(e.windows); w.U8(e.vstate); w.U16(e.trailer); }
        if (e.flags & kPopHasDesc) {
            w.U8(e.color1); w.U8(e.color2); w.U8(e.pearl); w.U8(e.wheel); w.U8(e.livery); w.Str(e.plate, 8);
            w.U8(e.tint); w.U8(e.dirt); w.U8(e.wheelType); w.U16(e.extras);
            size_t n = e.mods.size() < kMaxPopMods ? e.mods.size() : kMaxPopMods;
            w.U8((uint8_t)n); for (size_t i = 0; i < n; ++i) { w.U8(e.mods[i][0]); w.U8(e.mods[i][1]); }
        }
    }
}
inline bool GetPopEntity(wire::Reader &r, PopEntity &e) {
    e.id = r.U16(); e.kind = r.U8(); e.flags = r.U16(); e.model = r.U32();
    e.pos = GetVec(r);
    e.vel.x = r.I16() / 100.f; e.vel.y = r.I16() / 100.f; e.vel.z = r.I16() / 100.f;
    if (e.flags & kPopMigrated) { e.fromOwner = r.U16(); e.fromId = r.U16(); }
    if (e.kind == kPopPed) {
        e.heading = UnpackHeading(r.U16()); e.move = r.U8(); e.health = r.U8();
        if (e.flags & (kPopInVehicle | kPopEntering)) { e.vehId = r.U16(); e.seat = (int8_t)r.U8(); }
        if (e.flags & (kPopArmed | kPopShooting)) e.weapon = r.U32();
        if (e.flags & (kPopShooting | kPopAiming)) e.aim = GetVec(r);
        if (e.flags & kPopAction) { e.act = r.U8(); e.actArg = r.U8(); }
        if (e.flags & kPopScenario) e.scen = r.U8();
        if (e.flags & kPopExtra) { e.say = r.U8(); if (e.say > kSayMax) return false; }
        if (e.flags & kPopHasDesc) { for (auto &c : e.comp) { c[0] = r.U8(); c[1] = r.U8(); } for (auto &p : e.prop) { p[0] = r.U8(); p[1] = r.U8(); } e.money = r.U8(); }
    } else if (e.kind == kPopTrain) {
        e.rot.x = r.I16() / 32767.f; e.rot.y = r.I16() / 32767.f; e.rot.z = r.I16() / 32767.f; e.rot.w = r.I16() / 32767.f;
        e.speed = r.I16() / 100.f; e.config = r.U8();
        if (e.config >= kTrainConfigs) return false;
    } else if (e.kind == kPopVehicle) {
        e.rot.x = r.I16() / 32767.f; e.rot.y = r.I16() / 32767.f; e.rot.z = r.I16() / 32767.f; e.rot.w = r.I16() / 32767.f;
        e.angZ = r.I16() / 1000.f; e.vflags = r.U8(); e.body = r.U8(); e.engine = r.U8();
        if (e.flags & kPopExtra) { e.doorsOpen = r.U8(); e.doorsOff = r.U8(); e.tyres = r.U8(); e.windows = r.U8(); e.vstate = r.U8(); e.trailer = r.U16(); }
        if (e.flags & kPopHasDesc) {
            e.color1 = r.U8(); e.color2 = r.U8(); e.pearl = r.U8(); e.wheel = r.U8(); e.livery = r.U8(); e.plate = r.Str(8);
            e.tint = r.U8(); e.dirt = r.U8(); e.wheelType = r.U8(); e.extras = r.U16();
            size_t n = r.U8();
            if (!r.ok() || n > kMaxPopMods) return false;
            e.mods.resize(n); for (auto &m : e.mods) { m[0] = r.U8(); m[1] = r.U8(); }
        }
    } else return false;
    return r.ok() && e.id != 0 && e.model != 0 && std::fabs(e.pos.x) < 20000.f && std::fabs(e.pos.y) < 20000.f && std::fabs(e.pos.z) < 5000.f &&
           e.move <= (uint8_t)Move::Air && e.seat >= -1 && e.seat <= 15 && e.act <= kActMax && (!(e.flags & kPopMigrated) || (e.fromOwner && e.fromId));
}
inline void PutPopList(wire::Writer &w, const std::vector<PopEntity> &e) {
    size_t n = e.size() < kMaxPopPerPacket ? e.size() : kMaxPopPerPacket;
    w.U8((uint8_t)n);
    for (size_t i = 0; i < n; ++i) PutPopEntity(w, e[i]);
}
inline bool GetPopList(wire::Reader &r, std::vector<PopEntity> &e) {
    size_t n = r.U8();
    if (!r.ok() || n > kMaxPopPerPacket) return false;
    e.resize(n);
    for (auto &x : e) if (!GetPopEntity(r, x)) return false;
    return r.Done();
}
inline void Put(wire::Writer &w, const PopStateMsg &m) { PutHeader(w, MsgType::PopState); w.U32(m.seq); PutPopList(w, m.e); }
inline bool Get(wire::Reader &r, PopStateMsg &m) { m.seq = r.U32(); return GetPopList(r, m.e); }
inline void Put(wire::Writer &w, const PopRelayMsg &m) { PutHeader(w, MsgType::PopRelay); w.U16(m.authority); w.U32(m.serverMs); w.U32(m.seq); PutPopList(w, m.e); }
inline bool Get(wire::Reader &r, PopRelayMsg &m) { m.authority = r.U16(); m.serverMs = r.U32(); m.seq = r.U32(); return GetPopList(r, m.e); }
// Player messages between the games of one group (kind "lo.", never a mod's), items separated by ';':
//   "lo.pe" to an entity's owner: what we did to its puppet, "d|id|amount|weapon" (ped damage), "k|id|weapon" (we killed it),
//           "v|id|body|engine|explosion" (vehicle damage), "c|id" (we take that car: the owner gives it to us),
//           v18 "g|id" (we aim a gun at it), "r|id|vx|vy|vz" (we knocked it over), "x|id|tyres|windows" (we burst / broke those)
//   "lo.nd" an owner -> a player: its NPCs hurt that player's puppet, "amount|weapon"
//   "lo.pm" hand-over (v16): "o|id" the owner offers an entity (a vehicle with the people in it), "a|id|newId|old:new,..." the
//           peer took it (its new ids, the vehicle's people after the '|'), "n|id" the peer could not
constexpr const char *kMsgPopEvent = "lo.pe";
constexpr const char *kMsgNpcDamage = "lo.nd";
//   "lo.nc" an owner -> a player (v18): one of its NPCs saw that player's crime against another, "level": the stars it is worth
constexpr const char *kMsgPopMigrate = "lo.pm";
constexpr const char *kMsgNpcCrime = "lo.nc";

// ---- economy (Phase 8) -------------------------------------------------------------------------------
constexpr size_t kMaxMoneyReason = 40;
enum Account : uint8_t { kWallet = 0, kBank = 1, kDeposit = 2 };
struct MoneyChangeMsg { uint32_t requestId = 0; uint8_t account = kWallet; int64_t delta = 0; std::string reason; };
struct MoneyResultMsg { uint32_t requestId = 0; bool ok = false; int64_t wallet = 0, bank = 0; std::string reason; };
inline void Put(wire::Writer &w, const MoneyChangeMsg &m) { PutHeader(w, MsgType::MoneyChange); w.U32(m.requestId); w.U8(m.account); w.U64((uint64_t)m.delta); w.Str(m.reason, kMaxMoneyReason); }
inline bool Get(wire::Reader &r, MoneyChangeMsg &m) { m.requestId = r.U32(); m.account = r.U8(); m.delta = (int64_t)r.U64(); m.reason = r.Str(kMaxMoneyReason); return r.Done() && m.delta != 0 && m.account <= kDeposit; }
inline void Put(wire::Writer &w, const MoneyResultMsg &m) { PutHeader(w, MsgType::MoneyResult); w.U32(m.requestId); w.U8(m.ok); w.U64((uint64_t)m.wallet); w.U64((uint64_t)m.bank); w.Str(m.reason, kMaxReason); }
inline bool Get(wire::Reader &r, MoneyResultMsg &m) { m.requestId = r.U32(); m.ok = r.U8() != 0; m.wallet = (int64_t)r.U64(); m.bank = (int64_t)r.U64(); m.reason = r.Str(kMaxReason); return r.Done(); }

// The newest ledger rows of the character (the Maze Bank website's transaction log). account: kWallet
// or kBank (the ledger keeps one row per account touched; a deposit is -wallet / +bank).
constexpr size_t kMaxLedgerRows = 16, kMaxLedgerAt = 32;
struct LedgerRequestMsg { uint32_t requestId = 0; };
struct LedgerRow { int64_t delta = 0; uint8_t account = kWallet; std::string reason, at; };
struct LedgerMsg { uint32_t requestId = 0; std::vector<LedgerRow> rows; };
inline void Put(wire::Writer &w, const LedgerRequestMsg &m) { PutHeader(w, MsgType::LedgerRequest); w.U32(m.requestId); }
inline bool Get(wire::Reader &r, LedgerRequestMsg &m) { m.requestId = r.U32(); return r.Done(); }
inline void Put(wire::Writer &w, const LedgerMsg &m) {
    PutHeader(w, MsgType::Ledger);
    w.U32(m.requestId);
    size_t n = m.rows.size() < kMaxLedgerRows ? m.rows.size() : kMaxLedgerRows;
    w.U8((uint8_t)n);
    for (size_t i = 0; i < n; ++i) { w.U64((uint64_t)m.rows[i].delta); w.U8(m.rows[i].account); w.Str(m.rows[i].reason, kMaxReason); w.Str(m.rows[i].at, kMaxLedgerAt); }
}
inline bool Get(wire::Reader &r, LedgerMsg &m) {
    m.requestId = r.U32();
    uint8_t n = r.U8();
    if (n > kMaxLedgerRows) return false;
    m.rows.resize(n);
    for (auto &row : m.rows) { row.delta = (int64_t)r.U64(); row.account = r.U8(); row.reason = r.Str(kMaxReason); row.at = r.Str(kMaxLedgerAt); }
    return r.Done();
}

// ---- personal vehicles (Phase 8) ----------------------------------------------------------------------
constexpr size_t kMaxVehicleJson = 4096;
struct VehicleListMsg { std::vector<std::string> vehicles; };
struct VehicleRegisterMsg { uint32_t requestId = 0; std::string json; };
struct VehicleUpdateMsg { uint32_t requestId = 0; std::string uuid; uint8_t state = 0; Vec3 pos; float heading = 0, engine = 1000, body = 1000; };
struct VehicleResultMsg { uint32_t requestId = 0; bool ok = false; std::string uuid, reason; };
inline void PutVehicleListRequest(wire::Writer &w) { PutHeader(w, MsgType::VehicleListRequest); }
inline void Put(wire::Writer &w, const VehicleListMsg &m) {
    PutHeader(w, MsgType::VehicleList);
    size_t n = m.vehicles.size() < 32 ? m.vehicles.size() : 32;
    w.U8((uint8_t)n);
    for (size_t i = 0; i < n; ++i) w.Str(m.vehicles[i], kMaxVehicleJson);
}
inline bool Get(wire::Reader &r, VehicleListMsg &m) {
    uint8_t n = r.U8();
    if (n > 32) return false;
    m.vehicles.clear();
    for (uint8_t i = 0; i < n && r.ok(); ++i) m.vehicles.push_back(r.Str(kMaxVehicleJson));
    return r.Done();
}
inline void Put(wire::Writer &w, const VehicleRegisterMsg &m) { PutHeader(w, MsgType::VehicleRegister); w.U32(m.requestId); w.Str(m.json, kMaxVehicleJson); }
inline bool Get(wire::Reader &r, VehicleRegisterMsg &m) { m.requestId = r.U32(); m.json = r.Str(kMaxVehicleJson); return r.Done(); }
inline void Put(wire::Writer &w, const VehicleUpdateMsg &m) {
    PutHeader(w, MsgType::VehicleUpdate); w.U32(m.requestId); w.Str(m.uuid, 36); w.U8(m.state); PutVec(w, m.pos); w.F32(m.heading); w.F32(m.engine); w.F32(m.body);
}
inline bool Get(wire::Reader &r, VehicleUpdateMsg &m) {
    m.requestId = r.U32(); m.uuid = r.Str(36); m.state = r.U8(); m.pos = GetVec(r); m.heading = r.F32(); m.engine = r.F32(); m.body = r.F32();
    return r.Done() && m.state <= 3;
}
inline void Put(wire::Writer &w, const VehicleResultMsg &m) { PutHeader(w, MsgType::VehicleResult); w.U32(m.requestId); w.U8(m.ok); w.Str(m.uuid, 36); w.Str(m.reason, kMaxReason); }
inline bool Get(wire::Reader &r, VehicleResultMsg &m) { m.requestId = r.U32(); m.ok = r.U8() != 0; m.uuid = r.Str(36); m.reason = r.Str(kMaxReason); return r.Done(); }

// ---- co-op jobs (v9) ----------------------------------------------------------------------------------
// The host's own mission script runs everything; the server keeps who is in which job, relays the host's
// current objective to the members, and pays the members when the host reports the job passed.
constexpr size_t kMaxJobTitle = 48, kMaxJobText = 96, kMaxJobs = 16, kMaxJobMembers = 8;
enum JobStatus : uint8_t { kJobLobby = 0, kJobRunning = 1, kJobPassed = 2, kJobFailed = 3, kJobClosed = 4 };
// v10: a race job's racers (host included) start together at the server time startAt and are paid by position.
// Deathmatches (kind 2, same wire format) start the same way; the server counts kills/deaths from Death
// messages and sends them as RaceStandings (checkpoints = kills, finishMs = deaths).
// Scored events (kind 4, 2026-11-11: Arena War's modes between players): RaceProgress carries each player's score
// (checkpoints, up or down) and, once, a finish time; the standings are a race's (finished first by time, then by score)
// and everyone who started is paid by position.
enum JobKind : uint8_t { kJobMission = 0, kJobRace = 1, kJobDeathmatch = 2, kJobSurvival = 3, kJobScored = 4 };
// races, deathmatches, survivals and scored events start for everyone at once, after a countdown
inline bool StartsTogether(uint8_t kind) { return kind == kJobRace || kind == kJobDeathmatch || kind == kJobSurvival || kind == kJobScored; }
// survival: RaceProgress carries the kills (checkpoints) and, in finishMs, the waves the player has survived plus
// kSurvivalDown while they are down; each player is paid payout * waves / kSurvivalWaves
constexpr uint32_t kSurvivalWaves = 10, kSurvivalDown = 0x10000;
constexpr uint32_t kRaceStartDelayMs = 6000;   // lobby -> running: the countdown everyone sees
struct JobOpenMsg { std::string title; Vec3 start; uint32_t payout = 0; uint8_t kind = kJobMission; };
struct JobInfo { uint32_t id = 0; uint16_t host = 0; std::string title; Vec3 start; uint8_t members = 0, status = kJobLobby, kind = kJobMission; };
struct JobListMsg { std::vector<JobInfo> jobs; };
struct JobJoinMsg { uint32_t jobId = 0; };
constexpr size_t kMaxMsgKind = 16, kMaxMsgText = 200;
struct PlayerMessageMsg { uint16_t to = 0; std::string kind, text; };
struct PlayerMessageRelayMsg { uint16_t from = 0; std::string kind, text; };
constexpr size_t kMaxCreationId = 48, kMaxCreationKind = 16, kMaxCreationTitle = 32, kMaxCreationData = 56 * 1024, kMaxCreations = 400;
struct CreationInfo { std::string id, kind, title, author; uint32_t rev = 0; };
struct CreationPublishMsg { std::string id, kind, title, data; };
struct CreationIdMsg { std::string id; };                                  // CreationDelete, CreationRequest
struct CreationResultMsg { uint8_t ok = 0; std::string id, reason; };
struct CreationListMsg { std::vector<CreationInfo> list; };
struct CreationDataMsg { std::string id; uint32_t rev = 0; std::string data; };
// an id becomes a file name on every player's disk: letters, digits, - and _ only
inline bool CreationIdOk(const std::string &s) {
    if (s.empty() || s.size() > kMaxCreationId) return false;
    for (char c : s) if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_')) return false;
    return true;
}
inline bool CreationKindOk(const std::string &k) { return k == "race" || k == "deathmatch" || k == "survival"; }
inline void Put(wire::Writer &w, const CreationPublishMsg &m) { PutHeader(w, MsgType::CreationPublish); w.Str(m.id, kMaxCreationId); w.Str(m.kind, kMaxCreationKind); w.Str(m.title, kMaxCreationTitle); w.Str(m.data, kMaxCreationData); }
inline bool Get(wire::Reader &r, CreationPublishMsg &m) { m.id = r.Str(kMaxCreationId); m.kind = r.Str(kMaxCreationKind); m.title = r.Str(kMaxCreationTitle); m.data = r.Str(kMaxCreationData); return r.Done() && CreationIdOk(m.id) && CreationKindOk(m.kind); }
inline void PutId(wire::Writer &w, MsgType t, const std::string &id) { PutHeader(w, t); w.Str(id, kMaxCreationId); }
inline bool Get(wire::Reader &r, CreationIdMsg &m) { m.id = r.Str(kMaxCreationId); return r.Done() && CreationIdOk(m.id); }
inline void Put(wire::Writer &w, const CreationResultMsg &m) { PutHeader(w, MsgType::CreationResult); w.U8(m.ok); w.Str(m.id, kMaxCreationId); w.Str(m.reason, kMaxReason); }
inline bool Get(wire::Reader &r, CreationResultMsg &m) { m.ok = r.U8(); m.id = r.Str(kMaxCreationId); m.reason = r.Str(kMaxReason); return r.Done(); }
inline void Put(wire::Writer &w, const CreationListMsg &m) {
    PutHeader(w, MsgType::CreationList);
    size_t n = m.list.size() < kMaxCreations ? m.list.size() : kMaxCreations;
    w.U16((uint16_t)n);
    for (size_t i = 0; i < n; ++i) { const CreationInfo &c = m.list[i]; w.Str(c.id, kMaxCreationId); w.Str(c.kind, kMaxCreationKind); w.Str(c.title, kMaxCreationTitle); w.Str(c.author, kMaxName); w.U32(c.rev); }
}
inline bool Get(wire::Reader &r, CreationListMsg &m) {
    uint16_t n = r.U16();
    if (n > kMaxCreations) return false;
    m.list.resize(n);
    for (auto &c : m.list) { c.id = r.Str(kMaxCreationId); c.kind = r.Str(kMaxCreationKind); c.title = r.Str(kMaxCreationTitle); c.author = r.Str(kMaxName); c.rev = r.U32(); if (!r.ok() || !CreationIdOk(c.id)) return false; }
    return r.Done();
}
inline void Put(wire::Writer &w, const CreationDataMsg &m) { PutHeader(w, MsgType::CreationData); w.Str(m.id, kMaxCreationId); w.U32(m.rev); w.Str(m.data, kMaxCreationData); }
inline bool Get(wire::Reader &r, CreationDataMsg &m) { m.id = r.Str(kMaxCreationId); m.rev = r.U32(); m.data = r.Str(kMaxCreationData); return r.Done() && CreationIdOk(m.id); }
struct JobUpdateMsg { uint8_t status = kJobRunning; uint16_t step = 0; Vec3 objective; std::string text; };
struct JobStateMsg { uint32_t jobId = 0; uint16_t host = 0; uint8_t status = kJobLobby; uint16_t step = 0; Vec3 objective; std::string text; uint32_t payout = 0; std::vector<uint16_t> members;
                     uint8_t kind = kJobMission; uint32_t startAt = 0; };
struct RaceProgressMsg { uint16_t checkpoints = 0; uint32_t finishMs = 0; };   // finishMs 0 = still racing
// a scored event or a deathmatch: a player who sends this finishMs only watches it (not ranked, not paid; 2026-11-13)
constexpr uint32_t kJobWatching = 0xFFFFFFFF;
struct RaceEntry { uint16_t netId = 0, checkpoints = 0; uint32_t finishMs = 0; };
struct RaceStandingsMsg { uint32_t jobId = 0; std::vector<RaceEntry> entries; };
inline void Put(wire::Writer &w, const JobOpenMsg &m) { PutHeader(w, MsgType::JobOpen); w.Str(m.title, kMaxJobTitle); PutVec(w, m.start); w.U32(m.payout); w.U8(m.kind); }
inline bool Get(wire::Reader &r, JobOpenMsg &m) { m.title = r.Str(kMaxJobTitle); m.start = GetVec(r); m.payout = r.U32(); m.kind = r.U8(); return r.Done() && !m.title.empty() && m.kind <= kJobScored; }
inline void Put(wire::Writer &w, const JobListMsg &m) {
    PutHeader(w, MsgType::JobList);
    size_t n = m.jobs.size() < kMaxJobs ? m.jobs.size() : kMaxJobs;
    w.U8((uint8_t)n);
    for (size_t i = 0; i < n; ++i) { const JobInfo &j = m.jobs[i]; w.U32(j.id); w.U16(j.host); w.Str(j.title, kMaxJobTitle); PutVec(w, j.start); w.U8(j.members); w.U8(j.status); w.U8(j.kind); }
}
inline bool Get(wire::Reader &r, JobListMsg &m) {
    uint8_t n = r.U8();
    if (n > kMaxJobs) return false;
    m.jobs.resize(n);
    for (auto &j : m.jobs) { j.id = r.U32(); j.host = r.U16(); j.title = r.Str(kMaxJobTitle); j.start = GetVec(r); j.members = r.U8(); j.status = r.U8(); j.kind = r.U8(); }
    return r.Done();
}
inline void Put(wire::Writer &w, const JobJoinMsg &m) { PutHeader(w, MsgType::JobJoin); w.U32(m.jobId); }
inline void Put(wire::Writer &w, const PlayerMessageMsg &m) { PutHeader(w, MsgType::PlayerMessage); w.U16(m.to); w.Str(m.kind, kMaxMsgKind); w.Str(m.text, kMaxMsgText); }
inline bool Get(wire::Reader &r, PlayerMessageMsg &m) { m.to = r.U16(); m.kind = r.Str(kMaxMsgKind); m.text = r.Str(kMaxMsgText); return r.Done() && !m.kind.empty(); }
inline void Put(wire::Writer &w, const PlayerMessageRelayMsg &m) { PutHeader(w, MsgType::PlayerMessageRelay); w.U16(m.from); w.Str(m.kind, kMaxMsgKind); w.Str(m.text, kMaxMsgText); }
inline bool Get(wire::Reader &r, PlayerMessageRelayMsg &m) { m.from = r.U16(); m.kind = r.Str(kMaxMsgKind); m.text = r.Str(kMaxMsgText); return r.Done(); }
inline bool Get(wire::Reader &r, JobJoinMsg &m) { m.jobId = r.U32(); return r.Done(); }
inline void Put(wire::Writer &w, const JobUpdateMsg &m) { PutHeader(w, MsgType::JobUpdate); w.U8(m.status); w.U16(m.step); PutVec(w, m.objective); w.Str(m.text, kMaxJobText); }
inline bool Get(wire::Reader &r, JobUpdateMsg &m) { m.status = r.U8(); m.step = r.U16(); m.objective = GetVec(r); m.text = r.Str(kMaxJobText); return r.Done() && m.status <= kJobClosed; }
inline void Put(wire::Writer &w, const JobStateMsg &m) {
    PutHeader(w, MsgType::JobState);
    w.U32(m.jobId); w.U16(m.host); w.U8(m.status); w.U16(m.step); PutVec(w, m.objective); w.Str(m.text, kMaxJobText); w.U32(m.payout);
    size_t n = m.members.size() < kMaxJobMembers ? m.members.size() : kMaxJobMembers;
    w.U8((uint8_t)n);
    for (size_t i = 0; i < n; ++i) w.U16(m.members[i]);
    w.U8(m.kind); w.U32(m.startAt);
}
inline bool Get(wire::Reader &r, JobStateMsg &m) {
    m.jobId = r.U32(); m.host = r.U16(); m.status = r.U8(); m.step = r.U16(); m.objective = GetVec(r); m.text = r.Str(kMaxJobText); m.payout = r.U32();
    uint8_t n = r.U8();
    if (n > kMaxJobMembers) return false;
    m.members.resize(n);
    for (auto &x : m.members) x = r.U16();
    m.kind = r.U8(); m.startAt = r.U32();
    return r.Done();
}
inline void Put(wire::Writer &w, const RaceProgressMsg &m) { PutHeader(w, MsgType::RaceProgress); w.U16(m.checkpoints); w.U32(m.finishMs); }
inline bool Get(wire::Reader &r, RaceProgressMsg &m) { m.checkpoints = r.U16(); m.finishMs = r.U32(); return r.Done(); }
inline void Put(wire::Writer &w, const RaceStandingsMsg &m) {
    PutHeader(w, MsgType::RaceStandings);
    w.U32(m.jobId);
    size_t n = m.entries.size() < kMaxJobMembers ? m.entries.size() : kMaxJobMembers;
    w.U8((uint8_t)n);
    for (size_t i = 0; i < n; ++i) { w.U16(m.entries[i].netId); w.U16(m.entries[i].checkpoints); w.U32(m.entries[i].finishMs); }
}
inline bool Get(wire::Reader &r, RaceStandingsMsg &m) {
    m.jobId = r.U32();
    uint8_t n = r.U8();
    if (n > kMaxJobMembers) return false;
    m.entries.resize(n);
    for (auto &e : m.entries) { e.netId = r.U16(); e.checkpoints = r.U16(); e.finishMs = r.U32(); }
    return r.Done();
}

// Sequence comparison with wrap-around (a newer than b).
inline bool SeqNewer(uint32_t a, uint32_t b) { return (int32_t)(a - b) > 0; }

}  // namespace proto
