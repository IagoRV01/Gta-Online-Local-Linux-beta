// ---------------------------------------------------------------- the city's shops for YOU, as in GTA Online: clothes stores
// (Binco, Discount Store, Suburban, Ponsonbys), barbers, tattoo parlours, the mask shop and the convenience stores.
// Every shop's menu wears the game's own banner. The clothes, outfits, masks, DLC hairstyles and tattoos (names, prices, the
// pieces that go together) are read from the game's shop data (the EXTRAMETADATA natives the clothes scripts use); the
// character keeps what you buy through LocalOnline (API v19: GetLook / SetLook / AdoptOutfit).
// The story's own shop scripts are stopped while YOU plays (Shops.inc): they do not know the freemode character.

enum { BT_LOW, BT_MID, BT_HIGH, BT_MASKS, BT_BARBER, BT_TATTOO, BT_STORE };
struct BtShop { int kind; float x, y, z; const char *banner, *name; float cx = 0.f, cy = 0.f, cz = 0.f, ch = 0.f; };   // c*: the clerk
static const BtShop BT_SHOPS[] = {
    {BT_LOW, 72.3f, -1399.1f, 29.4f, "ShopUI_Title_LowEndFashion2", "Binco"}, {BT_LOW, 428.7f, -800.1f, 29.5f, "ShopUI_Title_LowEndFashion2", "Binco"},
    {BT_LOW, -829.4f, -1073.7f, 11.3f, "ShopUI_Title_LowEndFashion2", "Binco"}, {BT_LOW, 11.6f, 6514.2f, 31.9f, "ShopUI_Title_LowEndFashion", "Discount Store"},
    {BT_LOW, 1696.3f, 4829.3f, 42.1f, "ShopUI_Title_LowEndFashion", "Discount Store"}, {BT_LOW, 1190.6f, 2713.4f, 38.2f, "ShopUI_Title_LowEndFashion", "Discount Store"},
    {BT_LOW, -1108.4f, 2708.9f, 19.1f, "ShopUI_Title_LowEndFashion", "Discount Store"},
    {BT_MID, 123.6f, -219.4f, 54.6f, "ShopUI_Title_MidFashion", "Suburban"}, {BT_MID, 618.1f, 2759.6f, 42.1f, "ShopUI_Title_MidFashion", "Suburban"},
    {BT_MID, -1193.4f, -772.3f, 17.3f, "ShopUI_Title_MidFashion", "Suburban"}, {BT_MID, -3172.5f, 1048.1f, 20.9f, "ShopUI_Title_MidFashion", "Suburban"},
    {BT_HIGH, -703.8f, -152.3f, 37.4f, "ShopUI_Title_HighEndFashion", "Ponsonbys"}, {BT_HIGH, -167.9f, -299.0f, 39.7f, "ShopUI_Title_HighEndFashion", "Ponsonbys"},
    {BT_HIGH, -1447.8f, -242.5f, 49.8f, "ShopUI_Title_HighEndFashion", "Ponsonbys"},
    {BT_MASKS, -1337.0f, -1277.7f, 4.9f, "ShopUI_Title_Movie_Masks", "Vespucci Movie Masks"},
    {BT_BARBER, -814.3f, -183.8f, 37.6f, "ShopUI_Title_HighEndSalon", "Bob Mulet"}, {BT_BARBER, 136.8f, -1708.4f, 29.3f, "ShopUI_Title_Barber", "Herr Kutz Barber"},
    {BT_BARBER, -1282.6f, -1116.8f, 7.0f, "ShopUI_Title_Barber2", "Beachcombover Barbers"}, {BT_BARBER, 1931.5f, 3729.7f, 32.8f, "ShopUI_Title_Barber3", "O'Sheas Barbers Shop"},
    {BT_BARBER, 1212.8f, -472.9f, 66.2f, "ShopUI_Title_Barber", "Herr Kutz Barber"}, {BT_BARBER, -32.9f, -152.3f, 57.1f, "ShopUI_Title_Barber4", "Hair on Hawick"},
    {BT_BARBER, -278.1f, 6228.5f, 31.7f, "ShopUI_Title_Barber", "Herr Kutz Barber"},
    {BT_TATTOO, 1322.6f, -1651.9f, 52.2f, "ShopUI_Title_Tattoos4", "Los Santos Tattoos"}, {BT_TATTOO, -1153.6f, -1425.6f, 4.9f, "ShopUI_Title_Tattoos3", "The Pit"},
    {BT_TATTOO, 322.1f, 180.4f, 103.5f, "ShopUI_Title_Tattoos", "Blazing Tattoo"}, {BT_TATTOO, -3170.0f, 1075.0f, 20.8f, "ShopUI_Title_Tattoos5", "Ink Inc"},
    {BT_TATTOO, 1864.6f, 3747.7f, 33.0f, "ShopUI_Title_Tattoos2", "Body Art & Piercing"}, {BT_TATTOO, -293.7f, 6200.0f, 31.4f, "ShopUI_Title_Tattoos2", "Body Art & Piercing"},
    {BT_STORE, 25.7f, -1345.3f, 29.5f, "ShopUI_Title_ConvenienceStore", "24/7", 24.47f, -1346.62f, 29.5f, 271.7f},
    {BT_STORE, -3041.0f, 585.2f, 7.9f, "ShopUI_Title_ConvenienceStore", "24/7", -3039.54f, 584.38f, 7.91f, 17.3f},
    {BT_STORE, -3243.9f, 1001.4f, 12.8f, "ShopUI_Title_ConvenienceStore", "24/7", -3242.97f, 1000.01f, 12.83f, 357.6f},
    {BT_STORE, 1729.7f, 6416.4f, 35.0f, "ShopUI_Title_ConvenienceStore", "24/7", 1728.07f, 6415.63f, 35.04f, 243.f},
    {BT_STORE, 1960.1f, 3742.2f, 32.3f, "ShopUI_Title_ConvenienceStore", "24/7", 1959.82f, 3740.48f, 32.34f, 301.6f},
    {BT_STORE, 547.4f, 2669.6f, 42.2f, "ShopUI_Title_ConvenienceStore", "24/7", 549.13f, 2670.85f, 42.16f, 99.4f},
    {BT_STORE, 2677.1f, 3281.7f, 55.2f, "ShopUI_Title_ConvenienceStore", "24/7", 2677.47f, 3279.76f, 55.24f, 335.1f},
    {BT_STORE, 2555.5f, 382.2f, 108.6f, "ShopUI_Title_ConvenienceStore", "24/7", 2556.66f, 380.84f, 108.62f, 356.7f},
    {BT_STORE, 374.2f, 327.9f, 103.6f, "ShopUI_Title_ConvenienceStore", "24/7", 372.66f, 326.98f, 103.57f, 253.7f},
    {BT_STORE, -48.5f, -1757.0f, 29.4f, "ShopUI_Title_GasStation", "LTD Gasoline", -47.02f, -1758.23f, 29.42f, 45.f},
    {BT_STORE, -707.8f, -914.0f, 19.2f, "ShopUI_Title_GasStation", "LTD Gasoline", -706.06f, -913.97f, 19.22f, 88.f},
    {BT_STORE, -1821.3f, 792.8f, 138.1f, "ShopUI_Title_GasStation", "LTD Gasoline", -1820.02f, 794.03f, 138.09f, 135.5f},
    {BT_STORE, 1163.0f, -323.3f, 69.2f, "ShopUI_Title_GasStation", "LTD Gasoline", 1164.71f, -322.94f, 69.21f, 101.7f},
    {BT_STORE, 1698.9f, 4924.4f, 42.1f, "ShopUI_Title_GasStation", "LTD Gasoline", 1697.87f, 4922.96f, 42.06f, 324.7f},
    {BT_STORE, -1222.6f, -906.8f, 12.3f, "ShopUI_Title_LiquorStore2", "Rob's Liquor", -1221.58f, -908.15f, 12.33f, 35.5f},
    {BT_STORE, -1487.6f, -379.0f, 40.2f, "ShopUI_Title_LiquorStore2", "Rob's Liquor", -1486.59f, -377.68f, 40.16f, 139.5f},
    {BT_STORE, -2968.1f, 391.5f, 15.0f, "ShopUI_Title_LiquorStore2", "Rob's Liquor", -2966.39f, 391.42f, 15.04f, 87.5f},
    {BT_STORE, 1393.0f, 3604.0f, 35.0f, "ShopUI_Title_LiquorStore", "Liquor Ace", 1391.69f, 3605.97f, 34.98f, 198.f},
    {BT_STORE, 1165.2f, 2709.2f, 38.2f, "ShopUI_Title_LiquorStore3", "Scoops Liquor Barn", 1165.17f, 2710.88f, 38.16f, 179.4f},
    {BT_STORE, 1135.9f, -982.7f, 46.4f, "ShopUI_Title_LiquorStore2", "Rob's Liquor", 1134.2f, -982.91f, 46.42f, 277.2f},
};
static const int NBTSHOPS = (int)(sizeof BT_SHOPS / sizeof *BT_SHOPS);

enum { BM_ROOT = 1200, BM_CLOTHES, BM_OUTFITS, BM_HAIR, BM_HAIRCOL, BM_OVERLAY, BM_EYES, BM_TATTOO };

// ---- the shop data, as the clothes scripts read it: every field takes 8 bytes
struct BtItem { uint32_t hash = 0; int drawable = 0, texture = 0, cost = 0, shop = 0; std::string label; };
struct BtGroup { int drawable = 0, at = 0; std::vector<BtItem> tex; };
static int BtChar() { return IsFemale() ? 4 : 3; }
static std::string BtLabel(const long long *s, int at) { char b[17] = {0}; std::memcpy(b, s + at, 16); return b; }
// Online set the price of the newer clothes from its servers (0 in the game's data): a price of the same order, always the same
static int BtPrice(bool prop, int comp, int drawable, int texture) {
    static const int C[12] = {0, 9500, 300, 1500, 2600, 1500, 3100, 2400, 900, 1500, 500, 3500}, P[8] = {1800, 1900, 1200, 1000, 1000, 1000, 6900, 2800};
    int base = prop ? P[comp & 7] : C[comp < 12 ? comp : 0];
    uint32_t h = (uint32_t)(drawable * 2654435761u) >> 8;
    return (base * (60 + (int)(h % 81)) / 100 + texture * 25) / 5 * 5;
}
static std::vector<BtGroup> BtQuery(bool prop, int comp, int kind) {   // comp: the component, or the prop's anchor
    std::vector<BtGroup> out;
    long long s[40];
    int n = N<int>(N_SETUP_SHOP_PED_APPAREL_QUERY_TU, BtChar(), 11, -1, prop ? 1 : 0, -1, prop ? -1 : comp);
    std::map<int, int> at;
    int bare = 0, freebie = 0, only = 0;
    for (int i = 0; i < n; ++i) {
        std::memset(s, 0, sizeof s);
        if (prop) { N(N_INIT_SHOP_PED_PROP, s); N(N_GET_SHOP_PED_QUERY_PROP, i, s); if ((int)s[6] != comp) continue; }
        else { N(N_INIT_SHOP_PED_COMPONENT, s); N(N_GET_SHOP_PED_QUERY_COMPONENT, i, s); if ((int)s[6] != comp) continue; }
        BtItem it; it.hash = (uint32_t)s[1]; it.drawable = (int)s[3]; it.texture = (int)s[4]; it.cost = (int)s[5]; it.shop = (int)s[7]; it.label = Label(BtLabel(s, 9).c_str());
        if (it.label.empty()) { if (++bare < 4) Log("boutique: no text for %s (drawable %d)", BtLabel(s, 9).c_str(), it.drawable); } else if (it.cost <= 0) { if (++freebie % 400 == 1) Log("boutique: no price for %s (cost %lld, drawable %d, lock %lld)", it.label.c_str(), s[5], it.drawable, s[0]); it.cost = BtPrice(prop, comp, it.drawable, it.texture); }
        if (it.label.empty()) {} else if (NB(N<int>(N_DOES_SHOP_PED_APPAREL_HAVE_RESTRICTION_TAG, it.hash, Joaat("OUTFIT_ONLY"), prop ? 1 : 0))) ++only;
        if (it.label.empty() || it.cost <= 0 || NB(N<int>(N_DOES_SHOP_PED_APPAREL_HAVE_RESTRICTION_TAG, it.hash, Joaat("OUTFIT_ONLY"), prop ? 1 : 0))) continue;
        (void)kind;
        auto f = at.find(it.drawable);
        if (f == at.end()) { at[it.drawable] = (int)out.size(); out.push_back({it.drawable, 0, {}}); f = at.find(it.drawable); }
        out[f->second].tex.push_back(it);
    }
    Log("boutique: %s %d: %d items, %d kinds; no text %d, no price %d, outfit only %d", prop ? "prop" : "component", comp, n, (int)out.size(), bare, freebie, only);
    return out;
}

// ---- state
struct BtLook { int hair = 0, hairTex = 0, colour = 0, light = 0, eyes = 0; struct { int index = 255; float op = 1.f; int c1 = 0, c2 = 0; } ov[13]; std::vector<std::pair<uint32_t, uint32_t>> tat; };
static struct {
    int shop = -1, cat = -1, part = 0;
    float heading = 0.f, turn = 0.f;
    Vec3 at{};
    int wd[12] = {0}, wt[12] = {0}, pd[8] = {0}, pt[8] = {0};   // what is worn, to mark it in the lists
    std::string worn;            // the clothes as you came in (or last bought)
    BtLook look, base;
    std::vector<BtGroup> goods;
    std::vector<BtItem> outfits;
    int colour = -1, colours = 0; bool makeup = false;   // the palette under the menu
} g_bt;
static std::set<uint32_t> g_btOwned;   // bought: free to wear again
static void BtSave(std::string &out) {
    if (g_btOwned.empty()) return;
    out += "worn="; char b[12];
    for (uint32_t h : g_btOwned) { std::snprintf(b, sizeof b, "%08x;", h); out += b; }
    out += "\n";
}
static void BtLoad(const std::string &v) { g_btOwned.clear(); for (auto &h : Split(v, ';')) if (h.size() == 8) g_btOwned.insert((uint32_t)std::strtoul(h.c_str(), nullptr, 16)); }
static int g_btClerk = 0, g_btClerkShop = -1;

static BtLook BtRead() {
    BtLook l;
    char b[8192] = {0};
    if (!LO().getLook || LO().getLook(b, sizeof b) <= 0) return l;
    for (auto &e : Split(b, ';')) {
        unsigned a, c; int i, x, y, z; float f;
        if (std::sscanf(e.c_str(), "h %d %d %d %d", &l.hair, &l.hairTex, &l.colour, &l.light) == 4) continue;
        if (std::sscanf(e.c_str(), "e %d", &l.eyes) == 1) continue;
        if (std::sscanf(e.c_str(), "o %d %d %f %d %d", &i, &x, &f, &y, &z) == 5 && i >= 0 && i < 13) { l.ov[i].index = x; l.ov[i].op = f; l.ov[i].c1 = y; l.ov[i].c2 = z; continue; }
        if (std::sscanf(e.c_str(), "t %u %u", &a, &c) == 2) l.tat.push_back({a, c});
    }
    return l;
}
static std::string BtText(const BtLook &l) {
    char b[96];
    std::snprintf(b, sizeof b, "h %d %d %d %d;e %d;", l.hair, l.hairTex, l.colour, l.light, l.eyes);
    std::string s = b;
    for (int i = 0; i < 13; ++i) { std::snprintf(b, sizeof b, "o %d %d %.2f %d %d;", i, l.ov[i].index, l.ov[i].op, l.ov[i].c1, l.ov[i].c2); s += b; }
    s += "tc;";
    for (auto &t : l.tat) { std::snprintf(b, sizeof b, "t %u %u;", t.first, t.second); s += b; }
    return s;
}
static bool BtFace() { return g_bt.shop >= 0 && BT_SHOPS[g_bt.shop].kind == BT_BARBER; }
static void BtBare() {   // no hat, glasses or mask at the barber's; undressed for the tattoos
    int me = Me();
    if (BtFace()) { N(N_CLEAR_PED_PROP, me, 0, 0); N(N_CLEAR_PED_PROP, me, 1, 0); N(N_SET_PED_COMPONENT_VARIATION, me, 1, 0, 0, 0); }
    if (g_bt.shop >= 0 && BT_SHOPS[g_bt.shop].kind == BT_TATTOO) {
        bool f = IsFemale();
        static const int M[][2] = {{1, 0}, {3, 15}, {4, 61}, {5, 0}, {6, 34}, {7, 0}, {8, 15}, {9, 0}, {10, 0}, {11, 15}}, F[][2] = {{1, 0}, {3, 15}, {4, 15}, {5, 0}, {6, 35}, {7, 0}, {8, 14}, {9, 0}, {10, 0}, {11, 15}};
        for (auto &c : f ? F : M) N(N_SET_PED_COMPONENT_VARIATION, me, c[0], c[1], 0, 0);
        for (int p : {0, 1}) N(N_CLEAR_PED_PROP, me, p, 0);
    }
}
static void BtPreview() { if (LO().setLook) LO().setLook(BtText(g_bt.look).c_str(), false); BtBare(); }
static void BtCam(int part) {   // 0 the whole body, 1 head, 2 chest, 3 legs, 4 feet
    static const float P[5][3] = {{2.35f, 0.15f, 0.f}, {0.95f, 0.66f, 0.62f}, {1.35f, 0.42f, 0.30f}, {1.45f, -0.2f, -0.45f}, {1.1f, -0.45f, -0.80f}};   // distance, camera height, looked-at height
    g_bt.part = part;
    float h = g_bt.heading * 0.0174533f, fx = -std::sin(h), fy = std::cos(h), rx = std::cos(h), ry = std::sin(h);
    const float *p = P[part];
    float side = part == 1 ? 0.13f : 0.3f * p[0] / 2.f;   // the menu is on the left: the character stands to its right
    Vec3 c = V3(g_bt.at.x + fx * p[0] + rx * side, g_bt.at.y + fy * p[0] + ry * side, g_bt.at.z + p[1]), t = V3(g_bt.at.x + rx * side, g_bt.at.y + ry * side, g_bt.at.z + p[2]);
    ActCam(c, t, part == 1 ? 38.f : 48.f);
}
static bool g_btTrace = true;
// the undershirt each top is sold with: read from the shop's own outfits (top drawable -> undershirt drawable, texture)
static std::map<int, std::pair<int, int>> g_btUnder; static int g_btUnderOf = 0, g_btShirt = -1;
static bool BtJacket(uint32_t hash) {
    for (const char *t : {"JACKET", "OPEN_JACKET", "TAILS_JACKET", "SMOKING_JACKET", "TUX_JACKET", "JACKET_ONLY", "OPEN_SHORT", "OVER_JACKET", "HOODED_JACKET", "SCRUFFY_JACKET", "CREW_JACKET"})
        if (NB(N<int>(N_DOES_SHOP_PED_APPAREL_HAVE_RESTRICTION_TAG, hash, Joaat(t), 0))) return true;
    return false;
}
static void BtPairs() {
    if (g_btUnderOf == BtChar()) return;
    g_btUnderOf = BtChar(); g_btUnder.clear();
    std::map<int, int> votes;   // the usual undershirt of a jacket
    int none = IsFemale() ? 14 : 15, n = N<int>(N_SETUP_SHOP_PED_OUTFIT_QUERY, BtChar(), 0);
    std::vector<uint32_t> all;
    for (int i = 0; i < n; ++i) { long long o[40] = {0}; N(N_GET_SHOP_PED_QUERY_OUTFIT, i, o); if (o[1]) all.push_back((uint32_t)o[1]); }
    for (uint32_t h : all) {
        int top = -1, under = -1, tex = 0; uint32_t topHash = 0;
        long long o[40] = {0};
        N(N_GET_SHOP_PED_OUTFIT, h, o);
        for (int i = 0; i < (int)o[4] && i < 16; ++i) {
            long long v[8] = {0}, c[40] = {0};
            if (!NB(N<int>(N_GET_SHOP_PED_OUTFIT_COMPONENT_VARIANT, h, i, v)) || ((int)v[2] != 11 && (int)v[2] != 8)) continue;
            uint32_t name = (uint32_t)v[0]; int d = (int)v[1], t = 0;
            if (name && name != 0xFFFFFFFFu && name != Joaat("0")) { N(N_INIT_SHOP_PED_COMPONENT, c); N(N_GET_SHOP_PED_COMPONENT, name, c); if ((uint32_t)c[1] != name) continue; d = (int)c[3]; t = (int)c[4]; }
            if ((int)v[2] == 11) { top = d; topHash = name; } else { under = d; tex = t; }
        }
        if (top < 0 || under < 0) continue;
        g_btUnder.insert({top, {under, tex}});
        if (under != none && topHash && BtJacket(topHash)) ++votes[under];
    }
    int best = 0; g_btShirt = IsFemale() ? -1 : 10;
    if (IsFemale()) for (auto &v : votes) if (v.second > best) { best = v.second; g_btShirt = v.first; }
    Log("boutique: %d tops with their undershirt from %d outfits, a jacket's usual one is %d", (int)g_btUnder.size(), (int)all.size(), g_btShirt);
}
static void BtWear(const BtItem &it, bool prop, int comp) {   // the piece, and the ones that go with it
    int me = Me();
    if (prop) { N(N_SET_PED_PROP_INDEX, me, comp, it.drawable, it.texture, 1, 0); return; }
    N(N_SET_PED_COMPONENT_VARIATION, me, comp, it.drawable, it.texture, 0);
    int n = N<int>(N_GET_SHOP_PED_APPAREL_FORCED_COMPONENT_COUNT, it.hash);
    for (int i = 0; i < n && i < 12; ++i) {
        long long name = 0, value = 0, type = 0, s[40] = {0};
        N(N_GET_FORCED_COMPONENT, it.hash, i, &name, &value, &type);
        uint32_t h = (uint32_t)name; int c = (int)type;
        if (c < 0 || c > 11 || c == 2 || c == 0) continue;
        if (h && h != 0xFFFFFFFFu && h != Joaat("0")) { N(N_INIT_SHOP_PED_COMPONENT, s); N(N_GET_SHOP_PED_COMPONENT, h, s); if ((uint32_t)s[1] == h) N(N_SET_PED_COMPONENT_VARIATION, me, c, (int)s[3], (int)s[4], 0); }
        else if ((int)value >= 0) N(N_SET_PED_COMPONENT_VARIATION, me, c, (int)value, 0, 0);
    }
    if (comp != 11) return;
    // what can be worn under this top: its variants name the undershirts (component 8); the first one, unless yours is among them
    int v = N<int>(N_GET_SHOP_PED_APPAREL_VARIANT_COMPONENT_COUNT, it.hash), first = -1, firstTex = 0, now = N<int>(N_GET_PED_DRAWABLE_VARIATION, me, 8), found = 0;
    bool mine = false;
    for (int i = 0; i < v && i < 200; ++i) {
        long long name = 0, value = 0, type = 0, s[40] = {0};
        N(N_GET_VARIANT_COMPONENT, it.hash, i, &name, &value, &type);
        if ((int)type != 8) continue;
        ++found;
        uint32_t h = (uint32_t)name; int d = (int)value, t = 0;
        if (h && h != 0xFFFFFFFFu && h != Joaat("0")) { N(N_INIT_SHOP_PED_COMPONENT, s); N(N_GET_SHOP_PED_COMPONENT, h, s); if ((uint32_t)s[1] != h) continue; d = (int)s[3]; t = (int)s[4]; }
        if (d < 0) continue;
        if (first < 0) { first = d; firstTex = t; }
        mine = mine || d == now;
    }
    const char *from = "variants";
    if (first < 0) {
        BtPairs();
        auto p = g_btUnder.find(it.drawable);
        if (p != g_btUnder.end()) { first = p->second.first; firstTex = p->second.second; from = "outfit"; }
        else if (BtJacket(it.hash) && g_btShirt >= 0) { first = g_btShirt; from = "jacket"; }
        else { first = IsFemale() ? 14 : 15; from = "none"; }
    }
    if (g_btTrace) Log("boutique: top %d %s: %d forced, %d variants, %d undershirts, takes %d (%s)", it.drawable, it.label.c_str(), n, v, found, mine ? now : first, from);
    if (first >= 0 && !mine) N(N_SET_PED_COMPONENT_VARIATION, me, 8, first, firstTex, 0);
}
static void BtOutfit(uint32_t hash) {
    int me = Me();
    long long o[40] = {0};
    N(N_GET_SHOP_PED_OUTFIT, hash, o);
    for (int p : {0, 1}) N(N_CLEAR_PED_PROP, me, p, 0);
    for (int i = 0; i < (int)o[4] && i < 16; ++i) {
        long long v[8] = {0}, s[40] = {0};
        if (!NB(N<int>(N_GET_SHOP_PED_OUTFIT_COMPONENT_VARIANT, hash, i, v))) continue;
        uint32_t h = (uint32_t)v[0]; int c = (int)v[2];
        if (c < 1 || c > 11 || c == 2) continue;
        if (h && h != 0xFFFFFFFFu && h != Joaat("0")) { N(N_INIT_SHOP_PED_COMPONENT, s); N(N_GET_SHOP_PED_COMPONENT, h, s); if ((uint32_t)s[1] == h) N(N_SET_PED_COMPONENT_VARIATION, me, c, (int)s[3], (int)s[4], 0); }
        else if ((int)v[1] >= 0) N(N_SET_PED_COMPONENT_VARIATION, me, c, (int)v[1], 0, 0);
    }
    for (int i = 0; i < (int)o[3] && i < 9; ++i) {
        long long v[8] = {0}, s[40] = {0};
        if (!NB(N<int>(N_GET_SHOP_PED_OUTFIT_PROP_VARIANT, hash, i, v))) continue;
        uint32_t h = (uint32_t)v[0]; int c = (int)v[2];
        if (c < 0 || c > 7) continue;
        if (h && h != 0xFFFFFFFFu && h != Joaat("0")) { N(N_INIT_SHOP_PED_PROP, s); N(N_GET_SHOP_PED_PROP, h, s); if ((uint32_t)s[1] == h) N(N_SET_PED_PROP_INDEX, me, c, (int)s[3], (int)s[4], 1, 0); }
        else if ((int)v[1] >= 0) N(N_SET_PED_PROP_INDEX, me, c, (int)v[1], 0, 1, 0);
    }
}
static bool BtBuy(uint32_t hash, int cost) {   // true: it is yours
    if (hash && g_btOwned.count(hash)) return true;
    PayWhat what("clothes");
    if (!Pay(cost)) return false;
    if (hash) { if (g_btOwned.size() > 600) g_btOwned.erase(g_btOwned.begin()); g_btOwned.insert(hash); }
    Sound("PURCHASE", "HUD_LIQUOR_STORE_SOUNDSET");
    return true;
}
static void BtWorn() {
    int me = Me();
    for (int c = 0; c < 12; ++c) { g_bt.wd[c] = N<int>(N_GET_PED_DRAWABLE_VARIATION, me, c); g_bt.wt[c] = N<int>(N_GET_PED_TEXTURE_VARIATION, me, c); }
    for (int c = 0; c < 8; ++c) { g_bt.pd[c] = N<int>(N_GET_PED_PROP_INDEX, me, c, 1); g_bt.pt[c] = N<int>(N_GET_PED_PROP_TEXTURE_INDEX, me, c); }
}
static void BtKeep() { BtWorn(); if (LO().adoptOutfit) LO().adoptOutfit(); g_bt.worn = OutfitNow(); Save(); }

// ---- the categories
struct BtCat { const char *name; bool prop; int comp, cam; };
static const BtCat BT_CATS[] = {{"Tops", false, 11, 2}, {"Undershirts", false, 8, 2}, {"Pants", false, 4, 3}, {"Shoes", false, 6, 4}, {"Accessories", false, 7, 2}, {"Gloves", false, 3, 2},
    {"Hats", true, 0, 1}, {"Glasses", true, 1, 1}, {"Earpieces", true, 2, 1}, {"Watches", true, 6, 2}, {"Bracelets", true, 7, 2}, {"Masks", false, 1, 1}, {"Bags", false, 5, 0}};
static const char *BT_HAIR_M[23] = {"Close Shave", "Buzzcut", "Faux Hawk", "Hipster", "Side Parting", "Shorter Cut", "Biker", "Ponytail", "Cornrows", "Slicked", "Short Brushed", "Spikey",
    "Caesar", "Chopped", "Dreads", "Long Hair", "Shaggy Curls", "Surfer Dude", "Short Side Part", "High Slicked Sides", "Long Slicked", "Hipster Youth", "Mullet"};
static const char *BT_HAIR_F[24] = {"Close Shave", "Short", "Layered Bob", "Pigtails", "Ponytail", "Braided Mohawk", "Braids", "Bob", "Faux Hawk", "French Twist", "Long Bob", "Loose Tied",
    "Pixie", "Shaved Bangs", "Top Knot", "Wavy Bob", "Messy Bun", "Pin Up Girl", "Tight Bun", "Twisted Bob", "Flapper Bob", "Big Bangs", "Braided Top Knot", "Mullet"};
struct BtOverlay { const char *name; int id, base, step, tint; bool male, female; std::vector<const char *> names; };   // tint: 0 none, 1 hair colours, 2 makeup colours
static const std::vector<BtOverlay> &BtOverlays() {
    static const std::vector<BtOverlay> v = {
        {"Beards", 1, 120, 20, 1, true, false, {"Light Stubble", "Balbo", "Circle Beard", "Goatee", "Chin", "Chin Fuzz", "Pencil Chin Strap", "Scruffy", "Musketeer", "Mustache", "Trimmed Beard", "Stubble",
            "Thin Circle Beard", "Horseshoe", "Pencil and 'Chops", "Chin Strap Beard", "Balbo and Sideburns", "Mutton Chops", "Scruffy Beard", "Curly", "Curly & Deep Stranger", "Handlebar", "Faustic",
            "Otto & Patch", "Otto & Full Stranger", "Light Franz", "The Hampstead", "The Ambrose", "Lincoln Curtain"}},
        {"Eyebrows", 2, 100, 5, 1, true, true, {"Balanced", "Fashion", "Cleopatra", "Quizzical", "Femme", "Seductive", "Pinched", "Chola", "Triomphe", "Carefree", "Curvaceous", "Rodent", "Double Tram", "Thin",
            "Penciled", "Mother Plucker", "Straight and Narrow", "Natural", "Fuzzy", "Unkempt", "Caterpillar", "Regular", "Mediterranean", "Groomed", "Bushels", "Feathered", "Prickly", "Monobrow", "Winged",
            "Triple Tram", "Arched Tram", "Cutouts", "Fade Away", "Solo Tram"}},
        {"Chest", 10, 100, 10, 1, true, false, {"Natural", "The Strip", "The Tree", "Hairy", "Grisly", "Ape", "Groomed Ape", "Bikini", "Lightning Bolt", "Reverse Lightning", "Love Heart", "Chestache",
            "Happy Face", "Skull", "Snail Trail", "Slug and Nips", "Hairy Arms"}},
        {"Makeup", 4, 150, 10, 0, true, true, {"Smoky Black", "Bronze", "Soft Gray", "Retro Glam", "Natural Look", "Cat Eyes", "Chola", "Vamp", "Vinewood Glamour", "Bubblegum", "Aqua Dream", "Pin Up",
            "Purple Passion", "Smoky Cat Eye", "Smoldering Ruby", "Pop Princess"}},
        {"Blusher", 5, 100, 10, 2, false, true, {"Full", "Angled", "Round", "Horizontal", "High", "Sweetheart", "Eighties"}},
        {"Lipstick", 8, 100, 10, 2, false, true, {"Color Matte", "Color Gloss", "Lined Matte", "Lined Gloss", "Heavy Lined Matte", "Heavy Lined Gloss", "Lined Nude Matte", "Liner Nude Gloss", "Smudged", "Geisha"}},
    };
    return v;
}
static const char *BT_EYES[32] = {"Green", "Emerald", "Light Blue", "Ocean Blue", "Light Brown", "Dark Brown", "Hazel", "Dark Gray", "Light Gray", "Pink", "Yellow", "Purple", "Blackout", "Shades of Gray",
    "Tequila Sunrise", "Atomic", "Warp", "ECola", "Space Ranger", "Ying Yang", "Bullseye", "Lizard", "Dragon", "Extra Terrestrial", "Goat", "Smiley", "Possessed", "Demon", "Infected", "Alien", "Undead", "Zombie"};
static const char *BT_ZONES[6] = {"Torso", "Head", "Left Arm", "Right Arm", "Left Leg", "Right Leg"};   // GET_PED_DECORATION_ZONE_FROM_HASHES
struct BtTat { uint32_t col = 0, over = 0; int cost = 0, zone = 0; bool back = false; std::string label; };
static std::vector<BtTat> g_btTats; static int g_btTatsOf = 0;
static void BtTattoos() {
    if (g_btTatsOf == BtChar()) return;
    g_btTatsOf = BtChar(); g_btTats.clear();
    int n = N<int>(N_GET_NUM_TATTOO_SHOP_DLC_ITEMS, g_btTatsOf);
    for (int i = 0; i < n; ++i) {
        long long s[40] = {0};
        if (!NB(N<int>(N_GET_TATTOO_SHOP_DLC_ITEM_DATA, g_btTatsOf, i, s))) continue;
        BtTat t; t.col = (uint32_t)s[2]; t.over = (uint32_t)s[3]; t.cost = (int)s[4]; t.label = Label(BtLabel(s, 7).c_str()); t.back = (int)s[5] == 1;
        t.zone = N<int>(N_GET_PED_DECORATION_ZONE_FROM_HASHES, t.col, t.over);
        if (t.label.empty() || t.cost <= 0 || t.zone < 0 || t.zone > 5) continue;
        g_btTats.push_back(t);
    }
    std::stable_sort(g_btTats.begin(), g_btTats.end(), [](const BtTat &a, const BtTat &b) { return a.label < b.label; });
    Log("boutique: %d tattoos, %d with a name and a price", n, (int)g_btTats.size());
}
static void BtInk(const BtTat *extra) {   // the character's tattoos, and the one being looked at
    int me = Me();
    N(N_CLEAR_PED_DECORATIONS, me);
    for (auto &t : g_bt.look.tat) N(N_ADD_PED_DECORATION_FROM_HASHES, me, t.first, t.second);
    if (extra) N(N_ADD_PED_DECORATION_FROM_HASHES, me, extra->col, extra->over);
}
static bool BtHas(const BtTat &t) { for (auto &x : g_bt.look.tat) if (x.first == t.col && x.second == t.over) return true; return false; }

static void BtRevert() {   // what is on show goes back to what you own
    g_bt.look = g_bt.base; g_bt.colour = -1;
    int k = g_bt.shop >= 0 ? BT_SHOPS[g_bt.shop].kind : BT_STORE;
    if (k == BT_BARBER) BtPreview();
    else if (k == BT_TATTOO) BtInk(nullptr);
    else if (k != BT_STORE) OutfitWear(g_bt.worn);
}
static bool BtBack(const Frame &f) {
    if ((int)f.id != BM_ROOT) { BtRevert(); BtCam(BtFace() ? 1 : 0); g_bt.turn = 0.f; }
    return false;
}
static void BtLeave() {
    if (g_bt.shop < 0) return;
    int k = BT_SHOPS[g_bt.shop].kind;
    if (k != BT_STORE) {
        BtRevert();
        if (LO().setLook) LO().setLook(nullptr, false);
        ActCamEnd();
        N(N_FREEZE_ENTITY_POSITION, Me(), 0);
        N(N_CLEAR_PED_TASKS, Me());
    }
    g_bt.shop = -1; g_bt.goods.clear(); g_menuTurn = false;
    g_menuBackHook = nullptr; g_menuBanner = nullptr;
    g_noPauseUntil = Now() + 600;
}
static void BtEnter(int i) {
    const BtShop &s = BT_SHOPS[i];
    g_bt = {};
    g_bt.shop = i; g_bt.at = Pos(Me()); g_bt.heading = N<float>(N_GET_ENTITY_HEADING, Me());
    g_menuBanner = s.banner; N(N_REQUEST_STREAMED_TEXTURE_DICT, s.banner, 0);
    g_menuBackHook = BtBack;
    g_menuTurn = s.kind != BT_STORE;
    if (s.kind != BT_STORE) {
        BtWorn(); g_bt.worn = OutfitNow(); g_bt.look = g_bt.base = BtRead();
        N(N_CLEAR_PED_TASKS_IMMEDIATELY, Me());
        N(N_SET_CURRENT_PED_WEAPON, Me(), Joaat("WEAPON_UNARMED"), 1);
        N(N_FREEZE_ENTITY_POSITION, Me(), 1);
        BtBare();
        BtCam(s.kind == BT_BARBER ? 1 : 0);
    }
    if (s.kind == BT_TATTOO) BtTattoos();
    g_menuOpen = true; g_stack.clear(); Open((MenuId)BM_ROOT);
    Log("boutique: %s", s.name);
}

static bool BoutiqueMenu(const Frame &f, std::string &title, std::string &sub, std::vector<Item> &items) {
    int id = (int)f.id;
    if (id < BM_ROOT || id > BM_TATTOO || g_bt.shop < 0) return false;
    const BtShop &s = BT_SHOPS[g_bt.shop];
    title = s.name; g_bt.colour = -1;
    switch (id) {
    case BM_ROOT:
        if (s.kind == BT_STORE) {
            sub = "SNACKS";
            static const char *names[3] = {"P's & Q's", "EgoChaser", "Meteorite"};
            static const char *desc[3] = {"A little sugar: restores some of your health.", "An energy bar: restores more of your health.", "Dark chocolate with a liquid centre: restores the most health."};
            static const int price[3] = {1, 2, 4}, most[3] = {30, 15, 5};
            for (int i = 0; i < 3; ++i) {
                bool full = g_snacks[i] >= most[i];
                items.push_back({names[i], full ? "FULL" : Money(price[i]), std::string(desc[i]) + " You have " + std::to_string(g_snacks[i]) + " of " + std::to_string(most[i]) + ".", [i, full] {
                    if (full) return;
                    PayWhat what("snacks");
                    if (Pay(price[i])) { ++g_snacks[i]; Sound("PURCHASE", "HUD_LIQUOR_STORE_SOUNDSET"); Save(); }
                }});
            }
            return true;
        }
        if (s.kind == BT_BARBER) {
            sub = "CATEGORIES";
            items.push_back({"Hairstyles", ">", "Browse the hairstyles.", [] { Open((MenuId)BM_HAIR); }});
            items.push_back({"Hair Color", ">", "Change the color of your hair and its highlights.", [] { Open((MenuId)BM_HAIRCOL); }});
            auto &ov = BtOverlays();
            for (int i = 0; i < (int)ov.size(); ++i)
                if (IsFemale() ? ov[i].female : ov[i].male) items.push_back({ov[i].name, ">", "", [i] { Open((MenuId)BM_OVERLAY, i); BtCam(BtOverlays()[i].id == 10 ? 2 : 1); }});
            items.push_back({"Contacts", ">", "Change the color of your eyes.", [] { Open((MenuId)BM_EYES); }});
            return true;
        }
        if (s.kind == BT_TATTOO) {
            sub = "CATEGORIES";
            for (int z : {1, 0, 2, 3, 4, 5}) {
                int n = 0; for (auto &t : g_btTats) n += t.zone == z;
                if (n) items.push_back({BT_ZONES[z], ">", "Browse the tattoos for this part of the body.", [z] { Open((MenuId)BM_TATTOO, z); BtCam(z == 1 ? 1 : z >= 4 ? 3 : 2); }});
            }
            return true;
        }
        sub = "CATEGORIES";
        if (s.kind != BT_MASKS) items.push_back({"Outfits", ">", "Browse the complete outfits.", [] {
            g_bt.outfits.clear();
            int n = N<int>(N_SETUP_SHOP_PED_OUTFIT_QUERY, BtChar(), 0);
            for (int i = 0; i < n; ++i) {
                long long o[40] = {0};
                N(N_GET_SHOP_PED_QUERY_OUTFIT, i, o);
                BtItem it; it.hash = (uint32_t)o[1]; it.cost = (int)o[2]; it.label = Label(BtLabel(o, 7).c_str());
                if (it.hash && it.cost > 0 && !it.label.empty()) g_bt.outfits.push_back(it);
            }
            Log("boutique: %d outfits, %d for sale", n, (int)g_bt.outfits.size());
            Open((MenuId)BM_OUTFITS);
        }});
        for (int i = 0; i < (int)(sizeof BT_CATS / sizeof *BT_CATS); ++i) {
            if ((s.kind == BT_MASKS) != (BT_CATS[i].comp == 1 && !BT_CATS[i].prop)) continue;
            items.push_back({BT_CATS[i].name, ">", "", [i, kind = s.kind] {
                const BtCat &c = BT_CATS[i];
                g_bt.cat = i; g_bt.goods = BtQuery(c.prop, c.comp, kind);
                Open((MenuId)BM_CLOTHES, i); BtCam(c.cam);
            }});
        }
        return true;
    case BM_OUTFITS:
        sub = "OUTFITS";
        for (auto &o : g_bt.outfits)
            items.push_back({o.label, g_btOwned.count(o.hash) ? "#tick" : Money(o.cost), "", [o] { if (BtBuy(o.hash, o.cost)) { BtOutfit(o.hash); BtKeep(); } }, [o] { OutfitWear(g_bt.worn); BtOutfit(o.hash); }});
        return true;
    case BM_CLOTHES: {
        const BtCat &c = BT_CATS[g_bt.cat];
        sub = c.name;
        if (c.prop || c.comp == 7 || c.comp == 1 || c.comp == 5)
            items.push_back({"None", "", "Take off what you are wearing here.", [c] {
                if (c.prop) N(N_CLEAR_PED_PROP, Me(), c.comp, 0); else N(N_SET_PED_COMPONENT_VARIATION, Me(), c.comp, 0, 0, 0);
                BtKeep();
            }, [c] { OutfitWear(g_bt.worn); if (c.prop) N(N_CLEAR_PED_PROP, Me(), c.comp, 0); else N(N_SET_PED_COMPONENT_VARIATION, Me(), c.comp, 0, 0, 0); }});
        for (int i = 0; i < (int)g_bt.goods.size(); ++i) {
            BtGroup &g = g_bt.goods[i];
            const BtItem &it = g.tex[g.at];
            auto show = [i, c] { OutfitWear(g_bt.worn); BtWear(g_bt.goods[i].tex[g_bt.goods[i].at], c.prop, c.comp); };
            bool on = !c.prop ? g_bt.wd[c.comp] == it.drawable && g_bt.wt[c.comp] == it.texture : g_bt.pd[c.comp] == it.drawable && g_bt.pt[c.comp] == it.texture;
            Item row{it.label, on ? (c.comp == 1 && !c.prop ? "#mask" : "#clothing") : g_btOwned.count(it.hash) ? "#tick" : Money(it.cost),
                     g.tex.size() > 1 ? "Style " + std::to_string(g.at + 1) + " of " + std::to_string(g.tex.size()) + ". Left and right to change it." : "",
                     [i, show] { const BtItem &b = g_bt.goods[i].tex[g_bt.goods[i].at]; if (BtBuy(b.hash, b.cost)) { show(); BtKeep(); } }, show};
            if (g.tex.size() > 1) row.cycle = [i, show](int d) { BtGroup &q = g_bt.goods[i]; q.at = (q.at + d + (int)q.tex.size()) % (int)q.tex.size(); show(); };
            items.push_back(row);
        }
        return true;
    }
    case BM_HAIR: {
        sub = "HAIRSTYLES";
        bool fem = IsFemale();
        static std::vector<BtItem> list; static int of = 0;
        if (of != BtChar()) {   // the 23 of the base game, then those of the DLCs with their names
            of = BtChar(); list.clear();
            for (int d = 0; d < (fem ? 24 : 23); ++d) { BtItem b; b.drawable = d; b.cost = 150 + 25 * d; b.label = fem ? BT_HAIR_F[d] : BT_HAIR_M[d]; list.push_back(b); }
            for (auto &g : BtQuery(false, 2, BT_BARBER)) list.push_back(g.tex[0]);
        }
        g_bt.colour = g_bt.look.colour; g_bt.colours = N<int>(N_GET_NUM_PED_HAIR_TINTS); g_bt.makeup = false;
        for (auto &h : list) {
            bool on = g_bt.base.hair == h.drawable && g_bt.base.colour == g_bt.look.colour;
            items.push_back({h.label, on ? "#barber" : Money(h.cost), "Left and right to change the color.", [h, on] {
                if (on || !BtBuy(0, h.cost)) return;
                g_bt.look.hair = h.drawable; g_bt.look.hairTex = 0; g_bt.base = g_bt.look;
                if (LO().setLook) LO().setLook(BtText(g_bt.base).c_str(), true);
                BtBare(); Save();
            }, [h] { g_bt.look.hair = h.drawable; g_bt.look.hairTex = 0; BtPreview(); },
            [](int d) { g_bt.look.colour = (g_bt.look.colour + d + g_bt.colours) % g_bt.colours; BtPreview(); }});
        }
        return true;
    }
    case BM_HAIRCOL: {
        sub = "HAIR COLOR";
        g_bt.colours = N<int>(N_GET_NUM_PED_HAIR_TINTS); g_bt.makeup = false;
        g_bt.colour = f.sel == 1 ? g_bt.look.light : g_bt.look.colour;
        auto buy = [] {
            if (g_bt.look.colour == g_bt.base.colour && g_bt.look.light == g_bt.base.light) return;
            if (!BtBuy(0, 200)) return;
            g_bt.base = g_bt.look; if (LO().setLook) LO().setLook(BtText(g_bt.base).c_str(), true); BtBare(); Save();
        };
        bool same = g_bt.look.colour == g_bt.base.colour && g_bt.look.light == g_bt.base.light;
        items.push_back({"Color", same ? "#barber" : Money(200), "Left and right to change the color.", buy, nullptr, [](int d) { g_bt.look.colour = (g_bt.look.colour + d + g_bt.colours) % g_bt.colours; BtPreview(); }});
        items.push_back({"Highlights", same ? "#barber" : Money(200), "Left and right to change the highlights.", buy, nullptr, [](int d) { g_bt.look.light = (g_bt.look.light + d + g_bt.colours) % g_bt.colours; BtPreview(); }});
        return true;
    }
    case BM_OVERLAY: {
        const BtOverlay &o = BtOverlays()[f.param];
        sub = o.name;
        auto &now = g_bt.look.ov[o.id]; auto &was = g_bt.base.ov[o.id];
        if (o.tint) { g_bt.makeup = o.tint == 2; g_bt.colours = N<int>(o.tint == 2 ? N_GET_NUM_PED_MAKEUP_TINTS : N_GET_NUM_PED_HAIR_TINTS); g_bt.colour = now.c1; }
        int n = std::min((int)o.names.size(), N<int>(N_GET_PED_HEAD_OVERLAY_NUM, o.id));
        for (int i = -1; i < n; ++i) {
            int index = i < 0 ? 255 : i, cost = i < 0 ? 100 : o.base + o.step * i;
            bool on = was.index == index && (i < 0 || !o.tint || was.c1 == now.c1);
            Item row{i < 0 ? (o.id == 1 ? "Clean Shaven" : "None") : o.names[i], on ? "#barber" : Money(cost), o.tint && i >= 0 ? "Left and right to change the color." : "", [f, index, cost, on] {
                const BtOverlay &q = BtOverlays()[f.param];
                if (on || !BtBuy(0, cost)) return;
                g_bt.look.ov[q.id].index = index; g_bt.base = g_bt.look;
                if (LO().setLook) LO().setLook(BtText(g_bt.base).c_str(), true);
                BtBare(); Save();
            }, [f, index] { auto &q = g_bt.look.ov[BtOverlays()[f.param].id]; q.index = index; if (index != 255 && q.op < 0.05f) q.op = 1.f; BtPreview(); }};
            if (o.tint) row.cycle = [f](int d) { auto &q = g_bt.look.ov[BtOverlays()[f.param].id]; q.c1 = q.c2 = (q.c1 + d + g_bt.colours) % g_bt.colours; BtPreview(); };
            items.push_back(row);
        }
        return true;
    }
    case BM_EYES:
        sub = "CONTACTS";
        for (int i = 0; i < 32; ++i) {
            bool on = g_bt.base.eyes == i;
            int cost = i < 8 ? 100 : 100 + 50 * (i - 7);
            items.push_back({BT_EYES[i], on ? "#barber" : Money(cost), "", [i, on, cost] {
                if (on || !BtBuy(0, cost)) return;
                g_bt.look.eyes = i; g_bt.base = g_bt.look; if (LO().setLook) LO().setLook(BtText(g_bt.base).c_str(), true); BtBare(); Save();
            }, [i] { g_bt.look.eyes = i; BtPreview(); }});
        }
        return true;
    case BM_TATTOO:
        sub = BT_ZONES[f.param];
        for (int i = 0; i < (int)g_btTats.size(); ++i) {
            const BtTat &t = g_btTats[i];
            if (t.zone != f.param) continue;
            bool has = BtHas(t);
            items.push_back({t.label, has ? "#tattoos" : Money(t.cost), has ? "Select to remove this tattoo." : "", [i, has] {
                const BtTat &q = g_btTats[i];
                auto &v = g_bt.look.tat;
                if (has) { if (!Pay(q.cost / 2)) return; for (size_t k = 0; k < v.size(); ++k) if (v[k].first == q.col && v[k].second == q.over) { v.erase(v.begin() + k); break; } }
                else { if (!BtBuy(0, q.cost)) return; v.push_back({q.col, q.over}); }
                g_bt.base = g_bt.look;
                if (LO().setLook) LO().setLook(BtText(g_bt.base).c_str(), true);
                BtBare(); BtInk(nullptr); Save();
            }, [i] { const BtTat &q = g_btTats[i]; g_bt.turn = q.back ? 180.f : 0.f; BtInk(BtHas(q) ? nullptr : &q); }});
        }
        return true;
    }
    return false;
}
// the color palette under the menu: nine swatches around the chosen one, as at Online's barbers
static void BoutiquePalette(float left, float y, float w) {
    if (g_bt.shop < 0 || g_bt.colour < 0 || g_bt.colours <= 0) return;
    const float h = 0.074f, sw = (w - 0.014f) / 9.f;
    y += 0.0035f;
    Rect(left + w / 2, y + h / 2, w, h, 0, 0, 0, 190);
    Text("Color  " + std::to_string(g_bt.colour + 1) + " / " + std::to_string(g_bt.colours), left + w / 2, y + 0.004f, 0.33f, 0, 245, 245, 245, 255, 0);
    int first = std::max(0, std::min(g_bt.colour - 4, g_bt.colours - 9));
    for (int k = 0; k < 9 && first + k < g_bt.colours; ++k) {
        int r = 0, g = 0, b = 0, i = first + k;
        N(g_bt.makeup ? N_GET_PED_MAKEUP_TINT_COLOR : N_GET_PED_HAIR_TINT_COLOR, i, &r, &g, &b);
        float x = left + 0.007f + sw * (k + 0.5f);
        Rect(x, y + 0.05f, sw, 0.030f, r & 255, g & 255, b & 255, 255);
        if (i == g_bt.colour) Rect(x, y + 0.0325f, sw, 0.0035f, 255, 255, 255, 255);
    }
}
static void BoutiqueTick() {
    if (g_bt.shop >= 0) {
        if (!g_menuOpen || Dead(Me())) { if (g_menuOpen) CloseMenu(); BtLeave(); return; }
        if (BT_SHOPS[g_bt.shop].kind == BT_STORE) return;
        N(N_DISABLE_ALL_CONTROL_ACTIONS, 0);
        for (int c : {187, 188, 189, 190, 201, 202}) N(N_ENABLE_CONTROL_ACTION, 2, c, 1);
        float spin = (NB(N<int>(N_IS_DISABLED_CONTROL_PRESSED, 2, 206)) ? 1.f : 0.f) - (NB(N<int>(N_IS_DISABLED_CONTROL_PRESSED, 2, 205)) ? 1.f : 0.f);   // E / Q, RB / LB: turn around
        if (spin) g_bt.turn += spin * 3.f;
        N(N_SET_ENTITY_HEADING, Me(), g_bt.heading + g_bt.turn);
        N(N_HIDE_HUD_AND_RADAR_THIS_FRAME);
        N(N_SHOW_HUD_COMPONENT_THIS_FRAME, 3); N(N_SHOW_HUD_COMPONENT_THIS_FRAME, 4);
        return;
    }
    if (!YouActive()) { if (Exists(g_btClerk)) DeleteEntity(g_btClerk); return; }
    Vec3 p = Pos(Me());
    int closest = -1; float bd = 45.f;
    for (int i = 0; i < NBTSHOPS; ++i) { float d = Dist(p, V3(BT_SHOPS[i].x, BT_SHOPS[i].y, BT_SHOPS[i].z)); if (d < bd) { bd = d; closest = i; } }
    if (closest != g_btClerkShop && Exists(g_btClerk)) DeleteEntity(g_btClerk);
    g_btClerkShop = closest;
    if (closest < 0) return;
    const BtShop &s = BT_SHOPS[closest];
    if (s.cx != 0.f && !Exists(g_btClerk)) {
        uint32_t m = Joaat("mp_m_shopkeep_01");
        if (LoadModel(m)) {
            g_btClerk = N<int>(N_CREATE_PED, 4, m, s.cx, s.cy, s.cz - 1.f, s.ch, 0, 0);
            N(N_SET_MODEL_AS_NO_LONGER_NEEDED, m);
            N(N_SET_ENTITY_AS_MISSION_ENTITY, g_btClerk, 1, 1); N(N_SET_BLOCKING_OF_NON_TEMPORARY_EVENTS, g_btClerk, 1);
            N(N_SET_ENTITY_INVINCIBLE, g_btClerk, 1); N(N_SET_PED_DEFAULT_COMPONENT_VARIATION, g_btClerk); N(N_FREEZE_ENTITY_POSITION, g_btClerk, 1);
        }
    }
    if (g_menuOpen || g_mActive || InAnyVehicle() || Dead(Me()) || bd > (s.kind == BT_STORE ? 2.0f : 4.0f)) return;
    if (s.kind != BT_STORE && (!LO().setLook || !LO().getLook)) return;
    if (N<int>(N_GET_PLAYER_WANTED_LEVEL, N<int>(N_PLAYER_ID)) > 0) { Help("Lose the cops to use this shop."); return; }
    static const char *what[] = {"browse the clothes", "browse the clothes", "browse the clothes", "browse the masks", "sit down and browse the styles", "browse the tattoos", "browse the store"};
    Help(std::string("Press ~INPUT_CONTEXT~ to ") + what[s.kind] + ".");
    if (JustPressed(51)) BtEnter(closest);
}
static bool BoutiqueDebugCommand(const std::vector<std::string> &a) {   // boutique <n>: to that shop (test)
    if (a[0] != "boutique" || a.size() < 2) return false;
    int i = std::max(0, std::min(NBTSHOPS - 1, std::atoi(a[1].c_str())));
    N(N_SET_ENTITY_COORDS_NO_OFFSET, Me(), BT_SHOPS[i].x, BT_SHOPS[i].y, BT_SHOPS[i].z + 0.1f, 0, 0, 0);
    return true;
}
