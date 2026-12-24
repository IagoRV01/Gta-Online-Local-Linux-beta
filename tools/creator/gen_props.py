# Builds GoriOnlineNative/creator_props.h: the prop library of GTA Online's own Creator (category -> models, with the keys of
# the game's own names) out of a decompiled fm_race_creator.c kept in the git-ignored tools/ref/scripts. Names only, no game text.
import re, sys, os
here = os.path.dirname(os.path.abspath(__file__))
s = open(os.path.join(here, '..', 'ref', 'scripts', 'fm_race_creator.c'), encoding='utf-8', errors='replace').read()
def func(name):
    m = re.search(r'\n[\w\*]+ ' + name + r'\([^\n]*// Position[^\n]*\n', s); return s[m.start():s.find('\n}\n', m.start())]
def cases(f, ret):
    out = {}; pend = []
    for line in f.split('\n'):
        t = line.strip(); m = re.match(r'case (\d+):', t)
        if m: pend.append(int(m.group(1)))
        m = re.match(ret, t)
        if m:
            for c in pend: out.setdefault(c, m.group(1))
            pend = []
    return out
cat = cases(func('func_15073'), r'return "([^"]+)"')
label = dict(re.findall(r'== joaat\("([^"]+)"\)[^\n]*\n\s*return "([^"]+)"', func('func_12481')))
lib = {}; c = i = None
for line in func('func_635').split('\n'):
    ind = len(line) - len(line.lstrip('\t')); t = line.strip(); m = re.match(r'case (\d+):', t)
    if m and ind == 2: c = int(m.group(1))
    elif m: i = int(m.group(1))
    m = re.match(r'return joaat\("([^"]+)"\)', t)
    if m and m.group(1) not in lib.setdefault(c, []): lib[c].append(m.group(1))
out = ['// The Creator\'s prop library: made by gta-local-online/tools/creator/gen_props.py. Category key, then model and name key.', '#pragma once',
       'struct CrProp { const char *model, *label; };', 'struct CrCat { const char *label; int first, count; };', 'static const CrProp CR_PROPS[] = {']
cats = []; n = 0
for c, models in sorted(lib.items()):
    if c not in cat or not models: print('left out', c, len(models)); continue
    cats.append((cat[c], n, len(models)))
    for m in models: out.append('    {"%s", "%s"},' % (m, label.get(m, ''))); n += 1
out += ['};', 'static const CrCat CR_CATS[] = {'] + ['    {"%s", %d, %d},' % x for x in cats] + ['};', 'static const int NCR_CATS = %d;' % len(cats), '']
open(sys.argv[1], 'w', newline='\n').write('\n'.join(out)); print(len(cats), 'categories', n, 'props', sum(1 for m in lib.values() for x in m if x not in label), 'without a name')
