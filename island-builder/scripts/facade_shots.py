# python scripts/facade_shots.py <out.json> [prefix] [group] : camera list of the island's facades for pv.py (island coordinates below)
import json, sys
S = {
 'close': [('deco', -546, -140, 7, -526, -154, 11, 60), ('flat', -433, -186, 7.2, -443, -170, 13, 62), ('flat7', -170, -322, 6.9, -180, -308, 14, 62), ('shopsb', -250, -219, 6.9, -262, -233, 8.5, 62), ('shopfront', -254, -226.5, 6.8, -262, -233, 7.4, 60), ('flatwin', -434, -262, 13, -443, -268, 14, 50)],
 'mid': [('ocean', -556, -120, 7, -526, -60, 13, 62), ('avenue', -418, -240, 7, -444, -180, 18, 62), ('tower0', -262, -10, 8, -285, -50, 40, 66), ('tower2', -215, -330, 8, -241, -307, 28, 66), ('palace', -375, 8, 9, -375, -60, 30, 62), ('resort', -320, -450, 12, -320, -371, 18, 60)],
 'home': [('med', 238, -66, 11, 246, -41, 12, 60), ('cottage', 88, -155, 11, 104, -168, 11, 55), ('modern', 262, -66, 11, 281, -47, 12, 60), ('row', -470, -16, 7, -434, 2, 8, 60), ('villa', 585, -40, 11, 612, -10, 11, 62), ('ferry', -300, 168, 11, -264, 218, 11, 62)],
 'far': [('air', -640, -420, 90, -330, -160, 20, 50), ('air2', -60, -420, 70, -240, -180, 30, 50), ('sea', -700, -160, 12, -526, -160, 20, 45), ('towers', -330, 60, 45, -230, -60, 50, 60)],
}
out = sys.argv[1]; pre = sys.argv[2] if len(sys.argv) > 2 else 'f'; want = sys.argv[3].split(',') if len(sys.argv) > 3 else list(S); shots = []
for night in ((False, True) if 'n' not in sys.argv[4:] and 'd' not in sys.argv[4:] else ('n' in sys.argv[4:],)):
    for g in want:
        for i, (n, x, y, z, ax, ay, az, fov) in enumerate(S[g]):
            shots.append({'name': f'{pre}_{n}' + ('_n' if night else ''), 'eye': [x - 4650, y - 1250, z], 'at': [ax - 4650, ay - 1250, az], 'fov': fov, 'night': night, 'r': 900 if g == 'far' else 330, 'group': f'{g}{night}'})
json.dump(shots, open(out, 'w'))
