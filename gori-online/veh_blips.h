// GTA Online's icon on the map for each vehicle (freemode.ysc func_12690 + func_12686). Shared with LocalOnline (client/gta-plugin/src/game/veh_blips.h is a copy).
#pragma once
struct VehBlip { const char *model; int sprite; };
static const VehBlip VEH_BLIPS[] = {
    {"voltic2", 533}, {"ruiner2", 530}, {"dune4", 531}, {"dune5", 531}, {"phantom2", 528}, {"technical2", 534}, {"technical3", 534}, {"boxville5", 529},
    {"wastelander", 532}, {"blazer5", 512}, {"apc", 558}, {"oppressor", 559}, {"halftrack", 560}, {"dune3", 561}, {"tampa3", 562}, {"trailersmall2", 563},
    {"alphaz1", 572}, {"bombushka", 573}, {"havok", 574}, {"howard", 575}, {"hunter", 576}, {"microlight", 577}, {"mogul", 578}, {"molotok", 579},
    {"nokota", 580}, {"pyro", 581}, {"rogue", 582}, {"starling", 583}, {"seabreeze", 584}, {"tula", 585}, {"stromberg", 595}, {"deluxo", 596},
    {"thruster", 597}, {"khanjali", 598}, {"riot2", 599}, {"volatol", 600}, {"barrage", 601}, {"akula", 602}, {"chernobog", 603}, {"avenger", 589},
    {"avenger3", 589}, {"strikeforce", 640}, {"speedo4", 637}, {"mule4", 636}, {"pounder2", 635}, {"oppressor2", 639}, {"seasparrow", 612}, {"caracara", 613},
    {"rrocket", 348}, {"kosatka", 760}, {"champion", 824}, {"buffalo4", 825}, {"deity", 823}, {"jubilee", 820}, {"granger2", 821}, {"patriot3", 818},
    {"cargobob5", 905}, {"brickade2", 840}, {"firetruk", 943}, {"blimp3", 638}, {"pbus2", 631}, {"terbyte", 632}, {"menacer", 633}, {"scramjet", 634},
    {"trailerlarge", 564},
    {"bruiser", 658}, {"bruiser2", 658}, {"bruiser3", 658}, {"brutus", 659}, {"brutus2", 659}, {"brutus3", 659}, {"cerberus", 660}, {"cerberus2", 660},
    {"cerberus3", 660}, {"deathbike", 661}, {"deathbike2", 661}, {"deathbike3", 661}, {"dominator4", 662}, {"dominator5", 662}, {"dominator6", 662},
    {"impaler2", 663}, {"impaler3", 663}, {"impaler4", 663}, {"imperator", 664}, {"imperator2", 664}, {"imperator3", 664}, {"issi4", 665}, {"issi5", 665},
    {"issi6", 665}, {"monster3", 666}, {"monster4", 666}, {"monster5", 666}, {"scarab", 667}, {"scarab2", 667}, {"scarab3", 667}, {"slamvan4", 668},
    {"slamvan5", 668}, {"slamvan6", 668}, {"zr380", 669}, {"zr3802", 669}, {"zr3803", 669}, {"dinghy4", 427}, {"seasparrow2", 753}, {"avisa", 746},
    {"alkonost", 758}, {"manchez2", 348}, {"verus", 749}, {"squaddie", 757}, {"dinghy5", 754}, {"winky", 745}, {"patrolboat", 755}, {"annihilator2", 759},
    {"veto", 747}, {"veto2", 748}, {"vetir", 750}, {"taxi", 198}, {"predator", 755}, {"rhino", 421}, {"submersible", 308}, {"submersible2", 308},
    {"lazer", 424}, {"besra", 424}, {"hydra", 424},
    {"technical", 426}, {"insurgent", 426}, {"insurgent2", 426}, {"insurgent3", 426}, {"limo2", 426},
};
