"""admin_ask.py <port> <secret file> '<json>' [...]: asks a game server's admin API and prints the answers (tests)."""
import json, socket, sys, time
s = socket.create_connection(('127.0.0.1', int(sys.argv[1])), 3); s.settimeout(3); T0 = time.time()
s.sendall((json.dumps({"t": "auth", "secret": open(sys.argv[2]).read().strip()}) + '\n').encode())
f = s.makefile('rb')
print(f.readline().decode()[:300])
for i, q in enumerate(sys.argv[3:]):
    j = json.loads(q); j['id'] = i + 1; t = time.time(); s.sendall((json.dumps(j) + '\n').encode())
    try:
        while time.time() - T0 < 8:
            m = json.loads(f.readline())
            if m.get('id') == i + 1 and m.get('t') in ('reply', 'cmdr'): print(f'{(time.time() - t) * 1000:.0f} ms', json.dumps(m)[:1500]); break
    except OSError: print('no answer to', q)
