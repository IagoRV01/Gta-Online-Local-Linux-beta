// ---------------------------------------------------------------- Your vehicles on the map, as GTA Online shows them
// White, with the vehicle's own icon where it has one, turning with it for the icons that point somewhere (freemode.ysc
// func_2033), and gone while you are in it.
#include "veh_blips.h"
static int VehSprite(uint32_t m) {
    static std::map<uint32_t, int> t;
    if (t.empty()) for (const VehBlip &b : VEH_BLIPS) t[Joaat(b.model)] = b.sprite;
    auto it = t.find(m);
    if (it != t.end()) return it->second;
    if (NB(N<int>(N_IS_THIS_MODEL_A_BICYCLE, m))) return 859;
    if (NB(N<int>(N_IS_THIS_MODEL_A_BIKE, m))) return 226;
    if (NB(N<int>(N_IS_THIS_MODEL_A_HELI, m))) return 64;
    if (NB(N<int>(N_IS_THIS_MODEL_A_BOAT, m))) return 410;
    if (NB(N<int>(N_IS_THIS_MODEL_A_PLANE, m))) return 423;
    if (NB(N<int>(N_IS_THIS_MODEL_A_QUADBIKE, m))) return 512;
    return 225;
}
static bool VehBlipTurns(int s) {
    for (int k : {421, 424, 423, 426, 427, 533, 534, 558, 562, 460, 572, 573, 575, 577, 578, 579, 580, 581, 582, 583, 584, 585, 598, 600, 601, 633, 634, 640,
                  667, 646, 613, 742, 760, 404, 758, 747, 748, 307, 861, 865, 916, 917}) if (k == s) return true;
    return false;
}
static const char *VehBlipName(uint32_t m) {
    return NB(N<int>(N_IS_THIS_MODEL_A_HELI, m)) || NB(N<int>(N_IS_THIS_MODEL_A_PLANE, m)) ? "Personal Aircraft" : "Personal Vehicle";
}
struct OwnBlip { int veh, other; };              // other: a trailer's cab (or the trailer of a cab), being in either hides it
static std::map<int, OwnBlip> g_ownBlips;        // blip -> vehicle
static int OwnVehBlip(int v, const char *name, int other = 0) {
    uint32_t m = (uint32_t)N<int>(N_GET_ENTITY_MODEL, v);
    int b = AddBlip(v, VehSprite(m), 0, name ? name : VehBlipName(m));
    N(N_SET_BLIP_PRIORITY, b, 7);
    g_ownBlips[b] = {v, other};
    return b;
}
static void VehBlipsTick() {
    int in = InAnyVehicle() ? MyVehicle() : 0;
    for (auto it = g_ownBlips.begin(); it != g_ownBlips.end();) {
        int b = it->first;
        if (!NB(N<int>(N_DOES_BLIP_EXIST, b)) || !Exists(it->second.veh)) { it = g_ownBlips.erase(it); continue; }
        bool inside = in && (in == it->second.veh || in == it->second.other);
        N(N_SET_BLIP_DISPLAY, b, inside ? 0 : 4);
        if (!inside && VehBlipTurns(N<int>(N_GET_BLIP_SPRITE, b))) N(N_SET_BLIP_ROTATION, b, (int)std::lround(N<float>(N_GET_ENTITY_HEADING, it->second.veh)));
        ++it;
    }
}
