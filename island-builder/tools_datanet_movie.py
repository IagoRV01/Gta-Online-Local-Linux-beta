# The data center's computer: Rockstar's Bunker app (DISRUPTION_LOGISTICS.gfx) rebranded as "DataNet Systems".
#  - the movie: the same bytes with the movie name GORI_DATANET_SYSTEMS (same length) and every UA_ label as DN_
#    (our own texts in the DLC's global.gxt2; the image dictionary UA_GENERIC becomes DN_GENERIC);
#  - its texture dictionary gori_datanet_systems.ytd: the button atlas with a DataNet logo, the background as is;
#  - dn_generic.ytd: the pictures (resupply, research, staff, sell, upgrades, exploits) from datanet_img/*.png;
#  - global.gxt2: the DN_ texts, for x64/data/lang/americandlc.rpf.
# usage: python tools_datanet_movie.py   -> out_sf/   (then mkytd for the two ytds, see the end)
import os, struct, sys
from PIL import Image, ImageDraw, ImageFont, ImageOps
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from tools_gen_textures import save_dds

HERE = os.path.dirname(os.path.abspath(__file__))
SF = os.path.join(HERE, 'study', 'sf')
OUT = os.path.join(HERE, 'out_sf')
os.makedirs(os.path.join(OUT, 'gori_datanet_systems'), exist_ok=True)
os.makedirs(os.path.join(OUT, 'dn_generic'), exist_ok=True)

# ---- the movie
g = open(os.path.join(SF, 'disruption_logistics.gfx'), 'rb').read()
assert g.count(b'\x00UA_') == g.count(b'UA_')
g = g.replace(b'DISRUPTION_LOGISTICS', b'GORI_DATANET_SYSTEMS').replace(b'\x00UA_', b'\x00DN_')
open(os.path.join(OUT, 'gori_datanet_systems.gfx'), 'wb').write(g)

# ---- the atlas: buttons kept, the logo redrawn (DATANET in the red of the original, SYSTEMS in white)
TEX = os.path.join(SF, 'tex', 'disruption_logistics.ytd_files', 'disruption_logistics')
atlas = Image.open(os.path.join(TEX, 'textures_1.png')).convert('RGBA')
red = (190, 30, 45, 255)
logo = Image.new('RGBA', (1400, 400), (0, 0, 0, 0))
d = ImageDraw.Draw(logo)
f1 = ImageFont.truetype('C:/Windows/Fonts/ariblk.ttf', 230)
f2 = ImageFont.truetype('C:/Windows/Fonts/arialbi.ttf', 92)
d.text((40, -40), 'DATANET', font=f1, fill=red)
w2 = d.textlength('SYSTEMS', font=f2)
d.text((1300 - w2, 255), 'SYSTEMS', font=f2, fill=(255, 255, 255, 255))
logo = logo.transform(logo.size, Image.AFFINE, (1, 0.22, -60, 0, 1, 0), resample=Image.BICUBIC)   # italic, like the original
logo = logo.crop(logo.getbbox())
lw, lh = logo.size
scale = min(504 / lw, 118 / lh)
logo = logo.resize((int(lw * scale), int(lh * scale)), Image.LANCZOS)
clear = Image.new('RGBA', (512, 256 - 128), (0, 0, 0, 0))
atlas.paste(clear, (0, 128))
atlas.alpha_composite(logo, (510 - logo.size[0], 134))
atlas.save(os.path.join(OUT, 'textures_1_preview.png'))
save_dds(atlas, os.path.join(OUT, 'gori_datanet_systems', 'textures_1.dds'))
save_dds(Image.open(os.path.join(TEX, 'disruption_logistics_i2.png')), os.path.join(OUT, 'gori_datanet_systems', 'disruption_logistics_i2.dds'))

# ---- the pictures (256x256, the business picture 256x128), locked exploits greyed like Rockstar's
IMG = os.path.join(HERE, 'datanet_img')
if os.path.isdir(IMG):
    for f in sorted(os.listdir(IMG)):
        if not f.endswith('.png'): continue
        name = f[:-4]
        im = Image.open(os.path.join(IMG, f)).convert('RGB')
        size = (256, 128) if name == 'dn_datacenter' else (256, 256)
        im = ImageOps.fit(im, size, Image.LANCZOS)
        save_dds(im, os.path.join(OUT, 'dn_generic', name + '.dds'))
        if name.startswith('dn_unlock_'):
            grey = ImageOps.grayscale(im).point(lambda v: int(v * 0.45)).convert('RGB')
            save_dds(grey, os.path.join(OUT, 'dn_generic', name + '_locked.dds'))

# ---- the texts
T = {
 'ALL': 'ALL', 'BUY': 'Buy Supplies', 'CURR_PROJ': 'Current Project', 'EARNINGS': 'Total Earnings', 'INACTIVE': 'INACTIVE',
 'LOCATION': 'LOCATION:', 'LOCKED': 'LOCKED', 'LOGGED_IN': 'LOGGED IN AS:', 'LOGIN': 'Click To Enter', 'PURCHASED': 'PURCHASED',
 'RESEARCH': 'Research', 'RESEARCH_PROGRESS': 'Research Progress', 'RESEARCH_UNLOCKED': 'Exploits Developed', 'RESTART': 'Crypto Wallet',
 'RESUPPLY': 'Resupply', 'RESUPPLY_TITLE': 'Resupply', 'RESUPPLY_SUCC': 'Resupply Success Rate',
 'RESUPPLY_SUB': 'Hardware supplies are needed to mine encrypted data and to research new exploits. They can be stolen from rival crews or a fee can be paid to have supplies delivered directly to the data center.',
 'RSCH_FAST': 'Fast-track Research', 'RSCH_TITLE': 'Research',
 'RSCH_SUB': 'Assigned staff will use supplies to develop new exploits and hacking tools. Additional funds can also be used to complete the active research project early by selecting the Fast-track option.',
 'SALES': 'Total Sales', 'SELL': 'Sell Data', 'SELL_TITLE': 'Sell Data', 'SELL_BC': 'Sell To Local Buyers', 'SELL_LS': 'Sell Across Los Santos',
 'SELL_SUB': 'Sell your current stock of encrypted data to local buyers, or further across Los Santos to corporate buyers for a larger payment upon delivery.',
 'SELL_SUCC_BC': 'Sell Success (Local)', 'SELL_SUCC_LS': 'Sell Success (Los Santos)', 'SETUP': 'Hacking Contract', 'SHUTDOWN': 'Shut Down Business',
 'STAFF': 'Manage Staff', 'STAFF_BOTH': 'Assign Staff To Both', 'STAFF_MFG': 'Assign Staff To Data Mining', 'STAFF_RSCH': 'Assign Staff To Research',
 'STAFF_TITLE': 'Staff assigned to Data Mining use Supplies to harvest encrypted data. Staff assigned to Research use Supplies to develop exploits that improve your hacking contracts and sales.',
 'STATUS': 'BUSINESS STATUS:', 'STATUS_ACTIVE': 'ACTIVE', 'STATUS_NOT_SET_UP': 'INACTIVE - PENDING SET UP', 'STATUS_RESTART': 'INACTIVE - PENDING RESTART',
 'STATUS_SUSPENDED': 'SUSPENDED', 'STATUS_UNOWNED': 'UNOWNED', 'STEAL': 'Steal Supplies', 'STOCK': 'Data Stock', 'SUPPLIES': 'Supplies Level',
 'UNITS': 'Terabytes Mined', 'UNLOCKED': 'UNLOCKED', 'UPGRADES': 'Buy Upgrades',
 'UPGRADE_1': 'Equipment Upgrade', 'UPGRADE_2': 'Staff Upgrade', 'UPGRADE_3': 'Security Upgrade',
 'UPG_1_DESC': 'Purchase this upgrade to install high-density server racks. This will speed up data mining and research and improve the overall value of your stock.',
 'UPG_2_DESC': 'Purchase this upgrade to hire a full team of hackers. This will speed up data mining and research and improve the overall value of your stock.',
 'UPG_3_DESC': 'Purchase this upgrade to install cameras and a lockdown system. This will reduce the likelihood of your data being stolen by rival crews.',
 'VIEW_UNLOCKS': 'View Exploits',
}
def joaat(s):
    h = 0
    for c in s.lower().encode():
        h = (h + c) & 0xffffffff; h = (h + (h << 10)) & 0xffffffff; h ^= h >> 6
    h = (h + (h << 3)) & 0xffffffff; h ^= h >> 11; h = (h + (h << 15)) & 0xffffffff
    return h
ent = sorted((joaat('DN_' + k), v.encode('utf-8') + b'\0') for k, v in T.items())
n = len(ent); off = 8 + 8 * n + 8
table, strings = b'', b''
for h, sbytes in ent:
    table += struct.pack('<II', h, off + len(strings)); strings += sbytes
gxt = b'2TXG' + struct.pack('<I', n) + table + b'2TXG' + struct.pack('<I', off + len(strings)) + strings
open(os.path.join(OUT, 'global.gxt2'), 'wb').write(gxt)
print('movie, atlas, %d images, %d texts -> %s' % (len(os.listdir(os.path.join(OUT, 'dn_generic'))), n, OUT))
