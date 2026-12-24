"""The film on the mansion's cinema screen: a view of the island (frames/<name>.jpg, rendered by pv.py) at sunset with a title -> textures/isn_villa_film.dds
  python scripts/villa_film.py film_d
"""
import os, sys
import numpy as np
from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, ROOT)
src = open(f'{ROOT}/tools_gen_textures.py', encoding='utf8').read()
code = src[:src.index('def hexfloor')]                       # only save_dds: the file writes every texture when it is run
exec(code)

W, H = 1024, 512
im = Image.open(f'{ROOT}/frames/{sys.argv[1]}.jpg').convert('RGB').resize((W, H), Image.LANCZOS)
a = np.asarray(im).astype(float) / 255
y = np.linspace(0, 1, H)[:, None, None]
a = np.clip((a - .5) * 1.25 + .47, 0, 1) * np.array([1.08, .86, .82])
glow = np.exp(-((y - .55) / .3) ** 2) * np.array([.42, .16, .05]) + (1 - y) * np.array([.10, .0, .14])
a = np.clip(1 - (1 - a) * (1 - glow * .8), 0, 1)
im = Image.fromarray((a * 255).astype('uint8'))
d = ImageDraw.Draw(im)
big, small = ImageFont.truetype('arialbd.ttf', 92), ImageFont.truetype('arial.ttf', 24)
d.text((W / 2 + 3, 153), 'ISLA NEÓN', font=big, anchor='mm', fill=(60, 10, 50))
d.text((W / 2, 150), 'ISLA NEÓN', font=big, anchor='mm', fill=(255, 236, 214))
d.text((W / 2, 218), 'U N A   P E L Í C U L A   D E   G O R I', font=small, anchor='mm', fill=(255, 225, 200))
for q in ((0, 0, W, 26), (0, H - 26, W, H)):
    d.rectangle(q, fill=(0, 0, 0))
im.save(f'{ROOT}/debug/film_final.jpg')
save_dds(im, f'{ROOT}/textures/isn_villa_film.dds')
