// ---------------------------------------------------------------- The engine's own story-mode leftovers, switched to GTA Online's
// While you are YOU: the weapon and radio wheels do not slow the world down and use the network player's screen effect and
// colour instead of Michael's, the radar has Online's two bars (health and armour, no special ability), and story mode's own
// functions (special abilities, the character wheel, slow-motion stunt jumps, cheats) are off. Everything is put back for the
// story characters. Found by pattern in the running game; an unknown build is left alone.
static uint8_t *EoFind(const char *pat) {
    static uint8_t *base = (uint8_t *)GetModuleHandleA(nullptr);
    std::vector<int> p;
    for (const char *c = pat; *c;) { if (*c == ' ') { ++c; continue; } if (*c == '?') { p.push_back(-1); ++c; continue; } p.push_back((int)strtol(std::string(c, 2).c_str(), nullptr, 16)); c += 2; }
    auto *nt = (IMAGE_NT_HEADERS *)(base + ((IMAGE_DOS_HEADER *)base)->e_lfanew);
    auto *sec = IMAGE_FIRST_SECTION(nt);
    uint8_t *found = nullptr;
    for (int s = 0; s < nt->FileHeader.NumberOfSections; ++s) {
        if (!(sec[s].Characteristics & IMAGE_SCN_MEM_EXECUTE)) continue;
        uint8_t *a = base + sec[s].VirtualAddress, *e = a + sec[s].Misc.VirtualSize - p.size();
        for (; a < e; ++a) {
            if (*a != p[0]) continue;
            size_t k = 1; while (k < p.size() && (p[k] < 0 || a[k] == p[k])) ++k;
            if (k == p.size()) { if (found) return nullptr; found = a; }   // two places: not the one we know
        }
    }
    return found;
}
struct EoPatch { uint8_t *at = nullptr; std::vector<uint8_t> on, off; };
static void EoWrite(uint8_t *at, const std::vector<uint8_t> &b) {
    DWORD old = 0;
    if (!at || !VirtualProtect(at, b.size(), PAGE_EXECUTE_READWRITE, &old)) return;
    memcpy(at, b.data(), b.size());
    VirtualProtect(at, b.size(), old, &old);
    FlushInstructionCache(GetCurrentProcess(), at, b.size());
}
static std::vector<EoPatch> g_eoPatches;
static int *g_eoColour = nullptr;       // the HUD colour of the character being played (143 Michael, 144 Franklin, 145 Trevor)
static int g_eoState = -1, g_eoStoryColour = 143, g_eoBarsAt = 0;
static float *g_eoAlpha = nullptr;      // the radar map's opacity (visualsettings UI.minimap.alpha, 0.6)
static float g_eoStoryAlpha = 0.6f;
static void (*g_eoSetup)(bool) = nullptr;   // sends the radar its bars (true: a network game's)
static void EoInit() {
    auto add = [](const char *pat, int off, std::vector<uint8_t> on, const char *what) {
        uint8_t *a = EoFind(pat);
        if (!a) { Log("engine: %s not found", what); return (uint8_t *)nullptr; }
        EoPatch p; p.at = a + off; p.on = on; p.off.assign(p.at, p.at + on.size()); g_eoPatches.push_back(p);
        return a;
    };
    // the wheels' slow motion: the time scale stays 1, as in a network game
    add("83 FA 01 75 18 38 05 ? ? ? ? 0F 45 F8 38 51 64 74 19", 11, {0x8B, 0xF8, 0x90}, "wheel time scale");
    // the wheels' screen effect: the network player's (ped type 2) instead of the character's
    uint8_t *w = add("48 8B D8 E8 ? ? ? ? 45 33 F6 48 85 DB 74 17 8B BB 98 10 00 00", 16, {0xBF, 0x00, 0x80, 0x00, 0x00, 0x90}, "wheel effect");
    if (w) {
        uint8_t *f = w + 8 + *(int *)(w + 4);
        if (f[0] == 0x8B && f[1] == 0x05) g_eoColour = (int *)(f + 6 + *(int *)(f + 2));
    }
    // the radar's bars: whenever the game sets them again they are the network game's
    if (add("B9 02 00 00 00 84 DB 75 05 B9 01 00 00 00 E8", 7, {0xEB}, "radar bars"))
        g_eoSetup = (void (*)(bool))EoFind("48 89 5C 24 08 55 48 8D 6C 24 B0 48 81 EC 50 01 00 00 8B 05 ? ? ? ? 48 83 64 24 30 00 83 64");
    // the radar and the HUD think it is a network game: no special ability bar
    add("75 02 32 C9 38 0D ? ? ? ? 74", 2, {0x90, 0x90}, "radar network mode");
    add("48 83 EC 28 8A 05 ? ? ? ? 38 05 ? ? ? ? 74", 4, {0xB0, 0x01, 0x90, 0x90, 0x90, 0x90}, "HUD network mode");
    if (uint8_t *a = EoFind("48 83 EC 28 F3 0F 10 15 ? ? ? ? 48 8D 15 ? ? ? ? 48 8D 0D ? ? ? ? 41 B1 01 E8 ? ? ? ? F3 0F 11 05 ? ? ? ? 48 83 C4 28 C3")) {
        g_eoAlpha = (float *)(a + 42 + *(int *)(a + 38));
        if (*g_eoAlpha > 0.05f && *g_eoAlpha <= 1.f) g_eoStoryAlpha = *g_eoAlpha; else g_eoAlpha = nullptr;
    }
    Log("engine: %d patches, colour %s", (int)g_eoPatches.size(), g_eoColour ? "found" : "missing");
}
// the radar's bars, by the game's own function: story (health, armour, special ability) or Online (health and armour). Never
// request the "minimap" movie from here: it is the game's.
static void EoBars(int mode) { if (g_eoSetup) g_eoSetup(mode == 2); }
static void EngineOnlineTick() {
    static bool init = false;
    if (!init) { init = true; EoInit(); }
    int you = YouActive() ? 1 : 0, p = Player();
    if (you != g_eoState) {
        bool first = g_eoState < 0;
        g_eoState = you;
        if (you || !first) {
            for (EoPatch &x : g_eoPatches) EoWrite(x.at, you ? x.on : x.off);
            if (g_eoColour) { if (you) { if (*g_eoColour >= 143 && *g_eoColour <= 145) g_eoStoryColour = *g_eoColour; } else *g_eoColour = g_eoStoryColour; }
            N(N_SET_STUNT_JUMPS_CAN_TRIGGER, you ? 0 : 1);
            N(N_ENABLE_SPECIAL_ABILITY, p, you ? 0 : 1, 0);
            EoBars(you ? 2 : 1);
            N(N_SET_ABILITY_BAR_VISIBILITY, you ? 0 : 1);   // the radar's third bar (EoBars alone leaves it there)
            if (g_eoAlpha) *g_eoAlpha = you ? 0.9f : g_eoStoryAlpha;   // the painted map, solid enough to see its colours
            N(N_SET_MINIMAP_HIDE_FOW, you ? 1 : 0);       // story mode's fog over the places not visited yet
            Log("engine: %s", you ? "GTA Online's wheels, colours and bars" : "story mode's put back");
        }
    }
    static int again = 0;   // story mode's third bar: the first call is lost while the radar changes over
    if (you) again = Now() + 1500;
    else if (again && Now() > again) { again = 0; N(N_SET_ABILITY_BAR_VISIBILITY, 1); EoBars(1); }
    if (!you) return;
    if (g_eoColour && *g_eoColour != 116) *g_eoColour = 116;   // HUD_COLOUR_FREEMODE
    // the game sets the story bars again when the radar comes back (a new ped, a cutscene, the pause menu)
    static bool hid = false;
    bool gone = NB(N<int>(N_IS_PAUSE_MENU_ACTIVE)) || NB(N<int>(N_IS_RADAR_HIDDEN)) || Dead(Me());
    if (hid && !gone) g_eoBarsAt = Now() + 50;
    hid = gone;
    if (g_eoBarsAt && Now() >= g_eoBarsAt) { EoBars(2); g_eoBarsAt = 0; }
    static int slow = 0;
    if (Now() > slow && !InActivity())   // the trips to Wuhu (the GTA Resort plugin's piers and airstrips) are places, white like every other one
        for (int sp : {307, 427}) for (int b = N<int>(N_GET_FIRST_BLIP_INFO_ID, sp); NB(N<int>(N_DOES_BLIP_EXIST, b)); b = N<int>(N_GET_NEXT_BLIP_INFO_ID, sp))
            if (N<int>(N_GET_BLIP_INFO_ID_TYPE, b) == 4 && N<int>(N_GET_BLIP_COLOUR, b) == 3) N(N_SET_BLIP_COLOUR, b, 0);
    if (Now() > slow) { slow = Now() + 2000; N(N_SET_MINIMAP_HIDE_FOW, 1); N(N_SPECIAL_ABILITY_DEACTIVATE_FAST, p, 0); N(N_ENABLE_SPECIAL_ABILITY, p, 0, 0); N(N_SET_ABILITY_BAR_VISIBILITY, 0); }
    // special abilities, the character wheel, the characters' keys, the cheat box
    for (int k : {19, 28, 29, 171, 166, 167, 168, 169, 170, 243}) N(N_DISABLE_CONTROL_ACTION, 0, k, 1);
}
