# Generates our own textures (uncompressed A8R8G8B8 DDS) for the island mansion's garage, Asphalt 8 style:
# dark glossy hexagon floor, its normal map, neon colours and the big wall screen.
import math, struct
from PIL import Image, ImageDraw, ImageFilter, ImageFont

def save_dds(im, path):
    im = im.convert('RGBA')
    w, h = im.size
    # mip chain
    mips = [im]
    while min(mips[-1].size) > 4: mips.append(mips[-1].resize((max(1, mips[-1].size[0] // 2), max(1, mips[-1].size[1] // 2)), Image.LANCZOS))
    hdr = struct.pack('<4sIIIIIII', b'DDS ', 124, 0x1 | 0x2 | 0x4 | 0x1000 | 0x8 | 0x20000, h, w, w * 4, 0, len(mips))
    hdr += b'\0' * 44
    hdr += struct.pack('<IIIIIIII', 32, 0x41, 0, 32, 0x00FF0000, 0x0000FF00, 0x000000FF, 0xFF000000)   # BGRA
    hdr += struct.pack('<IIIII', 0x1000 | 0x8 | 0x400000, 0, 0, 0, 0)
    data = b''
    for m in mips:
        r, g, b, a = m.split()
        data += Image.merge('RGBA', (b, g, r, a)).tobytes()
    open(path, 'wb').write(hdr + data)

def hexfloor(S=512):
    # exact period: 4 hexagons across (w = 128 px), 4 rows down (4 * 1.5 r = 443 px), then squeezed to 512 (the uv scale undoes it)
    r = 128 / math.sqrt(3); PH = int(round(6 * r))
    im = Image.new('RGB', (S, PH), (14, 16, 20)); d = ImageDraw.Draw(im)
    w, h = math.sqrt(3) * r, 1.5 * r
    for row in range(-2, int(S / h) + 3):
        for col in range(-2, int(S / w) + 3):
            cx = col * w + (row % 2) * w / 2; cy = row * h
            pts = [(cx + (r - 3) * math.cos(math.radians(60 * k + 30)), cy + (r - 3) * math.sin(math.radians(60 * k + 30))) for k in range(6)]
            shade = 22 + (((row % 4) * 7 + (col % 4) * 13) % 5) * 3
            d.polygon(pts, fill=(shade, shade + 2, shade + 6), outline=(40, 70, 95))
    return im.resize((S, S), Image.LANCZOS)

def hexnormal(S=512):
    base = hexfloor(S).convert('L').filter(ImageFilter.GaussianBlur(1.2))
    px = base.load(); out = Image.new('RGB', (S, S)); po = out.load()
    for y in range(S):
        for x in range(S):
            dx = (px[(x + 1) % S, y] - px[(x - 1) % S, y]) / 255.0 * 3
            dy = (px[x, (y + 1) % S] - px[x, (y - 1) % S]) / 255.0 * 3
            nx, ny, nz = -dx, -dy, 1.0; l = math.sqrt(nx * nx + ny * ny + nz * nz)
            po[x, y] = (int((nx / l * 0.5 + 0.5) * 255), int((ny / l * 0.5 + 0.5) * 255), int((nz / l * 0.5 + 0.5) * 255))
    return out

def neon(col, S=64):
    im = Image.new('RGB', (S, S), col); d = ImageDraw.Draw(im)
    # bright core along the middle, softer edges (works on thin strips)
    for y in range(S):
        k = 1 - abs(y - S / 2) / (S / 2)
        c = tuple(int(min(255, v * (0.55 + 0.45 * k) + 120 * k * k)) for v in col)
        d.line([(0, y), (S, y)], fill=c)
    return im

def screen(W=1024, H=512):
    im = Image.new('RGB', (W, H), (5, 8, 16)); d = ImageDraw.Draw(im)
    for y in range(H):
        k = y / H
        d.line([(0, y), (W, y)], fill=(int(10 + 30 * k), int(20 + 60 * (1 - k)), int(60 + 120 * (1 - k))))
    for x in range(0, W, 32): d.line([(x, 0), (x, H)], fill=(30, 60, 110))
    for y in range(0, H, 32): d.line([(0, y), (W, y)], fill=(30, 60, 110))
    try: f1 = ImageFont.truetype('arialbd.ttf', 120); f2 = ImageFont.truetype('arial.ttf', 44)
    except Exception: f1 = f2 = ImageFont.load_default()
    d.text((W / 2, H / 2 - 40), 'ISLA NEON', font=f1, fill=(120, 240, 255), anchor='mm')
    d.text((W / 2, H / 2 + 70), 'G A R A G E', font=f2, fill=(255, 80, 200), anchor='mm')
    d.rectangle([20, 20, W - 20, H - 20], outline=(0, 220, 255), width=6)
    return im

def flatnormal(S=16): return Image.new('RGB', (S, S), (128, 128, 255))
def panel(S=256):
    im = Image.new('RGB', (S, S), (24, 26, 32)); d = ImageDraw.Draw(im)
    d.rectangle([4, 4, S - 5, S - 5], outline=(48, 52, 62), width=3)
    d.line([(S // 2, 4), (S // 2, S - 5)], fill=(36, 40, 48), width=2)
    return im

if __name__ == '__main__':
    T = 'textures/'
    save_dds(hexfloor(), T + 'isn_gar_hexfloor.dds')
    save_dds(hexnormal(), T + 'isn_gar_hexfloor_n.dds')
    save_dds(neon((0, 200, 255)), T + 'isn_gar_neon_cyan.dds')
    save_dds(neon((255, 40, 190)), T + 'isn_gar_neon_pink.dds')
    save_dds(neon((235, 240, 255)), T + 'isn_gar_neon_white.dds')
    save_dds(screen(), T + 'isn_gar_screen.dds')
    save_dds(panel(), T + 'isn_gar_panel.dds')
    save_dds(flatnormal(), T + 'isn_flat_n.dds')
    print('ok')

# ---- Mile High Club tower (MHC.cs)
def mhc_logo(W=1024, H=512):
    im = Image.new('RGB', (W, H), (14, 14, 16)); d = ImageDraw.Draw(im)
    for y in range(H): d.line([(0, y), (W, y)], fill=(16 + y // 40, 15 + y // 45, 18 + y // 40))
    try: f1 = ImageFont.truetype('georgiab.ttf', 110); f2 = ImageFont.truetype('arial.ttf', 40)
    except Exception: f1 = f2 = ImageFont.load_default()
    d.text((W / 2, H / 2 - 50), 'GORI EXECUTIVE', font=f1, fill=(212, 175, 92), anchor='mm')
    d.line([(W * 0.2, H / 2 + 30), (W * 0.8, H / 2 + 30)], fill=(212, 175, 92), width=3)
    d.text((W / 2, H / 2 + 80), 'MILE HIGH CLUB  -  LOS SANTOS', font=f2, fill=(200, 200, 205), anchor='mm')
    return im
def stripes(S=256):
    im = Image.new('RGB', (S, S), (20, 20, 20)); d = ImageDraw.Draw(im)
    for k in range(-S, 2 * S, 64): d.polygon([(k, 0), (k + 32, 0), (k + 32 - S, S), (k - S, S)], fill=(235, 190, 20))
    return im
def helipad(S=512):
    im = Image.new('RGB', (S, S), (60, 62, 66)); d = ImageDraw.Draw(im)
    d.ellipse([30, 30, S - 30, S - 30], outline=(235, 235, 235), width=18)
    try: f = ImageFont.truetype('arialbd.ttf', 300)
    except Exception: f = ImageFont.load_default()
    d.text((S / 2, S / 2), 'H', font=f, fill=(235, 235, 235), anchor='mm')
    return im
def floorsign(text, S=512):
    im = Image.new('RGB', (S, S // 2), (180, 182, 186)); d = ImageDraw.Draw(im)
    try: f = ImageFont.truetype('arialbd.ttf', 200)
    except Exception: f = ImageFont.load_default()
    d.text((S / 2, S / 4), text, font=f, fill=(25, 25, 28), anchor='mm')
    return im
def concrete_floor(S=512):
    import random
    random.seed(4)
    im = Image.new('RGB', (S, S), (118, 120, 122)); px = im.load()
    for y in range(S):
        for x in range(S):
            n = random.randint(-6, 6); v = 118 + n + (8 if (x % 128 < 2 or y % 128 < 2) else 0)
            px[x, y] = (v, v + 1, v + 3)
    return im.filter(ImageFilter.GaussianBlur(0.6))

# ---- Mile High Club garage MLO (MhcInteriors.cs): lighting_option01..09 colours and numbering_style01..09 floor signs
MHCG_LIGHTS = [(240, 244, 255), (255, 214, 150), (0, 200, 255), (40, 90, 255), (150, 60, 255), (255, 40, 190), (255, 40, 40), (255, 140, 20), (40, 255, 120)]
NUM_STYLES = [  # background, text colour, font, frame
    ((235, 236, 238), (25, 25, 28), 'arialbd.ttf', None), ((20, 20, 22), (240, 240, 240), 'arialbd.ttf', None),
    ((212, 175, 92), (20, 18, 14), 'georgiab.ttf', None), ((180, 20, 30), (250, 250, 250), 'impact.ttf', None),
    ((15, 40, 80), (120, 220, 255), 'arialbd.ttf', (120, 220, 255)), ((240, 200, 20), (20, 20, 20), 'impact.ttf', (20, 20, 20)),
    ((30, 30, 30), (255, 140, 20), 'consolab.ttf', (255, 140, 20)), ((245, 245, 245), (180, 20, 30), 'georgiab.ttf', (180, 20, 30)),
    ((40, 60, 45), (230, 240, 230), 'trebucbd.ttf', None)]
def numsign(style, floor, W=256, H=256):
    bg, fg, font, frame = NUM_STYLES[style]
    im = Image.new('RGB', (W, H), bg); d = ImageDraw.Draw(im)
    try: f = ImageFont.truetype(font, 150); f2 = ImageFont.truetype('arialbd.ttf', 24)
    except Exception: f = f2 = ImageFont.load_default()
    if frame: d.rectangle([9, 9, W - 9, H - 9], outline=frame, width=7)
    d.text((W / 2, H / 2 - 10), 'B%d' % floor, font=f, fill=fg, anchor='mm')
    d.text((W / 2, H - 35), 'LEVEL %d' % floor, font=f2, fill=fg, anchor='mm')
    return im
def gen_mhc_garage(T):
    for k, c in enumerate(MHCG_LIGHTS): save_dds(neon(c), T + 'isn_mhcg_lt_%d.dds' % (k + 1))
    for s in range(9):
        for fl in (1, 2): save_dds(numsign(s, fl), T + 'isn_mhcg_num_%d_%d.dds' % (s + 1, fl))

# ---- Mile High Data Center (Annex.cs): logo and the raised floor tiles of the server hall
def dc_logo(W=1024, H=512):   # (the second line was cut at the edge and ran over the bars)
    im = Image.new('RGB', (W, H), (8, 10, 14)); d = ImageDraw.Draw(im)
    try: f1 = ImageFont.truetype('arialbd.ttf', 128); f2 = ImageFont.truetype('arial.ttf', 36)
    except Exception: f1 = f2 = ImageFont.load_default()
    for k in range(6): d.rectangle([64 + k * 22, 146 + k * 11, 75 + k * 22, 366 - k * 11], fill=(0, 170 - k * 18, 255))
    d.text((226, 228), 'GORI DATA', font=f1, fill=(225, 235, 245), anchor='lm')
    d.text((230, 338), 'SECURE INFRASTRUCTURE  -  LOS SANTOS', font=f2, fill=(0, 170, 255), anchor='lm')
    return im
def dc_floor(S=256):
    im = Image.new('RGB', (S, S), (150, 154, 160)); d = ImageDraw.Draw(im)
    d.rectangle([0, 0, S - 1, S - 1], outline=(70, 72, 78), width=4)
    for y in range(40, S - 40, 16):   # a perforated vent tile
        for x in range(40, S - 40, 16): d.ellipse([x, y, x + 6, y + 6], fill=(60, 62, 68))
    return im

def dc_screen(W=1024, H=256):
    # the operations room's video wall: network map, traffic graphs, scrolling code
    import random
    random.seed(7)
    im = Image.new('RGB', (W, H), (4, 10, 20)); d = ImageDraw.Draw(im)
    try: f = ImageFont.truetype('consola.ttf', 11); fb = ImageFont.truetype('arialbd.ttf', 18)
    except Exception: f = fb = ImageFont.load_default()
    for x in range(0, 330, 8):   # world map of dots
        for y in range(40, 220, 8):
            if (math.sin(x * 0.05) + math.cos(y * 0.07) + random.random()) > 1.1: d.ellipse([x + 8, y, x + 11, y + 3], fill=(0, 90, 150))
    for k in range(9):
        a, b = (random.randint(20, 320), random.randint(50, 210)), (random.randint(20, 320), random.randint(50, 210))
        d.line([a, b], fill=(255, 60, 60) if k % 3 == 0 else (0, 220, 255), width=1)
    d.text((14, 12), 'GLOBAL INTRUSION MAP', font=fb, fill=(0, 200, 255))
    for g in range(3):   # traffic graphs
        x0, y0 = 360 + g * 0, 30 + g * 72
        d.rectangle([x0, y0, x0 + 300, y0 + 58], outline=(0, 90, 140))
        pts = [(x0 + i * 6, y0 + 50 - int(40 * abs(math.sin(i * 0.3 + g) * random.random()))) for i in range(51)]
        d.line(pts, fill=[(0, 255, 140), (255, 180, 0), (0, 200, 255)][g], width=2)
    for i in range(18):   # code
        line = ''.join(random.choice('0123456789ABCDEF ') for _ in range(36))
        d.text((690, 12 + i * 13), line, font=f, fill=(0, 255, 120) if i % 5 else (255, 80, 80))
    return im

# ---- the plaza round the Mile High Club (Plaza.cs): large granite slabs (4 x 4 per texture = 1.5 m slabs) and a dark border
def plaza_paving(S=512, seed=11, base=(178, 172, 162), var=14):
    import random
    random.seed(seed)
    im = Image.new('RGB', (S, S), base); px = im.load()
    n = 4; c = S // n
    for gy in range(n):
        for gx in range(n):
            t = random.randint(-var, var)
            for y in range(gy * c, gy * c + c):
                for x in range(gx * c, gx * c + c):
                    g = random.randint(-7, 7)
                    if x % c < 2 or y % c < 2: px[x, y] = (base[0] - 60, base[1] - 60, base[2] - 58)   # joints
                    else: px[x, y] = tuple(max(0, min(255, b + t + g)) for b in base)
    return im.filter(ImageFilter.GaussianBlur(0.5))

if __name__ == '__main__':
    T = 'textures/'
    save_dds(plaza_paving(), T + 'isn_plaza_paving.dds')
    save_dds(plaza_paving(seed=5, base=(70, 72, 76), var=6), T + 'isn_plaza_border.dds')
    save_dds(dc_screen(), T + 'isn_dc_screen.dds')
    save_dds(dc_logo(), T + 'isn_dc_logo.dds')
    save_dds(dc_floor(), T + 'isn_dc_floor.dds')
    gen_mhc_garage(T)
    save_dds(mhc_logo(), T + 'isn_mhc_logo.dds')
    save_dds(stripes(), T + 'isn_mhc_stripes.dds')
    save_dds(helipad(), T + 'isn_mhc_helipad.dds')
    save_dds(floorsign('B1'), T + 'isn_mhc_sign_b1.dds')
    save_dds(concrete_floor(), T + 'isn_mhc_concrete.dds')
    print('mhc ok')

# ---- daylight through a sheer curtain: the panes of the windows that have no real view behind them (CustomApts.cs, DataCenter.cs)
def sheer(S=512):
    im = Image.new('RGB', (S, S)); px = im.load()
    for x in range(S):
        t = 2 * math.pi * x / S
        fold = .5 + .5 * math.sin(9 * t + 1.7 * math.sin(2 * t) + .8 * math.sin(5 * t)); v = .80 + .13 * fold ** 1.5 + .03 * math.sin(3 * t + 1)
        for y in range(S): px[x, y] = tuple(int(255 * v * c) for c in (.965, .985, 1.0))
    return im
# ---- the sign over a garage entrance (Facade.cs CarRecess): the blue P, PARKING, a second line fitted to the width
# (the data center's first one was cut at the edge: "STAFF & DELIVERI")
def parking_sign(sub, W=1024, H=256):
    im = Image.new('RGB', (W, H), (16, 17, 21)); d = ImageDraw.Draw(im)
    try: f1 = ImageFont.truetype('arialbd.ttf', 86)
    except Exception: f1 = ImageFont.load_default()
    d.rounded_rectangle([24, 24, 232, 232], radius=22, fill=(22, 92, 208))
    try: fp = ImageFont.truetype('arialbd.ttf', 190)
    except Exception: fp = f1
    d.text((128, 132), 'P', font=fp, fill=(255, 255, 255), anchor='mm')
    d.text((272, 104), 'PARKING', font=f1, fill=(255, 255, 255), anchor='lm')
    size = 46
    while size > 16:
        try: f2 = ImageFont.truetype('arial.ttf', size)
        except Exception: f2 = ImageFont.load_default(); break
        if d.textlength(sub, font=f2) <= W - 272 - 28: break
        size -= 2
    d.text((274, 188), sub, font=f2, fill=(196, 206, 224), anchor='lm')
    return im
if __name__ == '__main__':
    save_dds(parking_sign('GORI DATA  \u00b7  STAFF & DELIVERIES'), T + 'isn_dc_parking.dds')
    save_dds(parking_sign('HAWICK GARDENS  \u00b7  RESIDENTS'), T + 'isn_hg_parking.dds')
    save_dds(sheer(), T + 'isn_sheer.dds')
