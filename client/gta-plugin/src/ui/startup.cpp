#include "ui/startup.h"
#include <cmath>
#include <cstdlib>
#include <vector>
#include "common/log.h"
#include "engine/gta.h"
#include "engine/shot.h"
#include "engine/shv.h"
#include "game/appearance.h"
#include "game/devcmd.h"
#include "game/hud.h"
#include "ui/menu.h"

namespace startup {

using namespace gta;

namespace {

const Vec3 kOrbitCentre{-75.f, -818.f, 160.f};   // Maze Bank Tower, downtown
const float kOrbitRadius = 950.f, kOrbitHeight = 380.f;

const char *kPortraits[] = {"CHAR_MICHAEL", "CHAR_FRANKLIN", "CHAR_TREVOR"};

// The look of the game's own pause menu: title at the top left, a strip of tabs, and a column of the chosen one below
struct Tab { float x; const char *title; };
const float kLeftX = 0.162f, kFullW = 0.677f, kTabW = kFullW / 2 - 0.001f, kTabY = 0.216f, kTabH = 0.038f;
const Tab kTabs[2] = {{kLeftX + kTabW / 2, "STORY MODE"}, {kLeftX + kFullW - kTabW / 2, "GTA ONLINE"}};
const float kBodyY = 0.2415f, kBodyH = 0.46f;
const Color kPanel{0, 0, 0, 190}, kTabOff{0, 0, 0, 205}, kTabOn{240, 240, 240, 255}, kInk{0, 0, 0, 255}, kStrip{93, 182, 229, 255};

void Sprite(const char *dict, float x, float y, float h, int alpha) {
    if (!NB(N<int>(N_HAS_STREAMED_TEXTURE_DICT_LOADED, dict))) return;
    float w = h * 9.f / 16.f;   // square texture on a 16:9 screen
    N(N_DRAW_SPRITE, dict, dict, x, y, w, h, 0.f, 255, 255, 255, alpha, 0, 0);
}
void Row(int i, const std::string &label, const std::string &value, bool on) {   // a row of the list, white while selected
    const float h = 0.0345f, w = kFullW / 3 - 0.001f, x = kLeftX + w / 2, y = kBodyY + h / 2 + i * (h + 0.002f);
    Rect(x, y, w, h, on ? kTabOn : kPanel);
    Text(label, kLeftX + 0.005f, y - 0.0135f, 0.35f, on ? kInk : kWhite, 1, 0);
    if (!value.empty()) Text(value, kLeftX + w - 0.005f, y - 0.0135f, 0.35f, on ? kInk : kWhite, 2, 0, kLeftX + w - 0.005f);
}
// ---- the character on the GTA ONLINE tab: its own look, standing in the list's third column, and its stats
static const int ONLINE_RP[100] = {0,0,800,2100,3800,6100,9500,12500,16000,19800,24000,28500,33400,38700,44200,50200,56400,63000,69900,77100,84700,92500,100700,109200,118000,127100,136500,146200,156200,166500,177100,188000,199200,210700,222400,234500,246800,259400,272300,285500,299000,312700,326800,341000,355600,370500,385600,401000,416600,432600,448800,465200,482000,499000,516300,533800,551600,569600,588000,606500,625400,644500,683400,683400,703300,723400,743800,764500,785400,806500,827900,849600,871500,893600,916000,938700,961600,984700,1008100,1031800,1055700,1079800,1104200,1128800,1153700,1178800,1204200,1229800,1255600,1281700,1308100,1334600,1361400,1388500,1415800,1443300,1471100,1499100,1527300,1555800};
int RpFor(int level) {   // GTA Online's RP table, as Gori Online's RpFor
    if (level <= 1) return 0;
    if (level <= 99) return ONLINE_RP[level];
    long long n = level - 99, rp = 1555800LL + n * 28500LL + (n * (n + 1) / 2) * 50LL;
    return rp > 2000000000LL ? 2000000000 : (int)rp;
}
int LevelOf(int rp) {
    int lo = 1, hi = 8000;
    while (lo < hi) { int mid = (lo + hi + 1) / 2; if (RpFor(mid) <= rp) lo = mid; else hi = mid - 1; }
    return lo;
}
struct Stats {
    int rp = 0, level = 1, properties = 0, vehicles = 0;
    std::vector<std::pair<std::string, std::string>> rows;
};
std::string Commas(long long v) {
    std::string s = std::to_string(v);
    for (int i = (int)s.size() - 3; i > 0; i -= 3) s.insert((size_t)i, ",");
    return s;
}
Stats ReadStats(const character::Character &c) {   // what Gori Online keeps with the profile ("gorionline": key=value lines)
    Stats st;
    long long minutes = 0, chips = 0;
    auto it = c.modData.find("gorionline");
    if (it != c.modData.end()) {
        const std::string &t = it->second;
        for (size_t p = 0; p < t.size();) {
            size_t e = t.find('\n', p);
            if (e == std::string::npos) e = t.size();
            std::string l = t.substr(p, e - p);
            p = e + 1;
            size_t q = l.find('=');
            if (q == std::string::npos) continue;
            std::string k = l.substr(0, q);
            const char *v = l.c_str() + q + 1;
            if (k == "rp") st.rp = std::atoi(v);
            else if (k == "playmin") minutes = std::atoll(v);
            else if (k == "chips") chips = std::atoll(v);
            else if (k == "prop") ++st.properties;
            else if (k == "veh") ++st.vehicles;
        }
    }
    if (!minutes) minutes = c.playSeconds / 60;
    st.level = LevelOf(st.rp);
    st.rows = {{"Cash", hud::Money(c.money)}, {"Bank", hud::Money(c.bank)}};
    if (chips) st.rows.push_back({"Casino Chips", Commas(chips)});
    st.rows.push_back({"Properties", std::to_string(st.properties)});
    st.rows.push_back({"Vehicles", std::to_string(st.vehicles)});
    st.rows.push_back({"Time Played", std::to_string(minutes / 1440) + "d " + std::to_string(minutes / 60 % 24) + "h " + std::to_string(minutes % 60) + "m"});
    if (c.updatedAt.size() >= 10) st.rows.push_back({"Last Played", c.updatedAt.substr(8, 2) + "/" + c.updatedAt.substr(5, 2) + "/" + c.updatedAt.substr(0, 4)});
    return st;
}
const char *kIdleDict = "anim@heists@heist_corona@single_team", *kIdle = "single_team_loop_boss";   // the job lobby's own pose
struct Doll {
    int ped = 0;
    const character::Character *who = nullptr;
    unsigned long long again = 0;
    void Make(const character::Character &c, const Vec3 &at) {
        uint32_t model = character::ModelHash(c);
        if (!LoadModel(model)) { LOGW("startup", "-", "the character's model did not load"); return; }
        ped = N<int>(N_CREATE_PED, c.female ? 5 : 4, model, at.x, at.y, at.z, 0.f, 0, 0);
        ReleaseModel(model);
        if (!ped) return;
        MakeMission(ped);
        N(N_FREEZE_ENTITY_POSITION, ped, 1); N(N_SET_ENTITY_COLLISION, ped, 0, 0); N(N_SET_ENTITY_INVINCIBLE, ped, 1);
        N(N_SET_BLOCKING_OF_NON_TEMPORARY_EVENTS, ped, 1);
        N(N_SET_PED_DEFAULT_COMPONENT_VARIATION, ped);   // a new freemode ped wears something random
        Wait(0);
        appearance::ApplyLook(ped, c);
        who = &c;
        again = GetTickCount64() + 1200;
        N(N_REQUEST_ANIM_DICT, kIdleDict);
        for (int i = 0; i < 120 && !NB(N<int>(N_HAS_ANIM_DICT_LOADED, kIdleDict)); ++i) Wait(0);
        N(N_TASK_PLAY_ANIM, ped, kIdleDict, kIdle, 8.f, -8.f, -1, 1, 0.f, 0, 0, 0);
    }
    // stands in the middle of the third column (the camera looks from eye to target, fov 50 on a 16:9 screen)
    void Place(const Vec3 &eye, const Vec3 &target, bool show) {
        if (!ped) return;
        SetVisible(ped, show);
        if (who && GetTickCount64() > again) { appearance::ApplyLook(ped, *who); who = nullptr; }   // once more when its clothes are in memory
        if (!show) return;
        float dx = target.x - eye.x, dy = target.y - eye.y, dz = target.z - eye.z, n = std::sqrt(dx * dx + dy * dy + dz * dz);
        dx /= n; dy /= n; dz /= n;
        float h = std::sqrt(dx * dx + dy * dy), rx = dy / h, ry = -dx / h;             // right
        float ux = -dz * dx / h, uy = -dz * dy / h, uz = h;                            // up
        const float dist = 4.0f, half = 0.4663f * dist, side = (kLeftX + kFullW * 5 / 6 - 0.5f) * 2 * half * 16.f / 9.f, up = 0.0f;
        Vec3 p{eye.x + dx * dist + rx * side + ux * up, eye.y + dy * dist + ry * side + uy * up, eye.z + dz * dist + uz * up};
        N(N_SET_ENTITY_COORDS_NO_OFFSET, ped, p.x, p.y, p.z, 0, 0, 0);
        N(N_SET_ENTITY_HEADING, ped, std::atan2(p.x - eye.x, eye.y - p.y) * 57.29578f);
        // a key light by the camera and a cool rim from behind
        N(N_DRAW_LIGHT_WITH_RANGE, eye.x + dx * 1.2f + rx * (side - 1.1f), eye.y + dy * 1.2f + ry * (side - 1.1f), eye.z + 0.6f, 255, 244, 228, 5.f, 9.f);
        N(N_DRAW_LIGHT_WITH_RANGE, p.x + dx * 1.6f + rx * 0.9f, p.y + dy * 1.6f + ry * 0.9f, p.z + 1.2f, 120, 170, 255, 4.f, 7.f);
    }
    void Drop() {
        if (ped && Exists(ped)) N(N_DELETE_PED, &ped);
        ped = 0;
        who = nullptr;
        N(N_REMOVE_ANIM_DICT, kIdleDict);
    }
};
void DrawMenu(int sel, int row, const std::string &note, const Info &info, const Stats *st) {
    Text("Grand Theft Auto V", kLeftX - 0.001f, 0.108f, 0.95f, kWhite, 1, 4);
    for (int i = 0; i < 2; ++i) {
        bool on = i == sel;
        Rect(kTabs[i].x, kTabY, kTabW, kTabH, on ? kTabOn : kTabOff);
        if (on) Rect(kTabs[i].x, kTabY - kTabH / 2 - 0.003f, kTabW, 0.006f, kStrip);
        Text(kTabs[i].title, kTabs[i].x, kTabY - 0.0135f, 0.35f, on ? kInk : kWhite, 0, 0);
    }
    const bool card = sel == 1 && st;   // the third column is the character's
    const float px = kLeftX + kFullW / 3 + 0.0005f, pw = card ? kFullW / 3 - 0.0005f : kFullW * 2 / 3 - 0.0005f, wrap = px + pw - 0.01f;
    Rect(px + pw / 2, kBodyY + kBodyH / 2, pw, kBodyH, kPanel);
    if (sel == 0) {
        Row(0, "Play Story Mode", "", true);
        for (int k = 0; k < 3; ++k) Sprite(kPortraits[k], px + pw / 2 + (k - 1) * 0.09f, kBodyY + 0.13f, 0.14f, 255);
        Text("Michael, Franklin and Trevor", px + 0.01f, kBodyY + 0.24f, 0.6f, kWhite, 1, 4, wrap);
        Text("Continue your story exactly where you left it.", px + 0.01f, kBodyY + 0.29f, 0.35f, kWhite, 1, 0, wrap);
    } else if (card) {
        Row(0, "Play GTA Online", "", row == 0);
        const float x0 = px + 0.01f, x1 = px + pw - 0.01f;
        Text(info.characterName, x0, kBodyY + 0.008f, 0.85f, kWhite, 1, 4, wrap);
        // the rank's globe, the RP bar under it
        const float gx = x1 - 0.016f, gy = kBodyY + 0.037f;
        if (NB(N<int>(N_HAS_STREAMED_TEXTURE_DICT_LOADED, "mprankbadge"))) N(N_DRAW_SPRITE, "mprankbadge", "globe", gx, gy, 0.0315f, 0.056f, 0.f, 93, 182, 229, 255, 0, 0);
        Text(std::to_string(st->level), gx, gy - 0.0155f, st->level > 999 ? 0.32f : 0.42f, kWhite, 0, 4);
        const int from = RpFor(st->level), to = RpFor(st->level + 1);
        const float f = to > from ? (float)(st->rp - from) / (float)(to - from) : 1.f, bw = x1 - x0, by = kBodyY + 0.082f;
        Rect(x0 + bw / 2, by, bw, 0.009f, {93, 182, 229, 70});
        if (f > 0.f) Rect(x0 + bw * f / 2, by, bw * f, 0.009f, kStrip);
        Text("Rank " + std::to_string(st->level), x0, by + 0.007f, 0.32f, kWhite, 1, 0);
        Text(Commas(st->rp) + " / " + Commas(to) + " RP", x1, by + 0.007f, 0.32f, kWhite, 2, 0, x1);
        float y = kBodyY + 0.135f;
        for (auto &r : st->rows) {
            Rect(px + pw / 2, y + 0.016f, pw - 0.012f, 0.0325f, {255, 255, 255, 14});
            Text(r.first, x0, y + 0.002f, 0.35f, kWhite, 1, 0);
            Text(r.second, x1, y + 0.002f, 0.35f, kWhite, 2, 0, x1);
            y += 0.0355f;
        }
    } else {
        bool fresh = info.characterName.empty();
        Row(0, fresh ? "Create Character" : "Play GTA Online", "", row == 0);
        Sprite("CHAR_MULTIPLAYER", px + pw / 2, kBodyY + 0.13f, 0.14f, 255);
        Text(fresh ? "Create your character" : info.characterName, px + 0.01f, kBodyY + 0.24f, 0.6f, kWhite, 1, 4, wrap);
        Text(fresh ? "Make your own character and enter Los Santos. It is saved on the server." : "Freeroam, Jobs, Races and Heists with the other players of your server.", px + 0.01f, kBodyY + 0.29f, 0.35f, kWhite, 1, 0, wrap);
    }
    if (sel == 1) {
        Row(1, "Server", info.server, row == 1);
        Row(2, "Paste Invite Code", "", row == 2);
        const float w = kFullW / 3 - 0.001f, top = kBodyY + 3 * 0.0365f;   // what the row does, or what came of it
        const char *help = row == 0 ? "" : row == 1 ? "Change between the server of your home network and the friend's server of your invite." : "Join a friend's server from anywhere: copy the invite code they sent you, then select this.";
        const std::string t = note.empty() ? help : note;
        if (!t.empty()) {
            Rect(kLeftX + w / 2, top + 0.052f, w, 0.104f, kPanel);
            Text(t, kLeftX + 0.005f, top + 0.006f, 0.32f, note.empty() ? kWhite : kAccent, 1, 0, kLeftX + w - 0.005f);
        }
        if (info.serverText) Text(info.serverText(), px + 0.01f, kBodyY + kBodyH - 0.045f, 0.3f, kAccent, 1, 0, wrap);
    }
}

}  // namespace

Choice Run(Info info) {
    N(N_DO_SCREEN_FADE_OUT, 0);
    int me = PlayerPed();
    N(N_SET_PLAYER_CONTROL, PlayerId(), 0, 0);
    Freeze(me, true);
    for (const char *d : kPortraits) N(N_REQUEST_STREAMED_TEXTURE_DICT, d, 0);
    N(N_REQUEST_STREAMED_TEXTURE_DICT, "CHAR_MULTIPLAYER", 0);
    N(N_REQUEST_STREAMED_TEXTURE_DICT, "mprankbadge", 0);

    unsigned long long t0 = GetTickCount64(), last = t0;
    float turned = 0.f;   // seconds of orbit: it waits while the character is on screen (it stands next to the camera)
    bool still = false;
    auto camAt = [&](float &angle) {
        unsigned long long now = GetTickCount64();
        if (!still) turned += (float)(now - last) / 1000.f;
        last = now;
        angle = turned * 0.012f + 3.6f;   // ~0.7 deg/s
        Vec3 eye{kOrbitCentre.x + kOrbitRadius * std::cos(angle), kOrbitCentre.y + kOrbitRadius * std::sin(angle), kOrbitHeight};
        return eye;
    };
    float angle = 0;
    Vec3 eye = camAt(angle);
    int cam = CamCreate(eye, kOrbitCentre, 50.f);
    N(N_SET_FOCUS_POS_AND_VEL, kOrbitCentre.x, kOrbitCentre.y, kOrbitCentre.z, 0.f, 0.f, 0.f);
    LOGI("startup", "-", "start screen shown (character: %s)", info.characterName.empty() ? "none" : info.characterName.c_str());

    Stats stats;
    Doll doll;
    if (info.character) { stats = ReadStats(*info.character); doll.Make(*info.character, {eye.x, eye.y, eye.z - 8.f}); last = GetTickCount64(); }

    int sel = 1, lastSel = -1, row = 0, lastRow = -1;   // Online preselected
    std::string note;
    auto act = [&](const std::function<std::string(Info &)> &f) {   // another server: its character comes on screen
        if (!f) return;
        note = f(info);
        doll.Drop();
        stats = info.character ? ReadStats(*info.character) : Stats{};
        if (info.character) doll.Make(*info.character, {eye.x, eye.y, eye.z - 8.f});
        last = GetTickCount64();
    };
    bool faded = false, done = false;
    Choice choice = Choice::LocalOnline;
    while (!done) {
        if (!faded && GetTickCount64() - t0 > 1800) { FadeIn(1200); faded = true; }   // give the city time to stream
        still = sel == 1 && doll.ped;
        eye = camAt(angle);
        CamMove(cam, eye, kOrbitCentre, 50.f);
        doll.Place(eye, kOrbitCentre, still);

        DisableAllControls();
        N(N_HIDE_HUD_AND_RADAR_THIS_FRAME);
        N(N_THEFEED_HIDE_THIS_FRAME);
        N(N_SET_MOUSE_CURSOR_THIS_FRAME);

        // input: pad/keyboard left-right, mouse hover + click
        if (JustPressed(kLeft)) sel = 0;
        if (JustPressed(kRight)) sel = 1;
        float mx = N<float>(N_GET_DISABLED_CONTROL_NORMAL, 0, 239), my = N<float>(N_GET_DISABLED_CONTROL_NORMAL, 0, 240);
        int hover = -1;
        for (int i = 0; i < 2; ++i)
            if (std::fabs(mx - kTabs[i].x) < kTabW / 2 && std::fabs(my - kTabY) < kTabH / 2) hover = i;
        const int rows = sel == 1 ? 3 : 1;
        if (JustPressed(kUp)) row = (row + rows - 1) % rows;
        if (JustPressed(kDown)) row = (row + 1) % rows;
        if (row >= rows) row = 0;
        int over = mx > kLeftX && mx < kLeftX + kFullW / 3 && my > kBodyY ? (int)((my - kBodyY) / 0.0365f) : -1;   // the list's row under the mouse
        const bool click = JustPressed(237), onRow = over >= 0 && over < rows;
        if (onRow && click) row = over;
        if (hover >= 0 && click) sel = hover;
        if (JustPressed(kAccept) || (onRow && click)) {
            if (row == 1) act(info.switchServer);
            else if (row == 2) act(info.pasteInvite);
            else { choice = sel == 0 ? Choice::Story : Choice::LocalOnline; done = true; }
            if (row) N(N_PLAY_SOUND_FRONTEND, -1, "SELECT", "HUD_FRONTEND_DEFAULT_SOUNDSET", 1);
        }
        if (row != lastRow) { if (lastRow >= 0) N(N_PLAY_SOUND_FRONTEND, -1, "NAV_UP_DOWN", "HUD_FRONTEND_DEFAULT_SOUNDSET", 1); note.clear(); lastRow = row; }
        if (info.straight) {   // no menu: the character, and in; Back brings the menu
            const unsigned long long t = GetTickCount64() - t0;
            if (JustPressed(kCancel) || sel == 0) { info.straight = false; sel = 1; }
            else if (t > (doll.ped ? 5200u : 2600u) && (!info.ready || info.ready() || t > 25000)) { choice = Choice::LocalOnline; done = true; }
        }
        std::string line;
        if (devcmd::NextFor("ui", line)) {
            if (line.find("story") != std::string::npos) { choice = Choice::Story; done = true; }
            else if (line.find("online") != std::string::npos) { choice = Choice::LocalOnline; done = true; }
        }

        // draw
        if (sel != lastSel) { if (lastSel >= 0) N(N_PLAY_SOUND_FRONTEND, -1, "NAV_LEFT_RIGHT", "HUD_FRONTEND_DEFAULT_SOUNDSET", 1); lastSel = sel; }
        Rect(0.5f, 0.5f, 1.f, 1.f, {0, 0, 0, 90});
        DrawMenu(sel, row, info.straight ? "Joining..." : note, info, info.character ? &stats : nullptr);
        if (info.straight) ui::Buttons({{202, "Cancel"}}); else ui::Buttons({{201, "Select"}, {190, "Next"}, {189, "Previous"}});
        // the picture the launcher shows of this character: the last frame before going in, only its column of the screen
        if (done && choice == Choice::LocalOnline && still && faded && GetTickCount64() - t0 > 3400 && info.portrait) {
            const float x = kLeftX + kFullW * 5 / 6, half = 0.078f, top = 0.205f, h = half * 2 * 16.f / 9.f / 0.775f;   // head to waist, a tall hat too
            for (int i = 0; i < 6; ++i) {   // nothing over it for those frames; the screen runs a frame or two behind
                if (i == 3) shot::Take(info.portrait(), x - half, top, x + half, top + h);
                Wait(0);
                doll.Place(eye, kOrbitCentre, true);
                N(N_HIDE_HUD_AND_RADAR_THIS_FRAME);
                DisableAllControls();
            }
            shot::Finish(500);
        }
        Wait(0);
    }

    N(N_PLAY_SOUND_FRONTEND, -1, "SELECT", "HUD_FRONTEND_DEFAULT_SOUNDSET", 1);
    LOGI("startup", "-", "chose %s", choice == Choice::Story ? "STORY MODE" : "LOCAL ONLINE");
    FadeOut(500);
    doll.Drop();
    CamDestroy(cam);
    N(N_CLEAR_FOCUS);
    for (const char *d : kPortraits) N(N_SET_STREAMED_TEXTURE_DICT_AS_NO_LONGER_NEEDED, d);
    N(N_SET_STREAMED_TEXTURE_DICT_AS_NO_LONGER_NEEDED, "CHAR_MULTIPLAYER");
    N(N_SET_STREAMED_TEXTURE_DICT_AS_NO_LONGER_NEEDED, "mprankbadge");
    Freeze(me, false);
    N(N_SET_PLAYER_CONTROL, PlayerId(), 1, 0);
    if (choice == Choice::Story) { Wait(300); FadeIn(800); }
    return choice;
}

}  // namespace startup
