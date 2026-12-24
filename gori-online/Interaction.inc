// ---------------------------------------------------------------- pages of the interaction menu, as Online's am_pi_menu has them:
// Health and Ammo (snacks, body armor, ammo), and the personal vehicle's remote functions
enum { IM_SNACKS = 1230, IM_ARMOR, IM_AMMO, IM_REMOTE };
static int g_imWeapon = 0, g_imDoor = 0;
static bool g_imLights = false;

static void EatSnack(int i) {
    static const int heal[3] = {15, 30, 50};
    if (g_snacks[i] <= 0) { Notify("You have none left. Buy more at any convenience store."); return; }
    int me = Me(), maxh = N<int>(N_GET_ENTITY_MAX_HEALTH, me), h = N<int>(N_GET_ENTITY_HEALTH, me);
    if (h >= maxh) { Notify("Your health is already full."); return; }
    N(N_SET_ENTITY_HEALTH, me, std::min(maxh, h + (maxh - 100) * heal[i] / 100), 0, 0);
    --g_snacks[i]; Save();
}
static void WearArmor(int i) {
    if (g_armors[i] <= 0) { Notify("You have none left. Buy more at Ammu-Nation."); return; }
    if (N<int>(N_GET_PED_ARMOUR, Me()) >= ARMORS[i].armour) { Notify("You are already wearing armor as good as this."); return; }
    N(N_SET_PED_ARMOUR, Me(), ARMORS[i].armour);
    --g_armors[i]; Save();
}
static void DoorToggle(int v, int d) {
    if (N<float>(N_GET_VEHICLE_DOOR_ANGLE_RATIO, v, d) > 0.1f) N(N_SET_VEHICLE_DOOR_SHUT, v, d, 0);
    else N(N_SET_VEHICLE_DOOR_OPEN, v, d, 0, 0);
}
static bool InteractionMenu(const Frame &f, std::string &title, std::string &sub, std::vector<Item> &items) {
    switch ((int)f.id) {
    case IM_SNACKS: {
        title = "Interaction Menu"; sub = "SNACKS";
        static const char *names[3] = {"P's & Q's", "EgoChaser", "Meteorite"}, *desc[3] = {"Restores some of your health.", "Restores more of your health.", "Restores the most health."};
        for (int i = 0; i < 3; ++i) items.push_back({names[i], std::to_string(g_snacks[i]), std::string(desc[i]) + " Sold at convenience stores.", [i] { EatSnack(i); }});
        return true;
    }
    case IM_ARMOR:
        title = "Interaction Menu"; sub = "BODY ARMOR";
        for (int i = 0; i < 5; ++i) items.push_back({ARMORS[i].name, std::to_string(g_armors[i]), "Select to wear it. Sold at Ammu-Nation; you can carry 10 of each.", [i] { WearArmor(i); }});
        return true;
    case IM_AMMO: {
        title = "Interaction Menu"; sub = "AMMO";
        std::vector<int> own;
        for (int i = 0; i < NAMMU_WEAPONS; ++i)
            if (AMMU_WEAPONS[i].rounds > 0 && AMMU_WEAPONS[i].cat != 7 && NB(N<int>(N_HAS_PED_GOT_WEAPON, Me(), Joaat(AMMU_WEAPONS[i].weapon), 0))) own.push_back(i);
        if (own.empty()) { items.push_back({"No weapons", "", "You have no weapon that takes ammo. Buy one at Ammu-Nation.", nullptr}); return true; }
        g_imWeapon = (g_imWeapon % (int)own.size() + (int)own.size()) % (int)own.size();
        const AmmuWeapon &a = AMMU_WEAPONS[own[g_imWeapon]];
        uint32_t w = Joaat(a.weapon);
        int have = N<int>(N_GET_AMMO_IN_PED_WEAPON, Me(), w), most = 0, pack = AmmoPack(w, a.cat);
        N(N_GET_MAX_AMMO, Me(), w, &most);
        int missing = std::max(0, most - have), packs = (missing + pack - 1) / pack, all = packs * a.rounds, n = std::min(pack, missing);
        items.push_back({"Weapon", "< " + WeaponName(a.weapon) + " >", "You have " + std::to_string(have) + " of " + std::to_string(most) + ".", nullptr, nullptr, [](int d) { g_imWeapon += d; }});
        auto buy = [w](int rounds, int price) { if (rounds <= 0) return; PayWhat what("ammo"); if (Pay(price)) { N(N_ADD_AMMO_TO_PED, Me(), w, rounds); Sound("PURCHASE", "HUD_LIQUOR_STORE_SOUNDSET"); } };
        items.push_back({"Full Ammo", missing ? Money(all) : "FULL", "Fill this weapon up.", [buy, missing, all] { buy(missing, all); }});
        items.push_back({"Rounds x " + std::to_string(missing ? n : pack), missing ? Money(a.rounds) : "FULL", "Buy some ammo for this weapon.", [buy, n, p = a.rounds] { buy(n, p); }});
        return true;
    }
    case IM_REMOTE: {
        title = "Interaction Menu"; sub = "REMOTE FUNCTIONS";
        int v = g_personal;
        if (!Exists(v)) { items.push_back({"No personal vehicle", "", "Request one of your vehicles first.", nullptr}); return true; }
        bool away = Dist(Pos(Me()), Pos(v)) > 80.f;
        auto when = [away](std::function<void()> fn) { return [away, fn] { if (away) Notify("You are too far away from your personal vehicle."); else fn(); }; };
        bool on = NB(N<int>(N_GET_IS_VEHICLE_ENGINE_RUNNING, v));
        items.push_back({"Engine", on ? "On" : "Off", "Start or stop your personal vehicle's engine.", when([v, on] { N(N_SET_VEHICLE_KEEP_ENGINE_ON_WHEN_ABANDONED, v, on ? 0 : 1); N(N_SET_VEHICLE_ENGINE_ON, v, on ? 0 : 1, 1, 0); })});
        items.push_back({"Headlights", g_imLights ? "On" : "Off", "Turn the headlights on or off.", when([v] { g_imLights = !g_imLights; N(N_SET_VEHICLE_LIGHTS, v, g_imLights ? 2 : 0); })});
        static const char *names[] = {"All", "Front Left", "Front Right", "Rear Left", "Rear Right", "Hood", "Trunk"};
        std::vector<int> doors;
        for (int d = 0; d < 6; ++d) if (NB(N<int>(N_GET_IS_DOOR_VALID, v, d))) doors.push_back(d);
        if (!doors.empty()) {
            int n = (int)doors.size() + 1; g_imDoor = (g_imDoor % n + n) % n;
            int d = g_imDoor ? doors[g_imDoor - 1] : -1;
            items.push_back({"Doors", std::string("< ") + names[d + 1] + " >", "Select to open or close.", when([v, d, doors] {
                if (d >= 0) { DoorToggle(v, d); return; }
                bool open = false;
                for (int x : doors) open = open || N<float>(N_GET_VEHICLE_DOOR_ANGLE_RATIO, v, x) > 0.1f;
                if (open) N(N_SET_VEHICLE_DOORS_SHUT, v, 0); else for (int x : doors) N(N_SET_VEHICLE_DOOR_OPEN, v, x, 0, 0);
            }), nullptr, [](int k) { g_imDoor += k; }});
        }
        if (NB(N<int>(N_IS_VEHICLE_A_CONVERTIBLE, v, 0))) {
            bool down = N<int>(N_GET_CONVERTIBLE_ROOF_STATE, v) == 2;
            items.push_back({"Convertible Roof", down ? "Down" : "Up", "Raise or lower the roof.", when([v, down] { if (down) N(N_RAISE_CONVERTIBLE_ROOF, v, 0); else N(N_LOWER_CONVERTIBLE_ROOF, v, 0); })});
        }
        bool neon = false;
        for (int k = 0; k < 4; ++k) neon = neon || NB(N<int>(N_GET_VEHICLE_NEON_ENABLED, v, k));
        static bool dark = false;
        if (neon) items.push_back({"Neon Lights", dark ? "Off" : "On", "Turn the neon lights on or off.", when([v] { dark = !dark; N(N_SUPPRESS_NEONS_ON_VEHICLE, v, dark ? 1 : 0); })});
        return true;
    }
    }
    return false;
}
