"""The app in the emulator, with a Hub that answers as remote_plugin_gateway.c does (4.1.1)."""
import json, os, subprocess, threading, time
KEYS = ['device', 'source', 'available', 'power', 'input', 'volume', 'muted', 'playing', 'app', 'level', 'color_temp', 'hue', 'mode', 'fan_mode', 'temperature', 'title', 'artist',
        'album', 'elapsed', 'elapsedAt', 'duration', 'since', 'age']


def entry(**f):
    """One device as entry_json() of device_state.c writes it: every field, in this order"""
    return {k: f.get(k, 'plugin' if k == 'source' else None) for k in KEYS}


NONE = entry(device='20', available=False, power='unknown')
MUSIC = entry(device='15', available=True, power='on', playing='playing', title='Weather Bird', artist='w1 1 2 3 4 5|6 7,8,9', album='1 2 3 F 4 5|6', app='x')


class App:
    def __init__(self, emu, app, out, weather=None, **attrs):
        os.makedirs(out, exist_ok=True)
        self.dir, self.weather, self.calls, self.lock = out, weather, [], threading.Lock()
        self.names = [('1', 'BR "TV"'), ('15', 'A8'), ('20', 'My Weather')]
        self.deny = {}          # call -> (code, error)
        self.other = {}         # device id -> what it does with Refresh: 'refuse', 'none' (reports no weather) or 'quiet' (no event)
        self.silent = False     # answers nothing
        self.subscribed = False
        self.lose = 0           # so many weather events are replaced by another device's: the Hub keeps the latest only
        self.event_first = False  # the event overtakes the command's answer
        self.env = {}           # for the emulator
        self.__dict__.update(attrs)
        self.err = open(out + '/err.txt', 'w+')
        self.p = subprocess.Popen([emu, '-o', out, app], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=self.err, text=True, env={**os.environ, **self.env})
        threading.Thread(target=self.serve, daemon=True).start()

    def line(self, s):
        with self.lock:
            try:
                self.p.stdin.write(s + '\n')
                self.p.stdin.flush()
            except (OSError, ValueError):
                pass

    def say(self, o):
        self.line('hub ' + json.dumps(o, ensure_ascii=False, separators=(',', ':')))

    def event(self, *devices):
        if self.subscribed:
            self.say({'event': 'device_state', 'data': {'devices': list(devices)}})

    def serve(self):
        for l in self.p.stdout:
            if not l.startswith('hub< '):
                continue
            q = json.loads(l[5:])
            call, args = q['call'], q['args']
            self.calls.append((time.time(), call, args))
            if self.silent:
                continue
            code, error, result = 200, '', {}
            if call in self.deny:
                code, error = self.deny[call]
            elif call == 'devices.list':
                result = {'devices': [{'id': i, 'name': n} for i, n in self.names]}
            elif call == 'devices.state':
                code, error = 400, 'reporter required'
            elif call == 'events.subscribe':
                self.subscribed = args == {'events': ['device_state']}
                result = {'expires_in': 600}
            elif call == 'devices.command' and args.get('deviceId') not in [i for i, _ in self.names]:
                code, error = 404, 'Device not found'
            elif call == 'devices.command' and self.other.get(args['deviceId']) == 'refuse':
                code, error = 400, 'Unknown command'
            elif call != 'devices.command':
                code, error = 404, 'no service'
            if self.event_first and call == 'devices.command' and code == 200:
                self.event(entry(**self.weather))
                time.sleep(.2)
            self.say({'id': q['id'], 'ok': True, 'result': result} if code == 200 else {'id': q['id'], 'ok': False, 'code': code, 'error': error})
            if not self.event_first and call == 'devices.command' and code == 200 and args.get('command') == 'Refresh':
                time.sleep(.05)
                self.event(MUSIC)  # another device's news comes first
                if args['deviceId'] in self.other:
                    if self.other[args['deviceId']] == 'none':
                        self.event(entry(device=args['deviceId'], available=True, power='on', app='Netflix'))
                    continue
                if self.lose > 0:
                    self.lose -= 1
                    continue
                self.event(MUSIC, entry(**self.weather) if self.weather else NONE)

    def do(self, *lines, wait=.7):
        for x in lines:
            self.line(x)
            time.sleep(.04)
        time.sleep(wait)

    def count(self, call):
        return sum(c[1] == call for c in self.calls)

    def until(self, pred, t=5):
        end = time.time() + t
        while time.time() < end and not pred():
            time.sleep(.03)
        return bool(pred())

    def frame(self):
        return open(self.dir + '/frame.ppm', 'rb').read()

    def end(self):
        self.line('quit')
        self.p.wait(8)
        self.err.seek(0)
        return self.err.read()
