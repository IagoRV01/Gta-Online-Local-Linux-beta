# shots_sheet.py <dir> <out.jpg> [cols] [names...]: contact sheet of the screenshots pulled into <dir>
import sys, glob, os
from PIL import Image, ImageDraw
D = sys.argv[1]; c = int(sys.argv[3]) if len(sys.argv) > 3 else 3; n = sys.argv[4:] or sorted((os.path.basename(f)[:-4] for f in glob.glob(D + '/*.jpg')), key=lambda q: os.path.getmtime(f'{D}/{q}.jpg'))
w = 1920 // c; h = w * 9 // 16; m = Image.new('RGB', (w * c, h * ((len(n) + c - 1) // c)))
for i, q in enumerate(n): im = Image.open(f'{D}/{q}.jpg').resize((w, h)); ImageDraw.Draw(im).text((6, 4), q, fill='white'); m.paste(im, (w * (i % c), h * (i // c)))
m.save(sys.argv[2], quality=88)
