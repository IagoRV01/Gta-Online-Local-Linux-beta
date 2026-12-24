// ---------------------------------------------------------------- Darnell Inc. (Agents of Sabotage): the Garment Factory's app and The FIB Files
// Owning the Darnell Bros Garment Factory puts "Darnell Inc." on the phone (cellphone_flashhand func_109: slot 23, icon 62,
// in Settings' place) and on the computer inside. Both are Rockstar's ROBBERY_COMPUTER movie, fed like apphackerden.ysc:
// log in -> the four files (one of them the week's Priority File, paying double) -> the open file's three preps and its finale.
// Opening the first file is free, the next ones have a setup cost. Objectives are the game's own texts (Label), the places
// are the ones in the fm_content_hacker_* scripts. The mission engine is GoriOnline.cpp's (Step / Mission).
// Included from GoriOnline.cpp after BizAppsUI.inc.
static const float DARNELL_PC[] = {749.45f, -994.91f, -47.38f, 270.f};   // am_mp_hacker_den: the computer's trigger
static const Vec3 DARNELL_DROP = V3(718.1f, -983.5f, 23.5f);             // the factory's front steps
static const int DARNELL_SETUP = 20000, DARNELL_PAY = 150000, DARNELL_COOLDOWN = 20 * 60;
static int DarnellProp() { return OwnedOfType(T_GARMENT); }
static std::string DaKey(const std::string &k) { return "Darnell|" + k; }
static int DaFile() { return CustInt(DaKey("File")) - 1; }                      // the open file, -1 none
static bool DaPrep(int i) { return CustInt(DaKey("Preps")) >> i & 1; }
static bool DaReady() { return (CustInt(DaKey("Preps")) & 7) == 7; }
static int DaPriority() { return (int)((EpochNow() / 86400 + 3) / 7 % 4); }     // a new one each week
static int DaCool(int f) { return std::max(0, CustInt(DaKey("Done" + std::to_string(f))) + DARNELL_COOLDOWN - (int)EpochNow()); }
static int DaPay(int f) { return DARNELL_PAY * (f == DaPriority() ? 2 : 1); }
static std::string DaL(const char *label, const char *fallback) { std::string t = Label(label); return t.empty() ? fallback : t; }
static const char *DA_FILE_NAME[] = {"HF_BMPS_4", "HF_BMPS_2", "HF_BMPS_1", "HF_BMPS_3"}, *DA_FILE_TITLE[] = {"HF_BMT_4", "HF_BMT_2", "HF_BMT_1", "HF_BMT_3"};
static const char *DaSet() { return g_app.pi == -2 ? "Darnell_App_Phone_Sounds" : "Darnell_App_Computer_Sounds"; }

// ---- the missions
static Step DaIn(Step s) { s.indoors = true; return s; }
static Step DaOut(const std::string &text, Vec3 door, Vec3 street, float h) {   // back at the way in: out to the street
    Step s = DaIn(Goto(text, door, 1.8f));
    s.onDone = [street, h] { N(N_DO_SCREEN_FADE_OUT, 400); Wait(450); Teleport(street.x, street.y, street.z, h); N(N_DO_SCREEN_FADE_IN, 500); };
    return s;
}
static Step DaBoom(Step s) { Vec3 p = s.pos; s.onDone = [p] { N(N_ADD_EXPLOSION, p.x, p.y, p.z, 2, 5.f, 1, 0, 1.f, 0); }; return s; }
static Vec3 DaBuyer() { static const Vec3 B[] = {V3(693.3f, -875.6f, 23.1f), V3(759.8f, -698.9f, 27.7f), V3(898.1f, -875.8f, 25.1f)}; return B[Rand(3)]; }
static const char *DA_MW = "s_m_y_blackops_01", *DA_RIFLE = "weapon_carbinerifle", *DA_SMG = "weapon_smg";

static void DaPrepSteps(int f, int i, Mission &m) {
    auto &st = m.steps;
    auto home = [&](const char *lab, const char *fb) { st.push_back(Deliver(DaL(lab, fb), DARNELL_DROP, false)); };
    switch (f * 4 + i) {
    case 0: {   // Hacking Device: seize it, plant it in LSIA's control tower
        st.push_back(Enemies(Goto(DaL("CPPD_OBJ_2", "Locate the hacking device."), V3(480.0f, -3060.0f, 6.1f), 25.f), 6, DA_MW, DA_SMG));
        st.push_back(Pickup(DaL("CPPD_OBJ_3", "Steal the ~g~hacking device~s~."), V3(480.0f, -3060.0f, 6.1f), 1, "prop_cs_tablet"));
        st.push_back(Goto(DaL("CPPD_OBJ_4", "Go to ~y~LSIA~s~."), V3(-1050.0f, -2720.0f, 13.8f), 25.f));
        Step h = Hold(DaL("CPPD_OBJ_6", "Plant the ~g~hacking device~s~."), V3(-1337.3f, -2544.3f, 12.9f), 6); h.snapFoot = true; h.wanted = 0;
        st.push_back(h);
        Step e = Escape(DaL("CP_OT_LEAVE1", "Leave LSIA."), V3(-1337.3f, -2544.3f, 12.9f), 500.f); e.wanted = 2; st.push_back(e);
        break;
    }
    case 1: {   // Sonar Equipment: on a salvage crew's boat at the docks
        Vec3 d = V3(-549.4f, -2856.8f, 6.1f);
        st.push_back(Enemies(Goto(DaL("CPSE_HLP_4", "Search the docks for the sonar equipment."), d, 25.f), 6, "s_m_y_dockwork_01", "weapon_pistol"));
        st.back().text = "Search the ~y~docks~s~ for the salvage crew.";
        st.push_back(Pickup(DaL("CPSE_OBJ_4", "Steal the ~g~sonar equipment~s~."), d, 1, "prop_cs_cardbox_01"));
        home("CPSE_OBJ_5", "Deliver the sonar to the ~y~Garment Factory~s~."); break;
    }
    case 2: {   // Weaponized Aircraft: Merryweather's Tula, moored off the coast
        Step s = Steal(DaL("CPT_OBJ_2", "Steal the ~b~Tula~s~."), V3(-1650.f, -3200.f, 14.0f), 330.f, "tula");
        st.push_back(Enemies(s, 6, DA_MW, DA_RIFLE));
        Step dl = Deliver(DaL("CPT_OBJ_4", "Stash the Tula at a ~y~marked location~s~."), V3(1700.f, 3250.f, 41.f), true); dl.snapRoad = false; dl.radius = 45.f; dl.indoors = true;
        st.push_back(dl); break;
    }
    case 4: {   // Private Military Armor: a Merryweather lockup
        Vec3 l = V3(142.5f, 6366.4f, 30.5f);
        st.push_back(Enemies(Goto(DaL("HZPA_OBJ01", "Go to the ~y~Merryweather lockup~s~."), l, 30.f), 7, DA_MW, DA_RIFLE));
        st.push_back(KillAll(DaL("HZPA_OBJ03", "Take out the ~r~Merryweather agents~s~."), l, 0, DA_MW, DA_RIFLE));
        st.push_back(Pickup(DaL("HZPA_OBJ04", "Locate the armor."), l, 1, "prop_mil_crate_01"));
        home("HZPA_OBJ07A", "Deliver the armor to the ~y~Garment Factory~s~."); break;
    }
    case 5: {   // Infiltration Equipment: an NCO's military pass, then a military vehicle
        Vec3 l = V3(2885.8f, 4375.7f, 49.3f);
        st.push_back(Enemies(Goto("Go to the ~y~military lockup~s~.", l, 30.f), 6, "s_m_y_marine_01", DA_RIFLE));
        st.push_back(Pickup("Take the ~g~military pass~s~.", l, 1, "prop_ld_wallet_01"));
        st.push_back(Steal("Steal the ~b~military vehicle~s~.", V3(l.x + 14.f, l.y + 8.f, l.z), 20.f, "crusader"));
        Step dl = Deliver("Stash the vehicle at the ~y~marked location~s~.", V3(-1149.2f, -1993.5f, 13.2f)); dl.chasers = 2; st.push_back(dl); break;
    }
    case 6:     // Override Key: the contact in the Music Locker (under the casino)
        st.push_back(Goto("Meet the contact at the ~y~Music Locker~s~.", V3(987.3f, 79.3f, 80.9f), 5.f));
        st.push_back(Pickup(DaL("HZPO_OBJ01", "Collect the ~g~override key~s~."), V3(987.3f, 79.3f, 80.9f), 1, "prop_cs_keys_01"));
        home("HZPO_OBJ02", "Deliver the override key to the ~y~Garment Factory~s~."); break;
    case 8: {   // EMP Charges: one of three places
        static const struct { const char *lab, *fb; Vec3 p; } W[] = {{"EMP_OT_GOTO0", "Go to the ~y~Palmer-Taylor Power Station~s~.", V3(2787.9f, 1417.7f, 24.4f)},
            {"EMP_OT_GOTO1", "Go to the ~y~Redwood Lights Track~s~.", V3(1100.f, 2400.f, 50.f)}, {"EMP_OT_GOTO2", "Go to ~y~La Puerta~s~.", V3(-596.f, -1650.f, 20.f)}};
        auto &w = W[Rand(3)];
        st.push_back(Enemies(Goto(DaL(w.lab, w.fb), w.p, 25.f), 6, "s_m_m_security_01", DA_SMG));
        st.push_back(KillAll(DaL("EMP_OT_TAKEO", "Take out the ~r~security~s~."), w.p, 0, DA_MW, DA_SMG));
        st.push_back(Pickup(DaL("EMP_OT_COLLE", "Collect the ~g~EMP charges~s~."), w.p, 1, "prop_box_ammo04a"));
        home("EMP_OT_DELIV", "Deliver the EMP charges to the ~y~Garment Factory~s~."); break;
    }
    case 9: {   // Approach Vehicle: a helicopter out of an LSIA hangar
        st.push_back(Goto(DaL("HELI_OT_GOTO", "Go to ~y~LSIA~s~."), V3(-1050.0f, -2720.0f, 13.8f), 30.f));
        st.push_back(Enemies(Steal(DaL("HELI_OT_STEAL", "Steal a ~b~helicopter~s~."), V3(-1145.9f, -2864.4f, 13.9f), 240.f, "supervolito"), 5, "s_m_m_security_01", "weapon_pistol"));
        Step dl = Deliver(DaL("HELI_OT_DELIV", "Stash the helicopter at the ~y~marked location~s~."), V3(1770.f, 3240.f, 42.f)); dl.snapRoad = false; dl.radius = 30.f; dl.indoors = true; dl.wanted = 2;
        st.push_back(dl); break;
    }
    case 10: {  // Facial Recognition: a surveillance drone out of a Felon's trunk, then the target's face
        static const struct { const char *lab, *fb; Vec3 p; } W[] = {{"SCAN_OT_GOTO0", "Go to ~y~Vespucci~s~.", V3(-1199.f, -1155.f, 7.7f)},
            {"SCAN_OT_GOTO1", "Go to ~y~Alta~s~.", V3(285.f, -170.f, 60.f)}, {"SCAN_OT_GOTO2", "Go to ~y~Davis~s~.", V3(100.f, -1920.f, 20.8f)}};
        auto &w = W[Rand(3)];
        st.push_back(Pickup(DaL("SCAN_OT_STEAL", "Steal the ~g~surveillance drone~s~."), V3(-340.6f, -876.5f, 31.1f), 1, "prop_cs_cardbox_01"));
        st.push_back(Goto(DaL(w.lab, w.fb), w.p, 20.f));
        Step h = Hold("Scan the ~b~target's~s~ face from here.", w.p, 12); h.holdStill = true; h.snapFoot = true; st.push_back(h);
        break;
    }
    case 12: {  // Mobile Tracking: the tracker under an Eberhard van
        static const struct { const char *lab, *fb; Vec3 p; } W[] = {{"WBRC_OBJ_GOTO0", "Go to ~y~Rockford Hills~s~.", V3(-846.1f, -400.4f, 31.4f)},
            {"WBRC_OBJ_GOTO1", "Go to ~y~La Puerta~s~.", V3(-586.3f, -1599.1f, 27.f)}, {"WBRC_OBJ_GOTO2", "Go to ~y~La Mesa~s~.", V3(819.1f, -2396.8f, 25.f)}};
        auto &w = W[Rand(3)];
        st.push_back(Goto(DaL(w.lab, w.fb), w.p, 30.f));
        Step h = Hold("Plant the ~g~tracker~s~ on the van.", w.p, 8); h.snapFoot = true; st.push_back(h);
        Step e = Escape(DaL("WBRC_OBJ_STSH", "Leave the area."), w.p, 250.f); e.text = "Leave the area."; st.push_back(e); break;
    }
    case 13: {  // Thermal Charges: the delivery list at Post OP, then the warehouse
        Vec3 p = V3(-451.0f, -1689.6f, 18.f);
        st.push_back(Goto(DaL("WBTC_OBJ_GOTO1", "Go to the ~y~Post OP depot~s~."), V3(-421.f, -2787.f, 6.f), 15.f));
        Step h = Hold(DaL("WBTC_OBJ_SRCH1", "Search the ~y~depot~s~ for a delivery list."), V3(-421.f, -2787.f, 6.f), 5); h.holdStill = true; h.snapFoot = true; st.push_back(h);
        st.push_back(Enemies(Goto(DaL("WBTC_OBJ_GOTO2", "Go to the ~y~warehouse~s~."), p, 25.f), 7, "s_m_m_security_01", DA_SMG));
        st.push_back(Pickup(DaL("WBTC_OBJ_STEAL", "Steal the ~g~thermal charges~s~."), p, 1, "prop_box_ammo04a"));
        home("WBTC_OBJ_DLVR", "Deliver the charges to the ~y~Garment Factory~s~."); break;
    }
    case 14: {  // Encryption Bypass: an agent's flat and the malware in it
        static const struct { const char *lab, *fb; Vec3 p; } W[] = {{"WBMW_OBJ_GOTO0", "Go to ~y~Downtown Vinewood~s~.", V3(285.f, 80.f, 94.f)},
            {"WBMW_OBJ_GOTO1", "Go to ~y~Vespucci Canals~s~.", V3(-1100.f, -1050.f, 2.2f)}, {"WBMW_OBJ_GOTO2", "Go to ~y~West Vinewood~s~.", V3(-480.f, 220.f, 83.f)}};
        auto &w = W[Rand(3)];
        const InteriorDef *d = FindInterior("house_mid");
        st.push_back(Goto(DaL(w.lab, w.fb), w.p, 25.f));
        st.push_back(Interior(Goto(DaL("WBMW_OBJ_BREAK", "Break into the ~y~apartment~s~."), w.p, 3.f), "house_mid"));
        if (d) {
            st.push_back(DaIn(Pickup(DaL("WBMW_OBJ_STEAL", "Steal the ~g~malware~s~."), V3(d->x - 3.f, d->y + 3.f, d->z), 1, "prop_cs_usb_drive")));
            st.push_back(DaOut(DaL("WBMW_OBJ_LEAVE", "Leave the ~y~apartment~s~."), V3(d->x, d->y, d->z), w.p, 0.f));
        }
        Step dl = Deliver(DaL("WBMW_OBJ_DLVR", "Deliver the malware to the ~y~Garment Factory~s~."), DARNELL_DROP, false); dl.chasers = 2; st.push_back(dl); break;
    }
    }
}
static void DaFinaleSteps(int f, Mission &m) {
    auto &st = m.steps;
    Vec3 buyer = DaBuyer();
    if (f == 0) {   // The Black Box File: ground the plane, take its black box
        Step h = HackAt("Hack ~g~air traffic control~s~ at LSIA.", V3(-1337.3f, -2544.3f, 12.95f), 60.f); h.indoors = false; h.snapFoot = false; st.push_back(h);
        Step fly = Steal("Enter the ~b~Tula~s~.", V3(-1650.f, -3200.f, 14.0f), 330.f, "tula"); fly.wanted = 2; st.push_back(fly);
        Step c = Goto("Follow the plane to the ~y~crash site~s~.", V3(-539.f, 4430.f, 60.f), 350.f); c.indoors = true; st.push_back(c);
        Vec3 crash = V3(320.89f, 3980.26f, 2.727f);   // on the bed of the Alamo Sea: a dive
        st.push_back(DaIn(Pickup(DaL("HCF_OBJ_10", "Search the ~y~crash site~s~ for the black box."), crash, 1, "prop_box_ammo04a")));
        Step dl = Deliver("Deliver the black box to the ~y~buyer~s~.", buyer, false); dl.chasers = 3; dl.snapRoad = true; st.push_back(dl);
    } else if (f == 1) {   // The Brute Force File: Fort Zancudo's Scarab
        Vec3 z = V3(-1813.f, 3080.f, 32.8f);
        st.push_back(Goto("Go to ~y~Fort Zancudo~s~.", V3(-1590.f, 2800.f, 17.f), 25.f));
        Step go = Enemies(Goto("Enter the ~y~loading bay~s~.", z, 15.f), 8, "s_m_y_marine_01", DA_RIFLE);
        go.onStart = [] { N(N_SET_MAX_WANTED_LEVEL, 0); }; st.push_back(go);   // the disguise: the base doesn't shoot on sight
        Step sc = Steal("Steal the ~b~HVY Scarab~s~.", V3(-1835.f, 3065.f, 32.8f), 150.f, "scarab"); st.push_back(sc);
        Step out = Goto("Escape through the ~y~tunnel~s~.", V3(-2624.f, 2969.f, 8.8f), 14.f); out.onStart = [] { N(N_SET_MAX_WANTED_LEVEL, 5); }; out.wanted = 3; out.snapFoot = false; out.indoors = true; st.push_back(out);
        st.push_back(Escape("Lose the ~r~cops~s~."));
        st.push_back(Deliver("Deliver the Scarab to the ~y~buyer~s~.", V3(-3252.f, 991.2f, 11.5f)));
        m.onCleanup = [] { N(N_SET_MAX_WANTED_LEVEL, 5); };
    } else if (f == 2) {   // The Fine Art File: the penthouse at Maze Bank West
        const InteriorDef *d = FindInterior("office_mbw");
        Vec3 in = d ? V3(d->x, d->y, d->z) : V3(-1392.7f, -480.5f, 72.f), door = V3(-1370.4f, -503.1f, 33.2f);
        int art = Rand(3); char a[16], b[16], c[16];
        std::snprintf(a, sizeof a, "PH_OT_STETIK%d", art); std::snprintf(b, sizeof b, "PH_OT_DELTIK%d", art); std::snprintf(c, sizeof c, "PH_OT_COLTIK%d", art);
        Step emp = Hold(DaL("PH_OT_PLAEMP", "Plant the ~g~EMP charges~s~."), door, 6); emp.snapFoot = true;
        emp.onDone = [] { N(N_SET_ARTIFICIAL_LIGHTS_STATE, 1); }; st.push_back(emp);
        st.push_back(Interior(Goto(DaL("PH_OT_ENTPEN0", "Enter the hatch to the ~y~penthouse~s~."), door, 5.f), "office_mbw"));
        st.push_back(DaIn(KillAll(DaL("EMP_OT_TAKEO", "Take out the ~r~security~s~."), in, 5, "s_m_m_highsec_01", DA_SMG)));
        Step p = DaIn(Pickup(DaL(a, "Steal the ~g~artwork~s~."), V3(in.x + 1.f, in.y + 6.f, in.z), 1, "prop_idol_01")); st.push_back(p);
        st.push_back(DaOut(DaL("PH_OT_ENTGAR0", "Exit to the ~y~garage~s~."), in, V3(-1406.f, -462.f, 34.5f), 30.f));
        Step dl = Deliver(DaL(b, "Deliver the artwork to the ~y~buyer~s~."), buyer, false); dl.chasers = 3; dl.wanted = 3; dl.snapRoad = true; st.push_back(dl);
        m.onCleanup = [] { N(N_SET_ARTIFICIAL_LIGHTS_STATE, 0); };
    } else {   // Project Breakaway: under the Union Depository
        static const char *EV[][3] = {{"WBFIN_OBJ_STEHD", "WBFIN_OBJ_DELHD", "prop_cs_tablet"}, {"WBFIN_OBJ_STESS", "WBFIN_OBJ_DELSS", "prop_box_ammo04a"}, {"WBFIN_OBJ_STEBB", "WBFIN_OBJ_DELBB", "prop_cs_cardbox_01"}};
        auto &e = EV[Rand(3)];
        const InteriorDef *d = FindInterior("breakaway");
        Vec3 in = d ? V3(d->x, d->y, d->z) : V3(2.7f, -667.f, 16.1f), door = V3(10.f, -668.f, 33.4f);
        st.push_back(Goto(DaL("WBFIN_OBJ_GOTO", "Use Trackify to locate Project Breakaway."), door, 25.f));
        st.push_back(Interior(Goto(DaL("WBFIN_OBJ_ESF", "Break into ~y~Project Breakaway~s~."), door, 5.f), "breakaway"));
        st.push_back(DaIn(KillAll(DaL("WBFIN_OBJ_KILL", "Take out the ~r~security~s~."), in, 6, DA_MW, DA_SMG)));
        st.push_back(HackAt(DaL("WBFIN_OBJ_HPC", "Hack the ~g~terminal~s~."), V3(in.x, in.y - 5.f, in.z), 180.f));
        Step mw = DaIn(Hold(DaL("WBFIN_OBJ_WMW", "Wait for the malware to upload."), V3(in.x, in.y - 5.f, in.z), 15)); mw.holdStill = true; mw.radius = 8.f; mw.enemies = 5; mw.enemyModel = DA_MW; mw.enemyWeapon = DA_SMG; st.push_back(mw);
        st.push_back(DaIn(Pickup(DaL(e[0], "Steal the ~g~evidence~s~."), V3(in.x + 2.f, in.y - 9.f, in.z), 1, e[2])));
        st.push_back(DaOut(DaL("WBFIN_OBJ_LSF", "Exit ~y~Project Breakaway~s~."), in, door, 200.f));
        Step dl = Deliver(DaL(e[1], "Deliver the evidence to the ~y~buyer~s~."), buyer, false); dl.chasers = 3; dl.wanted = 3; dl.snapRoad = true; st.push_back(dl);
    }
}
static void DarnellMission(int f, int i) {
    if (f < 0 || f > 3 || i < 0 || i > 3) return;
    char lab[20]; std::snprintf(lab, sizeof lab, "APPR_MN%d_%d", f, i);
    Mission m;
    m.name = DaL(lab, "FIB FILE");
    m.timeLimitMs = i == 3 ? 40 * 60000 : 25 * 60000;
    if (i < 3) {
        DaPrepSteps(f, i, m);
        m.coopPay = 10000;
        m.onSuccess = [f, i] {
            if (DaFile() == f) g_cust[DaKey("Preps")] = CustInt(DaKey("Preps")) | 1 << i;
            Save(); GiveRP(1000, "FIB File prep");
            Shard("~g~PREP COMPLETE", DaReady() ? "The finale is ready: open the ~b~Darnell Inc.~s~ app." : Label(DA_FILE_NAME[f]));
        };
    } else {
        DaFinaleSteps(f, m);
        int pay = DaPay(f);
        m.coopPay = pay / 2;
        m.onSuccess = [f, pay] {
            g_cust[DaKey("Done" + std::to_string(f))] = (int)EpochNow();
            g_cust[DaKey("File")] = 0; g_cust[DaKey("Preps")] = 0; CustAdd(DaKey("Finished"), 1);
            AddCash(pay); Save(); GiveRP(5000, "FIB File");
            Shard("~g~FILE COMPLETE", Label(DA_FILE_NAME[f]) + ": " + Money(pay));
        };
    }
    StartMission(m);
}

// ---- the app
static void DaFeedFiles() {
    for (int f = 0; f < 4; ++f) {
        int state = DaCool(f) ? 1 : 0;
        char lab[20]; std::snprintf(lab, sizeof lab, "APPR_MD%d_3", f);
        AppCall("ADD_ROBBERY");
        PInt(f); PLabel(DA_FILE_NAME[f]); PInt(DaPay(f)); PStr("robbery_" + std::to_string(f)); PStr("ROBBERY_COMPUTER_IMG");
        PBool(f == DaPriority()); PInt(state); PBool(state == 0); PLabel(lab);
        AppEnd();
    }
}
static void DaFeedMissions(int f) {
    for (int i = 0; i < 4; ++i) {
        char n[20], d[20]; std::snprintf(n, sizeof n, "APPR_MN%d_%d", f, i); std::snprintf(d, sizeof d, "APPR_MD%d_%d", f, i);
        AppCall("ADD_MISSION");
        PInt(f); PInt(i); PLabel(n); PLabel(d); PStr("mission_" + std::to_string(f) + "_" + std::to_string(i) + (f == 2 && i == 3 ? "a" : "")); PStr("ROBBERY_COMPUTER_IMG");
        PInt(i == 3 ? (DaReady() ? 0 : 2) : DaPrep(i) ? 1 : 0);
        AppEnd();
    }
}
static void DaShow(int s) { g_app.screen = s; AppCall("SHOW_SCREEN"); PInt(s); AppEnd(); }
static void DaFocus() { AppCall("SET_MOUSE_INPUT"); PFloat(0.5f); PFloat(0.5f); AppEnd(); AppInput(189); }   // apphackerden func_90
static void DaMain() {   // after the log in: the files, or the open one's missions
    int f = DaFile();
    DaFeedFiles();
    if (f >= 0) { DaFeedMissions(f); AppCall("SET_ACTIVE_ROBBERY_INDEX"); PInt(f); AppEnd(); }
    DaShow(f >= 0 ? 2 : 1);
}
static void DaError(const char *label, int n = -1) {
    AppCall("SHOW_OVERLAY"); PLabel("APPR_ERR_T");
    N(N_BEGIN_TEXT_COMMAND_SCALEFORM_STRING, label); if (n >= 0) N(N_ADD_TEXT_COMPONENT_INTEGER, n); N(N_END_TEXT_COMMAND_SCALEFORM_STRING);
    PLabel("APPR_BTN_B"); AppEnd(); DaFocus();
    g_app.pending = 9; AppSound("Error", DaSet());
}
static void DaHide() { g_app.pending = 0; AppCall("HIDE_OVERLAY"); AppEnd(); }
enum { DAP_NONE, DAP_FILE, DAP_MISSION };
static void DaSelect(int sel) {
    Log("darnell: selection %d (screen %d, pending %d)", sel, g_app.screen, g_app.pending);
    if (g_app.screen == 0) { AppSound("Confirm", DaSet()); DaMain(); return; }
    if (g_app.pending == 9) { DaHide(); AppSound("Cancel", DaSet()); return; }
    if (sel == 2 && g_app.pending) { DaHide(); AppSound("Cancel", DaSet()); return; }
    if (sel == 1 && g_app.pending) {
        int what = g_app.pending, arg = g_app.pendArg;
        DaHide();
        if (what == DAP_FILE) {
            int cost = CustInt(DaKey("Opened")) ? DARNELL_SETUP : 0;
            if (cost) { PayWhat pw("FIB File setup"); g_payFromBank = true; bool ok = Pay(cost); g_payFromBank = false; if (!ok) { DaError("APPR_ERR_D0", DARNELL_SETUP); return; } }
            g_cust[DaKey("File")] = arg + 1; g_cust[DaKey("Preps")] = 0; CustAdd(DaKey("Opened"), 1); Save();
            AppSound("Confirm", DaSet()); DaMain(); return;
        }
        if (what == DAP_MISSION) { int f = DaFile(); AppSound("Launch_Mission", DaSet()); AppClose([f, arg] { DarnellMission(f, arg); }); return; }
        return;
    }
    if (g_app.pending) return;
    if (g_app.screen == 1 && sel >= 3 && sel <= 6) {
        int f = sel - 3;
        if (g_mActive) { DaError("APPR_ERR_D5"); return; }
        if (DaCool(f)) { DaError("APPR_ERR_D7"); return; }
        AppCall("SHOW_OVERLAY"); PLabel(DA_FILE_TITLE[f]); PLabel("APPR_CONF_R_D"); PLabel("APPR_BTN_CONF"); PBool(true); PLabel("APPR_BTN_CANCEL");
        PInt(CustInt(DaKey("Opened")) ? DARNELL_SETUP : 0); AppEnd(); DaFocus();
        g_app.pending = DAP_FILE; g_app.pendArg = f; AppSound("Confirm", DaSet());
    } else if (g_app.screen == 2 && sel >= 7 && sel <= 10) {
        int f = DaFile(), i = sel - 7;
        if (f < 0) return;
        if (g_mActive) { DaError("APPR_ERR_D5"); return; }
        if (i == 3 ? !DaReady() : DaPrep(i)) { if (i == 3) DaError("APPR_ERR_D4"); else AppSound("Error", DaSet()); return; }
        char t[24]; std::snprintf(t, sizeof t, "APPR_MN%d_%d%s", f, i, i == 3 ? "T" : "");
        AppCall("SHOW_OVERLAY"); PLabel(t); PLabel("APPR_CONF_MD"); PLabel("APPR_BTN_CONF"); PBool(true); PLabel("APPR_BTN_CANCEL"); AppEnd(); DaFocus();
        g_app.pending = DAP_MISSION; g_app.pendArg = i; AppSound("Confirm", DaSet());
    }
}
static bool DaBack() {   // true: the app closes
    if (g_app.pending) { DaHide(); AppSound("Cancel", DaSet()); return false; }
    return true;
}
static void BizOpenDarnell(int pi) {   // pi -2: from the phone
    if (g_menuOpen) CloseMenu();
    g_app = BizApp(); g_app.kind = 3; g_app.pi = pi;
    N(N_REQUEST_STREAMED_TEXTURE_DICT, "ROBBERY_COMPUTER_IMG", 0);
    if (!AppLoad("ROBBERY_COMPUTER")) return;
    g_app.kind = 3; g_app.pi = pi; g_app.openedAt = Now(); g_app.screen = 0;
    AppCall("SET_GAMERNAME"); PStr(PlayerTag()); AppEnd();
    DaShow(0);
    Log("darnell: opened from the %s (file %d, preps %d)", pi == -2 ? "phone" : "computer", DaFile(), CustInt(DaKey("Preps")));
}
static bool DarnellDeskTick(int pi, const Vec3 &mp, bool onFoot) { return DeskTick(pi, DARNELL_PC, "the Darnell Inc. computer", BizOpenDarnell, mp, onFoot); }
