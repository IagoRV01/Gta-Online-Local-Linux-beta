#include "server.h"
#include <enet/enet.h>
#include <chrono>
#include <cctype>
#include <algorithm>
#include <functional>
#include <cmath>
#include <cstdlib>
#include <cstdio>
#include <thread>
#include "common/character.h"
#include "common/json.h"
#include "common/sha256.h"
#include "common/vehicle.h"
#include "common/log.h"

using namespace proto;

static long long WallMs() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}
int Server::NowMs() const { return (int)(WallMs() - startMs_); }

static std::string PeerAddress(ENetPeer *p) {
    char ip[64] = "?";
    enet_address_get_host_ip(&p->address, ip, sizeof ip);
    return std::string(ip) + ":" + std::to_string(p->address.port);
}

bool Server::Start(const ServerConfig &cfg, Storage *storage) {
    cfg_ = cfg;
    db_ = storage;
    startMs_ = WallMs();
    if (enet_initialize() != 0) { LOGE("net", "-", "enet_initialize failed"); return false; }
    ENetAddress addr{};
    if (cfg.bind == "0.0.0.0" || cfg.bind.empty()) addr.host = ENET_HOST_ANY;
    else if (enet_address_set_host_ip(&addr, cfg.bind.c_str()) != 0) { LOGE("net", "-", "bad bind address %s", cfg.bind.c_str()); return false; }
    addr.port = (enet_uint16)cfg.port;
    host_ = enet_host_create(&addr, 34, kNumChannels, 0, 0);   // the most the host may set (32), +2: room to send polite rejects
    if (!host_) { LOGE("net", "-", "cannot bind UDP %s:%d (port in use?)", cfg.bind.c_str(), cfg.port); return false; }
    host_->maximumPacketSize = kMaxPacket;
    LOGI("net", "-", "listening on UDP %s:%d, tick %d Hz, max %d players, protocol v%d", cfg.bind.c_str(), cfg.port, cfg.tickRate, cfg.maxPlayers, kProtocolVersion);
    // world state survives restarts
    if (auto v = db_->GetWorld("clock_minutes")) clock_.SetMinutes(std::atof(v->c_str()));
    if (auto v = db_->GetWorld("clock_frozen")) clock_.frozen = *v == "1";
    if (auto v = db_->GetWorld("weather")) weather_.Set(*v, WallMs());
    if (auto v = db_->GetWorld("blackout")) blackout_ = *v == "1";
    weather_.automatic = cfg.weatherAutomatic;
    lastWorldMs_ = WallMs();
    LOGI("world", "-", "clock %02d:%02d%s, weather %s%s", clock_.Hour(), clock_.Minute(), clock_.frozen ? " (frozen)" : "",
         weather_.Current().c_str(), blackout_ ? ", blackout" : "");
    AdminApiStart();   // a failure is logged; the game keeps running without GodEye
    return true;
}

void Server::Run(volatile bool &stop) {
    const int tickMs = 1000 / (cfg_.tickRate > 0 ? cfg_.tickRate : 20);
    long long next = WallMs();
    while (!stop && !wantStop_) {
        ENetEvent ev;
        // service until the next tick is due
        int wait = (int)(next - WallMs());
        while (enet_host_service(host_, &ev, wait > 0 ? (enet_uint32)wait : 0) > 0) {
            switch (ev.type) {
                case ENET_EVENT_TYPE_CONNECT: OnConnect(ev.peer); break;
                case ENET_EVENT_TYPE_DISCONNECT: OnDisconnect(ev.peer); break;
                case ENET_EVENT_TYPE_RECEIVE:
                    OnPacket(ev.peer, ev.packet->data, ev.packet->dataLength, ev.channelID);
                    enet_packet_destroy(ev.packet);
                    break;
                default: break;
            }
            wait = (int)(next - WallMs());
            if (wait <= 0) break;
        }
        long long now = WallMs();
        if (now >= next) {
            ++tick_;
            WorldTick(now);
            BroadcastSnapshot();
            AdminApiPoll(now);
            if (tick_ % 20 == 0) AfterJobTick(NowMs());
            if (tick_ % 10 == 0) PopTick();
            next += tickMs;
            if (now - next > 1000) next = now;   // we fell far behind (debugger, sleep): don't spiral
        }
    }
}

void Server::Shutdown() {
    AdminApiStop();
    if (!host_) return;
    for (auto &kv : clients_) enet_peer_disconnect(kv.first, 0);
    enet_host_flush(host_);
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    enet_host_destroy(host_);
    host_ = nullptr;
    enet_deinitialize();
    LOGI("net", "-", "server stopped");
}

void Server::OnConnect(ENetPeer *peer) {
    Client c;
    c.peer = peer;
    c.address = PeerAddress(peer);
    c.windowStartMs = NowMs();
    enet_peer_timeout(peer, 0, (enet_uint32)cfg_.timeoutMs / 2, (enet_uint32)cfg_.timeoutMs);
    clients_[peer] = c;
    LOGI("net", c.address.c_str(), "connected (%d peers)", (int)clients_.size());
}

void Server::OnDisconnect(ENetPeer *peer) {
    auto it = clients_.find(peer);
    if (it == clients_.end()) return;
    Client &c = it->second;
    LOGI("net", c.authed ? c.name.c_str() : c.address.c_str(), "disconnected (netId %u, dropped %d, malformed %d)", c.netId, c.dropped, c.malformed);
    if (c.sessionId) db_->EndSession(c.sessionId, "disconnect");
    if (c.authed) { afterJob_.erase(c.netId); LeaveJobs(c.netId); }
    if (c.authed) {
        db_->Event("leave", c.playerUuid, "");
        wire::Writer w;
        PutHeader(w, MsgType::PlayerLeft);
        w.U16(c.netId);
        w.U8(0);
        if (!c.camera)
            for (auto &kv : clients_) {
                if (kv.first == peer || !kv.second.authed) continue;
                Send(kv.first, w, kChanControl, true);
                if (kv.second.camera && kv.second.cam.target == c.netId && kv.second.cam.mode != kCamCctv) {
                    kv.second.cam = DefaultCamera();
                    SendCamera(kv.second);
                }
            }
    }
    clients_.erase(it);
}

void Server::Send(ENetPeer *peer, const wire::Writer &w, uint8_t channel, bool reliable) {
    ENetPacket *p = enet_packet_create(w.Bytes().data(), w.Size(), reliable ? ENET_PACKET_FLAG_RELIABLE : 0);
    enet_peer_send(peer, channel, p);
}

void Server::Reject(Client &c, RejectCode code, const std::string &reason) {
    wire::Writer w;
    PutHeader(w, MsgType::Reject);
    w.U8((uint8_t)code);
    w.Str(reason, kMaxReason);
    Send(c.peer, w, kChanControl, true);
    enet_peer_disconnect_later(c.peer, (enet_uint32)code);
    LOGW("net", c.address.c_str(), "rejected (%d): %s", (int)code, reason.c_str());
}

void Server::OnPacket(ENetPeer *peer, const uint8_t *data, size_t size, uint8_t channel) {
    auto it = clients_.find(peer);
    if (it == clients_.end()) return;
    Client &c = it->second;
    const char *who = c.authed ? c.name.c_str() : c.address.c_str();

    // rate limit: a fixed one-second window per peer
    int now = NowMs();
    if (now - c.windowStartMs >= 1000) { c.windowStartMs = now; c.windowPackets = 0; }
    if (++c.windowPackets > cfg_.maxPacketsPerSecond) { if (++c.dropped % 100 == 1) LOGW("net", who, "rate limit: dropping packets (%d so far)", c.dropped); return; }

    if (size > kMaxPacket) { ++c.malformed; return; }
    wire::Reader r(data, size);
    Header h;
    if (!GetHeader(r, h)) {
        ++c.malformed;
        if (!c.hello) Reject(c, RejectCode::BadVersion, "protocol mismatch: server speaks v" + std::to_string(kProtocolVersion));
        return;
    }
    auto malformed = [&](const char *what) {
        if (++c.malformed % 50 == 1) LOGW("net", who, "malformed %s (%d so far)", what, c.malformed);
        if (c.malformed > 500) Reject(c, RejectCode::Malformed, "too many malformed packets");
    };

    switch (h.type) {
        case MsgType::Hello: {
            HelloMsg m;
            if (!Get(r, m)) return malformed("Hello");
            c.hello = true;
            LOGI("net", who, "hello: client %s, game build %u", m.clientVersion.c_str(), m.gameBuild);
            wire::Writer w;
            Put(w, WelcomeMsg{(uint16_t)cfg_.tickRate, (uint32_t)NowMs(), cfg_.name});
            Send(peer, w, kChanControl, true);
            break;
        }
        case MsgType::Auth: {
            AuthMsg m;
            if (!Get(r, m) || !c.hello) return malformed("Auth");
            if (c.authed) return malformed("Auth twice");
            HandleAuth(c, m);
            break;
        }
        case MsgType::ProfileRequest: {
            if (!r.Done()) return malformed("ProfileRequest");
            if (!c.authed) return malformed("ProfileRequest before auth");
            HandleProfileRequest(c);
            break;
        }
        case MsgType::ProfileSave: {
            ProfileSaveMsg m;
            if (!Get(r, m)) return malformed("ProfileSave");
            if (!c.authed) return malformed("ProfileSave before auth");
            HandleProfileSave(c, m);
            break;
        }
        case MsgType::AppearanceUpdate: {
            AppearanceUpdateMsg m;
            if (!Get(r, m)) return malformed("AppearanceUpdate");
            if (!c.authed) return malformed("AppearanceUpdate before auth");
            HandleAppearance(c, m);
            break;
        }
        case MsgType::PlayerInfo: {
            PlayerInfoMsg m;
            if (!Get(r, m)) return malformed("PlayerInfo");
            if (c.authed) HandlePlayerInfo(c, m);
            break;
        }
        case MsgType::Shot: {
            ShotMsg m;
            if (!Get(r, m)) return malformed("Shot");
            if (c.authed) HandleShot(c, m);
            break;
        }
        case MsgType::Damage: {
            DamageMsg m;
            if (!Get(r, m)) return malformed("Damage");
            if (c.authed) HandleDamage(c, m);
            break;
        }
        case MsgType::Death: {
            DeathMsg m;
            if (!Get(r, m)) return malformed("Death");
            if (c.authed) HandleDeath(c, m);
            break;
        }
        case MsgType::JobOpen: {
            JobOpenMsg m;
            if (!Get(r, m)) return malformed("JobOpen");
            if (c.authed) HandleJobOpen(c, m);
            break;
        }
        case MsgType::JobJoin: {
            JobJoinMsg m;
            if (!Get(r, m)) return malformed("JobJoin");
            if (c.authed) HandleJobJoin(c, m);
            break;
        }
        case MsgType::PlayerMessage: {
            PlayerMessageMsg m;
            if (!Get(r, m)) return malformed("PlayerMessage");
            if (c.authed && !c.camera) HandlePlayerMessage(c, m);
            break;
        }
        case MsgType::CreationPublish: {
            CreationPublishMsg m;
            if (!Get(r, m)) return malformed("CreationPublish");
            if (c.authed && !c.camera) HandleCreationPublish(c, m);
            break;
        }
        case MsgType::CreationDelete:
        case MsgType::CreationRequest: {
            CreationIdMsg m;
            if (!Get(r, m)) return malformed("CreationId");
            if (c.authed && !c.camera) { if (h.type == MsgType::CreationDelete) HandleCreationDelete(c, m.id); else HandleCreationRequest(c, m.id); }
            break;
        }
        case MsgType::CreationListRequest:
            if (c.authed && !c.camera) SendCreations(&c);
            break;
        case MsgType::JobUpdate: {
            JobUpdateMsg m;
            if (!Get(r, m)) return malformed("JobUpdate");
            if (c.authed) HandleJobUpdate(c, m);
            break;
        }
        case MsgType::RaceProgress: {
            RaceProgressMsg m;
            if (!Get(r, m)) return malformed("RaceProgress");
            if (c.authed) HandleRaceProgress(c, m);
            break;
        }
        case MsgType::LedgerRequest: {
            LedgerRequestMsg m;
            if (!Get(r, m)) return malformed("LedgerRequest");
            if (c.authed) HandleLedger(c, m);
            break;
        }
        case MsgType::MoneyChange: {
            MoneyChangeMsg m;
            if (!Get(r, m)) return malformed("MoneyChange");
            if (c.authed) HandleMoney(c, m);
            break;
        }
        case MsgType::VehicleListRequest: {
            if (!r.Done()) return malformed("VehicleListRequest");
            if (c.authed) HandleVehicleList(c);
            break;
        }
        case MsgType::VehicleRegister: {
            VehicleRegisterMsg m;
            if (!Get(r, m)) return malformed("VehicleRegister");
            if (c.authed) HandleVehicleRegister(c, m);
            break;
        }
        case MsgType::VehicleUpdate: {
            VehicleUpdateMsg m;
            if (!Get(r, m)) return malformed("VehicleUpdate");
            if (c.authed) HandleVehicleUpdate(c, m);
            break;
        }
        case MsgType::GadgetState: {   // 2026-11-17: where GodEye's hacks on this player are (GodEye's map, the cameras)
            GadgetStateMsg m;
            if (!Get(r, m)) return malformed("GadgetState");
            if (!c.authed) return;   // a camera client too (2026-11-17): its free-driving car
            if (c.camera && m.g.empty() && !c.gadgets.empty())   // its free car is gone: the cameras on it go back (2026-11-18)
                for (auto &kv : clients_) {
                    Client &o = kv.second;
                    if (!o.authed || !o.camera || !o.onFree || o.cam.target != c.netId) continue;
                    o.cam = o.camBeforeFree.label.empty() ? DefaultCamera() : o.camBeforeFree;
                    o.onFree = false;
                    SendCamera(o);
                    LOGI("camera", o.name.c_str(), "the free-driving car is gone: back to %s", o.cam.label.c_str());
                }
            c.gadgets = m.g;
            c.gadgetsMs = now;
            GadgetRelayMsg relay;
            relay.owner = c.netId;
            relay.g = m.g;
            wire::Writer w;
            Put(w, relay);
            for (auto &kv : clients_)
                if (kv.second.authed && kv.second.camera && kv.first != c.peer) Send(kv.first, w, kChanState, false);
            break;
        }
        case MsgType::PopState: {   // v15: the authority's NPCs and traffic, for its viewers
            PopStateMsg m;
            if (!Get(r, m)) return malformed("PopState");
            if (c.authed && !c.camera) HandlePopState(c, m);
            break;
        }
        case MsgType::PlayerState: {
            if (!c.authed) return;   // state before auth is ignored, not an error
            PlayerStateMsg s;
            if (!GetPlayerState(r, s)) return malformed("PlayerState");
            if (channel != kChanState) return malformed("PlayerState channel");
            if (c.haveState && !SeqNewer(s.seq, c.lastSeq)) return;   // late/duplicate: unreliable channel, just drop
            c.lastSeq = s.seq;
            c.state = s;
            c.haveState = true;
            break;
        }
        default:
            malformed("unknown type");
            break;
    }
}

void Server::BroadcastSnapshot() {
    std::vector<RemoteState> all;
    for (auto &kv : clients_) {
        const Client &c = kv.second;
        if (!c.authed || !c.haveState) continue;
        RemoteState s;
        s.netId = c.netId; s.seq = c.lastSeq;
        s.pos = c.state.pos; s.vel = c.state.vel; s.heading = c.state.heading;
        s.move = c.state.move; s.flags = c.state.flags;
        s.health = c.state.health; s.armour = c.state.armour; s.weapon = c.state.weapon; s.wanted = c.state.wanted;
        s.veh = c.state.veh;   // the driver's client is authoritative for its vehicle
        all.push_back(s);
    }
    for (auto &kv : clients_) {
        if (!kv.second.authed) continue;
        // each client gets everyone in its own session except itself (its own ped is local)
        std::vector<RemoteState> others;
        for (auto &s : all) {
            if (s.netId == kv.second.netId) continue;
            const Client *o = nullptr;
            for (auto &kv2 : clients_) if (kv2.second.netId == s.netId) o = &kv2.second;
            if (o && (kv.second.camera || o->session == kv.second.session)) others.push_back(s);
        }
        wire::Writer w;
        PutSnapshot(w, tick_, (uint32_t)NowMs(), others);
        Send(kv.first, w, kChanState, false);
    }
}

// ---------------------------------------------------------------- auth / profile

static std::string AddressJson(const std::string &addr) { return "{\"address\":\"" + addr + "\"}"; }

void Server::HandleAuth(Client &c, const AuthMsg &m) {
    if (!character::ValidName(m.name)) return Reject(c, RejectCode::BadAuth, "invalid player name");
    for (auto &kv : clients_)
        if (kv.second.authed && kv.second.name == m.name) return Reject(c, RejectCode::AlreadyConnected, m.name + " is already connected");
    int authed = 0, cameras = 0;
    for (auto &kv : clients_) { authed += kv.second.authed && !kv.second.camera; cameras += kv.second.authed && kv.second.camera; }
    if (m.role == kRoleCamera ? cameras >= cfg_.maxCameras : authed >= cfg_.maxPlayers) return Reject(c, RejectCode::ServerFull, "server full");

    AuthResultMsg res;
    auto player = db_->FindPlayer(m.name);
    if (player) {
        if (player->banned) return Reject(c, RejectCode::Banned, "The host does not let you in.");
        if (auto k = kickedUntil_.find(player->uuid); k != kickedUntil_.end()) {
            if (WallMs() < k->second) return Reject(c, RejectCode::Kicked, "The host took you out of the session.");
            kickedUntil_.erase(k);
        }
        if (player->tokenHash.empty()) {   // the host let this name in from a new PC
            res.newToken = sha256::RandomToken();
            if (!db_->SetToken(player->uuid, sha256::Hex(res.newToken))) return Reject(c, RejectCode::BadAuth, "could not renew the account");
            db_->Event("token_renewed", player->uuid, AddressJson(c.address));
            LOGI("session", m.name.c_str(), "a new token for a new PC, from %s", c.address.c_str());
        } else if (m.token.empty() || sha256::Hex(m.token) != player->tokenHash) {
            db_->Event("auth_failed", player->uuid, AddressJson(c.address));
            return Reject(c, RejectCode::BadAuth, "wrong token for " + m.name);
        }
    } else {
        if (!cfg_.allowRegistration) return Reject(c, RejectCode::BadAuth, "unknown player " + m.name);
        PlayerRow p;
        p.uuid = character::NewUuid();
        p.name = m.name;
        res.newToken = sha256::RandomToken();
        p.tokenHash = sha256::Hex(res.newToken);
        if (!db_->CreatePlayer(p)) return Reject(c, RejectCode::BadAuth, "could not create the account");
        db_->Event("register", p.uuid, AddressJson(c.address));
        LOGI("session", m.name.c_str(), "new account %s registered from %s", p.uuid.c_str(), c.address.c_str());
        player = p;
    }
    c.authed = true;
    c.camera = m.role == kRoleCamera;
    c.name = m.name;
    c.playerUuid = player->uuid;
    c.netId = nextNetId_++;
    c.sessionId = db_->StartSession(c.playerUuid, c.address);
    db_->TouchPlayer(c.playerUuid);
    db_->Event("join", c.playerUuid, AddressJson(c.address));
    res.ok = true;
    res.netId = c.netId;
    res.playerUuid = c.playerUuid;
    wire::Writer w;
    Put(w, res);
    Send(c.peer, w, kChanControl, true);
    LOGI("session", c.name.c_str(), "authenticated as %s %u from %s", c.camera ? "camera client" : "netId", c.netId, c.address.c_str());
    SendWorld(c.peer);
    if (trafficMode_ != kTrafficNormal) SendTraffic(c.peer);   // a GodEye traffic hack still running
    SendJobList(c.peer);   // the open co-op jobs
    for (auto &kv : clients_) {   // tell everyone (both ways) who is here; camera clients see the players, never the reverse
        if (kv.first == c.peer || !kv.second.authed) continue;
        if (kv.second.camera && c.camera) continue;
        if (!c.camera) {
            wire::Writer a;
            Put(a, PlayerJoinedMsg{c.netId, c.name});
            Send(kv.first, a, kChanControl, true);
        }
        if (kv.second.camera) continue;
        wire::Writer b;
        Put(b, PlayerJoinedMsg{kv.second.netId, kv.second.name});
        Send(c.peer, b, kChanControl, true);
        if (!kv.second.appearanceJson.empty()) {
            wire::Writer ap;
            Put(ap, PlayerAppearanceMsg{kv.second.netId, kv.second.appearanceJson});
            Send(c.peer, ap, kChanControl, true);
        }
        RelayInfo(kv.second, c.peer);
    }
    if (c.camera) { c.cam = DefaultCamera(); SendCamera(c); }
    else RelayInfo(c, nullptr);
}

// ---------------------------------------------------------------- player info and sessions (v11)
void Server::RelayInfo(const Client &c, ENetPeer *only) {
    wire::Writer w;
    Put(w, PlayerInfoRelayMsg{c.netId, c.rank, c.infoFlags, c.session});
    if (only) { Send(only, w, kChanControl, true); return; }
    for (auto &kv : clients_)
        if (kv.second.authed) Send(kv.first, w, kChanControl, true);
}

uint32_t Server::SessionOf(const Client &c) const {
    for (auto &kv : jobs_) {   // a running job: its own session (the lobby is still freemode)
        const Job &j = kv.second;
        if (j.status != kJobRunning) continue;
        if (j.host == c.netId || std::find(j.members.begin(), j.members.end(), c.netId) != j.members.end()) return j.id;
    }
    auto aj = afterJob_.find(c.netId);   // a job just finished: still with its crew (results, vote)
    if (aj != afterJob_.end() && NowMs() < aj->second.until) return aj->second.job;
    if (c.infoFlags & kInfoActivity) return kPrivateSession | c.netId;   // a solo activity: alone
    return 0;
}

void Server::AfterJobTick(long long now) {
    bool changed = false;
    for (auto it = afterJob_.begin(); it != afterJob_.end();) {
        if (now >= it->second.until) { it = afterJob_.erase(it); changed = true; } else ++it;
    }
    if (changed) RefreshSessions();
}

void Server::RefreshSessions() {
    for (auto &kv : clients_) {
        Client &c = kv.second;
        if (!c.authed) continue;
        uint32_t s = SessionOf(c);
        if (s == c.session) continue;
        LOGI("session", c.name.c_str(), "session %u -> %u", c.session, s);
        c.session = s;
        RelayInfo(c, nullptr);
    }
}

void Server::HandlePlayerInfo(Client &c, const PlayerInfoMsg &m) {
    if (m.rank == c.rank && m.flags == c.infoFlags) return;
    bool passiveChanged = (m.flags ^ c.infoFlags) & kInfoPassive;
    auto aj = afterJob_.find(c.netId);
    if (aj != afterJob_.end() && (c.infoFlags & kInfoActivity) && !(m.flags & kInfoActivity)) {   // back in freemode
        uint32_t job = aj->second.job; bool host = aj->second.host;
        afterJob_.erase(aj);
        if (host) {   // the vote is over: the crew goes too
            for (auto it = afterJob_.begin(); it != afterJob_.end();) { if (it->second.job == job) it = afterJob_.erase(it); else ++it; }
            c.infoFlags = m.flags;
            RefreshSessions();
        }
    }
    c.rank = m.rank; c.infoFlags = m.flags;
    if (passiveChanged) LOGI("session", c.name.c_str(), "passive mode %s", (m.flags & kInfoPassive) ? "on" : "off");
    uint32_t s = SessionOf(c);
    if (s != c.session) LOGI("session", c.name.c_str(), "session %u -> %u", c.session, s);
    c.session = s;
    RelayInfo(c, nullptr);
}

void Server::HandleAppearance(Client &c, const AppearanceUpdateMsg &m) {
    json::Value v;
    std::string err;
    character::Character ch;
    if (!json::Parse(m.json, v, err) || !character::FromJson(v, ch, err)) {
        LOGW("profile", c.name.c_str(), "appearance rejected: %s", err.c_str());
        return;
    }
    // Re-serialise from the validated struct: others only ever get clean, look-only data.
    c.appearanceJson = json::Write(character::ToJson(character::AppearanceOnly(ch)), 0);
    LOGI("profile", c.name.c_str(), "appearance of %s (%s) relayed", ch.name.c_str(), ch.female ? "female" : "male");
    wire::Writer w;
    Put(w, PlayerAppearanceMsg{c.netId, c.appearanceJson});
    for (auto &kv : clients_)
        if (kv.first != c.peer && kv.second.authed) Send(kv.first, w, kChanControl, true);
}

void Server::HandleProfileRequest(Client &c) {
    ProfileMsg res;
    if (auto row = db_->LoadCharacter(c.playerUuid)) {
        res.exists = true;
        res.revision = row->revision;
        res.json = row->json;
        c.characterUuid = row->uuid;
        // the money column is authoritative: put it into the profile the client gets
        json::Value v;
        std::string err;
        character::Character ch;
        if (json::Parse(row->json, v, err) && character::FromJson(v, ch, err)) {
            long long money = db_->GetMoney(row->uuid), bank = db_->GetBank(row->uuid);
            if ((money >= 0 && money != ch.money) || (bank >= 0 && bank != ch.bank)) {
                if (money >= 0) ch.money = money;
                if (bank >= 0) ch.bank = bank;
                res.json = json::Write(character::ToJson(ch), 0);
            }
        }
    }
    wire::Writer w;
    Put(w, res);
    Send(c.peer, w, kChanControl, true);
    LOGI("profile", c.name.c_str(), "profile sent (%s, rev %u, %d bytes)", res.exists ? "exists" : "none", res.revision, (int)res.json.size());
}

void Server::HandleProfileSave(Client &c, const ProfileSaveMsg &m) {
    auto reply = [&](bool ok, uint32_t rev, const std::string &why) {
        ProfileSavedMsg res;
        res.ok = ok; res.revision = rev; res.reason = why;
        wire::Writer w;
        Put(w, res);
        Send(c.peer, w, kChanControl, true);
    };
    int now = NowMs();
    if (now - c.lastProfileSaveMs < cfg_.minProfileSaveIntervalMs) return reply(false, m.baseRevision, "too many saves");
    c.lastProfileSaveMs = now;

    // Validate exactly like the client does: parse, schema, clamp; never store what fails.
    json::Value v;
    std::string err;
    character::Character ch;
    if (!json::Parse(m.json, v, err) || !character::FromJson(v, ch, err)) {
        LOGW("profile", c.name.c_str(), "rejected invalid profile: %s", err.c_str());
        db_->Event("profile_rejected", c.playerUuid, "");
        return reply(false, m.baseRevision, "invalid profile: " + err);
    }
    auto existing = db_->LoadCharacter(c.playerUuid);
    if (existing && existing->uuid != ch.uuid) return reply(false, existing->revision, "this account already has another character");

    // Money is never taken from a profile save: existing characters keep the server balance (changed
    // only through MoneyChange); a new character may bring at most startingMoneyCap.
    if (existing) {
        long long money = db_->GetMoney(existing->uuid), bank = db_->GetBank(existing->uuid);
        if (money >= 0 && money != ch.money) { LOGD("economy", c.name.c_str(), "profile money %lld ignored (server %lld)", (long long)ch.money, money); ch.money = money; }
        if (bank >= 0 && bank != ch.bank) ch.bank = bank;
    } else {
        if (ch.money > cfg_.startingMoneyCap) {
            LOGW("economy", c.name.c_str(), "new character money %lld capped to %lld", (long long)ch.money, cfg_.startingMoneyCap);
            ch.money = cfg_.startingMoneyCap;
        }
        ch.bank = 0;
    }
    c.characterUuid = ch.uuid;
    CharacterRow row;
    row.uuid = ch.uuid;
    row.playerUuid = c.playerUuid;
    ch.revision = m.baseRevision + 1;   // the stored copy carries the revision it is stored under
    row.json = json::Write(character::ToJson(ch), 0);
    row.name = ch.name;
    row.model = ch.female ? "mp_f_freemode_01" : "mp_m_freemode_01";
    row.money = ch.money;
    row.bank = ch.bank;
    row.x = ch.pos.x; row.y = ch.pos.y; row.z = ch.pos.z; row.heading = ch.pos.heading;
    uint32_t newRev = 0;
    switch (db_->SaveCharacter(row, m.baseRevision, newRev, err)) {
        case SaveResult::Ok:
            LOGD("profile", c.name.c_str(), "saved rev %u (%.1f %.1f %.1f)", newRev, ch.pos.x, ch.pos.y, ch.pos.z);
            return reply(true, newRev, "");
        case SaveResult::Conflict:
            LOGW("profile", c.name.c_str(), "save conflict: %s", err.c_str());
            return reply(false, newRev, err);
        default:
            LOGE("profile", c.name.c_str(), "save failed: %s", err.c_str());
            return reply(false, m.baseRevision, err);
    }
}

// ---------------------------------------------------------------- combat (Phase 6)
// Every hit is reported by the shooter's client ("I hit netId N for X with weapon W"); the server
// checks it is plausible and forwards it to the victim, whose client applies it to its own ped.
// The victim reports its death (with the last attacker); the server announces it to everyone.

static float Dist(const Vec3 &a, const Vec3 &b) {
    float dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

// ---------------------------------------------------------------- shared population (v15, v16 per-entity owners)
// Every 500 ms: the players near each other (same session, linked within 250 m, kept together up to 350 m) form a
// group, and so do a running co-op mission's or survival's host and its crew (within 500 m, kept up to 700 m). Every
// game of a group owns the NPCs and vehicles nearest to its player and streams them to the rest of the group (v16; v15
// had one authority per group). A mission's host owns the mission's entities. A camera client draws the group of the
// player nearest to what it shows (a lone player then streams for the camera).
static float Dist2(const Vec3 &a, const Vec3 &b) { float x = a.x - b.x, y = a.y - b.y, z = a.z - b.z; return x * x + y * y + z * z; }

void Server::PopTick() {
    std::vector<Client *> pl;
    for (auto &kv : clients_)
        if (kv.second.authed && !kv.second.camera && kv.second.haveState) pl.push_back(&kv.second);
    std::map<uint16_t, int> idx;
    for (size_t i = 0; i < pl.size(); ++i) idx[pl[i]->netId] = (int)i;
    std::vector<int> grp(pl.size());
    for (size_t i = 0; i < pl.size(); ++i) grp[i] = (int)i;
    std::function<int(int)> root = [&](int i) { return grp[i] == i ? i : grp[i] = root(grp[i]); };
    auto together = [&](const Client *a, const Client *b) { return std::find(a->pop.peers.begin(), a->pop.peers.end(), b->netId) != a->pop.peers.end(); };
    std::map<uint16_t, uint16_t> hostOf;   // netId -> the mission host whose entities it sees
    for (auto &kv : jobs_) {   // a co-op mission or survival: its host owns the enemies
        const Job &j = kv.second;
        if (j.status != kJobRunning || (j.kind != kJobMission && j.kind != kJobSurvival)) continue;
        Client *h = ByNetId(j.host);
        if (!h || !h->authed || !h->haveState || h->camera || !idx.count(h->netId)) continue;
        hostOf[h->netId] = h->netId;   // also when only a camera watches it
        for (uint16_t m : j.members) {
            Client *mc = ByNetId(m);
            if (!mc || !mc->haveState || mc->camera || mc->session != h->session || !idx.count(m) || m == h->netId) continue;
            float keep = together(mc, h) ? 700.f : 500.f;
            if (Dist2(mc->state.pos, h->state.pos) > keep * keep) continue;
            grp[root(idx[m])] = root(idx[h->netId]);
            hostOf[m] = h->netId;
        }
    }
    for (size_t i = 0; i < pl.size(); ++i)   // the others: single-link groups per session
        for (size_t k = i + 1; k < pl.size(); ++k) {
            if (pl[i]->session != pl[k]->session) continue;
            float link = together(pl[i], pl[k]) ? 350.f : 250.f;
            if (Dist2(pl[i]->state.pos, pl[k]->state.pos) <= link * link) grp[root((int)i)] = root((int)k);
        }
    std::map<int, std::vector<uint16_t>> groups;
    for (size_t i = 0; i < pl.size(); ++i) groups[root((int)i)].push_back(pl[i]->netId);
    std::map<uint16_t, PopRoleMsg> roles;
    for (auto &g : groups) {
        uint16_t host = 0;   // the group's mission host (one per group: the first found)
        for (uint16_t n : g.second) if (hostOf.count(n) && !host) host = hostOf[n];
        // v17: one game runs GTA's trains for the group (the one that already did, else the lowest netId)
        uint16_t trains = 0;
        for (uint16_t n : g.second) { Client *c = ByNetId(n); if (c && c->pop.trains == n && g.second.size() > 1) trains = n; }
        if (!trains && g.second.size() > 1) trains = *std::min_element(g.second.begin(), g.second.end());
        for (uint16_t n : g.second) {
            PopRoleMsg &r = roles[n];
            for (uint16_t o : g.second) if (o != n) r.peers.push_back(o);
            if (!r.peers.empty()) { r.mode = kPopShared; r.trains = trains; }
            if (host && (hostOf.count(n) || n == host)) { r.flags = kPopRoleMission; r.host = host; }
        }
    }
    // camera clients: the group of the player nearest to what they show
    std::map<uint16_t, PopRoleMsg> camRoles;
    for (auto &kv : clients_) {
        Client &cam = kv.second;
        if (!cam.authed || !cam.camera || cam.onFree) continue;   // on its own free-driving car: its own world
        Vec3 at = cam.cam.pos;
        if (cam.cam.mode != kCamCctv && cam.cam.mode != kCamFree) {
            Client *t = ByNetId(cam.cam.target);
            if (!t || t->camera || !t->haveState) continue;
            at = t->state.pos;
        }
        Client *best = nullptr; float bd = 300.f * 300.f;
        for (Client *c : pl) { float d = Dist2(c->state.pos, at); if (d < bd) { bd = d; best = c; } }
        if (!best) continue;
        PopRoleMsg r;
        r.mode = kPopViewer;
        r.peers.push_back(best->netId);
        for (uint16_t o : roles[best->netId].peers) r.peers.push_back(o);
        r.flags = roles[best->netId].flags; r.host = roles[best->netId].host;
        r.trains = roles[best->netId].trains ? roles[best->netId].trains : best->netId;   // a lone player runs the trains the camera draws
        if (!roles[best->netId].trains) roles[best->netId].trains = best->netId;
        for (uint16_t o : r.peers) {   // the games it draws stream for it (a lone player too)
            PopRoleMsg &orl = roles[o];
            orl.mode = kPopShared;
            ++orl.viewers;
        }
        camRoles[cam.netId] = r;
    }
    for (auto &kv : roles) kv.second.viewers = (uint8_t)std::min<size_t>(255, kv.second.viewers + kv.second.peers.size());
    for (auto &kv : clients_) {
        Client &c = kv.second;
        if (!c.authed) continue;
        PopRoleMsg r;
        if (c.camera) { auto it = camRoles.find(c.netId); if (it != camRoles.end()) r = it->second; }
        else { auto it = roles.find(c.netId); if (it != roles.end()) r = it->second; }
        if (r.mode == kPopShared && r.peers.empty() && !r.viewers) r.mode = kPopOwn;
        if (r.mode == kPopOwn) { r.flags = 0; r.host = 0; r.trains = 0; }
        std::sort(r.peers.begin(), r.peers.end());
        if (r.mode == c.pop.mode && r.host == c.pop.host && r.flags == c.pop.flags && r.viewers == c.pop.viewers && r.peers == c.pop.peers && r.trains == c.pop.trains) continue;
        if (r.mode != c.pop.mode || r.peers != c.pop.peers || r.host != c.pop.host || r.trains != c.pop.trains) {
            std::string names;
            for (uint16_t o : r.peers) { Client *oc = ByNetId(o); names += (names.empty() ? "" : ", ") + (oc ? oc->name : std::to_string(o)); }
            Client *hc = r.host ? ByNetId(r.host) : nullptr;
            std::string tail = hc ? " (mission entities: " + hc->name + ")" : "";
            Client *tc = r.trains ? ByNetId(r.trains) : nullptr;
            if (tc) tail += " (trains: " + tc->name + ")";
            LOGI("pop", c.name.c_str(), "%s%s%s", r.mode == kPopOwn ? "own world" : r.mode == kPopShared ? "shares the NPCs and traffic with " : "draws the NPCs and traffic of ",
                 r.mode == kPopShared && r.peers.empty() ? "its camera(s) only" : names.c_str(), tail.c_str());
        }
        c.pop = r;
        wire::Writer w;
        Put(w, r);
        Send(kv.first, w, kChanControl, true);
    }
}

void Server::HandlePopState(Client &c, const PopStateMsg &m) {
    if (c.pop.mode != kPopShared) return;   // late packets after the role moved on
    PopRelayMsg relay;
    relay.authority = c.netId;
    relay.serverMs = (uint32_t)NowMs();
    relay.seq = m.seq;
    relay.e = m.e;
    wire::Writer w;
    Put(w, relay);
    for (auto &kv : clients_) {
        const Client &o = kv.second;
        if (!o.authed || &o == &c || o.pop.mode == kPopOwn) continue;
        if (std::find(o.pop.peers.begin(), o.pop.peers.end(), c.netId) != o.pop.peers.end()) Send(kv.first, w, kChanState, false);
    }
}

Server::Client *Server::ByNetId(uint16_t id) {
    for (auto &kv : clients_)
        if (kv.second.authed && kv.second.netId == id) return &kv.second;
    return nullptr;
}

void Server::CombatWindow(Client &c) {
    int now = NowMs();
    if (now - c.combatWindowMs >= 1000) { c.combatWindowMs = now; c.shotsInWindow = 0; c.damageInWindow = 0; }
}

void Server::HandleShot(Client &c, const ShotMsg &m) {
    CombatWindow(c);
    if (++c.shotsInWindow > cfg_.maxShotsPerSecond) return;
    if (c.haveState && (c.state.flags & kFlagDead)) return;
    // the shot must start near the shooter and not end absurdly far away
    if (c.haveState) {
        Vec3 from = (c.state.flags & kFlagInVehicle) ? c.state.veh.pos : c.state.pos;
        if (Dist(m.origin, from) > 12.f) { LOGD("combat", c.name.c_str(), "shot origin %.1f m from the shooter: dropped", Dist(m.origin, from)); return; }
    }
    if (Dist(m.origin, m.target) > 1500.f) return;
    wire::Writer w;
    Put(w, ShotRelayMsg{c.netId, m.weapon, m.origin, m.target});
    for (auto &kv : clients_)
        if (kv.first != c.peer && kv.second.authed && kv.second.session == c.session) Send(kv.first, w, kChanEvents, true);
}

void Server::HandleDamage(Client &c, const DamageMsg &m) {
    const char *who = c.name.c_str();
    if (!cfg_.pvp) { LOGD("combat", who, "hit on netId %u ignored: pvp off", m.target); return; }
    Client *v = ByNetId(m.target);
    if (!v || v == &c) return;
    if (!c.haveState || !v->haveState) return;
    if ((c.state.flags & kFlagDead) || (v->state.flags & kFlagDead)) return;
    if (v->session != c.session) { LOGD("combat", who, "hit on %s refused: another session", v->name.c_str()); return; }
    if ((c.infoFlags | v->infoFlags) & kInfoPassive) { LOGD("combat", who, "hit on %s refused: passive mode", v->name.c_str()); return; }
    Vec3 a = (c.state.flags & kFlagInVehicle) ? c.state.veh.pos : c.state.pos;
    Vec3 b = (v->state.flags & kFlagInVehicle) ? v->state.veh.pos : v->state.pos;
    float d = Dist(a, b);
    if (d > cfg_.maxHitDistance) { LOGW("combat", who, "hit on %s refused: %.0f m away", v->name.c_str(), d); return; }
    CombatWindow(c);
    if ((c.damageInWindow += m.amount) > cfg_.maxDamagePerSecond) { LOGW("combat", who, "damage rate limit hit (%d/s)", c.damageInWindow); return; }
    LOGI("combat", who, "hit %s for %u (weapon 0x%08X, bone %u, %.0f m)", v->name.c_str(), m.amount, m.weapon, m.bone, d);
    wire::Writer w;
    Put(w, DamageApplyMsg{c.netId, m.amount, m.weapon, m.bone});
    Send(v->peer, w, kChanEvents, true);
}

void Server::HandleDeath(Client &c, const DeathMsg &m) {
    Client *k = m.killer ? ByNetId(m.killer) : nullptr;
    if (k == &c) k = nullptr;
    c.deaths++;
    if (k) k->kills++;
    LOGI("combat", c.name.c_str(), "died%s%s (weapon 0x%08X)", k ? ", killed by " : "", k ? k->name.c_str() : "", m.weapon);
    char data[160];
    std::snprintf(data, sizeof data, "{\"killer\":\"%s\",\"weapon\":%u}", k ? k->playerUuid.c_str() : "", m.weapon);
    db_->Event(k ? "kill" : "death", c.playerUuid, data);
    for (auto &kv : jobs_) {   // a deathmatch both are playing in: the score
        Job &j = kv.second;
        if (j.kind != kJobDeathmatch || j.status != kJobRunning || NowMs() < j.startAt) continue;
        auto vi = j.racers.find(c.netId);
        if (vi == j.racers.end()) continue;
        vi->second.finishMs++;   // deaths
        if (k) { auto ki = j.racers.find(k->netId); if (ki != j.racers.end()) { ki->second.checkpoints++; ki->second.atMs = NowMs(); } }
        SendRaceStandings(j);
    }
    wire::Writer w;
    Put(w, KillFeedMsg{c.netId, k ? k->netId : (uint16_t)0, m.weapon});
    for (auto &kv : clients_)
        if (kv.second.authed) Send(kv.first, w, kChanEvents, true);
}

// ---------------------------------------------------------------- world (Phase 7)

void Server::SendWorld(ENetPeer *only) {
    long long now = WallMs();
    WorldStateMsg m;
    m.hour = (uint8_t)clock_.Hour(); m.minute = (uint8_t)clock_.Minute(); m.second = (uint8_t)clock_.Second();
    m.flags = (clock_.frozen ? kWorldClockFrozen : 0) | (blackout_ ? kWorldBlackout : 0);
    m.weather = weather_.Current();
    m.nextWeather = weather_.Next();
    m.transition = weather_.Transition(now);
    wire::Writer w;
    Put(w, m);
    if (only) { Send(only, w, kChanControl, true); return; }
    for (auto &kv : clients_)
        if (kv.second.authed) Send(kv.first, w, kChanControl, true);
}

void Server::WorldTick(long long now) {
    clock_.Advance(now - lastWorldMs_);
    lastWorldMs_ = now;
    std::string before = weather_.Current() + ">" + weather_.Next();
    weather_.Advance(now);
    std::string after = weather_.Current() + ">" + weather_.Next();
    if (after != before) {
        LOGI("world", "-", "weather %s", weather_.Current() == weather_.Next() ? weather_.Current().c_str() : (weather_.Current() + " -> " + weather_.Next()).c_str());
        SendWorld(nullptr);
        lastWorldSentMs_ = now;
    }
    if (now - lastWorldSentMs_ >= 10000) { SendWorld(nullptr); lastWorldSentMs_ = now; }
    if (trafficUntilMs_ && now >= trafficUntilMs_) {   // a timed traffic hack ran out
        trafficMode_ = kTrafficNormal; trafficUntilMs_ = 0;
        LOGI("godeye", "-", "traffic back to normal");
        SendTraffic(nullptr);
    }
    if (now - lastPersistMs_ >= 60000) {
        lastPersistMs_ = now;
        char buf[32];
        std::snprintf(buf, sizeof buf, "%.2f", clock_.Minutes());
        db_->SetWorld("clock_minutes", buf);
        db_->SetWorld("weather", weather_.Current());
    }
    if (!cfg_.adminCommandFile.empty() && now - lastCmdPollMs_ >= 1000) {
        lastCmdPollMs_ = now;
        FILE *f = std::fopen(cfg_.adminCommandFile.c_str(), "rb");
        if (f) {
            std::string text;
            char b[512];
            size_t n;
            while ((n = std::fread(b, 1, sizeof b, f)) > 0 && text.size() < 8192) text.append(b, n);
            std::fclose(f);
            if (!text.empty()) {
                if (FILE *t = std::fopen(cfg_.adminCommandFile.c_str(), "wb")) std::fclose(t);   // consume
                size_t start = 0;
                while (start < text.size()) {
                    size_t end = text.find('\n', start);
                    std::string line = text.substr(start, end == std::string::npos ? std::string::npos : end - start);
                    while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
                    if (!line.empty()) AdminCommand(line);
                    if (end == std::string::npos) break;
                    start = end + 1;
                }
            }
        }
    }
}

static std::string JsonEsc(const std::string &s) {
    std::string o;
    for (unsigned char ch : s) {
        if (ch == '"' || ch == '\\') { o += '\\'; o += (char)ch; }
        else if (ch >= 0x20) o += (char)ch;
    }
    return o;
}

// GodEye actions (Phase 10): to one player's client, or the traffic mode to everyone
void Server::SendGodEye(Client &c, const GodEyeActionMsg &m) {
    wire::Writer w;
    Put(w, m);
    Send(c.peer, w, kChanControl, true);
}

void Server::SendTraffic(ENetPeer *only) {
    GodEyeActionMsg m;
    m.kind = kGeTraffic;
    m.value = trafficMode_;
    long long left = trafficUntilMs_ ? trafficUntilMs_ - WallMs() : 0;
    m.durationMs = left > 0 ? (uint32_t)left : 0;
    wire::Writer w;
    Put(w, m);
    if (only) { Send(only, w, kChanControl, true); return; }
    for (auto &kv : clients_)
        if (kv.second.authed) Send(kv.first, w, kChanControl, true);
}

// The GodEye commands that act on players: "wanted 2 +1", "alert 2 [text]", "roadblock 2", "notify 2|all text",
// "traffic red|green|random|normal [seconds]". false when the player is unknown or not in the world.
bool Server::GodEyeCommand(const std::string &v, const std::string &line) {
    char a1[32] = {0};
    int consumed = 0;
    std::sscanf(line.c_str(), "%*s %31s %n", a1, &consumed);
    std::string arg = a1, rest = consumed > 0 && consumed <= (int)line.size() ? line.substr(consumed) : "";
    if (rest.size() > kMaxGodEyeText) rest.resize(kMaxGodEyeText);
    if (v == "traffic") {
        static const char *modes[] = {"normal", "red", "green", "random"};
        int mode = -1;
        for (int i = 0; i < 4; ++i) if (arg == modes[i]) mode = i;
        if (mode < 0) return false;
        int secs = std::atoi(rest.c_str());
        if (secs < 0 || secs > 3600) return false;
        trafficMode_ = (uint8_t)mode;
        trafficUntilMs_ = mode != kTrafficNormal && secs > 0 ? WallMs() + secs * 1000LL : 0;
        SendTraffic(nullptr);
        return true;
    }
    if (v == "drop" || v == "mark" || v == "move") {   // GodEye 2: places. "drop all|2 x y", "mark all|2 x y name", "mark all|2 clear", "move 2 x y [z]"
        GodEyeActionMsg m;
        m.kind = v == "drop" ? kGeDrop : v == "mark" ? kGeMark : kGeMove;
        float x = 0, y = 0, z = 0;
        int at = 0;
        char place[64];
        if (v == "mark" && rest == "clear") m.text.clear();
        else {
            if (std::sscanf(rest.c_str(), "%f %f %n", &x, &y, &at) != 2 || !std::isfinite(x) || !std::isfinite(y) || std::fabs(x) > 9000.f || std::fabs(y) > 9000.f) return false;
            std::snprintf(place, sizeof place, "%.1f %.1f", x, y);
            m.text = place;
            std::string tail = at > 0 && at <= (int)rest.size() ? rest.substr((size_t)at) : "";
            if (v == "move" && !tail.empty()) {
                if (std::sscanf(tail.c_str(), "%f", &z) != 1 || !std::isfinite(z) || z < -200.f || z > 2500.f) return false;
                std::snprintf(place, sizeof place, " %.1f", z);
                m.text += place;
            } else if (v == "mark" && !tail.empty()) m.text += " " + tail.substr(0, 40);
            if (v == "mark") m.durationMs = 600000;
        }
        if (arg == "all") {
            if (v == "move") return false;
            for (auto &kv : clients_)
                if (kv.second.authed && !kv.second.camera) SendGodEye(kv.second, m);
            return true;
        }
        Client *c = ByNetId((uint16_t)std::atoi(arg.c_str()));
        if (!c || !c->haveState) return false;
        SendGodEye(*c, m);
        return true;
    }
    if (v == "notify" && arg == "all") {
        if (rest.empty()) return false;
        for (auto &kv : clients_)
            if (kv.second.authed) SendGodEye(kv.second, GodEyeActionMsg{kGeNotice, 0, 0, rest});
        return true;
    }
    Client *c = ByNetId((uint16_t)std::atoi(arg.c_str()));
    // free driving (2026-11-17): "rcbomb <camera netId> 120" / "taxis <camera netId> 120" put the car in the camera's
    // own GTA, for a GodEye user to drive with nobody online. Everything else needs a player in the world.
    bool freeDrive = c && c->camera && (v == "rcbomb" || v == "taxis");
    if (!c || (!c->haveState && !freeDrive)) return false;   // the actions need the player in the world (YOU, not story mode)
    GodEyeActionMsg m;
    if (v == "wanted") {
        int now = c->state.wanted, want;
        if (!rest.empty() && (rest[0] == '+' || rest[0] == '-')) want = now + std::atoi(rest.c_str());
        else if (!rest.empty() && std::isdigit((unsigned char)rest[0])) want = std::atoi(rest.c_str());
        else return false;
        m.kind = kGeWanted;
        m.value = (uint8_t)(want < 0 ? 0 : want > 5 ? 5 : want);
    } else if (v == "alert") {
        m.kind = kGePoliceAlert;
        m.text = rest.empty() ? "Dispatch has your description." : rest;
    } else if (v == "roadblock") m.kind = kGeRoadblock;
    else if (v == "drone" || v == "rcbomb" || v == "taxis") {   // GodEye's hacks (2026-11-16); "drone 2 120": driven, 120 s
        m.kind = v == "drone" ? kGeDrone : v == "rcbomb" ? kGeRcBomb : kGeTaxis;
        int secs = std::atoi(rest.c_str());
        m.durationMs = (uint32_t)(secs < 0 ? 0 : secs > 180 ? 180 : secs) * 1000u;
    }
    else if (v == "heli" || v == "spikes" || v == "emp" || v == "brakes" || v == "jam" || v == "swarm" || v == "heal") {   // "emp 2 8": seconds
        m.kind = v == "heli" ? kGeHeli : v == "spikes" ? kGeSpikes : v == "emp" ? kGeEmp : v == "brakes" ? kGeBrakes : v == "jam" ? kGeJam : v == "swarm" ? kGeSwarm : kGeHeal;
        int secs = std::atoi(rest.c_str());
        m.durationMs = (uint32_t)(secs < 0 ? 0 : secs > 300 ? 300 : secs) * 1000u;
    }
    else if (v == "notify") {
        if (rest.empty()) return false;
        m.kind = kGeNotice;
        m.text = rest;
    } else return false;
    SendGodEye(*c, m);
    return true;
}

// ---------------------------------------------------------------- camera clients (Phase 12)

CameraSetMsg Server::DefaultCamera() const {
    CameraSetMsg m;
    if (!cfg_.cctv.empty()) {
        const auto &k = cfg_.cctv.front();
        m.mode = kCamCctv; m.cameraId = k.id; m.pos = k.pos; m.rot = k.rot; m.fov = k.fov; m.label = k.id + " " + k.name;
    } else {
        m.mode = kCamFree; m.pos = {200, -900, 400}; m.rot = {-60, 0, 0}; m.fov = 60; m.label = "LOS SANTOS";
    }
    return m;
}

void Server::SendCamera(Client &c) {
    wire::Writer w;
    Put(w, c.cam);
    Send(c.peer, w, kChanControl, true);
}

// "camera <camera netId|all> cctv CAM_001" | "camera <id|all> follow|heli|drone|cinematic|third|chase <player netId>"
bool Server::CameraCommand(const std::string &line) {
    char who[16] = {0}, mode[16] = {0}, arg[32] = {0}, driver[32] = {0};
    if (std::sscanf(line.c_str(), "%*s %15s %15s %31s %31s", who, mode, arg, driver) < 3) return false;
    bool free = false;
    CameraSetMsg m;
    std::string md = mode;
    int mi = -1;
    for (int i = 0; i <= kCamGadget; ++i) if (i != kCamFree && md == kCameraModeNames[i]) mi = i;
    if (mi < 0) return false;
    m.mode = (uint8_t)mi;
    if (m.mode == kCamCctv) {
        const ServerConfig::Cctv *k = nullptr;
        for (const auto &x : cfg_.cctv) if (x.id == arg) k = &x;
        if (!k) return false;
        m.cameraId = k->id; m.pos = k->pos; m.rot = k->rot; m.fov = k->fov; m.label = k->id + " " + k->name;
    } else {
        Client *t = ByNetId((uint16_t)std::atoi(arg));
        // a player in the world, or (2026-11-18) a camera client's free-driving car: "camera all chase 2 Alex", the
        // last word the name of whoever drives it (GodEye knows it, the game server does not)
        free = t && t->camera && !t->gadgets.empty() && NowMs() - t->gadgetsMs < 1500;
        if (!t || (!free && (t->camera || !t->haveState))) return false;
        m.target = t->netId;
        m.fov = m.mode == kCamHeli ? 40.f : m.mode == kCamCinematic ? 35.f : m.mode == kCamGadget ? 65.f : 55.f;
        std::string up = m.mode == kCamGadget ? std::string("hack") : md;
        for (auto &ch : up) ch = (char)toupper((unsigned char)ch);
        m.label = up + " " + t->name;
        if (free) {
            std::string who2;
            for (const char *p = driver; *p; ++p) if (std::isalnum((unsigned char)*p) || *p == '_' || *p == '-') who2 += *p;
            m.label = up + " " + (who2.empty() ? std::string("FREE DRIVE") : who2 + "'s") + (t->gadgets[0].kind == kGeRcBomb ? " RC BANDITO" : " KNOWAY");
        }
    }
    bool all = std::string(who) == "all", any = false;
    for (auto &kv : clients_) {
        Client &c = kv.second;
        if (!c.authed || !c.camera || (!all && c.netId != (uint16_t)std::atoi(who))) continue;
        if (free && !c.onFree) c.camBeforeFree = c.cam;   // where it goes back to when the car is gone
        c.onFree = free;
        c.cam = m;
        SendCamera(c);
        any = true;
    }
    return any;
}

// "steer <player netId> <kind> <x> <y> <z> <buttons>" (2026-11-17): a GodEye user's stick for the hack on that player,
// ~10 a second while they drive it; not logged one by one
bool Server::SteerCommand(const std::string &line) {
    int id = 0, kind = 0, x = 0, y = 0, z = 0, b = 0;
    if (std::sscanf(line.c_str(), "%*s %d %d %d %d %d %d", &id, &kind, &x, &y, &z, &b) != 6) return false;
    if (kind < kGeDrone || kind > kGeTaxis || x < -100 || x > 100 || y < -100 || y > 100 || z < -100 || z > 100 || b < 0 || b > 3) return false;
    Client *c = ByNetId((uint16_t)id);
    if (!c || (c->camera ? kind == kGeDrone : !c->haveState)) return false;   // a camera: its free RC car / Knoway
    GodEyeSteerMsg m{(uint8_t)kind, (int8_t)x, (int8_t)y, (int8_t)z, (uint8_t)b};
    wire::Writer w;
    Put(w, m);
    Send(c->peer, w, kChanState, false);
    return true;
}

// Admin commands (server.cmd and the GodEye admin API). Every change is logged and stored, and pushed to the
// clients immediately.
bool Server::AdminCommand(const std::string &line) {
    char verb[32] = {0}, arg[64] = {0};
    int a = 0, b = 0;
    std::sscanf(line.c_str(), "%31s %63s", verb, arg);
    std::string v = verb, x = arg;
    if (v == "steer") return SteerCommand(line);
    if (v == "camera") {
        bool ok = CameraCommand(line);
        LOGI("admin", "-", "%s: %s", line.c_str(), ok ? "ok" : "rejected");
        return ok;
    }
    if (v == "wanted" || v == "alert" || v == "roadblock" || v == "notify" || v == "traffic" || v == "drone" || v == "rcbomb" || v == "taxis" ||
        v == "heli" || v == "spikes" || v == "emp" || v == "brakes" || v == "jam" || v == "swarm" || v == "drop" || v == "mark" || v == "move" || v == "heal") {
        bool ok = GodEyeCommand(v, line);
        LOGI("admin", "-", "%s: %s", line.c_str(), ok ? "ok" : "rejected");
        if (ok) db_->Event("godeye", "", "{\"command\":\"" + JsonEsc(line.substr(0, 160)) + "\"}");
        return ok;
    }
    if (v == "kick" || v == "ban" || v == "unban" || v == "give" || v == "newpc" || v == "set") {
        size_t at = line.find(' ');
        std::string rest = at == std::string::npos ? "" : line.substr(at + 1);
        at = rest.find(' ');
        std::string tail = at == std::string::npos ? "" : rest.substr(at + 1);
        bool done = HostCommand(v, rest.substr(0, at), tail);
        LOGI("admin", "-", "%s: %s", line.c_str(), done ? "ok" : "rejected");
        if (done) db_->Event("admin", "", "{\"command\":\"" + JsonEsc(line.substr(0, 100)) + "\"}");
        return done;
    }
    bool ok = true;
    if (v == "time" && std::sscanf(line.c_str(), "%*s %d %d", &a, &b) >= 1) clock_.Set(a, b);
    else if (v == "freeze") { clock_.frozen = x == "on"; db_->SetWorld("clock_frozen", clock_.frozen ? "1" : "0"); }
    else if (v == "weather") {
        if (x == "auto") weather_.automatic = true;
        else { std::string up = x; for (auto &ch : up) ch = (char)toupper((unsigned char)ch); ok = weather_.Set(up, WallMs()); weather_.automatic = !ok ? weather_.automatic : false; }
    } else if (v == "blackout") { blackout_ = x == "on"; db_->SetWorld("blackout", blackout_ ? "1" : "0"); }
    else ok = false;
    LOGI("admin", "-", "%s: %s", line.c_str(), ok ? "ok" : "rejected");
    if (ok) {
        char buf[32];
        std::snprintf(buf, sizeof buf, "%.2f", clock_.Minutes());
        db_->SetWorld("clock_minutes", buf);
        db_->SetWorld("weather", weather_.Current());
        db_->Event("admin", "", "{\"command\":\"" + JsonEsc(line.substr(0, 60)) + "\"}");
        SendWorld(nullptr);
    }
    return ok;
}

// ---------------------------------------------------------------- the host app (2026-12-23)

// kick <account> [seconds] | ban <account> | unban <account> | give <account> wallet|bank <amount, may be negative> |
// newpc <account> (its next login gets a new token) | set pvp|registration on|off | set max_players <n>
bool Server::HostCommand(const std::string &v, const std::string &arg, const std::string &rest) {
    if (v == "set") {
        if (arg == "pvp" && (rest == "on" || rest == "off")) { cfg_.pvp = rest == "on"; return true; }
        if (arg == "registration" && (rest == "on" || rest == "off")) { cfg_.allowRegistration = rest == "on"; return true; }
        int n = std::atoi(rest.c_str());
        if (arg == "max_players" && n >= 1 && n <= 32) { cfg_.maxPlayers = n; return true; }
        return false;
    }
    Client *on = nullptr;
    for (auto &kv : clients_) if (kv.second.authed && kv.second.playerUuid == arg) on = &kv.second;
    if (v == "kick") {
        int secs = rest.empty() ? 60 : std::atoi(rest.c_str());
        if (!on || secs < 0 || secs > 86400) return false;
        kickedUntil_[arg] = WallMs() + secs * 1000LL;
        Reject(*on, RejectCode::Kicked, "The host took you out of the session.");
        return true;
    }
    if (v == "ban") {
        if (!db_->SetBanned(arg, true)) return false;
        if (on) Reject(*on, RejectCode::Banned, "The host does not let you in.");
        return true;
    }
    if (v == "unban") { kickedUntil_.erase(arg); return db_->SetBanned(arg, false); }
    if (v == "newpc") return !on && db_->ClearToken(arg);
    if (v == "give") {
        char acct[16] = {0};
        long long n = 0;
        if (std::sscanf(rest.c_str(), "%15s %lld", acct, &n) != 2 || n == 0 || n > 1000000000LL || n < -1000000000LL) return false;
        bool bank = std::strcmp(acct, "bank") == 0;
        if (!bank && std::strcmp(acct, "wallet") != 0) return false;
        std::string cu = on ? on->characterUuid : "", err;
        if (cu.empty()) for (auto &a : db_->ListAccounts()) if (a.uuid == arg) cu = a.characterUuid;
        long long w = 0, b = 0;
        if (cu.empty() || !db_->AdjustAccounts(cu, bank ? 0 : n, bank ? n : 0, "from the host", w, b, err)) return false;
        if (on) {
            wire::Writer mw;
            Put(mw, MoneyResultMsg{0, true, w, b, ""});
            Send(on->peer, mw, kChanEvents, true);
        }
        return true;
    }
    return false;
}

// every account and its character: {"uuid","name","banned","created","seen","visits","online":netId,"char":{...}}
std::string Server::AccountsJson() {
    std::string s = "[";
    for (auto &a : db_->ListAccounts()) {
        const Client *on = nullptr;
        for (auto &kv : clients_) if (kv.second.authed && kv.second.playerUuid == a.uuid) on = &kv.second;
        s += (s.size() > 1 ? ",{" : "{") + std::string("\"uuid\":\"") + a.uuid + "\",\"name\":\"" + JsonEsc(a.name) + "\",\"banned\":" + (a.banned ? "true" : "false") +
             ",\"created\":\"" + a.createdAt + "\",\"seen\":\"" + a.lastSeenAt + "\",\"visits\":" + std::to_string(a.visits) + ",\"online\":" + std::to_string(on ? on->netId : 0) +
             ",\"address\":\"" + (on ? JsonEsc(on->address) : "") + "\",\"camera\":" + (on && on->camera ? "true" : "false");
        if (!a.characterUuid.empty()) {
            json::Value j;
            std::string err, extra;
            if (json::Parse(a.profile, j, err)) {
                if (const json::Value *st = j.Find("state")) extra += ",\"playSeconds\":" + std::to_string((long long)st->Num("playSeconds", 0)) + ",\"deaths\":" + std::to_string((long long)st->Num("deaths", 0));
                if (const json::Value *m = j.Find("mods")) extra += ",\"mods\":\"" + JsonEsc(m->Str("gorionline", "")) + "\"";
            }
            s += ",\"char\":{\"name\":\"" + JsonEsc(a.characterName) + "\",\"female\":" + (a.model == "mp_f_freemode_01" ? "true" : "false") + ",\"money\":" + std::to_string(a.money) +
                 ",\"bank\":" + std::to_string(a.bank) + ",\"vehicles\":" + std::to_string(a.vehicles) + extra + "}";
        }
        s += "}";
    }
    return s + "]";
}

// ---------------------------------------------------------------- economy (Phase 8)

void Server::HandleMoney(Client &c, const MoneyChangeMsg &m) {
    MoneyResultMsg res;
    res.requestId = m.requestId;
    auto reply = [&](bool ok, long long wallet, long long bank, const std::string &why) {
        res.ok = ok; res.wallet = wallet; res.bank = bank; res.reason = why;
        wire::Writer w;
        Put(w, res);
        Send(c.peer, w, kChanEvents, true);
    };
    if (c.characterUuid.empty()) return reply(false, 0, 0, "no character loaded");
    long long curW = db_->GetMoney(c.characterUuid), curB = db_->GetBank(c.characterUuid);
    if (m.delta > cfg_.maxTransaction || m.delta < -cfg_.maxTransaction) {
        LOGW("economy", c.name.c_str(), "refused %+lld (%s): over the per-transaction limit", (long long)m.delta, m.reason.c_str());
        return reply(false, curW, curB, "transaction too large");
    }
    long long dW = 0, dB = 0;
    if (m.account == kWallet) dW = m.delta;
    else if (m.account == kBank) dB = m.delta;
    else { dW = -m.delta; dB = m.delta; }   // deposit (or withdraw when negative): no new money
    long long income = (dW > 0 ? dW : 0) + (dB > 0 ? dB : 0);
    if (m.account != kDeposit && income > 0) {
        long long now = NowMs();
        if (now - c.incomeWindowMs >= 60000) { c.incomeWindowMs = now; c.incomeInWindow = 0; }
        if (c.incomeInWindow + income > cfg_.maxIncomePerMinute) {
            LOGW("economy", c.name.c_str(), "refused %+lld (%s): income limit", (long long)m.delta, m.reason.c_str());
            return reply(false, curW, curB, "income limit reached, try later");
        }
        c.incomeInWindow += income;
    }
    long long wallet = 0, bank = 0;
    std::string err;
    std::string reason = m.reason.empty() ? "unspecified" : m.reason;
    if (!db_->AdjustAccounts(c.characterUuid, dW, dB, reason, wallet, bank, err)) {
        LOGI("economy", c.name.c_str(), "refused %+lld %s (%s): %s", (long long)m.delta, m.account == kWallet ? "wallet" : m.account == kBank ? "bank" : "deposit", reason.c_str(), err.c_str());
        return reply(false, wallet, bank, err);
    }
    LOGI("economy", c.name.c_str(), "%+lld %s (%s) -> wallet %lld, bank %lld", (long long)m.delta, m.account == kWallet ? "wallet" : m.account == kBank ? "bank" : "deposit",
         reason.c_str(), wallet, bank);
    reply(true, wallet, bank, "");
}

// The Maze Bank website's transaction log: the character's newest ledger rows.
void Server::HandleLedger(Client &c, const LedgerRequestMsg &m) {
    LedgerMsg res;
    res.requestId = m.requestId;
    if (!c.characterUuid.empty()) {
        for (const auto &row : db_->GetLedger(c.characterUuid, (int)kMaxLedgerRows)) {
            LedgerRow out;
            out.delta = row.delta;
            out.reason = row.reason;
            if (out.reason.rfind("bank: ", 0) == 0) { out.account = kBank; out.reason = out.reason.substr(6); }
            else if (out.reason.rfind("wallet: ", 0) == 0) { out.account = kWallet; out.reason = out.reason.substr(8); }
            out.at = row.at;
            res.rows.push_back(out);
        }
    }
    wire::Writer w;
    Put(w, res);
    Send(c.peer, w, kChanEvents, true);
}

// ---------------------------------------------------------------- personal vehicles (Phase 8)

static void VehicleReply(Server *, std::function<void(const wire::Writer &)> send, uint32_t id, bool ok, const std::string &uuid, const std::string &why) {
    wire::Writer w;
    Put(w, VehicleResultMsg{id, ok, uuid, why});
    send(w);
}

void Server::HandleVehicleList(Client &c) {
    VehicleListMsg m;
    if (!c.characterUuid.empty())
        for (auto &row : db_->ListVehicles(c.characterUuid)) m.vehicles.push_back(row.json);
    wire::Writer w;
    Put(w, m);
    Send(c.peer, w, kChanControl, true);
    LOGI("vehicles", c.name.c_str(), "list sent (%d)", (int)m.vehicles.size());
}

void Server::HandleVehicleRegister(Client &c, const VehicleRegisterMsg &m) {
    auto send = [&](const wire::Writer &w) { Send(c.peer, w, kChanControl, true); };
    if (c.characterUuid.empty()) return VehicleReply(this, send, m.requestId, false, "", "no character loaded");
    json::Value j;
    std::string err;
    vehicle::Personal v;
    if (!json::Parse(m.json, j, err) || !vehicle::FromJson(j, v, err)) return VehicleReply(this, send, m.requestId, false, "", "invalid vehicle: " + err);
    if ((int)db_->ListVehicles(c.characterUuid).size() >= vehicle::kMaxPerCharacter)
        return VehicleReply(this, send, m.requestId, false, "", "garage full (" + std::to_string(vehicle::kMaxPerCharacter) + " vehicles)");
    v.uuid = character::NewUuid();   // ids are always the server's
    v.state = vehicle::State::Active;
    std::string json = json::Write(vehicle::ToJson(v), 0);
    if (!db_->PutVehicle({v.uuid, c.characterUuid, json, "active"}, v.plate, v.model, v.x, v.y, v.z, v.heading, v.engineHealth))
        return VehicleReply(this, send, m.requestId, false, "", "database error");
    db_->Event("vehicle_register", c.playerUuid, "{\"vehicle\":\"" + v.uuid + "\",\"plate\":\"" + v.plate + "\"}");
    LOGI("vehicles", c.name.c_str(), "registered 0x%08X plate %s as %s", v.model, v.plate.c_str(), v.uuid.c_str());
    VehicleReply(this, send, m.requestId, true, v.uuid, "");
}

void Server::HandleVehicleUpdate(Client &c, const VehicleUpdateMsg &m) {
    auto send = [&](const wire::Writer &w) { Send(c.peer, w, kChanControl, true); };
    auto row = db_->GetVehicle(m.uuid);
    if (!row || row->ownerUuid != c.characterUuid) return VehicleReply(this, send, m.requestId, false, m.uuid, "not your vehicle");
    json::Value j;
    std::string err;
    vehicle::Personal v;
    if (!json::Parse(row->json, j, err) || !vehicle::FromJson(j, v, err)) return VehicleReply(this, send, m.requestId, false, m.uuid, "stored vehicle unreadable");
    auto to = (vehicle::State)m.state;
    if (!vehicle::CanTransition(v.state, to))
        return VehicleReply(this, send, m.requestId, false, m.uuid, std::string("cannot go from ") + vehicle::StateName(v.state) + " to " + vehicle::StateName(to));
    // leaving destroyed/impounded costs money (server-side, through the ledger)
    long long fee = v.state == vehicle::State::Destroyed ? cfg_.insuranceCost : v.state == vehicle::State::Impounded ? cfg_.impoundCost : 0;
    if (fee > 0) {
        long long wallet = 0, bank = 0;
        const char *why = v.state == vehicle::State::Destroyed ? "vehicle insurance" : "impound release";
        if (!db_->AdjustAccounts(c.characterUuid, 0, -fee, why, wallet, bank, err) && !db_->AdjustAccounts(c.characterUuid, -fee, 0, why, wallet, bank, err))
            return VehicleReply(this, send, m.requestId, false, m.uuid, err);
        wire::Writer mw;   // tell the client its new balances
        Put(mw, MoneyResultMsg{0, true, wallet, bank, ""});
        Send(c.peer, mw, kChanEvents, true);
    }
    v.state = to;
    if (to == vehicle::State::Active || to == vehicle::State::Stored || to == vehicle::State::Destroyed) {
        if (std::isfinite(m.pos.x) && (m.pos.x != 0 || m.pos.y != 0)) { v.x = m.pos.x; v.y = m.pos.y; v.z = m.pos.z; v.heading = m.heading; }
        v.engineHealth = m.engine;
        v.bodyHealth = m.body;
    }
    if (to == vehicle::State::Stored && fee > 0) { v.engineHealth = 1000; v.bodyHealth = 1000; }   // repaired by the insurer/impound
    vehicle::Validate(v, err);
    std::string json = json::Write(vehicle::ToJson(v), 0);
    if (!db_->PutVehicle({v.uuid, c.characterUuid, json, vehicle::StateName(v.state)}, v.plate, v.model, v.x, v.y, v.z, v.heading, v.engineHealth))
        return VehicleReply(this, send, m.requestId, false, m.uuid, "database error");
    LOGI("vehicles", c.name.c_str(), "%s %s -> %s%s", v.plate.c_str(), v.uuid.c_str(), vehicle::StateName(v.state), fee ? (" (paid " + std::to_string(fee) + ")").c_str() : "");
    VehicleReply(this, send, m.requestId, true, v.uuid, "");
}

// ---- co-op jobs (v9) -------------------------------------------------------------------------------------
void Server::SendJobList(ENetPeer *only) {
    JobListMsg m;
    for (const auto &kv : jobs_) {
        const Job &j = kv.second;
        JobInfo i;
        i.id = j.id; i.host = j.host; i.title = j.title; i.start = j.start; i.members = (uint8_t)j.members.size(); i.status = j.status; i.kind = j.kind;
        m.jobs.push_back(i);
    }
    wire::Writer w;
    Put(w, m);
    if (only) { Send(only, w, kChanEvents, true); return; }
    for (auto &kv : clients_) if (kv.second.authed) Send(kv.first, w, kChanEvents, true);
}

void Server::SendJobState(const Job &j) {
    JobStateMsg m;
    m.jobId = j.id; m.host = j.host; m.status = j.status; m.step = j.step; m.objective = j.objective; m.text = j.text; m.payout = j.payout; m.members = j.members;
    m.kind = j.kind; m.startAt = (uint32_t)j.startAt;
    wire::Writer w;
    Put(w, m);
    for (auto &kv : clients_) {
        const Client &c = kv.second;
        if (!c.authed) continue;
        if (c.netId == j.host || std::find(j.members.begin(), j.members.end(), c.netId) != j.members.end()) Send(kv.first, w, kChanEvents, true);
    }
}

void Server::CloseJob(uint32_t id, const char *why) {
    auto it = jobs_.find(id);
    if (it == jobs_.end()) return;
    if (it->second.status == kJobRunning || it->second.status == kJobPassed || it->second.status == kJobFailed) {
        // played together: they stay in its session for the results and the next-job vote (2 players at least)
        const Job &j = it->second;
        if (!j.members.empty()) {
            long long until = NowMs() + kAfterJobMs;
            afterJob_[j.host] = {j.id, until, true};
            for (uint16_t id : j.members) afterJob_[id] = {j.id, until, false};
        }
    }
    it->second.status = kJobClosed;
    SendJobState(it->second);
    LOGI("jobs", "-", "job %u \"%s\" closed (%s)", id, it->second.title.c_str(), why);
    jobs_.erase(it);
    SendJobList(nullptr);
    RefreshSessions();
}

void Server::LeaveJobs(uint16_t netId) {
    std::vector<uint32_t> hosted;
    bool changed = false;
    for (auto &kv : jobs_) {
        Job &j = kv.second;
        if (j.host == netId) { hosted.push_back(j.id); continue; }
        auto m = std::find(j.members.begin(), j.members.end(), netId);
        if (m != j.members.end()) { j.members.erase(m); SendJobState(j); changed = true; }
    }
    for (uint32_t id : hosted) CloseJob(id, "host left");
    if (changed && hosted.empty()) SendJobList(nullptr);
    if (changed) RefreshSessions();
}

void Server::HandleJobOpen(Client &c, const JobOpenMsg &m) {
    LeaveJobs(c.netId);   // one job per player, hosting or joined
    Job j;
    j.id = nextJobId_++;
    j.host = c.netId;
    j.title = m.title;
    j.start = m.start;
    j.objective = m.start;
    j.payout = (uint32_t)std::min<long long>(m.payout, cfg_.maxJobPayout);
    j.startedMs = NowMs();
    j.kind = m.kind;
    jobs_[j.id] = j;
    LOGI("jobs", c.name.c_str(), "opened %s %u \"%s\" (payout %u)", j.kind == kJobRace ? "race" : j.kind == kJobDeathmatch ? "deathmatch" : j.kind == kJobSurvival ? "survival" : j.kind == kJobScored ? "event" : "job", j.id, j.title.c_str(), j.payout);
    SendJobState(jobs_[j.id]);
    SendJobList(nullptr);
}

// ---- the Creator: the players' own jobs. Each belongs to who published it first; at most 40 a player, one every 3 s.
void Server::SendCreations(Client *only) {
    CreationListMsg l;
    for (auto &row : db_->ListCreations()) l.list.push_back({row.id, row.kind, row.title, row.author, row.rev});
    wire::Writer w;
    Put(w, l);
    for (auto &kv : clients_) if (kv.second.authed && !kv.second.camera && (!only || &kv.second == only)) Send(kv.first, w, kChanEvents, true);
}
void Server::HandleCreationPublish(Client &c, const CreationPublishMsg &m) {
    auto answer = [&](bool ok, const std::string &why) {
        wire::Writer w; Put(w, CreationResultMsg{(uint8_t)ok, m.id, why});
        for (auto &kv : clients_) if (&kv.second == &c) Send(kv.first, w, kChanEvents, true);
    };
    if (NowMs() - c.creationAt < 3000) return answer(false, "Wait a moment and try again.");
    c.creationAt = NowMs();
    if (m.title.empty() || m.data.size() < 32) return answer(false, "The job is empty.");
    for (unsigned char ch : m.title) if (ch < 32 || ch == '~' || ch == '<' || ch == '|') return answer(false, "The title has characters that can't be used.");
    auto old = db_->GetCreation(m.id);
    if (old && old->authorUuid != c.playerUuid) return answer(false, "This job belongs to another player.");
    if (!old) {
        int mine = 0, all = 0;
        for (auto &row : db_->ListCreations()) { ++all; mine += row.authorUuid == c.playerUuid; }
        if (mine >= 40 || all >= (int)kMaxCreations) return answer(false, "You can't publish more jobs: delete one first.");
    }
    Storage::CreationRow row;
    row.id = m.id; row.kind = m.kind; row.title = m.title; row.author = c.name; row.authorUuid = c.playerUuid; row.data = m.data;
    if (!db_->PutCreation(row)) return answer(false, "The server could not save it.");
    LOGI("creator", c.name.c_str(), "published %s \"%s\" (%s, rev %u, %u bytes)", m.kind.c_str(), m.title.c_str(), m.id.c_str(), row.rev, (unsigned)m.data.size());
    answer(true, "");
    SendCreations(nullptr);
}
void Server::HandleCreationDelete(Client &c, const std::string &id) {
    auto old = db_->GetCreation(id);
    bool ok = old && old->authorUuid == c.playerUuid && db_->DeleteCreation(id);
    if (ok) LOGI("creator", c.name.c_str(), "deleted %s", id.c_str());
    wire::Writer w; Put(w, CreationResultMsg{(uint8_t)ok, id, ok ? "deleted" : "This job is not yours."});
    for (auto &kv : clients_) if (&kv.second == &c) Send(kv.first, w, kChanEvents, true);
    if (ok) SendCreations(nullptr);
}
void Server::HandleCreationRequest(Client &c, const std::string &id) {
    auto row = db_->GetCreation(id);
    if (!row) return;
    wire::Writer w; Put(w, CreationDataMsg{row->id, row->rev, row->data});
    for (auto &kv : clients_) if (&kv.second == &c) Send(kv.first, w, kChanEvents, true);
}

// v14: one player's mod to another's (the apartment buzzer...): only within the sender's session, at most 30 a second
// (10 until 2026-11-11: Arena War's Bomb Ball sends its ball 8 times a second on top of the player's own state)
void Server::HandlePlayerMessage(Client &c, const PlayerMessageMsg &m) {
    long long now = NowMs();
    if (now - c.msgWindowAt > 1000) { c.msgWindowAt = now; c.msgsInWindow = 0; }
    // the client's own kinds ("lo.": vehicle damage, the shared NPCs' events and hand-overs) may come faster than a mod's
    bool own = m.kind.compare(0, 3, kMsgClientPrefix) == 0;
    if (++c.msgsInWindow > (own ? 90 : 30)) { LOGW("msg", c.name.c_str(), "message rate limit"); return; }
    wire::Writer w;
    Put(w, PlayerMessageRelayMsg{c.netId, m.kind, m.text});
    int n = 0;
    for (auto &kv : clients_) {
        Client &o = kv.second;
        if (!o.authed || o.camera || o.netId == c.netId || o.session != c.session) continue;
        if (m.to && o.netId != m.to) continue;
        Send(kv.first, w, kChanEvents, true);
        ++n;
    }
    LOGD("msg", c.name.c_str(), "%s -> %u (%d delivered)", m.kind.c_str(), m.to, n);
}

void Server::HandleJobJoin(Client &c, const JobJoinMsg &m) {
    if (m.jobId == 0) { LeaveJobs(c.netId); return; }
    auto it = jobs_.find(m.jobId);
    if (it == jobs_.end() || it->second.host == c.netId) return;
    Job &j = it->second;
    if (std::find(j.members.begin(), j.members.end(), c.netId) != j.members.end()) { SendJobState(j); return; }
    if (j.members.size() + 1 >= kMaxJobMembers || j.status >= kJobPassed) return;
    bool racing = StartsTogether(j.kind) && j.status == kJobRunning;
    if (racing && NowMs() >= j.startAt) return;   // a race can be joined until its countdown ends
    LeaveJobs(c.netId);
    j.members.push_back(c.netId);
    if (racing) j.racers[c.netId] = {};
    LOGI("jobs", c.name.c_str(), "joined job %u \"%s\"", j.id, j.title.c_str());
    SendJobState(j);
    SendJobList(nullptr);
    RefreshSessions();
}

void Server::PayJob(const Job &j) {
    if (NowMs() - j.startedMs < cfg_.minJobMs) { LOGW("jobs", "-", "job %u \"%s\" passed too quickly: no payout", j.id, j.title.c_str()); return; }
    std::vector<std::pair<uint16_t, uint32_t>> pay;   // netId, amount
    if (j.kind == kJobDeathmatch) {   // everyone who played, by position
        static const double kShare[kMaxJobMembers] = {1.0, 0.75, 0.6, 0.5, 0.4, 0.35, 0.3, 0.25};
        std::vector<RaceEntry> order = RaceOrder(j);
        for (size_t i = 0; i < order.size(); ++i)
            if (order[i].checkpoints || order[i].finishMs) pay.push_back({order[i].netId, (uint32_t)(j.payout * kShare[i < kMaxJobMembers ? i : kMaxJobMembers - 1])});
    } else if (j.kind == kJobSurvival) {   // everyone who started it, by the waves they survived
        for (auto &kv : j.racers) {
            uint32_t waves = kv.second.finishMs & 0xFFFF;
            if (waves > kSurvivalWaves) waves = kSurvivalWaves;
            pay.push_back({kv.first, (uint32_t)((unsigned long long)j.payout * waves / kSurvivalWaves)});
        }
    } else if (j.kind == kJobScored) {   // everyone who started, by position
        static const double kShare[kMaxJobMembers] = {1.0, 0.75, 0.6, 0.5, 0.4, 0.35, 0.3, 0.25};
        std::vector<RaceEntry> order = RaceOrder(j);
        for (size_t i = 0; i < order.size(); ++i) pay.push_back({order[i].netId, (uint32_t)(j.payout * kShare[i < kMaxJobMembers ? i : kMaxJobMembers - 1])});
    } else if (j.kind == kJobRace) {
        static const double kShare[kMaxJobMembers] = {1.0, 0.75, 0.6, 0.5, 0.4, 0.35, 0.3, 0.25};
        std::vector<RaceEntry> order = RaceOrder(j);
        for (size_t i = 0; i < order.size(); ++i) {
            if (!order[i].checkpoints) continue;   // never left the grid
            double share = order[i].finishMs ? kShare[i < kMaxJobMembers ? i : kMaxJobMembers - 1] : 0.1;   // did not finish
            pay.push_back({order[i].netId, (uint32_t)(j.payout * share)});
        }
    } else for (uint16_t id : j.members) pay.push_back({id, j.payout});
    for (auto &pr : pay) {
        uint16_t id = pr.first;
        uint32_t amount = pr.second;
        Client *c = ByNetId(id);
        if (!c || c->characterUuid.empty() || amount == 0) continue;
        long long wallet = 0, bank = 0;
        std::string err, reason = (j.kind == kJobRace ? "Race: " : j.kind == kJobDeathmatch ? "Deathmatch: " : j.kind == kJobSurvival ? "Survival: " : j.kind == kJobScored ? "" : "Job: ") + j.title;
        if (reason.size() > kMaxMoneyReason) reason.resize(kMaxMoneyReason);
        if (!db_->AdjustAccounts(c->characterUuid, 0, (long long)amount, reason, wallet, bank, err)) {
            LOGW("jobs", c->name.c_str(), "payout of job %u failed: %s", j.id, err.c_str());
            continue;
        }
        LOGI("jobs", c->name.c_str(), "paid %u for job %u \"%s\" -> bank %lld", amount, j.id, j.title.c_str(), bank);
        MoneyResultMsg res;   // unsolicited (requestId 0): the client takes the server's balances
        res.ok = true; res.wallet = wallet; res.bank = bank;
        wire::Writer w;
        Put(w, res);
        Send(c->peer, w, kChanEvents, true);
    }
}

// race order: finished first (by time), then by checkpoints passed, then by who got there first
std::vector<RaceEntry> Server::RaceOrder(const Job &j) const {
    std::vector<std::pair<RaceEntry, long long>> rows;
    for (const auto &kv : j.racers)
        if (!kv.second.watching) rows.push_back({RaceEntry{kv.first, kv.second.checkpoints, kv.second.finishMs}, kv.second.atMs});   // (those who only watch: not ranked, not paid)
    if (j.kind == kJobSurvival)   // most kills, then the most waves, then who got there first
        std::sort(rows.begin(), rows.end(), [](const auto &a, const auto &b) {
            if (a.first.checkpoints != b.first.checkpoints) return a.first.checkpoints > b.first.checkpoints;
            if ((a.first.finishMs & 0xFFFF) != (b.first.finishMs & 0xFFFF)) return (a.first.finishMs & 0xFFFF) > (b.first.finishMs & 0xFFFF);
            return a.second < b.second;
        });
    else if (j.kind == kJobDeathmatch)   // most kills, then fewest deaths, then who got there first
        std::sort(rows.begin(), rows.end(), [](const auto &a, const auto &b) {
            if (a.first.checkpoints != b.first.checkpoints) return a.first.checkpoints > b.first.checkpoints;
            if (a.first.finishMs != b.first.finishMs) return a.first.finishMs < b.first.finishMs;
            return a.second < b.second;
        });
    else std::sort(rows.begin(), rows.end(), [](const auto &a, const auto &b) {
        bool fa = a.first.finishMs != 0, fb = b.first.finishMs != 0;
        if (fa != fb) return fa;
        if (fa) return a.first.finishMs < b.first.finishMs;
        if (a.first.checkpoints != b.first.checkpoints) return a.first.checkpoints > b.first.checkpoints;
        return a.second < b.second;
    });
    std::vector<RaceEntry> out;
    for (auto &r : rows) out.push_back(r.first);
    return out;
}

void Server::SendRaceStandings(const Job &j) {
    RaceStandingsMsg m;
    m.jobId = j.id;
    m.entries = RaceOrder(j);
    wire::Writer w;
    Put(w, m);
    for (auto &kv : clients_) {
        const Client &c = kv.second;
        if (c.authed && j.racers.count(c.netId)) Send(kv.first, w, kChanEvents, true);
    }
}

void Server::HandleRaceProgress(Client &c, const RaceProgressMsg &m) {
    for (auto &kv : jobs_) {
        Job &j = kv.second;
        bool watch = m.finishMs == kJobWatching && (j.kind == kJobScored || j.kind == kJobDeathmatch);
        if ((j.kind != kJobRace && j.kind != kJobSurvival && j.kind != kJobScored && !watch) || j.status != kJobRunning) continue;
        auto it = j.racers.find(c.netId);
        if (it == j.racers.end()) continue;
        Job::Racer &r = it->second;
        if (watch) {   // only watching (Arena War's spectator box): out of the standings and of the payout, from before the start on
            if (!r.watching) { r.watching = true; LOGI("jobs", c.name.c_str(), "only watches job %u", j.id); SendRaceStandings(j); }
            return;
        }
        if (r.watching) return;
        if (j.kind == kJobScored) {   // the score as the player's game has it (it can go down); a finish time only once
            if (NowMs() < j.startAt) return;
            bool changed = m.checkpoints != r.checkpoints || (m.finishMs && !r.finishMs);
            if (m.checkpoints != r.checkpoints) { r.checkpoints = m.checkpoints; r.atMs = NowMs(); }
            if (m.finishMs && !r.finishMs) {
                r.finishMs = m.finishMs;
                LOGI("jobs", c.name.c_str(), "finished event %u in %.3f s", j.id, m.finishMs / 1000.0);
            }
            if (changed) SendRaceStandings(j);
            return;
        }
        if (j.kind == kJobSurvival) {   // kills never go back; the waves only grow, the down flag comes and goes
            if (NowMs() < j.startAt || m.checkpoints < r.checkpoints) return;
            uint32_t waves = m.finishMs & 0xFFFF, had = r.finishMs & 0xFFFF;
            if (waves < had) waves = had;
            if (waves > kSurvivalWaves) waves = kSurvivalWaves;
            if (m.checkpoints != r.checkpoints) r.atMs = NowMs();
            r.checkpoints = m.checkpoints;
            r.finishMs = waves | (m.finishMs & kSurvivalDown);
            SendRaceStandings(j);
            return;
        }
        if (r.finishMs || NowMs() < j.startAt) return;              // finished already / before the start
        if (m.checkpoints < r.checkpoints) return;                   // never backwards
        if (m.checkpoints != r.checkpoints) { r.checkpoints = m.checkpoints; r.atMs = NowMs(); }
        if (m.finishMs) {
            r.finishMs = m.finishMs;
            LOGI("jobs", c.name.c_str(), "finished race %u \"%s\" in %.3f s", j.id, j.title.c_str(), m.finishMs / 1000.0);
        }
        SendRaceStandings(j);
        return;
    }
}

void Server::HandleJobUpdate(Client &c, const JobUpdateMsg &m) {
    Job *j = nullptr;
    for (auto &kv : jobs_) if (kv.second.host == c.netId) j = &kv.second;
    if (!j) return;
    bool statusChanged = j->status != m.status;
    bool startStandings = false;
    if (j->status == kJobLobby && m.status == kJobRunning) {
        j->startedMs = NowMs();
        if (StartsTogether(j->kind)) {   // everyone starts together: the countdown ends at startAt
            j->startAt = NowMs() + kRaceStartDelayMs;
            j->startedMs = j->startAt;
            j->racers.clear();
            j->racers[j->host] = {};
            for (uint16_t id : j->members) j->racers[id] = {};
            startStandings = true;   // everyone listed from the start: POSITION 1/2, not 1/1 until the first kill
            LOGI("jobs", c.name.c_str(), "%s %u \"%s\" starts with %d player(s)", j->kind == kJobRace ? "race" : j->kind == kJobDeathmatch ? "deathmatch" : j->kind == kJobScored ? "event" : "survival", j->id, j->title.c_str(), (int)j->racers.size());
        }
    }
    j->status = m.status; j->step = m.step; j->objective = m.objective; j->text = m.text;
    if (startStandings) SendRaceStandings(*j);
    if (m.status == kJobPassed) {
        LOGI("jobs", c.name.c_str(), "job %u \"%s\" passed with %d member(s)", j->id, j->title.c_str(), (int)j->members.size());
        PayJob(*j);
    } else if (m.status == kJobFailed) LOGI("jobs", c.name.c_str(), "job %u \"%s\" failed", j->id, j->title.c_str());
    SendJobState(*j);
    if (m.status >= kJobPassed) { CloseJob(j->id, m.status == kJobPassed ? "passed" : m.status == kJobFailed ? "failed" : "closed by host"); return; }
    if (statusChanged) { SendJobList(nullptr); RefreshSessions(); }
}
