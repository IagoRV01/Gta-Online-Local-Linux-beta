// ---------------------------------------------------------------- Who gets the buttons (controller above all), as in GTA Online
// The game world never stops here, so what you press in a menu would also reach your character or your car: L2 zooming the map
// out was the brake, B closing the menu the cinematic camera, the D-pad the phone, the radio and the headlights. A network
// game cuts them off; these are the same rules (am_pi_menu.ysc's lists, and everything while the pause menu is up).
// g_ctlBusy (GoriOnline.cpp): a full-screen screen of ours has the controller (set by its own tick each frame)
static void CtlBlockAll() {                  // every action of the character and the vehicle; the frontend's stay
    for (int k = 0; k <= 186; ++k) N(N_DISABLE_CONTROL_ACTION, 0, k, 1);
    for (int k = 244; k <= 360; ++k) if (k != 249 && k != 348 && k != 245 && k != 246) N(N_DISABLE_CONTROL_ACTION, 0, k, 1);   // not: push to talk, map points, chat
}
static void CtlBlockMenu() {                 // the interaction menu: you can still walk, drive and look around
    static const int L[] = {25, 99, 24, 53, 54, 142, 140, 141, 143, 114, 70, 69, 68, 47, 100, 257, 263, 264, 102, 74, 75, 22, 37, 92, 91, 157, 158, 159, 160, 161, 162, 163,
                            164, 165, 23, 101, 36, 44, 199, 200, 85, 81, 82, 83, 84, 104, 80, 14, 15, 16, 17, 0, 45, 55, 73, 27, 19, 20, 51, 52, 46, 48, 86, 244,
                            288, 289, 290, 291, 292, 293, 294, 295, 296, 297, 298, 299, 300, 301, 302, 303, 304, 305, 306, 337, 345, 346, 347, 349, 350, 351, 352, 353, 354, 355, 356, 357};
    for (int k : L) N(N_DISABLE_CONTROL_ACTION, 0, k, 1);
}
static bool CtlPaused() { return NB(N<int>(N_IS_PAUSE_MENU_ACTIVE)) || N<int>(N_GET_PAUSE_MENU_STATE) != 0; }
static void ControlsTick() {
    static int allUntil = 0, menuUntil = 0;
    if (!YouActive()) { allUntil = menuUntil = 0; g_ctlBusy = false; return; }
    int now = Now();
    if (CtlPaused() || g_ctlBusy || CoronaActive() || NjActive() || g_rw.open || g_webOpen) allUntil = now + 250;   // a little longer: the press that closes it is not one of the game's
    else if (g_menuOpen) menuUntil = now + 250;
    g_ctlBusy = false;
    if (now < allUntil) CtlBlockAll();
    else if (now < menuUntil) CtlBlockMenu();
}
