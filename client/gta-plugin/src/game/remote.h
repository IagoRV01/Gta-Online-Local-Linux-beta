// Remote players (Phase 4): one puppet freemode ped per other player, driven from server snapshots
// through an interpolation buffer (100 ms behind, dead reckoning up to 250 ms). Peds walk/run with
// tasks so animations look natural; large errors snap. Each puppet has a named blip and a name tag.
#pragma once
#include <string>
#include <vector>
#include "protocol/protocol.h"

namespace remote {

void Init();                       // installs the net::OnGameMessage handler
void SetSelf(uint16_t netId);      // our own netId (never drawn)
void Frame();                      // every frame while YOU is active and online
void Clear();                      // deletes every puppet (leaving YOU / disconnect)
int Count();
// Spectator camera that follows a remote player (name prefix, "" = first). false if none found.
bool Spectate(const std::string &namePrefix);
void StopSpectate();
uint16_t NetIdOfPed(int ped);      // remote player driving/owning this ped, 0 if none
bool IsPuppetEntity(int e);
std::vector<int> WantedPuppets();  // v17: the puppets of the players who have a wanted level (our police go for them)        // a remote player's puppet ped or vehicle (v15: never streamed as population)
void Busy(uint16_t netId, int ms);  // v18 its puppet is at a task of ours (a carjacking): not driven from the stream for ms
std::string NameOf(uint16_t netId); // account name of a remote player ("player N" if unknown)
double ServerNowMs();                // the server's clock (ms) as estimated from the snapshots, -1 before the first one
int PedOf(const std::string &namePrefix);
int PedOfNetId(uint16_t netId);    // the puppet of that player (0 if not spawned)
int VehOfNetId(uint16_t netId);    // the vehicle that player drives (0 if none)
void SeeAllSessions(bool on);      // camera clients (Phase 12): draw the players of every session
int LookPed(uint16_t netId, float x, float y, float z);   // a frozen copy of a player who is far away, for their picture; 0 while the model loads
struct Row { uint16_t netId; std::string name; int wanted; int rank; bool passive; int ped; };
std::vector<Row> Rows();           // for the player list (HUD): the players in our session only
// v11 player info: our rank and InfoFlags (from Gori through the exports), sent when they change;
// the session the server put us in (players of other sessions are not drawn).
void SetMyInfo(int rank, int flags);
void Highlight(uint16_t netId, int ms);
void SetOrg(uint16_t netId, int hud, int tag, const char *name);   // Gori's organisations: the colour of a player (0: yourself)
void SetNameTags(bool on);
int OrgHud(uint16_t netId);
int PedOf(uint16_t netId);                // the player's puppet ped here, 0 if none
void HoldPuppets(int ms);                 // a cutscene animates them: no network driving for ms (renewed while it plays)   // "Highlight Player": the blip flashes for a while
int MyRank();
int MyFlags();
uint32_t MySession();
std::string PlayersText();         // "netId|name|rank|flags|session" per line, every known player (Gori's menus)

}  // namespace remote
