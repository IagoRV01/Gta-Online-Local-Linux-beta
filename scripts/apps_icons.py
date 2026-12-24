"""apps_icons.py: draws the two apps' icons with the apps' own engine (off-screen) and writes apps/icons/*.ico and *.png."""
import os, subprocess, sys
from PIL import Image, ImageDraw
A = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', 'apps')); D = os.path.join(A, '..', 'debug')
def round_and_save(im, n):
    m = Image.new('L', (4096, 4096), 0); ImageDraw.Draw(m).rounded_rectangle((0, 0, 4095, 4095), 4096 * .225, fill=255)
    im.putalpha(m.resize((1024, 1024), Image.LANCZOS))
    big = im.resize((256, 256), Image.LANCZOS)
    big.save(os.path.join(A, 'icons', n + '.png'))
    big.save(os.path.join(A, 'icons', n + '.ico'), sizes=[(s, s) for s in (16, 20, 24, 32, 40, 48, 64, 128, 256)])
    print(n, 'ok')

for n in sys.argv[1:] or ('launcher', 'host'):
    if n == 'host':   # the host is GodEye's: its Zorua, every pixel kept square (art: PMDCollab, CC BY-NC 4.0, godeye/frontend/zorua/CREDITS.md)
        im = Image.open(os.path.join(A, '..', 'godeye', 'frontend', 'zorua', 'Normal.png')).convert('RGBA').resize((960, 960), Image.NEAREST).resize((1024, 1024), Image.LANCZOS)
        round_and_save(im, n); continue
    shot = os.path.join(D, f'icon-{n}.png').replace('\\', '/')
    subprocess.run(['cargo', '+stable-x86_64-pc-windows-msvc', 'run', '-q', '-p', 'glo-ui', '--example', 'icon', n], cwd=A, check=True,
                   env={**os.environ, 'GLO_SHOT': f'size 256 256 4;wait 0.3;shot {shot}', 'GLO_GPU': '1'})
    im = Image.open(shot).convert('RGB').resize((1024, 1024))
    round_and_save(im, n)
