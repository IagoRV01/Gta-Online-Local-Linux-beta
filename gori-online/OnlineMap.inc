// ---------------------------------------------------------------- The map as GTA Online has it
// In GTA Online every building is in the state building_controller gives it, whatever the story save says: Lester's factory
// whole and with Darnell Bros' own front, the casino with its doors and windows, the FIB tower whole, no crime
// tape, no graffiti... In story mode our game shows the SAVE's states, so while YOU plays the whole table is put in
// Online's (map_states.h, generated), plus the parts building_controller asks for by name; the story's come back after.
#include "map_states.h"
static const int BLD_STORY = 122461;   // Global_114963.f_7268.f_229[id] (an array carries its size first): the story save's states
// building_controller func_133: its first branch is the story's (game mode Global_33815 = -1), the second one Online's
static int OnlineState(int id) {
    for (int one : {14, 62, 70, 71, 73, 76, 86, 94, 173, 179}) if (id == one) return 1;
    return 0;
}
// func_13: what it asks for by name in freemode (businesses' and mansions' parts are in WORLD_IPLS)
static const char *ONLINE_PARTS =
    "hei_dlc_windows_casino;hei_dlc_casino_door;vw_dlc_casino_door;ch_dlc_casino_aircon_broken;ch_h3_casino_cameras;"
    "m24_2_garment_factory;m24_2_garment_factory_door;lr_cs6_08_grave_closed;hei_bi_hw1_13_door;bkr_bi_id1_23_door;"
    "h4_ClubPoster_KeineMusik;h4_ClubPoster_MoodyMann;h4_ClubPoster_PalmsTraxx;tr_tuner_meetup;tr_tuner_race_line;"
    "sf_musicrooftop;sf_phones;sf_franklin;sf_mansionroof;sf_franklin_slidefix;reh_simeonFix;hei_showroom_open;hei_showroom_open_props;"
    "xm3_garage_fix;xm3_warehouse;xm3_collision_fixes;xm3_doc_sign;xm3_sum2_fix;xm3_security_fix;xm3_warehouse_grnd;"
    "m23_2_lifeguard_access;m23_2_tug_collision;m23_2_hei_yacht_collision_fixes;m23_2_legacy_fixes;"
    "m24_1_pizzasigns;m24_1_legacyfixes;m24_2_Prop_M42_HangerDoor_02a;m24_2_legacy_fixes;m24_2_hanger_additions;m24_2_airstrip;"
    "m25_1_legacy_fixes;m25_1_bobcat;m25_1_quikpharma;m25_2_payphones;m25_2_knoway_sign;"
    "m26_1_mp2026_01_additions_exterior_maintenance;m26_1_mp2026_01_additions_kortz_lowerbarriers_up";
static const char *ONLINE_GONE =
    "hei_dlc_casino_door_broken;hei_dlc_casino_aircon;lr_cs6_08_grave_open;hei_showroom_closed;xm3_stash_cams;M23_2_Vinewood_Garage;TrevorsMP;"
    "m26_1_mp2026_01_additions_kortz_lowerbarriers;m23_2_cargoship;m23_2_cargoship_bridge;SUNK_SHIP_FIRE;SpaceInterior;PO1_08_sub_waterplane;"
    // the heists' carrier and yacht: at sea only while a heist uses them (HeistCarrier, HeistYacht)
    "hei_carrier;hei_carrier_int1;hei_carrier_int2;hei_carrier_int3;hei_carrier_int4;hei_carrier_int5;hei_carrier_int6;hei_carrier_LODLights;hei_carrier_DistantLights;"
    "hei_yacht_heist;hei_yacht_heist_Bar;hei_yacht_heist_Bedrm;hei_yacht_heist_Bridge;hei_yacht_heist_enginrm;hei_yacht_heist_Lounge;"
    "hei_yacht_heist_bar_lod;hei_yacht_heist_bedrm_lod;hei_yacht_heist_bridge_lod;hei_yacht_heist_enginrm_lod;hei_yacht_heist_lod;hei_yacht_heist_lounge_lod;hei_yacht_heist_slod";
struct MapWant { std::string part; bool on; int id; };
static std::vector<MapWant> g_mapWant;          // Online's map, one line a part
static std::vector<std::pair<std::string, bool>> g_mapStory;   // what this changed, as the story had it
static bool g_mapOnline = false;
static bool PartOn(const char *p) { return NB(N<int>(N_IS_IPL_ACTIVE, p)); }
static void MapWants() {
    if (!g_mapWant.empty()) return;
    auto want = [](const std::string &p, bool on, int id) {
        if (p.empty()) return;
        for (MapWant &w : g_mapWant) if (Joaat(w.part.c_str()) == Joaat(p.c_str())) { w.on |= on; return; }   // two buildings may share a part
        g_mapWant.push_back({p, on, id});
    };
    for (const MapState &s : MAP_STATES) if (s.type == 1) {
        int st = OnlineState(s.id);
        for (int i = 0; i < 3; ++i) want(s.part[i], i == st, s.id);
        want(s.extra, st == 0, s.id);
    }
    for (auto &p : Split(ONLINE_PARTS, ';')) want(p, true, -1);
    for (auto &p : Split(ONLINE_GONE, ';')) want(p, false, -1);
}
static bool MapFix(const MapWant &w) {
    bool on = PartOn(w.part.c_str());
    if (on == w.on) return false;
    bool known = false;
    for (auto &s : g_mapStory) known |= s.first == w.part;
    if (!known) g_mapStory.push_back({w.part, on});
    N(w.on ? N_REQUEST_IPL : N_REMOVE_IPL, w.part.c_str());
    return true;
}
static void MapSwaps(bool online) {   // the FIB tower's damaged model
    for (const MapState &s : MAP_STATES) if (s.type == 4) {
        uint64_t *g = GlobalPtr(BLD_STORY + s.id);
        bool dmg = !online && g && (int)*g == 1;
        if (dmg) N(N_CREATE_MODEL_SWAP, s.x, s.y, s.z, 50.f, Joaat(s.part[0]), Joaat(s.part[1]), 1);
        else N(N_REMOVE_MODEL_SWAP, s.x, s.y, s.z, 50.f, Joaat(s.part[1]), Joaat(s.part[0]), 0);
    }
}
static void MapGoOnline() {
    MapWants();
    std::string on, off;
    for (const MapWant &w : g_mapWant) if (MapFix(w)) (w.on ? on : off) += " " + w.part;
    MapSwaps(true);
    g_mapOnline = true;
    Log("map: Online's; put:%s", on.c_str());
    Log("map: Online's; gone:%s", off.c_str());
}
static void MapGoStory() {
    for (auto &s : g_mapStory) N(s.second ? N_REQUEST_IPL : N_REMOVE_IPL, s.first.c_str());
    MapSwaps(false);
    Log("map: the story's again (%d parts)", (int)g_mapStory.size());
    g_mapStory.clear();
    g_mapOnline = false;
}
static void OnlineMapTick(bool ready) {
    bool want = ready && YouActive() && g_optMpMap;
    if (want != g_mapOnline) {
        if (NB(N<int>(N_IS_PLAYER_SWITCH_IN_PROGRESS))) return;
        if (want) MapGoOnline(); else if (!YouActive()) MapGoStory();
        return;
    }
    if (!g_mapOnline || g_mActive || g_inside >= 0) return;
    // a mission's or an interior's change left behind: one part looked at every few frames
    static size_t i = 0; static int at = 0;
    if (Now() - at < 100) return;
    at = Now();
    const MapWant &w = g_mapWant[i++ % g_mapWant.size()];
    if (MapFix(w)) Log("map: %s %s again", w.part.c_str(), w.on ? "put" : "taken off");
}
