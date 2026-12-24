# Night textures for our towers and parks (2026-11-15), drawn with the emissivenight shader (template fhnight):
#  - isn_nightwin: lit office/flat windows, 4 bands (one storey each) of 8 panes = 12 m of facade per texture width;
#    unlit panes are transparent (HardAlphaBlend), so the curtain wall shows through them;
#  - isn_led_warm / isn_led_cool / isn_led_red / isn_led_green: solid glow for LED lines, lamp heads, beacons.
# Until then the night windows asked for Rockstar's rsn_dc_emissive_windows atlas, which is not in our dictionary: they
# never showed. Usage: python tools_gen_night.py   (writes into textures/)
import random
from PIL import Image, ImageDraw, ImageFilter
from tools_gen_textures import save_dds

T = 'textures/'

def nightwin(W=1024, H=512, seed=5):
    rnd = random.Random(seed)
    im = Image.new('RGBA', (W, H), (0, 0, 0, 0)); d = ImageDraw.Draw(im)
    bands, panes = 4, 8
    bh, pw = H // bands, W // panes
    # saturated ambers like Rockstar's lit windows (pale tones read as white once the emissive is up), a few cool offices
    tones = [(255, 176, 82), (255, 192, 104), (255, 160, 66), (250, 206, 132), (255, 184, 90), (150, 188, 255)]
    for b in range(bands):
        run = 0
        for p in range(panes):
            # lit in runs (a flat's or an office's windows together), a few dark
            if run <= 0:
                run = rnd.randint(1, 4); lit = rnd.random() < 0.7; tone = rnd.choice(tones); dim = 0.72 + rnd.random() * 0.28
            run -= 1
            if not lit: continue
            x0, y0, x1, y1 = p * pw + 6, b * bh + 8, (p + 1) * pw - 6, (b + 1) * bh - 10
            c = tuple(int(v * dim) for v in tone)
            d.rectangle([x0, y0, x1, y1], fill=c + (255,))
            # a ceiling glow at the top of the pane, a soft vertical blind or curtain now and then
            for y in range(y0, y0 + 14): d.line([(x0, y), (x1, y)], fill=tuple(min(255, int(v * 1.12)) for v in c) + (255,))
            if rnd.random() < 0.35:
                for x in range(x0, x1, 7): d.line([(x, y0), (x, y1)], fill=tuple(int(v * 0.8) for v in c) + (255,))
            if rnd.random() < 0.25:   # someone's lamp, a warmer pool low in the pane
                cx = rnd.randint(x0 + 15, x1 - 15)
                d.ellipse([cx - 14, y1 - 40, cx + 14, y1 - 6], fill=(255, 190, 110, 255))
    return im

def glow(col, S=64):
    im = Image.new('RGB', (S, S), col); d = ImageDraw.Draw(im)
    for y in range(S):
        k = 1 - abs(y - S / 2) / (S / 2)
        c = tuple(int(min(255, v * (0.75 + 0.25 * k) + 60 * k * k)) for v in col)
        d.line([(0, y), (S, y)], fill=c)
    return im

if __name__ == '__main__':
    save_dds(nightwin(), T + 'isn_nightwin.dds')
    save_dds(glow((255, 200, 140)), T + 'isn_led_warm.dds')
    save_dds(glow((200, 228, 255)), T + 'isn_led_cool.dds')
    save_dds(glow((255, 30, 20)), T + 'isn_led_red.dds')
    save_dds(glow((40, 255, 90)), T + 'isn_led_green.dds')
    nightwin().save('out/isn_nightwin_preview.png')
    print('ok')
