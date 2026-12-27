#!/usr/bin/env python3
"""shots.py <out dir>: runs the app in the emulator for several kinds of weather and keeps a picture of every page."""
import os, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from fake_hub import App  # noqa: E402
HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); OUT = os.path.abspath(sys.argv[1]); os.makedirs(OUT, exist_ok=True)
now = int(time.time() // 60); hhmm = lambda h, m: h * 60 + m
def off(h, m):  # the offset that makes the clock show h:m
    o = (hhmm(h, m) - now) % 1440
    return o - 1440 if o > 840 else o
def state(at, o, code, t, f, h0, hours, wind, hum, rain, unit, days, text, place='Home', sr=404, ss=1016):
    return {'device': '20', 'available': True, 'power': 'unknown', 'playing': None, 'app': place, 'title': '%d°%s %s' % (t, unit, text),
            'artist': 'w1 %d %d %d %d %d|%d %s' % (at, o, code, t, f, h0, ' '.join('%d,%d,%d' % x for x in hours)),
            'album': '%d %d %d %s %d %d|%s' % (wind, hum, rain, unit, sr, ss, ' '.join('%d,%d,%d,%d' % x for x in days))}
H = [(2, 65, 10), (2, 67, 10), (3, 69, 20), (51, 70, 40), (63, 68, 70), (95, 66, 80)]
D = [(2, 71, 52, 10), (95, 71, 58, 80), (63, 66, 51, 60), (3, 62, 44, 20), (0, 64, 41, 0), (2, 68, 47, 10)]
CASES = {
 'day': state(now, off(9, 37), 2, 64, 63, 10, H, 8, 58, 10, 'F', D, 'Partly Cloudy'),
 'wetnight': state(now, off(20, 12), 165, 57, 54, 21, [(163, 56, 90), (161, 55, 60), (103, 54, 30), (102, 53, 10), (100, 52, 0), (145, 51, 5)], 14, 93, 90, 'F', D, 'Heavy Rain'),
 'sunset': state(now, off(16, 55), 0, 62, 61, 17, [(100, 60, 0)] * 6, 5, 44, 0, 'F', D, 'Clear Sky'),
 'hot': state(now, off(14, 5), 96, 104, 112, 15, [(95, 104, 100)] * 6, 38, 100, 100, 'F', [(99, 104, 81, 100)] * 6, 'Heavy Freezing Drizzle', 'Saint-Rémy-de-Provence-les-Bains'),
 'cold': state(now, off(0, 1), 175, -18, -29, 1, [(173, -18, 95)] * 6, 112, 88, 95, 'C', [(75, -11, -28, 100), (71, -9, -30, 20), (3, -10, -21, 0), (45, 0, -12, 5), (77, 2, -8, 60), (85, 11, -3, 45)], 'Heavy Snow Showers', 'Ålesund'),
 'old': state(now - 200, off(11, 15), 3, 7, 5, 9, H, 3, 50, 20, 'F', D, 'Cloudy'),
}
def run(name, weather, keys, **attrs):
    a = App(HERE + '/build/hng_emu', HERE + '/build/weather-host', os.path.join(OUT, name), weather, **attrs)
    for i, k in enumerate(keys):
        a.do(*([k] if k else []), wait=1.2)
        open('%s/%s-%d.ppm' % (OUT, name, i + 1), 'wb').write(a.frame())
    a.end()


if __name__ == '__main__':
    from concurrent.futures import ThreadPoolExecutor
    with ThreadPoolExecutor(8) as ex:
        jobs = [ex.submit(run, n, s, [None, 'right', 'right']) for n, s in CASES.items()]
        jobs.append(ex.submit(run, 'nodevice', None, [None], names=[('1', 'BR TV')]))
        jobs.append(ex.submit(run, 'denied', None, [None], deny={'devices.list': (403, 'devices.list needs the permission devices.read')}))
        for j in jobs:
            j.result()
