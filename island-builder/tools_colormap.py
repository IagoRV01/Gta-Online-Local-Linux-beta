# Colours GTA's radar/pause-map tiles (minimap_X_Y, minimap_sea_X_Y) in an "atlas" style:
# land green/olive/tan with grey urban areas (dense roads), cream roads, sandy coast, turquoise to deep blue water.
import sys, glob, os, math
import numpy as np
from PIL import Image, ImageFilter

def blur(a, r):
    im = Image.fromarray(np.clip(a * 255, 0, 255).astype(np.uint8))
    return np.asarray(im.filter(ImageFilter.GaussianBlur(r))).astype(np.float32) / 255.0

def noise(h, w, scale, seed):
    rng = np.random.default_rng(seed)
    small = rng.random((max(2, h // scale), max(2, w // scale))).astype(np.float32)
    return np.asarray(Image.fromarray((small * 255).astype(np.uint8)).resize((w, h), Image.BICUBIC)).astype(np.float32) / 255.0

def colour(src, out_size, seed):
    im = Image.open(src).convert('RGBA').resize((out_size, out_size), Image.LANCZOS)
    a = np.asarray(im).astype(np.float32) / 255.0
    rgb, alpha = a[..., :3], a[..., 3]
    L = rgb.mean(axis=2)
    blue = rgb[..., 2] - rgb[..., 0]                         # sea pixels are blue-grey, land is neutral
    water = blue > 0.03
    land = ~water
    blocks = land & (L > 0.21) & (L < 0.45)                 # city blocks: mid grey between the roads
    landf = blur(land.astype(np.float32), out_size / 512 * 1.2)
    road = land & (L >= 0.45)
    density = blur(road.astype(np.float32), out_size / 512 * 14)
    n1, n2 = noise(*L.shape, out_size // 24, seed), noise(*L.shape, out_size // 6, seed + 1)
    # land palette
    green = np.array([0.40, 0.52, 0.30]); dark = np.array([0.27, 0.40, 0.22]); tan = np.array([0.66, 0.60, 0.42]); urban = np.array([0.56, 0.56, 0.54])
    wild = np.clip(1 - density * 6, 0, 1)                  # few roads: hills and forest
    base = green[None, None] * (1 - n1[..., None] * 0.6) + tan[None, None] * (n1[..., None] * 0.6)
    base = base * (1 - wild[..., None] * 0.55) + dark[None, None] * (wild[..., None] * 0.55)
    base = base * (1 - np.clip(density * 5, 0, 0.85)[..., None]) + urban[None, None] * np.clip(density * 5, 0, 0.85)[..., None]
    base *= (0.92 + n2[..., None] * 0.16)
    roadc = np.array([0.93, 0.90, 0.80])
    # water palette by brightness of the original depth bands (bright = shallow)
    shallow = np.clip((L - 0.25) / 0.6, 0, 1)
    deep = np.array([0.16, 0.38, 0.62]); turq = np.array([0.38, 0.72, 0.80]); sand = np.array([0.85, 0.80, 0.62])
    waterc = deep[None, None] * (1 - shallow[..., None]) + turq[None, None] * shallow[..., None]
    coast = np.clip((landf - 0.05) / 0.4, 0, 1) * (~land)  # thin sandy rim round the land
    waterc = waterc * (1 - coast[..., None] * 0.8) + sand[None, None] * coast[..., None] * 0.8
    base = np.where(blocks[..., None], urban[None, None] * (0.85 + 0.3 * (L[..., None] - 0.21)), base)
    out = np.where(land[..., None], base, waterc)
    out = np.where(road[..., None], roadc[None, None] * (0.75 + 0.25 * np.clip((L - 0.33) / 0.4, 0, 1))[..., None], out)
    res = np.dstack([np.clip(out, 0, 1), alpha])
    return Image.fromarray((res * 255).astype(np.uint8), 'RGBA')

if __name__ == '__main__':
    src_dir, out_dir, size = sys.argv[1], sys.argv[2], int(sys.argv[3]) if len(sys.argv) > 3 else 1024
    os.makedirs(out_dir, exist_ok=True)
    sys.path.insert(0, os.path.dirname(__file__))
    from tools_gen_textures import save_dds
    for k, f in enumerate(sorted(glob.glob(os.path.join(src_dir, '*', '*', 'minimap_*.dds')))):
        name = os.path.basename(f)[:-4]
        sz = 128 if 'lod' in name else size
        im = colour(f, sz, k * 7 + 3)
        save_dds(im, os.path.join(out_dir, name + '.dds'))
        im.convert('RGB').resize((256, 256)).save(os.path.join(out_dir, name + '_preview.png'))
        print(name, im.size)
