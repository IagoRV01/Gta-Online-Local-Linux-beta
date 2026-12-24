# tour_int.py <out.txt> [ids,...]: one shot of every room of our apartments (placements from out_apt/apartments_data.h, rooms from out_prev/scene.json) -> a list for bc250_tour.sh
import json, math, re, sys
sj = json.load(open('out_prev/scene.json')); out = []; only = sys.argv[2].split(',') if len(sys.argv) > 2 else None
for m in re.finditer(r'^\s*\{"(\w+)", "\w+", "(\w+)", ([-\d.f, ]+?), (?=-?[\d.]+f, -?[\d.]+f, -?[\d.]+f, -?[\d.]+f, -?[\d.]+f, true)', open('out_apt/apartments_data.h').read(), re.M):
    i, mlo, v = m[1], 'islaneon_' + m[2], [float(q.strip(' f')) for q in m[3].split(',')][:4]
    if only and i not in only: continue
    x, y, z, h = v; c, s = math.cos(math.radians(h)), math.sin(math.radians(h)); out.append(f'@ 7 napt {i} in')
    for r in sj['mlos'][mlo]['rooms'][1:]:
        (x0, y0, _), (x1, y1, _) = r[1], r[2]; ex, ey, ax, ay = x0 + (x1 - x0) * .16 + .3, y0 + (y1 - y0) * .16 + .3, x1, y1
        d = math.hypot(ax - ex, ay - ey); hd = (math.degrees(math.atan2(-(ax - ex), ay - ey)) + h) % 360
        out.append(f"_{i}_{r[0][:-3]} {x + ex * c - ey * s:.2f} {y + ex * s + ey * c:.2f} {z + 1.75:.2f} {math.degrees(math.atan2(-.65, d)):.1f} {hd:.1f} 60 14 1.2")
open(sys.argv[1], 'w', newline='\n').write('\n'.join(out) + '\n'); print(len(out), 'lines')
# tour_int.py <out> [ids] then writes <out>.big: the office suite (first style) and the data centre
lines = []
for ipl, mlo, x, y, z, h in sj['places']:
    if not (ipl.endswith('office_s01') or 'dc_datacenter' in ipl): continue
    c, s = math.cos(math.radians(h)), math.sin(math.radians(h)); first = True
    for r in sj['mlos'][mlo]['rooms'][1:]:
        (x0, y0, z0), (x1, y1, _) = r[1], r[2]; cx, cy = (x0 + x1) / 2, (y0 + y1) / 2
        ex, ey = x0 + (x1 - x0) * .14 + .3, y0 + (y1 - y0) * .14 + .3; d = math.hypot(x1 - ex, y1 - ey); hd = (math.degrees(math.atan2(-(x1 - ex), y1 - ey)) + h) % 360
        if first: lines += [f'@ 1 camoff', f'@ 6 ipl {ipl}', '@ 0.3 freeze 1', f'@ 9 tpx {x + cx * c - cy * s:.2f} {y + cx * s + cy * c:.2f} {z + z0 + 1.2:.2f} {h % 360:.0f}']; first = False; dc = 'dc_datacenter' in ipl
        if dc and r is sj['mlos'][mlo]['rooms'][1]: lines.append(f'@ 5 intsets {x + cx * c - cy * s:.2f} {y + cx * s + cy * c:.2f} {z + z0 + 1.2:.2f} dc_equipment_basic;dc_equipment_upgrade;dc_staff_basic;dc_staff_upgrade;dc_security_basic;dc_security_upgrade;dc_lights_blue;dc_product_03;dc_supplies_03')
        lines.append(f"_{'dc' if 'dc' in ipl else 'suite'}_{r[0]} {x + ex * c - ey * s:.2f} {y + ex * s + ey * c:.2f} {z + z0 + 1.85:.2f} {math.degrees(math.atan2(-.65, d)):.1f} {hd:.1f} 65 14 1.5")
open(sys.argv[1] + '.big', 'w', newline='\n').write('\n'.join(lines) + '\n'); print(len(lines), 'lines (suite, data centre)')
