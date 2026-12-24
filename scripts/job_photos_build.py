# The job cards' photos: the pictures taken in the game by `jobphotos` (<id>.jpg, id = hash of the job's title) become 24
# texture dictionaries gjp_00..gjp_23.ytd (id % 24, as JobPhoto.inc looks them up): 512x256, DXT1 with mip maps.
# usage: python job_photos_build.py <folder with the jpgs> <out folder> <IslandBuilder exe>
# (DOTNET_ROOT = gta-mods/tools/dotnet)
import io, os, re, struct, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
from PIL import Image, ImageEnhance, ImageStat

src, out, tool = map(os.path.abspath, sys.argv[1:4])
dds = os.path.join(out, 'dds'); os.makedirs(dds, exist_ok=True)

def dxt1(im, path):
    data, head, n = b'', None, 0
    while min(im.size) >= 4:
        b = io.BytesIO(); im.save(b, 'DDS', pixel_format='DXT1'); b = b.getvalue()
        head = head or bytearray(b[:128]); data += b[128:]; n += 1
        im = im.resize((im.size[0] // 2, im.size[1] // 2), Image.LANCZOS)
    struct.pack_into('<I', head, 8, struct.unpack_from('<I', head, 8)[0] | 0x20000)   # DDSD_MIPMAPCOUNT
    struct.pack_into('<I', head, 28, n)
    struct.pack_into('<I', head, 108, 0x1000 | 0x8 | 0x400000)
    open(path, 'wb').write(bytes(head) + data)

def one(f):
    im = Image.open(os.path.join(src, f)).convert('RGB').resize((512, 256), Image.LANCZOS)
    mean = sum(ImageStat.Stat(im).mean) / 3
    if mean < 85: im = ImageEnhance.Brightness(im).enhance(min(1.6, 85 / max(mean, 1)))   # taken in the shade
    im = ImageEnhance.Contrast(im).enhance(1.05)
    dxt1(im, os.path.join(dds, f[:-4] + '.dds'))
    return f[:-4]

with ThreadPoolExecutor(8) as ex: ids = list(ex.map(one, [f for f in os.listdir(src) if re.fullmatch(r'[0-9a-f]{8}\.jpg', f)]))
def pack(d):
    mine = sorted(i for i in ids if int(i, 16) % 24 == d)
    if not mine: return 0
    subprocess.run([tool, 'mkytd', os.path.join(out, 'gjp_%02d.ytd' % d)] + [os.path.join(dds, i + '.dds') for i in mine], check=True, stdout=subprocess.DEVNULL)
    return len(mine)
with ThreadPoolExecutor(4) as ex: n = list(ex.map(pack, range(24)))
size = sum(os.path.getsize(os.path.join(out, f)) for f in os.listdir(out) if f.endswith('.ytd'))
print(sum(n), 'photos in', sum(1 for x in n if x), 'dictionaries,', size // 1024, 'KB')
