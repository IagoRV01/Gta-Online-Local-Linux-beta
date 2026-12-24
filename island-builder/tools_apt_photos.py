# The Dynasty 8 pictures of the new apartments: a screenshot of each building (Gori Online `naptphoto <id>`, saved as
# apt_photos/<id>.png) cropped to the listing's 2:1 frame and scaled to 256x128 like Rockstar's dyn_mp_<n> pictures,
# written as out_dyn/dyn_mp_<n>.dds (then `IslandBuilder mkytd out_dyn/dyn_mp_<n>.ytd out_dyn/dyn_mp_<n>.dds` and
# `put mods/update/update.rpf x64/data/cdimages/scaleform_generic.rpf dyn_mp_<n>.ytd ...`).
# usage: python tools_apt_photos.py
import os, sys
from PIL import Image, ImageEnhance
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from tools_gen_textures import save_dds

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, 'apt_photos')
OUT = os.path.join(HERE, 'out_dyn')
os.makedirs(OUT, exist_ok=True)
# picture number of each apartment (NewApartments.inc NEW_APTS .pic)
PICS = {'dt10': 901, 'dt12': 902, 'dt09': 903, 'sm12': 904, 'sm18': 905, 'sm01': 906,
        'pb_coast': 907, 'pb_hill': 908, 'pb_village': 909, 'pb_main': 910,
        'vw02': 911, 'mw34': 912, 'mp09': 913, 'ss06': 914, 'ch12': 915, 'hg_sky': 916, 'hg_garden': 917}
for aid, n in PICS.items():
    src = os.path.join(SRC, aid + '.png')
    if not os.path.exists(src):
        print('missing', src); continue
    im = Image.open(src).convert('RGB')
    w, h = im.size
    # a 2:1 frame below the debug text other mods draw at the top left and right of the radar (bottom left)
    ch = int(h * 0.60); cw = ch * 2
    x0 = (w - cw) // 2; y0 = int(h * 0.34)
    im = im.crop((x0, y0, x0 + cw, y0 + ch)).resize((256, 128), Image.LANCZOS)
    im = ImageEnhance.Contrast(im).enhance(1.06)
    save_dds(im, os.path.join(OUT, 'dyn_mp_%d.dds' % n))
    im.save(os.path.join(OUT, 'dyn_mp_%d.png' % n))
    print(aid, '->', 'dyn_mp_%d' % n)
