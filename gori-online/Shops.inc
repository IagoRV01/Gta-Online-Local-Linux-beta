// ---------------------------------------------------------------- Los Santos Customs and Ammu-Nation for YOU
// The story shops (carmod_shop / gunclub_shop, launched by shop_controller) are written for Michael, Franklin
// and Trevor: with GTA Local Online's freemode character they do not work, so while YOU plays they are stopped
// and Gori runs GTA Online's versions: the Vehicle Workshop menu at every LS Customs (Online prices, saved on
// the personal vehicle) and gunclub_shop's multiplayer catalogue at every Ammu-Nation counter (ammunation.h).
// Both pay like Online shops: cash first, then the bank.
#include "ammunation.h"
enum { SH_AMMU = 190, SH_AMMUCAT, SH_ARMOR };
struct ShopSpot { const char *name; float x, y, z; };
// LS Customs: in front of each garage door (the car stays there while it is modified)
static const ShopSpot LSC_SPOTS[] = {
    {"Los Santos Customs", -365.4f, -131.8f, 37.9f},        // Burton
    {"Los Santos Customs", 731.8f, -1088.9f, 22.2f},        // La Mesa
    {"Los Santos Customs", -1155.5f, -2005.4f, 13.2f},      // LSIA
    {"Los Santos Customs", 1175.0f, 2640.0f, 37.8f},        // Route 68, Harmony
    {"Beeker's Garage", 110.9f, 6626.4f, 31.8f},            // Paleto Bay
    {"Benny's Original Motor Works", -205.0f, -1310.0f, 31.0f},
};
// Ammu-Nation: the counters (carmod_shop.c's shop table, shops 28-38)
static const ShopSpot AMMU_SPOTS[] = {
    {"Ammu-Nation", 23.6862f, -1106.4612f, 29.9159f}, {"Ammu-Nation", 1693.5724f, 3761.6008f, 34.8242f},
    {"Ammu-Nation", 252.8583f, -51.6284f, 70.06f}, {"Ammu-Nation", 841.0564f, -1034.7616f, 28.3137f},
    {"Ammu-Nation", -330.2908f, 6085.548f, 31.5737f}, {"Ammu-Nation", -660.9294f, -934.1031f, 21.9481f},
    {"Ammu-Nation", -1304.9764f, -395.8181f, 36.8147f}, {"Ammu-Nation", -1117.6122f, 2700.264f, 18.673f},
    {"Ammu-Nation", -3172.5115f, 1089.4125f, 20.9576f}, {"Ammu-Nation", 2566.5918f, 293.1332f, 108.8538f},
    {"Ammu-Nation", 808.8609f, -2158.5078f, 29.7379f},
};
static const char *AMMU_CATS[] = {"", "Submachine Guns", "Shotguns", "Assault Rifles", "Sniper Rifles", "Machine Guns", "Heavy Weapons",
                                  "Melee", "Pistols", "Throwables", "Jerry Can"};
static const int AMMU_CAT_ORDER[] = {7, 8, 1, 2, 3, 5, 4, 6, 9, 10};
static const struct { const char *name; int price, armour; } ARMORS[] = {{"Super Light Armor", 500, 20}, {"Light Armor", 1000, 40},
    {"Standard Armor", 1500, 60}, {"Heavy Armor", 2000, 80}, {"Super Heavy Armor", 2500, 100}};
static int g_shopNext = 0;

static int NearShop(const ShopSpot *spots, int n, float range) {
    Vec3 p = Pos(Me());
    for (int i = 0; i < n; ++i)
        if (std::hypot(p.x - spots[i].x, p.y - spots[i].y) < range && std::fabs(p.z - spots[i].z) < 4.f) return i;
    return -1;
}
// rounds bought at a time: two magazines (thrown weapons: one)
static int AmmoPack(uint32_t w, int cat) {
    if (cat == 9 || cat == 10) return 1;
    int clip = N<int>(N_GET_MAX_AMMO_IN_CLIP, Me(), w, 1);
    return std::max(1, clip) * 2;
}

// ---- LS Customs
static void LscStart(int shop) {
    int v = MyVehicle(), me = Me();
    if (!Exists(v) || N<int>(N_GET_PED_IN_VEHICLE_SEAT, v, -1, 0) != me) return;
    g_lscAt = shop;
    g_wsVeh = v;
    g_wsIdx = v == g_personal ? g_personalIdx : -1;
    // the value Online's mod prices are based on: the catalogue price of the model
    g_wsValue = 0;
    uint32_t model = (uint32_t)N<int>(N_GET_ENTITY_MODEL, v);
    auto it = g_catByHash.find(model);
    if (it != g_catByHash.end()) g_wsValue = g_cat[it->second].price;
    N(N_SET_VEHICLE_FORWARD_SPEED, v, 0.f);
    N(N_FREEZE_ENTITY_POSITION, v, 1);
    N(N_SET_VEHICLE_ENGINE_ON, v, 0, 1, 1);
    Sound("SELECT", "HUD_FRONTEND_DEFAULT_SOUNDSET");
    g_menuOpen = true; g_stack.clear(); Open((MenuId)SM_TUNE);
    Log("lsc: %s, vehicle %d (garage %d, value %d)", LSC_SPOTS[shop].name, v, g_wsIdx, g_wsValue);
}
static void LscFinish() {   // from SpvWorkshopFinish
    int v = g_wsVeh;
    if (Exists(v)) {
        N(N_FREEZE_ENTITY_POSITION, v, 0);
        N(N_SET_VEHICLE_ENGINE_ON, v, 1, 1, 0);
        if (g_wsIdx >= 0) Notify("Your ~b~personal vehicle~s~'s modifications are saved.");
    }
    g_lscAt = -1;
}
static int RepairPrice(int v) {
    float body = N<float>(N_GET_VEHICLE_BODY_HEALTH, v), eng = N<float>(N_GET_VEHICLE_ENGINE_HEALTH, v);
    float dmg = std::max(0.f, 1000.f - body) + std::max(0.f, 1000.f - eng);
    if (dmg < 1.f && !NB(N<int>(N_ARE_ALL_VEHICLE_WINDOWS_INTACT, v))) dmg = 50.f;
    return dmg < 1.f ? 0 : std::max(100, (int)(dmg * 2.f / 50.f) * 50);
}
static void LscItems(std::vector<Item> &items) {   // added on top of the Vehicle Workshop menu at LS Customs
    int v = g_wsVeh;
    if (!Exists(v)) return;
    int price = RepairPrice(v);
    if (price > 0)
        items.insert(items.begin(), {"Repair", Money(price), "Fix the body, the engine and the windows.", [price] {
            int v2 = g_wsVeh; if (!Exists(v2)) return;
            PayWhat what("vehicle repair");
            if (!Pay(price)) return;
            N(N_SET_VEHICLE_FIXED, v2); N(N_SET_VEHICLE_DEFORMATION_FIXED, v2); N(N_SET_VEHICLE_DIRT_LEVEL, v2, 0.f);
            Sound("PURCHASE", "HUD_LIQUOR_STORE_SOUNDSET");
        }});
    if (g_wsIdx < 0)
        items.insert(items.begin(), {"Not your personal vehicle", "", "Modifications on other vehicles are not saved. Buy vehicles on the vehicle websites.", nullptr});
}

// ---- Ammu-Nation
// the weapon being looked at, turning in front of the camera, and its four bars under the menu, as in Online's shop
static uint32_t g_ammuShow = 0; static int g_ammuObj = 0; static uint32_t g_ammuObjOf = 0; static float g_ammuSize = 1.f;
static bool AmmuLooking() { return g_menuOpen && !g_stack.empty() && (int)g_stack.back().id == SH_AMMUCAT && g_ammuShow; }
static void AmmuShowTick() {
    if (!AmmuLooking()) { if (g_ammuObj) DeleteEntity(g_ammuObj); g_ammuObj = 0; g_ammuObjOf = g_ammuShow = 0; return; }
    if (g_ammuObjOf != g_ammuShow) {
        if (g_ammuObj) DeleteEntity(g_ammuObj);
        g_ammuObj = 0;
        N(N_REQUEST_WEAPON_ASSET, g_ammuShow, 31, 0);
        if (!NB(N<int>(N_HAS_WEAPON_ASSET_LOADED, g_ammuShow))) return;
        Vec3 p = Pos(Me());
        g_ammuObj = N<int>(N_CREATE_WEAPON_OBJECT, g_ammuShow, 1, p.x, p.y, p.z + 2.f, 1, 1.f, 0, 0, 0);
        g_ammuObjOf = g_ammuShow;
        if (g_ammuObj) {
            Vec3 mn{}, mx{}; N(N_GET_MODEL_DIMENSIONS, N<uint32_t>(N_GET_ENTITY_MODEL, g_ammuObj), &mn, &mx);
            g_ammuSize = std::max(0.2f, std::min(1.4f, std::max(mx.x - mn.x, std::max(mx.y - mn.y, mx.z - mn.z))));
        }
        if (g_ammuObj) { N(N_SET_ENTITY_COLLISION, g_ammuObj, 0, 0); N(N_FREEZE_ENTITY_POSITION, g_ammuObj, 1); }
        N(N_REMOVE_WEAPON_ASSET, g_ammuShow);
    }
    if (!Exists(g_ammuObj)) return;
    Vec3 c = N<Vec3>(N_GET_GAMEPLAY_CAM_COORD), a = N<Vec3>(N_GET_GAMEPLAY_CAM_ROT, 2);
    float h = a.z * 0.0174533f, v = a.x * 0.0174533f, d = 0.45f + g_ammuSize * 1.05f, right = d * 0.27f;   // the same size on screen for a knife and a rocket launcher
    Vec3 f = V3(-std::sin(h) * std::cos(v), std::cos(h) * std::cos(v), std::sin(v));
    N(N_SET_ENTITY_COORDS_NO_OFFSET, g_ammuObj, c.x + f.x * d + std::cos(h) * right, c.y + f.y * d + std::sin(h) * right, c.z + f.z * d + 0.08f, 0, 0, 0);
    N(N_SET_ENTITY_ROTATION, g_ammuObj, 0.f, 0.f, std::fmod(Now() / 25.f, 360.f), 2, 1);
}
static void AmmuStats(float left, float y, float w) {
    if (!AmmuLooking()) return;
    long long s[5] = {0};
    if (!NB(N<int>(N_GET_WEAPON_HUD_STATS, g_ammuShow, s))) return;
    static const struct { const char *name; int at; } B[] = {{"Damage", 0}, {"Fire Rate", 1}, {"Accuracy", 3}, {"Range", 4}};
    const float rh = 0.0285f, h = 4 * rh + 0.01f;
    y += 0.0035f;
    Rect(left + w / 2, y + h / 2, w, h, 0, 0, 0, 190);
    for (int i = 0; i < 4; ++i) {
        float ry = y + 0.005f + rh * i, bx = left + 0.085f, bw = w - 0.092f, k = std::max(0.f, std::min(1.f, (int)s[B[i].at] / 100.f));
        Text(B[i].name, left + 0.005f, ry + 0.001f, 0.31f, 0, 245, 245, 245, 255, 1);
        for (int j = 0; j < 5; ++j) {   // five cells
            float cw = bw / 5.f, x0 = bx + cw * j, fill = std::max(0.f, std::min(1.f, k * 5.f - j)), ww = cw - 0.0018f;
            Rect(x0 + ww / 2, ry + 0.0135f, ww, 0.0075f, 90, 90, 90, 200);
            if (fill > 0.f) Rect(x0 + ww * fill / 2, ry + 0.0135f, ww * fill, 0.0075f, 245, 245, 245, 255);
        }
    }
}
static void AmmuBuy(int i) {
    const AmmuWeapon &a = AMMU_WEAPONS[i];
    uint32_t w = Joaat(a.weapon);
    int me = Me();
    bool owned = NB(N<int>(N_HAS_PED_GOT_WEAPON, me, w, 0));
    if (owned && a.cat == 7) return;   // melee: nothing more to buy
    int price = owned ? a.rounds : a.price;   // ammunation.h: "rounds" is the ammo price of the weapon
    if (owned && price <= 0) return;
    PayWhat what(owned ? "ammo" : "weapon");
    if (price > 0 && !Pay(price)) return;
    int pack = AmmoPack(w, a.cat);
    if (owned) N(N_ADD_AMMO_TO_PED, me, w, pack);
    else N(N_GIVE_WEAPON_TO_PED, me, w, a.cat == 7 ? 1 : pack, 0, 1);
    Sound("PURCHASE", "HUD_LIQUOR_STORE_SOUNDSET");
}
static bool ShopsMenu(const Frame &f, std::string &title, std::string &sub, std::vector<Item> &items) {
    int me = Me();
    switch ((int)f.id) {
    case SH_AMMU: {
        title = "Ammu-Nation"; sub = "WEAPONS";
        for (int c : AMMU_CAT_ORDER) items.push_back({AMMU_CATS[c], ">", "", [c] { Open((MenuId)SH_AMMUCAT, c); }});
        items.push_back({"Armor", ">", "Body armor.", [] { Open((MenuId)SH_ARMOR); }});
        items.push_back({"Parachute", Money(500), "A parachute: jump from high enough and open it.", [] {
            PayWhat what("parachute");
            if (Pay(500)) { N(N_GIVE_WEAPON_TO_PED, Me(), Joaat("GADGET_PARACHUTE"), 1, 0, 0); Sound("PURCHASE", "HUD_LIQUOR_STORE_SOUNDSET"); }
        }});
        items.push_back({"Weapon Workshop", ">", "Upgrades, tints and attachments for the weapons you own.", [] { Open((MenuId)SM_WWS); }});
        return true;
    }
    case SH_AMMUCAT: {
        int c = f.param;
        title = AMMU_CATS[c]; sub = "AMMU-NATION";
        std::vector<int> list;
        for (int i = 0; i < NAMMU_WEAPONS; ++i)
            if (AMMU_WEAPONS[i].cat == c && NB(N<int>(N_IS_WEAPON_VALID, Joaat(AMMU_WEAPONS[i].weapon)))) list.push_back(i);
        std::sort(list.begin(), list.end(), [](int a, int b) { return AMMU_WEAPONS[a].price < AMMU_WEAPONS[b].price; });
        for (int i : list) {
            const AmmuWeapon &a = AMMU_WEAPONS[i];
            uint32_t w = Joaat(a.weapon);
            bool owned = NB(N<int>(N_HAS_PED_GOT_WEAPON, me, w, 0));
            std::string right = !owned ? Money(a.price) : c == 7 ? "#gunclub" : a.rounds > 0 ? "Ammo " + Money(a.rounds) : "#gunclub";
            std::string about = WeaponDesc(a.weapon);
            std::string desc = !owned ? (about.empty() ? "Buy it." : about) : c == 7 ? "You own it." : "Buy " + std::to_string(AmmoPack(w, c)) + (c == 9 || c == 10 ? "" : " rounds") + ".";
            items.push_back({WeaponName(a.weapon), right, desc, [i] { AmmuBuy(i); }, [w] { g_ammuShow = w; }});
        }
        if (items.empty()) items.push_back({"Nothing for sale", "", "", nullptr});
        return true;
    }
    case SH_ARMOR: {
        title = "Armor"; sub = "AMMU-NATION";
        int cur = N<int>(N_GET_PED_ARMOUR, me);
        for (int i = 0; i < 5; ++i) {   // worn at once if it is better than yours, else carried (10 of each at most)
            bool full = g_armors[i] >= 10 && cur >= ARMORS[i].armour;
            items.push_back({ARMORS[i].name, full ? "FULL" : Money(ARMORS[i].price), "You carry " + std::to_string(g_armors[i]) + " of 10. Wear them from the interaction menu.", [i, full] {
                if (full) return;
                PayWhat what("armor");
                if (!Pay(ARMORS[i].price)) return;
                if (N<int>(N_GET_PED_ARMOUR, Me()) < ARMORS[i].armour) N(N_SET_PED_ARMOUR, Me(), ARMORS[i].armour); else { ++g_armors[i]; Save(); }
                Sound("PURCHASE", "HUD_LIQUOR_STORE_SOUNDSET");
            }});
        }
        return true;
    }
    }
    return false;
}

// the clerk behind each counter (gunclub_shop spawns him; it is stopped while YOU plays)
static int g_clerk = 0, g_clerkShop = -1;
static void AmmuClerkTick() {
    Vec3 p = Pos(Me());
    int shop = -1;
    for (int i = 0; i < (int)(sizeof AMMU_SPOTS / sizeof *AMMU_SPOTS); ++i)
        if (Dist(p, V3(AMMU_SPOTS[i].x, AMMU_SPOTS[i].y, AMMU_SPOTS[i].z)) < 60.f) shop = i;
    if (shop != g_clerkShop && Exists(g_clerk)) DeleteEntity(g_clerk);
    g_clerkShop = shop;
    if (shop < 0) return;
    if (!Exists(g_clerk)) {
        static const bool country[11] = {false, true, false, false, true, false, false, true, true, true, false};
        uint32_t m = Joaat(country[shop] ? "s_m_m_ammucountry" : "s_m_y_ammucity_01");
        if (!LoadModel(m)) return;
        const ShopSpot &s = AMMU_SPOTS[shop];
        g_clerk = N<int>(N_CREATE_PED, 4, m, s.x, s.y, s.z - 0.9f, 0.f, 0, 0);
        N(N_SET_MODEL_AS_NO_LONGER_NEEDED, m);
        if (!g_clerk) return;
        N(N_SET_ENTITY_AS_MISSION_ENTITY, g_clerk, 1, 1);
        N(N_SET_BLOCKING_OF_NON_TEMPORARY_EVENTS, g_clerk, 1);
        N(N_SET_ENTITY_INVINCIBLE, g_clerk, 1);
        N(N_SET_PED_DEFAULT_COMPONENT_VARIATION, g_clerk);
        N(N_FREEZE_ENTITY_POSITION, g_clerk, 1);
    }
    if (Dist(p, Pos(g_clerk)) < 9.f) {   // he is held behind the counter, so a turning task does nothing: turned by hand
        Vec3 c = Pos(g_clerk);
        float want = std::atan2(-(p.x - c.x), p.y - c.y) * 57.29578f, h = N<float>(N_GET_ENTITY_HEADING, g_clerk);
        float d = std::fmod(want - h + 900.f, 360.f) - 180.f, step = 160.f * N<float>(N_GET_FRAME_TIME);
        if (std::fabs(d) > 4.f) N(N_SET_ENTITY_HEADING, g_clerk, h + std::max(-step, std::min(step, d)));
    }
}
static void ShopsTick() {
    AmmuShowTick();
    if (!YouActive()) { if (Exists(g_clerk)) DeleteEntity(g_clerk); return; }
    AmmuClerkTick();
    // the story shop scripts misbehave with the freemode character: Gori's shops replace them (and the story's race launcher has no place in Online)
    if (Now() > g_shopNext) {
        g_shopNext = Now() + 1000;
        for (const char *s : {"carmod_shop", "gunclub_shop", "clothes_shop_sp", "hairdo_shop_sp", "tattoo_shop", "mask_shop", "launcher_racing"})
            if (N<int>(N_GET_NUMBER_OF_THREADS_RUNNING_THE_SCRIPT_WITH_THIS_HASH, Joaat(s)) > 0) { N(N_TERMINATE_ALL_SCRIPTS_WITH_THIS_NAME, s); Log("shops: stopped %s (YOU uses Gori's shop)", s); }
    }
    if (g_menuOpen || g_lscAt >= 0 || g_mActive) return;
    int me = Me();
    if (InAnyVehicle()) return;   // LS Customs and Benny's: ModShop.inc (drive into the garage)
    int s = NearShop(AMMU_SPOTS, (int)(sizeof AMMU_SPOTS / sizeof *AMMU_SPOTS), 3.f);
    if (s < 0 || Dead(me)) return;
    Help("Press ~INPUT_CONTEXT~ to browse Ammu-Nation.");
    if (JustPressed(51)) { g_menuOpen = true; g_stack.clear(); Open((MenuId)SH_AMMU); }
}
