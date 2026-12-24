#include "ui/menu.h"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include "engine/gta.h"
#include "engine/shv.h"

namespace ui {

using namespace gta;

// GTA Online's interaction menu look (am_pi_menu.c, the CommonMenu textures): the header picture with the title, the section
// in blue with "n / N", gradient rows, the white bar on the selected one, the arrows of a value, the description, the buttons.
static const int kVisible = 10;
static const float kW = 0.225f, kRow = 0.034722f, kText = 0.35f;
static void Spr(const char *tex, float x, float y, float w, float h, int c = 255) { N(N_DRAW_SPRITE, "CommonMenu", tex, x, y, w, h, 0.f, c, c, c, 255, 0, 0); }
static int Lines(const std::string &t, float x, float end) {
    N(N_SET_TEXT_FONT, 0); N(N_SET_TEXT_SCALE, kText, kText); N(N_SET_TEXT_WRAP, x, end);
    N(N_BEGIN_TEXT_COMMAND_GET_NUMBER_OF_LINES_FOR_STRING, "STRING");
    N(N_ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME, t.c_str());
    return N<int>(N_END_TEXT_COMMAND_GET_NUMBER_OF_LINES_FOR_STRING, x, 0.5f);
}
void Buttons(const std::vector<std::pair<int, const char *>> &btns) {   // the instructional buttons, bottom right (the first one is the rightmost)
    static int mv = 0, built = 0;
    static std::string shown;
    if (!mv) mv = N<int>(N_REQUEST_SCALEFORM_MOVIE, "instructional_buttons");
    if (!NB(N<int>(N_HAS_SCALEFORM_MOVIE_LOADED, mv))) return;
    std::string key;
    for (auto &b : btns) key += std::to_string(b.first) + b.second;
    if (key != shown || GameTimeMs() - built > 1000) {
        built = GameTimeMs(); shown = key;
        N<int>(N_BEGIN_SCALEFORM_MOVIE_METHOD, mv, "CLEAR_ALL"); N(N_END_SCALEFORM_MOVIE_METHOD);
        for (int i = 0; i < (int)btns.size(); ++i) {
            N<int>(N_BEGIN_SCALEFORM_MOVIE_METHOD, mv, "SET_DATA_SLOT");
            N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_INT, i);
            N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_PLAYER_NAME_STRING, N<const char *>(N_GET_CONTROL_INSTRUCTIONAL_BUTTONS_STRING, 2, btns[i].first, 1));
            N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_PLAYER_NAME_STRING, btns[i].second);
            N(N_END_SCALEFORM_MOVIE_METHOD);
        }
        N<int>(N_BEGIN_SCALEFORM_MOVIE_METHOD, mv, "DRAW_INSTRUCTIONAL_BUTTONS"); N(N_SCALEFORM_MOVIE_METHOD_ADD_PARAM_INT, 0); N(N_END_SCALEFORM_MOVIE_METHOD);
    }
    N(N_DRAW_SCALEFORM_MOVIE_FULLSCREEN, mv, 255, 255, 255, 255, 0);
}

bool Menu::Frame() {
    DisableAllControls();
    N(N_HIDE_HUD_AND_RADAR_THIS_FRAME);
    int n = (int)items.size();
    if (sel >= n) sel = n - 1;
    if (sel < 0) sel = 0;

    // ---- input
    bool back = false;
    if (JustPressed(kUp)) { sel = (sel + n - 1) % n; N(N_PLAY_SOUND_FRONTEND, -1, "NAV_UP_DOWN", "HUD_FRONTEND_DEFAULT_SOUNDSET", 1); }
    if (JustPressed(kDown)) { sel = (sel + 1) % n; N(N_PLAY_SOUND_FRONTEND, -1, "NAV_UP_DOWN", "HUD_FRONTEND_DEFAULT_SOUNDSET", 1); }
    int now = GameTimeMs();
    int dir = Pressed(kLeft) ? -1 : Pressed(kRight) ? 1 : 0;
    if (dir && n) {
        bool fire = false;
        if (dir != holdDir_) { holdDir_ = dir; holdStart_ = now; lastRepeat_ = now; fire = true; }
        else if (now - holdStart_ > 350 && now - lastRepeat_ > (now - holdStart_ > 1500 ? 30 : 90)) { lastRepeat_ = now; fire = true; }
        if (fire && items[sel].change) { items[sel].change(dir); N(N_PLAY_SOUND_FRONTEND, -1, "NAV_LEFT_RIGHT", "HUD_FRONTEND_DEFAULT_SOUNDSET", 1); }
    } else holdDir_ = 0;
    if (JustPressed(kAccept) && n && items[sel].select) {
        N(N_PLAY_SOUND_FRONTEND, -1, "SELECT", "HUD_FRONTEND_DEFAULT_SOUNDSET", 1);
        items[sel].select();
    }
    if (JustPressed(kCancel)) { back = true; N(N_PLAY_SOUND_FRONTEND, -1, "BACK", "HUD_FRONTEND_DEFAULT_SOUNDSET", 1); }

    // ---- draw
    n = (int)items.size();   // select() may have changed the list
    if (sel >= n) sel = n - 1;
    N(N_REQUEST_STREAMED_TEXTURE_DICT, "CommonMenu", 0);
    const bool cm = NB(N<int>(N_HAS_STREAMED_TEXTURE_DICT_LOADED, "CommonMenu"));
    float sz = N<float>(N_GET_SAFE_ZONE_SIZE);
    if (sz < 0.85f || sz > 1.f) sz = 1.f;
    const float m = (1.f - sz) * 0.5f, left = m + 0.016f, right = left + kW, x = left + kW / 2, hh = 0.0898f;
    const Color blue{93, 182, 229, 255};
    float y = m + 0.018f;   // the top edge of the next block
    if (cm) Spr("interaction_bgd", x, y + hh / 2, kW, hh); else Rect(x, y + hh / 2, kW, hh, {25, 85, 160, 255});
    float hs = title.size() > 20 ? 0.6f : 0.75f;
    const float room = kW - 0.024f, need = TextWidth(title, hs, 0);   // a long title ("CREATE CHARACTER") shrinks to its header
    if (need > room) hs *= room / need;
    Text(title, left + 0.012f, y + hh / 2 - hs * 0.037f, hs, kWhite, 1, 0);
    y += hh;
    Rect(x, y + kRow / 2, kW, kRow, {0, 0, 0, 255});
    std::string s = subtitle;
    for (char &c : s) c = (char)toupper((unsigned char)c);
    Text(s, left + 0.005f, y + 0.0045f, kText, blue, 1, 0);
    char pos[24];
    std::snprintf(pos, sizeof pos, "%d / %d", sel + 1, n);
    Text(pos, 0, y + 0.0045f, kText, blue, 2, 0, right - 0.005f);
    y += kRow;
    int first = std::max(0, sel - kVisible + 1), shown = std::min(kVisible, n - first);
    if (cm) Spr("gradient_bgd", x, y + kRow * shown / 2, kW, kRow * shown); else Rect(x, y + kRow * shown / 2, kW, kRow * shown, {0, 0, 0, 160});
    for (int i = first; i < first + shown; ++i, y += kRow) {
        const bool on = i == sel, off = !items[i].select && !items[i].change;
        if (on) { if (cm) Spr("gradient_nav", x, y + kRow / 2, kW, kRow); else Rect(x, y + kRow / 2, kW, kRow, {245, 245, 245, 255}); }
        Color tc = on ? Color{0, 0, 0, 255} : off ? Color{155, 155, 155, 255} : Color{245, 245, 245, 255};
        Text(items[i].label, left + 0.005f, y + 0.0045f, kText, tc, 1, 0);
        if (!items[i].value) continue;
        std::string v = items[i].value();
        if (items[i].change && on && cm) {   // the arrows around the value
            float rx = right - 0.016f, vw = TextWidth(v, kText, 0);
            Text(v, 0, y + 0.0045f, kText, tc, 2, 0, rx);
            Spr("arrowright", rx + 0.0075f, y + kRow / 2, 0.0115f, 0.0204f, 0);
            Spr("arrowleft", rx - vw - 0.0075f, y + kRow / 2, 0.0115f, 0.0204f, 0);
        } else Text(v, 0, y + 0.0045f, kText, tc, 2, 0, right - 0.005f);
    }
    if (n > kVisible) {
        Rect(x, y + kRow / 2, kW, kRow, {0, 0, 0, 204});
        if (cm) Spr("shop_arrows_upanddown", x, y + kRow / 2, 0.0156f, 0.0347f);
        y += kRow;
    }
    if (n && !items[sel].help.empty()) {
        const std::string &d = items[sel].help;
        y += 0.0028f;
        Rect(x, y + 0.0014f, kW, 0.0028f, {0, 0, 0, 255});
        y += 0.0028f;
        float dh = 0.011f + 0.0262f * Lines(d, left + 0.005f, right - 0.005f);
        if (cm) Spr("gradient_bgd", x, y + dh / 2, kW, dh); else Rect(x, y + dh / 2, kW, dh, {0, 0, 0, 160});
        Text(d, left + 0.005f, y + 0.004f, kText, kWhite, 1, 0, right - 0.005f);
    }
    Buttons({{202, "Back"}, {201, "Select"}});
    return !back;
}

bool Menu::Activate(const std::string &prefix, int dir) {
    for (size_t i = 0; i < items.size(); ++i) {
        if (items[i].label.compare(0, prefix.size(), prefix) != 0) continue;
        sel = (int)i;
        if (dir && items[i].change) items[i].change(dir);
        else if (!dir && items[i].select) items[i].select();
        return true;
    }
    return false;
}

}  // namespace ui
