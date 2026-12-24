# Cuts real shader blocks (and the vertex layout their geometry uses) out of exported Cayo Perico drawables.
import re, os
OUT = 'templates'
def shaders(path):
    s = open(path, encoding='utf-8').read()
    sg = s[s.index('<Shaders>'):s.index('</Shaders>')]
    items = re.findall(r'(   <Item>\s*<Name>.*?</Parameters>\s*</Item>)', sg, re.S)
    geos = re.findall(r'<ShaderIndex value="(\d+)" />.*?(<Layout type="GTAV1">.*?</Layout>)', s, re.S)
    lay = {}
    for i, l in geos: lay.setdefault(int(i), l)
    return items, lay
def pick(path, name, must):
    items, lay = shaders(path)
    for i, it in enumerate(items):
        if all(m.lower() in it.lower() for m in must):
            open(os.path.join(OUT, name + '.shader.xml'), 'w', encoding='utf-8').write(it)
            open(os.path.join(OUT, name + '.layout.xml'), 'w', encoding='utf-8').write(lay[i])
            print(name, 'from', os.path.basename(path), 'shader', i, re.sub(r'\s+', ' ', lay[i])[:120]); return
    raise SystemExit('not found: ' + name)
S = 'study/'
pick(S + 'xml3/h4_mph4_ter02_terr_04.ydr.xml', 'land', ['islx_cs_flat_dirt', 'im_grass13bdeep'])
pick(S + 'xml3/h4_mph4_ter01_01.ydr.xml', 'rock', ['CS_ISLX_CstCliff_0003c', 'cs_cm_river_rck_dark02', 'CS_ISLX_sea_cliff_01', 'cs_rsn_sl_searock_01'])
pick(S + 'xml/h4_mph4_ter03_ext_64.ydr.xml', 'sand', ['cs_rns_cm_beach_duneW_001'])
pick(S + 'xml4/h4_mph4_man_building_front.ydr.xml', 'stucco', ['<Name>normal_spec</Name>', 'MLW_Stucco_Rustic_ab'])
pick(S + 'xml4/h4_mph4_man_main_building.ydr.xml', 'painted', ['normal_spec_detail', 'RSN_AM_Wall_Concrete_Painted_Red'])
pick(S + 'xml4/h4_mph4_man_main_building.ydr.xml', 'rooftile', ['normal_spec_pxm', 'RSN_NS_TeracottaTile_0001'])
pick(S + 'xml4/h4_mph4_man_main_building.ydr.xml', 'winvilla', ['<Name>spec</Name>', 'AM_Villa_Windows'])
pick(S + 'xml4/h4_mph4_man_main_building.ydr.xml', 'winglass', ['<Name>default_spec</Name>', 'CH1_06b_windows'])
pick(S + 'xml4/h4_mph4_man_main_building.ydr.xml', 'concrete', ['<Name>normal</Name>', 'IM_Ground_Concrete_13_ab'])
pick(S + 'xml4/h4_mph4_man_main_building.ydr.xml', 'wood', ['<Name>normal_spec</Name>', 'LS_WoodCeiling_D'])
pick(S + 'xml4/h4_mph4_man_main_building.ydr.xml', 'stone', ['normal_spec_pxm', 'am_villa_brick_1'])
# materials of Franklin's Vinewood house (v_int_24), for the island mansion
F = S + 'fr24/'
pick(F + 'v_24_shell.ydr.xml', 'fhwhite', ['<Name>normal_spec</Name>', 'mh_V_fh_PaintWhite_d'])
pick(F + 'v_24_shell.ydr.xml', 'fhwood', ['<Name>spec</Name>', 'mh_v_fh_woodFloor02_d'])
pick(F + 'v_24_shell.ydr.xml', 'fhtile', ['normal_spec_detail', 'OS_v_fh_floortile_d'])
pick(F + 'v_24_shell.ydr.xml', 'fhbrick', ['<Name>normal_spec</Name>', 'mh_v_fh_brickWall_d'])
pick(F + 'v_24_shell.ydr.xml', 'fhceil', ['<Name>normal_spec</Name>', 'OS_Woodceiling'])
pick(F + 'v_24_shell.ydr.xml', 'fhframe', ['<Name>normal_spec</Name>', 'mh_V_fh_windowFrame_d'])
pick(F + 'v_24_shell.ydr.xml', 'fhdark', ['normal_spec_detail', 'os_v_fh_paintdark_d'])
pick(F + 'v_24_lna_mesh_win1.ydr.xml', 'fhglass', ['<Name>glass_env</Name>', 'v_glass_d_DARKgreen'])
pick(F + 'v_24_sta_mesh_glass.ydr.xml', 'fhclear', ['glass_pv_env', 'v_glass_d'])
pick(F + 'v_24_lnb_mesh_lightceiling.ydr.xml', 'fhlight', ['<Name>emissive</Name>', 'mh_v_lightceiling_d'])
pick(S + 'pw/h4_mph4_man_water.ydr.xml', 'poolwater', ['water_fountain'])
