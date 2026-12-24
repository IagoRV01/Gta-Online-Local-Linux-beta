// GodEye 2 (2026-12-23): the newer actions in this player's world, beside godeye.cpp's: the police helicopter, spike strips,
// the hacks on a car (EMP, brakes, traffic gone mad), the jammed radar, supply crates, marks on the map, and the host's help
// (move, heal). All on this player's own game, like the rest.
#pragma once
#include <string>
#include <vector>
#include "engine/gta.h"
#include "protocol/protocol.h"

namespace godeye {

bool MoreAction(const proto::GodEyeActionMsg &m, int me);   // true: it was one of these
void MoreFrame(int me);
void MoreEnd();

namespace shared {   // godeye.cpp's own tools
int Car(uint32_t model, const gta::Vec3 &p, float heading);
int Cop(uint32_t model, int veh, int seat, const gta::Vec3 &p, float heading);
int Blip(int entity, int colour);
void Fight(int ped, int me);   // an officer attacks the player
void Calm(int ped, int me);    // and stops for good
bool RoadAhead(int me, float metres, gta::Vec3 &node, float &heading, gta::Vec3 &away);   // along the road the player is on
const std::vector<int> &Vehicles();   // every vehicle the game has now
float Dist(const gta::Vec3 &a, const gta::Vec3 &b);
}  // namespace shared

}  // namespace godeye
