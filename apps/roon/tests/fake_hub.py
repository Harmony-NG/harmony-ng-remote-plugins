"""The app in the emulator, with a Hub whose Roon plugin answers as its app.h does. No Roon anywhere."""
import base64, json, os, queue, subprocess, threading, time
HERE = os.path.dirname(os.path.abspath(__file__))
PART, DATA, PAGE = 180, 440, 360
GIVES_UP = 4  # s: the Hub's daemon waits this long for the radio to bring an answer to the remote
HEAD = 607  # bytes of a JPEG's header, which the plugin leaves out
STOPPED, PAUSED, PLAYING = 0, 1, 2
VIOLET = (195, 174, 255)
ALBUMS = [('Brothers in Arms', 'Dire Straits'), ('Kind of Blue', 'Miles Davis'), ('Live at the Circus Maximus', 'David Gilmour'), ('Rumours', 'Fleetwood Mac'), ('Wildfire', 'Rachel Platten')]
ALBUMS += [('Album %03d' % i, 'Artist %d' % (i % 40)) for i in range(6, 601)]
ACTIONS = [('Play Now', '', 'a'), ('Add Next', '', 'a'), ('Queue', '', 'a'), ('Start Radio', '', 'a')]


def zone(out, name, state=STOPPED, title='', artist='', album='', length=-1, at=-1, img='', shuffle=0, repeat=0, radio=0):
    return dict(out=out, name=name, state=state, title=title, artist=artist, album=album, len=length, at=at, img=img, shuffle=shuffle, repeat=repeat, radio=radio)


def house():
    """The zones of the mock-up"""
    hold = dict(title='Hold Me While You Wait', artist='Lewis Capaldi', album='Divinely Uninspired To A Hellish Extent', length=206, at=72, img='square')
    return [zone('o1', 'Living Room', PAUSED, repeat=1, radio=1, **hold), zone('o2', 'Bedroom', PAUSED, **hold), zone('o3', 'Office', PAUSED, 'Sorrow', 'Pink Floyd', 'A Momentary Lapse of Reason', 526, 3, 'wide'),
            zone('o4', 'Kitchen'), zone('o5', 'Patio')]


PARTS = {k: -(-(os.path.getsize('%s/cover_%s.jpg' % (HERE, k)) - HEAD) // PART) for k in ('square', 'wide', 'busy')}


class App:
    def __init__(self, emu, app, out, zones=None, pick='o1', **attrs):
        os.makedirs(out, exist_ok=True)
        self.dir, self.calls, self.lock = out, [], threading.Lock()
        self.zones, self.pick, self.seq, self.keys = zones if zones is not None else house(), pick, 7, 1
        self.t0 = time.time()
        self.clock = 16 * 3600 + 31 * 60
        self.refuse = {}         # action -> (code, error), for every such question
        self.silent = set()      # these actions get no answer
        self.deaf = set()        # these are done, but the answer is lost
        self.late = {}           # action -> (code, error): these are done, and answered so
        self.lag = 0
        self.h, self.level = None, []   # Roon's list that is open: its rows' names from the top
        self.after = 'none'      # what Roon says after an action: 'none', 'list' (one level up) or a message
        self.env = {}
        self.tokens, self.t_tok, self.slowed, self.barred = 10., time.time(), 0, 0
        self.played = []
        self.__dict__.update(attrs)
        self.sent, self.lost, self.sizes, self.q = [], [], {}, queue.Queue()   # sent: when the radio was busy, from and to
        self.err = open(out + '/err.txt', 'w+')
        self.said = []
        self.p = subprocess.Popen([emu, '-o', out, app], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=self.err, text=True, env={**os.environ, **self.env})
        threading.Thread(target=self.serve, daemon=True).start()
        threading.Thread(target=self.radio, daemon=True).start()

    want = ''  # the activity's zone, when Roon does not have it
    old_hub = False  # as before "a busy radio is not a missing permission"
    free = known = 0.

    def looked_up(self):
        """The Hub asks its radio's program which remote this is, every 10 s, and waits 2 s for it"""
        if self.rate and time.time() - self.known > 10:
            if self.free - time.time() > 2:
                time.sleep(2)
                return False
            self.known = time.time()
        return True

    rate = 0  # bytes a second to the remote, 0: at once

    def radio(self):
        """One message at a time. A late one is lost, but the radio goes on with it all the same, and the next one waits"""
        while True:
            t0, action, text = self.q.get()
            start, n = time.time(), len(text.encode()) + 5
            self.free = start + n / self.rate
            time.sleep(n / self.rate)
            self.sent.append((start, time.time()))
            if time.time() - t0 > GIVES_UP:
                self.lost.append((action, n))
            else:
                self.line('hub ' + text)

    def held(self):
        """The longest the radio had no moment for anything else (a pause of 50 ms is one)"""
        most, a, b = 0, 0, 0
        for x, y in sorted(self.sent):
            a, b = (a, y) if x - b < .05 else (x, y)
            most = max(most, b - a)
        return most

    def line(self, s):
        with self.lock:
            try:
                self.p.stdin.write(s + '\n')
                self.p.stdin.flush()
            except (OSError, ValueError):
                pass

    def z(self, out=None):
        return next((z for z in self.zones if z['out'] == (out or self.pick)), None)

    def change(self, out=None, **f):
        self.z(out).update(f)
        self.seq += 1

    def rows(self):
        """The rows of the list that is open: (title, subtitle, kind)"""
        if self.level and self.level[-1] in ('Play Album', 'Play Now Track'):
            return ACTIONS
        if self.h == 'internet_radio':
            return [('Radio Paradise', 'Eclectic', 'a'), ('FIP', 'Paris', 'a')]
        if self.h == 'genres':
            return [('Main Genres', '', 'x'), ('Jazz', '412 albums', 'l'), ('Pop/Rock', '1802 albums', 'l')] if not self.level else [('Nothing', '', 'x')]
        if self.h == 'artists':
            return []
        if not self.level:
            return [(t, s, 'l') for t, s in ALBUMS] if self.h == 'albums' else [('Playlist %d "%s"' % (i, chr(64 + i)), '%d tracks' % i, 'l') for i in range(1, 13)]
        return [('Play Album', '', 'm')] + [('%d. Track' % i, 'x', 'm') for i in range(1, 8)]

    def page(self, at, n, head=True):
        rows, items = self.rows(), []
        title = self.level[-1] if self.level else {'playlists': 'Playlists', 'albums': 'Albums', 'genres': 'Genres', 'artists': 'Artists', 'internet_radio': 'My Live Radio'}[self.h]
        at = at if at < len(rows) else 0
        d = {**({'title': title, 'sub': '', 'level': len(self.level), 'act': int(rows is ACTIONS)} if head else {}), 'count': len(rows), 'at': at, 'items': items}
        for i, (t, s, h) in list(enumerate(rows))[at:at + n]:
            items.append({'k': '%d:%d' % (len(self.level), i) if h != 'x' else '', 't': t, 's': s, 'h': h})
            if len(json.dumps(d, ensure_ascii=False, separators=(',', ':')).encode()) > PAGE:
                items.pop()
                break
        return d

    def answer(self, action, p):
        z = self.z()
        if action == 'now':
            d = {'keys': self.keys}
            if p['seq'] != self.seq and z:
                d.update({'out': z['out'], 'zone': z['name'], **{k: z[k] for k in ('state', 'shuffle', 'repeat', 'radio', 'len', 'title', 'artist', 'album', 'img')}})
            elif p['seq'] == self.seq:
                d = {}
            elif self.want:
                d['want'] = self.want
            at = z['at'] + (time.time() - self.t0 if z['state'] == PLAYING and z['at'] >= 0 else 0) if z else -1
            return {**d, 'seq': self.seq, 'clock': int(self.clock + time.time() - self.t0) % 86400, 'at': int(at)}
        if action == 'zones':
            if p.get('seq') == self.seq:
                return {'seq': self.seq}
            order = [{'i': x['out'], 'n': x['name'], 's': x['state'], 't': x['title'][:32]} for x in sorted(self.zones, key=lambda x: x['out'] != self.pick)][p.get('from', 0):]
            while True:
                d = {'keys': self.keys, 'pick': self.pick, 'n': len(self.zones), 'zones': order, 'seq': self.seq}
                if len(json.dumps(d, separators=(',', ':'))) <= PAGE or len(order) == 1:
                    return d
                order = order[:-1]
        if action in ('pick', 'move'):
            to = self.z(p['id'])
            if not to:
                return 'The zone is gone'
            if action == 'move':
                keep = {k: z[k] for k in ('title', 'artist', 'album', 'len', 'at', 'img')}
                z.update(zone(z['out'], z['name']))
                to.update(keep, state=PAUSED)
            self.pick = p['id']
            self.seq += 1
            return {'done': 1}
        if action == 'set':
            self.change(**p)
            return {'done': 1}
        if action == 'open':
            if p.get('zone') != self.pick:
                return 'The zone has changed'
            if 'key' in p:
                lvl, i = map(int, p['key'].split(':'))
                if lvl != len(self.level) or i >= len(self.rows()):
                    return 'Roon refused: InvalidItemKey'
                t, _, kind = self.rows()[i]
                if kind == 'a':
                    self.played.append(t)
                    if self.after == 'list':
                        self.level.pop()
                        return self.page(p['at'], p['n'])
                    return {'done': 1} if self.after == 'none' else {'msg': self.after, 'err': 1}
                self.level.append('Play Now Track' if 'Track' in t else t)
            elif p.get('back'):
                self.level = self.level[:-1]
            else:
                self.h, self.level = p['h'], []
            return self.page(p['at'], p['n'])
        if action == 'page':
            return self.page(p['at'], p['n'], False)
        if action == 'cover':
            raw = open('%s/cover_%s.jpg' % (HERE, p['key'].rstrip('0')), 'rb').read() if p['key'].rstrip('0') in ('square', 'wide', 'busy') else b'\xff\xd8 broken'
            w, h = 92, 58 if p['key'].startswith('wide') else 92
            if raw[-2:] == b'\xff\xd9':
                raw = raw[HEAD:]
            return {'size': len(raw), 'at': p['at'], **({'w': w, 'h': h} if not p['at'] else {}), 'd': base64.b64encode(raw[p['at']:p['at'] + PART]).decode()}
        return 'Unknown action'

    def serve(self):
        for l in self.p.stdout:
            if not l.startswith('hub< '):
                self.said.append(l)
                continue
            q = json.loads(l[5:])
            args, now = q['args'], time.time()
            action = args.get('action')
            assert q['call'] == 'plugin.call' and args['plugin'] == 'roon', q
            self.calls.append((now, action, args['params']))
            self.tokens, self.t_tok = min(10., self.tokens + (now - self.t_tok) * 4), now
            if action in self.silent:
                continue
            if self.tokens < 1:
                self.slowed += 1
                r = (429, 'too many calls')
            elif not self.looked_up():
                self.barred += 1
                r = (403, 'install the app through the Hub to use plugin.call') if self.old_hub else (503, 'the Hub is busy with the remote: try again')
            elif action in self.refuse:
                r = self.refuse[action]
            else:
                self.tokens -= 1
                r = self.answer(action, args['params'])
                r = (400, r) if isinstance(r, str) else self.late.get(action, r)
                if action in self.deaf:
                    continue
            time.sleep(self.lag + (len(l) / self.rate if self.rate else 0))
            o = {'id': q['id'], 'ok': False, 'code': r[0], 'error': r[1]} if isinstance(r, tuple) else {'id': q['id'], 'ok': True, 'result': r}
            text = json.dumps(o, ensure_ascii=False, separators=(',', ':'))
            self.sizes[action] = max(self.sizes.get(action, 0), len(text.encode()) + 5)
            assert len(text.encode()) <= 4079, len(text)
            if self.rate:
                self.q.put((time.time(), action, text))
            else:
                self.line('hub ' + text)

    def do(self, *lines, wait=.5):
        for x in lines:
            self.line(x)
            time.sleep(.05)
        time.sleep(wait)

    def of(self, action):
        return [c[2] for c in self.calls if c[1] == action]

    def until(self, pred, t=6):
        end = time.time() + t
        while time.time() < end and not pred():
            time.sleep(.03)
        return bool(pred())

    def ready(self, cover=True):
        """What plays is on the screen, with its cover"""
        self.until(lambda: self.of('cover') if cover and self.z() and self.z()['img'] else self.of('now'))
        if cover and self.z() and self.z()['img'] in PARTS and 'cover' not in self.refuse:
            self.until(lambda: len(self.of('cover')) >= PARTS[self.z()['img']], 15)
        time.sleep(.6)

    def frame(self):
        for _ in range(20):
            b = open(self.dir + '/frame.ppm', 'rb').read()
            if len(b) == 15 + 240 * 320 * 3:
                return b
            time.sleep(.01)
        raise OSError('no whole frame: %d' % len(b))

    def px(self, x, y, f=None):
        return tuple((f or self.frame())[15 + (y * 240 + x) * 3:][:3])

    def tab(self):
        """The tab with the violet line"""
        f = self.frame()
        on = [i for i in range(3) if near(self.px(i * 80 + 40, 269, f), VIOLET)]
        return on[0] if len(on) == 1 else None

    def sel(self, top=35):
        """The row with the violet frame, None when there is not exactly one"""
        f = self.frame()
        on = [i for i in range(5) if top + i * 46 + 20 < 266 and near(self.px(8, top + i * 46 + 20, f), VIOLET)]
        return on[0] if len(on) == 1 else None

    def toast(self):
        return near(self.px(120, 260), (23, 20, 63), 12)

    def area(self, x0, y0, x1, y1):
        f = self.frame()
        return b''.join(f[15 + (y * 240 + x0) * 3:15 + (y * 240 + x1) * 3] for y in range(y0, y1))

    def end(self):
        self.line('quit')
        self.p.wait(8)
        try:
            self.p.stdin.close()
        except OSError:
            pass
        self.err.seek(0)
        return self.err.read()


def near(a, b, by=16):
    return all(abs(x - y) <= by for x, y in zip(a, b))
