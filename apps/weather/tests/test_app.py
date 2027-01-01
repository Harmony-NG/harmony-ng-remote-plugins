#!/usr/bin/env python3
"""test_app.py <work dir>: builds the app with memory checks and works it in the emulator, as the remote and the Hub would."""
import os, random, subprocess, sys, time
from concurrent.futures import ThreadPoolExecutor
HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.abspath(sys.argv[1])
SDK = HERE + '/../../sdk'
os.makedirs(OUT, exist_ok=True)
sys.argv = ['shots', OUT]
sys.path.insert(0, os.path.join(HERE, 'tests'))
from shots import CASES, D, H, now, off, state  # noqa: E402
from fake_hub import App, MUSIC, NONE, entry  # noqa: E402
os.environ['WX_NOW'] = str(now * 60)
APP, EMU = OUT + '/weather', OUT + '/hng_emu'
subprocess.run(['gcc', '-g', '-O1', '-Wall', '-Wextra', '-Werror', '-fsanitize=address,undefined', '-include', HERE + '/tests/fixed_time.h', '-I', SDK, HERE + '/src/weather.c', '-o', APP], check=True)
subprocess.run(['gcc', '-O1', '-I', SDK, HERE + '/tests/hng_emu.c', '-o', EMU], check=True)
results = []


def check(a, what, ok):
    results.append((a.name, what, bool(ok)))


def swipe(a, x1):
    """The remote tells an app only where a finger left the screen (docs/REMOTE_PLUGINS.md: "gets the lifts")"""
    a.do('finger up %d 150' % x1)


def pages(a):
    a.until(lambda: a.count('devices.command'))
    a.do()
    check(a, 'asks for a refresh of its own device', a.calls[-1][2] == {'deviceId': '20', 'command': 'Refresh'})
    check(a, 'three questions are enough', len(a.calls) == 3)
    one = a.frame()
    a.do('right')
    two = a.frame()
    a.do('right')
    three = a.frame()
    check(a, 'three different pages', len({one, two, three}) == 3)
    credits = [crop(f, 30, 294, 210, 309) for f in (one, two, three)]
    check(a, 'every page credits Open-Meteo in the same place', len(set(credits)) == 1 and max(credits[0]) - min(credits[0][::3]) > 150)
    a.do('right')
    check(a, 'right stops at the last page', a.frame() == three)
    a.do('left')
    check(a, 'left goes back', a.frame() == two)
    a.do('left', 'left')
    check(a, 'left stops at the first page', a.frame() == one)
    for x in (40, 150):
        swipe(a, x)
        check(a, 'a swipe on the first page shows the next one (lift at %d)' % x, a.frame() == two)
        a.do('left')
    swipe(a, 40)
    swipe(a, 40)
    check(a, 'a swipe to the left on the second page goes on', a.frame() == three)
    swipe(a, 200)
    check(a, 'a swipe to the right on the last page goes back', a.frame() == two)
    swipe(a, 200)
    check(a, 'a swipe to the right on the second page goes back', a.frame() == one)
    a.do('touch 40 150')
    check(a, 'a finger that is also seen going down counts once', a.frame() == two)
    a.do('left')
    a.do('right')
    a.do('ok', 'ok')
    check(a, 'OK goes round', a.frame() == one)
    check(a, 'with weather on the screen the Hub is left alone', len(a.calls) == 3)


def frames(a):
    a.until(lambda: a.count('devices.command'))
    a.do()
    one = a.frame()
    for k in range(12):
        a.do('finger up 40 150', 'finger up 40 150', wait=.05 * (k % 4))
        a.do('left', 'left', 'left', wait=.03 * (k % 3))
    a.do(wait=1.5)
    check(a, 'hurried swipes never freeze the pages', a.frame() == one)
    a.do('right')
    check(a, 'and the next swipe still moves', a.frame() != one)


def dropped(a):
    a.until(lambda: a.count('devices.command'))
    a.do(wait=2.5)
    one = a.frame()
    for k in range(4):
        a.do('right', wait=2.5)
        two = a.frame()
        a.do('left', wait=2.5)
        check(a, 'a frame that is lost does not stop the app (%d)' % k, two != one and a.frame() == one)


def leave(a, how):
    a.until(lambda: a.count('devices.list'))
    a.do()
    a.do('touch 120 150', 'chdown', 'chup')
    check(a, 'other touches and keys stay in the app', a.p.poll() is None)
    a.do(how, wait=0)
    check(a, '%s leaves the app' % how, a.until(lambda: a.p.poll() is not None, 3))


def fingers(a):
    """Remote software that also tells where the finger went down"""
    a.until(lambda: a.count('devices.command'))
    a.do()
    one = a.frame()
    a.do('swipe 40 150 200 150')
    check(a, 'to the right on the first page stays', a.frame() == one)
    a.do('swipe 120 150 121 152', 'swipe 120 250 100 60', 'swipe 130 150 110 150')
    check(a, 'a tap, a finger going up and a short slip turn no page', a.frame() == one)
    a.do('swipe 200 18 20 18')
    two = a.frame()
    check(a, 'a swipe to the left that ends on the arrow turns the page', two != one)
    a.do('swipe 100 150 10 150')
    three = a.frame()
    check(a, 'to the left goes on', three not in (one, two))
    a.do('swipe 100 150 10 150')
    check(a, 'to the left on the last page stays', a.frame() == three)
    a.do('swipe 10 150 100 150')
    check(a, 'to the right on the left half goes back', a.frame() == two)
    a.do('swipe 10 150 100 150')
    check(a, 'to the first page', a.frame() == one)


def past(a, to, *lines):
    """One of the remote's main pages: past its first or last page it hands over to them"""
    a.until(lambda: a.count('devices.command'))
    a.do()
    a.do(*lines[:-1])
    check(a, 'its own pages come first', a.p.poll() is None)
    a.do(lines[-1], wait=0)
    check(a, 'then it goes to the %s page' % to, a.until(lambda: a.p.poll() is not None, 3))
    a.err.seek(0)
    check(a, 'and says so', 'exits, to the %s page' % to in a.err.read())


def kept(a, shows):
    data = a.dir + '-data'
    os.makedirs(data, exist_ok=True)
    first = App(EMU, APP, a.dir + '-first', weather=CASES['day'], env={'EMU_DATA': data})
    first.until(lambda: first.count('devices.command'))
    first.do()
    seen = first.frame()
    first.end()
    again = App(EMU, APP, a.dir + '-again', silent=True, env={'EMU_DATA': data, 'WX_NOW': str((now + (0 if shows else 4 * 60)) * 60)})
    again.do()
    check(a, 'the last weather shows before the Hub answers' if shows else 'weather from hours ago does not', (again.frame() == seen) == shows)
    again.end()


def channel(a):
    a.until(lambda: a.count('devices.command'))
    a.do()
    one = a.frame()
    a.do('chdown')
    two = a.frame()
    a.do('chup')
    check(a, 'the channel keys turn the pages', two != one and a.frame() == one)


def news(a):
    a.until(lambda: a.count('devices.command'))
    a.do()
    one = a.frame()
    a.event(MUSIC)
    a.do()
    check(a, 'another device changes nothing', a.frame() == one)
    a.event(NONE)
    a.do()
    check(a, 'weather already shown stays when the Hub has none for a while', a.frame() == one)
    a.event(entry(**CASES['wetnight']), MUSIC)
    a.do()
    check(a, 'new weather shows without asking', a.frame() != one and len(a.calls) == 3)


def overtaken(a):
    a.until(lambda: a.count('devices.command'))
    a.do(wait=15)
    check(a, 'weather that comes before the command\'s answer counts', len(a.calls) == 3)


def lost(a):
    a.until(lambda: a.count('devices.command') == 3, 12)
    a.do(wait=1)
    t = [c[0] for c in a.calls if c[1] == 'devices.command']
    check(a, 'a lost event is asked for again soon', len(t) == 3 and t[2] - t[0] < 7.5)
    check(a, 'without looking for the device again', a.count('devices.list') == 1)
    first = a.frame()
    a.do('right')
    check(a, 'and the weather shows', a.frame() != first)


def asleep(a):
    a.until(lambda: a.count('devices.command'))
    a.do()
    one = a.frame()
    a.do('pause', wait=1)
    a.weather = CASES['wetnight']
    a.do('resume')
    check(a, 'asks again when the screen comes back', a.until(lambda: a.count('devices.command') == 2, 2) and a.count('events.subscribe') == 2)
    a.do()
    check(a, 'and shows the new weather', a.frame() != one)


def refused(a):
    a.until(lambda: a.count('devices.list'))
    a.do()
    denied = a.frame()
    check(a, 'it does not hammer the Hub', a.count('devices.list') == 1)
    a.do('right', 'touch 120 150')
    check(a, 'keys without weather do nothing', a.frame() == denied)
    a.deny = {'devices.command': (500, 'x')}
    check(a, 'it asks again on its own', a.until(lambda: a.count('devices.command'), 7) and 4 < a.calls[1][0] - a.calls[0][0] < 7)
    a.do()
    check(a, 'another refusal says something else', a.frame() != denied)
    said = a.frame()
    a.deny, a.weather = {}, CASES['day']
    check(a, 'and the weather comes in the end', a.until(lambda: len(a.frame()) > 230000 and a.frame() != said, 14))


def silent(a):
    a.until(lambda: a.calls)
    before = a.frame()
    a.silent, a.weather = False, CASES['day']
    check(a, 'a Hub that never answers is asked again', a.until(lambda: a.count('devices.command'), 16))
    a.do()
    check(a, 'and then the weather shows', a.frame() != before)


def fetching(a):
    a.until(lambda: a.count('devices.command'))
    a.do()
    nothing = a.frame()
    a.event(entry(**CASES['day']))
    a.do()
    check(a, 'the first weather shows as soon as the Hub has it', a.frame() != nothing)


def crop(frame, x0, y0, x1, y1):
    px = frame[-240 * 320 * 3:]
    return b''.join(px[(y * 240 + x0) * 3:(y * 240 + x1) * 3] for y in range(y0, y1))


def rows(frame, step):
    """How many boxes of the hours or days page there are: lighter than the sky beside them"""
    n = 0
    while n < 6 and 36 + n * step + 20 < 300:
        y = 36 + n * step + 20
        if sum(crop(frame, 10, y, 14, y + 1)) - sum(crop(frame, 2, y, 6, y + 1)) < 100:
            break
        n += 1
    return n


def fits(frame):
    """No text in the 4 px at either side, from y 130 to 240"""
    return max(crop(frame, 0, 130, 4, 240) + crop(frame, 236, 130, 240, 240)) < 150


def aged(a, hours, days, same=None):
    """A forecast from a while ago: hours and days that passed are gone. same: a new forecast that starts with those left"""
    a.until(lambda: a.count('devices.command'))
    a.do()
    a.do('right')
    h = a.frame()
    a.do('right')
    d = a.frame()
    check(a, '%d hours and %d days are left' % (hours, days), (rows(h, 43), rows(d, 52)) == (hours, days))
    check(a, 'its text fits', fits(h) and fits(d))
    if same:
        a.event(entry(**same))
        a.do('left')
        check(a, 'the first one is the running hour', crop(a.frame(), 0, 36, 240, 36 + 43 * hours) == crop(h, 0, 36, 240, 36 + 43 * hours))
        check(a, 'and the title tells how many', crop(a.frame(), 25, 5, 130, 30) != crop(h, 25, 5, 130, 30))


def quiet(a, event):
    """The forecast service fails: the plugin has no weather, and the Hub tells of changes only"""
    a.until(lambda: a.count('devices.command'))
    a.do(wait=20)
    check(a, 'the Hub is not asked over and over while it has no weather', a.count('devices.command') == (1 if event else 3) and a.count('devices.list') == 1)
    before = a.frame()
    a.event(entry(**CASES['day']))
    a.do()
    check(a, 'and the weather shows when it comes', a.frame() != before)


def names(a):
    a.until(lambda: a.count('devices.command'))
    a.do()

    def title(place):
        a.event(entry(**{**CASES['day'], 'app': place}))
        a.do(wait=.5)
        return crop(a.frame(), 25, 5, 160, 30)
    none = title('')
    for place, wrong in (('Gda\u0144sk', 'Gdask'), ('\u0141\u00f3d\u017a', '\u00f3d'), ('\u0397\u03c1\u03ac\u03ba\u03bb\u03b5\u03b9\u03bf', ''), ('\u041a\u0438\u0457\u0432', ''), ('H\u1ed9i An', 'Hi An'), ('L\u2019Aquila', 'LAquila')):
        t = title(place)
        check(a, 'every letter of %s is drawn' % place, t not in (none, title(wrong)))
    for place in ('\u05d7\u05d9\u05e4\u05d4', '\u6771\u4eac', 'Oslo \U0001f327'):
        check(a, 'a name with letters the font lacks is "Weather" (%s)' % place, title(place) == none)


def impostor(a):
    """A TV whose name has "weather" in it comes first"""
    check(a, 'the next device is asked', a.until(lambda: a.calls and a.calls[-1][2].get('deviceId') == '20', 14))
    a.do()
    seen = a.frame()
    a.do('right')
    check(a, 'and its weather shows', a.frame() != seen)
    n = a.count('devices.command')
    a.event(entry(device='5', available=True, power='on', app='Netflix'))
    a.do(wait=6)
    check(a, 'the TV is not asked again', a.count('devices.command') == n)


def cabin(a):
    a.until(lambda: a.count('devices.command'))
    a.do()
    one = a.frame()
    a.event(entry(**{**CASES['wetnight'], 'device': '21'}))
    a.do()
    check(a, 'with two places the first one stays', a.frame() == one)
    a.event(NONE)
    a.event(entry(**{**CASES['wetnight'], 'device': '21'}))
    a.do()
    check(a, 'also while it has no weather', a.frame() == one)


def many(a):
    """devices.list does not fit the gateway's 4 KB"""
    data = a.dir + '-data'
    os.makedirs(data, exist_ok=True)
    big = {'devices.list': (413, 'answer too large')}
    first = App(EMU, APP, a.dir + '-first', deny=big, weather=CASES['day'], env={'EMU_DATA': data})
    check(a, 'it follows the events instead', first.until(lambda: first.subscribed, 3))
    first.do(wait=7)
    check(a, 'and does not ask for the list again', first.count('devices.list') == 1)
    before = first.frame()
    check(a, 'its text fits', fits(before))
    first.event(MUSIC, entry(**CASES['day']))
    first.do()
    check(a, 'the device that has weather is it', first.frame() != before)
    first.end()
    later = App(EMU, APP, a.dir + '-again', deny=big, weather=CASES['wetnight'], env={'EMU_DATA': data, 'WX_NOW': str((now + 24 * 60) * 60)})
    check(a, 'the next start knows it', later.until(lambda: later.count('devices.command') and later.calls[-1][2]['deviceId'] == '20', 3))
    later.end()


def renumbered(a):
    a.until(lambda: a.count('devices.command'))
    a.do('pause')
    a.names = [('20', 'Lamp'), ('31', 'weather')]
    a.do('resume')
    check(a, 'a device added again is found under its new number', a.until(lambda: a.calls[-1][2].get('deviceId') == '31', 3))


def garbage(a, seed):
    rnd = random.Random(seed)
    a.until(lambda: a.count('devices.command'))
    a.do()
    for _ in range(40):
        st = dict(rnd.choice(list(CASES.values())))
        for k in ('artist', 'album', 'title', 'app'):
            t = list(st[k])
            for _ in range(rnd.randrange(4)):
                i = rnd.randrange(len(t) + 1)
                t[i:i + rnd.randrange(1, 9)] = rnd.choice(['', '-', '99999999999', '|', ',', ' ', '\u00e9', '%s%n', '-2147483648', '0'])
            st[k] = ''.join(t)
        a.event(entry(**st))
        a.do('right', 'right', 'left', 'left', wait=.02)
    a.do()
    check(a, 'damaged text never ends the app', a.p.poll() is None)
    a.event(entry(**CASES['hot']))
    a.do()
    hot = a.frame()
    a.event(entry(**CASES['wetnight']))
    a.do()
    check(a, 'good weather after it shows', a.frame() != hot)


def extremes(a, name):
    a.until(lambda: a.count('devices.command'))
    a.do()
    seen = [a.frame()]
    for _ in range(2):
        a.do('right')
        seen.append(a.frame())
    check(a, 'draws three pages', len(set(seen)) == 3)


JOBS = [('pages', pages, {'weather': CASES['day']}), ('frames', frames, {'weather': CASES['day']}), ('dropped', dropped, {'weather': CASES['day'], 'env': {'EMU_LOSE': '1'}}), ('channel', channel, {'weather': CASES['day']}),
        ('leave-key', lambda a: leave(a, '412'), {'weather': CASES['day']}), ('leave-arrow', lambda a: leave(a, 'finger up 20 18'), {'weather': CASES['day']}),
        ('leave-early', lambda a: leave(a, 'finger up 20 18'), {'deny': {'devices.list': (403, 'x')}}), ('fingers', fingers, {'weather': CASES['day']}), ('leave-next', lambda a: past(a, 'next', 'right', 'swipe 200 150 90 150', 'swipe 200 150 90 150'), {'weather': CASES['day'], 'env': {'EMU_ENTRY': 'page'}}), ('leave-back', lambda a: past(a, 'previous', 'right', 'left', 'swipe 40 150 200 150'), {'weather': CASES['day'], 'env': {'EMU_ENTRY': 'page'}}),
        ('leave-dpad', lambda a: past(a, 'next', 'right', 'right', 'right'), {'weather': CASES['day'], 'env': {'EMU_ENTRY': 'page'}}), ('leave-empty', lambda a: past(a, 'next', 'ok', 'right'), {'env': {'EMU_ENTRY': 'page'}}),
        ('kept', lambda a: kept(a, True), {}), ('kept-old', lambda a: kept(a, False), {}), ('news', news, {'weather': CASES['day']}), ('overtaken', overtaken, {'weather': CASES['day'], 'event_first': True}), ('lost', lost, {'weather': CASES['day'], 'lose': 2}), ('asleep', asleep, {'weather': CASES['day']}), ('refused', refused, {'deny': {'devices.list': (403, 'needs the permission')}}), ('silent', silent, {'silent': True}),
        ('aged-hours', lambda a: aged(a, 4, 5, state(now, off(11, 15), 3, 7, 5, 11, H[2:] + H[:2], 3, 50, 20, 'F', D, 'Cloudy')), {'weather': CASES['old']}),
        ('aged-all', lambda a: aged(a, 0, 5), {'weather': state(now - 480, off(17, 0), 3, 7, 5, 10, H, 3, 50, 20, 'F', D, 'Cloudy')}),
        ('aged-midnight', lambda a: aged(a, 4, 4), {'weather': state(now - 165, off(2, 15), 3, 7, 5, 0, H, 3, 50, 20, 'F', D, 'Cloudy')}),
        ('aged-days', lambda a: aged(a, 0, 3), {'weather': state(now - 2880, off(12, 0), 3, 7, 5, 13, H, 3, 50, 20, 'F', D, 'Cloudy')}),
        ('aged-week', lambda a: aged(a, 0, 0), {'weather': state(now - 10080, off(12, 0), 3, 7, 5, 13, H, 3, 50, 20, 'F', D, 'Cloudy')}),
        ('quiet-event', lambda a: quiet(a, True), {}), ('quiet', lambda a: quiet(a, False), {'lose': 99}), ('names', names, {'weather': CASES['day']}), ('many', many, {}),
        ('two-places', cabin, {'weather': CASES['day'], 'names': [('20', 'My Weather'), ('21', 'Weather Cabin')]}),
        ('impostor-refuse', impostor, {'weather': CASES['day'], 'names': [('5', 'Weather Channel TV'), ('20', 'Weather')], 'other': {'5': 'refuse'}}),
        ('impostor-none', impostor, {'weather': CASES['day'], 'names': [('5', 'Weather Channel TV'), ('20', 'Weather')], 'other': {'5': 'none'}}),
        ('impostor-quiet', impostor, {'weather': CASES['day'], 'names': [('5', 'Weather Channel TV'), ('20', 'Weather')], 'other': {'5': 'quiet'}}),
        ('fetching', fetching, {}), ('renumbered', renumbered, {'weather': CASES['day']})] + \
       [('garbage%d' % k, lambda a, k=k: garbage(a, k), {'weather': CASES['day']}) for k in range(6)] + [('extreme-' + n, lambda a, n=n: extremes(a, n), {'weather': CASES[n]}) for n in CASES]


def run(job):
    a = App(EMU, APP, OUT + '/' + job[0], name=job[0], **job[2])
    try:
        job[1](a)
    except Exception as e:
        check(a, 'runs to the end (%r)' % e, False)
    try:
        text = a.end()
        check(a, 'no memory error, no early end', 'ERROR' not in text and 'runtime error' not in text and ('the app exits' in text if job[0].startswith('leave') else 'the app ended' not in text))
    except Exception as e:
        a.p.kill()
        check(a, 'stops when told (%r)' % e, False)


with ThreadPoolExecutor(12) as ex:
    list(ex.map(run, JOBS))
for n, w, ok in results:
    if not ok or n[:4] not in ('garb', 'extr'):
        print('  %s %s: %s' % ('PASS' if ok else 'FAIL', n, w))
bad = sum(not r[2] for r in results)
print('%d of %d failed' % (bad, len(results)) if bad else 'ALL %d PASSED' % len(results))
sys.exit(1 if bad else 0)
