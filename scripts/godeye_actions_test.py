"""Runs every GodEye action against a test GodEye and prints what the server answered.
usage: python scripts/godeye_actions_test.py <port> <user> <password file> [player name]   (minigames are answered too)"""
import http.cookiejar, json, sys, time, urllib.error, urllib.request
port, user, pw = sys.argv[1], sys.argv[2], open(sys.argv[3]).read().strip()
base = f'http://127.0.0.1:{port}/'
op = urllib.request.build_opener(urllib.request.HTTPCookieProcessor(http.cookiejar.CookieJar()))
csrf = ''
def api(path, body=None):
    h = {'Origin': base[:-1], 'Content-Type': 'application/json', **({'X-CSRF-Token': csrf} if csrf else {})}
    try:
        r = op.open(urllib.request.Request(base + path, json.dumps(body).encode() if body is not None else None, h), timeout=8); return r.status, json.load(r)
    except urllib.error.HTTPError as e: return e.code, json.loads(e.read() or b'{}')
st, me = api('api/login', {'name': user, 'password': pw}); assert st == 200, me
csrf = me['csrf']
print('role', me['role'], 'can', len(me['can']))
def solve(p):
    if p['kind'] == 'memory': return p['cells']
    if p['kind'] == 'scan':
        n = len(p['code']); return next(i for i in range(len(p['cells'])) if i % p['w'] + n <= p['w'] and p['cells'][i:i + n] == p['code'])
    if p['kind'] == 'sequence':
        t = p['terms']; o = p['options']; a = t[:4]
        d = [a[i + 1] - a[i] for i in range(3)]
        for g in (a[3] + d[2] if d[0] == d[1] == d[2] else None, a[3] + d[1], a[3] * a[1] // max(a[0], 1), a[3] + 2 * d[2] - d[1]):
            if g in o: return g
        return o[0]
    link, q, seen = {tuple(sorted(l)) for l in p['links']}, [[p['start']]], {p['start']}
    while q:
        w = q.pop(0)
        if w[-1] == p['end']: return w
        for n in range(p['w'] * p['h']):
            if n not in seen and n not in p['locked'] and tuple(sorted((n, w[-1]))) in link: seen.add(n); q.append(w + [n])
players = [p for p in api('api/state')[1]['players'] if p.get('playing')]
who = next((p for p in players if len(sys.argv) > 4 and p['name'] == sys.argv[4]), players[0])
i = who['id']
print('player', who['name'], i, 'of', len(players))
T = {'target': i}
for a in [dict(action='alert', **T), dict(action='roadblock', **T), dict(action='spikes', **T), dict(action='heli', **T), dict(action='emp', **T), dict(action='brakes', **T), dict(action='jam', **T), dict(action='swarm', **T),
          dict(action='heal', **T), dict(action='mark', x=200, y=-900, text='Meet here', target='all'), dict(action='mark', x=250, y=-800, target=i), dict(action='drop', x=230.5, y=-860, target='all'),
          dict(action='move', x=195, y=-934, **T), dict(action='move', x=195, y=-934, target=999), dict(action='weather', value='HALLOWEEN'), dict(action='time', value='21:37'), dict(action='time', value='freeze'), dict(action='blackout', value='on', seconds=10),
          dict(action='event', value='supply')]:
    st, r = api('api/action', a)
    note = ''
    if st == 202:
        note = ' after ' + r['puzzle']['kind']; st, r = api('api/action', {**a, 'puzzle': {'id': r['puzzle']['id'], 'answer': solve(r['puzzle'])}})
    print(f"{a['action']:10}", st, r.get('error', 'ok') + note)
    time.sleep(0.25)
s = api('api/state')[1]
print('world', s['world'], '\nplaces', [(p['kind'], p['name'], p['target']) for p in s['places']], '\nevent', s['gameEvent'] and s['gameEvent']['key'])
time.sleep(12)
s = api('api/state')[1]
print('blackout after its 10 s:', s['world']['blackout'], ' history samples:', len(api('api/history')[1]))
