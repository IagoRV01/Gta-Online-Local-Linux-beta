#include "ui/startup.h"
#include <cmath>
#include "common/log.h"
#include "engine/gta.h"
#include "engine/shv.h"
#include "game/devcmd.h"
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
void DrawMenu(int sel, const Info &info) {
    Text("Grand Theft Auto V", kLeftX - 0.001f, 0.108f, 0.95f, kWhite, 1, 4);
    for (int i = 0; i < 2; ++i) {
        bool on = i == sel;
        Rect(kTabs[i].x, kTabY, kTabW, kTabH, on ? kTabOn : kTabOff);
        if (on) Rect(kTabs[i].x, kTabY - kTabH / 2 - 0.003f, kTabW, 0.006f, kStrip);
        Text(kTabs[i].title, kTabs[i].x, kTabY - 0.0135f, 0.35f, on ? kInk : kWhite, 0, 0);
    }
    const float px = kLeftX + kFullW / 3 + 0.0005f, pw = kFullW * 2 / 3 - 0.0005f, wrap = px + pw - 0.01f;
    Rect(px + pw / 2, kBodyY + kBodyH / 2, pw, kBodyH, kPanel);
    if (sel == 0) {
        Row(0, "Play Story Mode", "", true);
        for (int k = 0; k < 3; ++k) Sprite(kPortraits[k], px + pw / 2 + (k - 1) * 0.09f, kBodyY + 0.13f, 0.14f, 255);
        Text("Michael, Franklin and Trevor", px + 0.01f, kBodyY + 0.24f, 0.6f, kWhite, 1, 4, wrap);
        Text("Continue your story exactly where you left it.", px + 0.01f, kBodyY + 0.29f, 0.35f, kWhite, 1, 0, wrap);
    } else {
        bool fresh = info.characterName.empty();
        Row(0, fresh ? "Create Character" : "Play GTA Online", "", true);
        if (!fresh) Row(1, "Character", info.characterName, false);
        Sprite("CHAR_MULTIPLAYER", px + pw / 2, kBodyY + 0.13f, 0.14f, 255);
        Text(fresh ? "Create your character" : info.characterName, px + 0.01f, kBodyY + 0.24f, 0.6f, kWhite, 1, 4, wrap);
        Text(fresh ? "Make your own character and enter Los Santos. It is saved on your own server." : "Freeroam, Jobs, Races and Heists with the other players of your server.", px + 0.01f, kBodyY + 0.29f, 0.35f, kWhite, 1, 0, wrap);
        if (!info.serverText.empty()) Text(info.serverText, px + 0.01f, kBodyY + kBodyH - 0.045f, 0.32f, kAccent, 1, 0, wrap);
    }
}

}  // namespace

Choice Run(const Info &info) {
    N(N_DO_SCREEN_FADE_OUT, 0);
    int me = PlayerPed();
    N(N_SET_PLAYER_CONTROL, PlayerId(), 0, 0);
    Freeze(me, true);
    for (const char *d : kPortraits) N(N_REQUEST_STREAMED_TEXTURE_DICT, d, 0);
    N(N_REQUEST_STREAMED_TEXTURE_DICT, "CHAR_MULTIPLAYER", 0);

    unsigned long long t0 = GetTickCount64();
    auto camAt = [&](float &angle) {
        angle = (float)(GetTickCount64() - t0) / 1000.f * 0.012f + 3.6f;   // ~0.7 deg/s
        Vec3 eye{kOrbitCentre.x + kOrbitRadius * std::cos(angle), kOrbitCentre.y + kOrbitRadius * std::sin(angle), kOrbitHeight};
        return eye;
    };
    float angle = 0;
    Vec3 eye = camAt(angle);
    int cam = CamCreate(eye, kOrbitCentre, 50.f);
    N(N_SET_FOCUS_POS_AND_VEL, kOrbitCentre.x, kOrbitCentre.y, kOrbitCentre.z, 0.f, 0.f, 0.f);
    LOGI("startup", "-", "start screen shown (character: %s)", info.characterName.empty() ? "none" : info.characterName.c_str());

    int sel = 1, lastSel = -1;   // Online preselected
    bool faded = false, done = false;
    Choice choice = Choice::LocalOnline;
    while (!done) {
        if (!faded && GetTickCount64() - t0 > 1800) { FadeIn(1200); faded = true; }   // give the city time to stream
        eye = camAt(angle);
        CamMove(cam, eye, kOrbitCentre, 50.f);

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
        bool onRow = mx > kLeftX && mx < kLeftX + kFullW / 3 && my > kBodyY && my < kBodyY + 0.035f;   // the list's "Play" row
        if (hover >= 0 && JustPressed(237)) sel = hover;
        if (JustPressed(kAccept) || (onRow && JustPressed(237))) { choice = sel == 0 ? Choice::Story : Choice::LocalOnline; done = true; }
        std::string line;
        if (devcmd::NextFor("ui", line)) {
            if (line.find("story") != std::string::npos) { choice = Choice::Story; done = true; }
            else if (line.find("online") != std::string::npos) { choice = Choice::LocalOnline; done = true; }
        }

        // draw
        if (sel != lastSel) { if (lastSel >= 0) N(N_PLAY_SOUND_FRONTEND, -1, "NAV_LEFT_RIGHT", "HUD_FRONTEND_DEFAULT_SOUNDSET", 1); lastSel = sel; }
        Rect(0.5f, 0.5f, 1.f, 1.f, {0, 0, 0, 90});
        DrawMenu(sel, info);
        ui::Buttons({{201, "Select"}, {190, "Next"}, {189, "Previous"}});
        Wait(0);
    }

    N(N_PLAY_SOUND_FRONTEND, -1, "SELECT", "HUD_FRONTEND_DEFAULT_SOUNDSET", 1);
    LOGI("startup", "-", "chose %s", choice == Choice::Story ? "STORY MODE" : "LOCAL ONLINE");
    FadeOut(500);
    CamDestroy(cam);
    N(N_CLEAR_FOCUS);
    for (const char *d : kPortraits) N(N_SET_STREAMED_TEXTURE_DICT_AS_NO_LONGER_NEEDED, d);
    N(N_SET_STREAMED_TEXTURE_DICT_AS_NO_LONGER_NEEDED, "CHAR_MULTIPLAYER");
    Freeze(me, false);
    N(N_SET_PLAYER_CONTROL, PlayerId(), 1, 0);
    if (choice == Choice::Story) { Wait(300); FadeIn(800); }
    return choice;
}

}  // namespace startup
