#!/usr/bin/env python3
"""shots.py <out dir>: the pages of the mock-up and some hard cases, as PPM and PNG (at twice the size), and all of them on one page"""
import os, struct, sys, zlib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from fake_hub import App, PLAYING, house, player  # noqa: E402
from concurrent.futures import ThreadPoolExecutor  # noqa: E402
HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); OUT = os.path.abspath(sys.argv[1]); os.makedirs(OUT, exist_ok=True)


def png(path, w, h, rgb):
    raw = b''.join(b'\0' + rgb[y * w * 3:(y + 1) * w * 3] for y in range(h))
    part = lambda t, d: struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d))
    open(path, 'wb').write(b'\x89PNG\r\n\x1a\n' + part(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)) + part(b'IDAT', zlib.compress(raw, 9)) + part(b'IEND', b''))


def long_names():
    return [player('o1', 'Ανδρέας – Living Room & Kitchen', PLAYING, 'Концерт для фортепиано № 1, op. 23: Allegro non troppo e molto maestoso', 'Пётр Ильич Чайковский, Berliner Philharmoniker',
                   'Sinfonía de los Ángeles y las Estaciones Porteñas 春', 3911, 3725, 'wide', 1, 2)] + [player('o%d' % i, 'Speaker %d with a Very Long Name' % i, i % 3, 'Song %d of Many' % i) for i in range(2, 12)]


CASES = {  # name -> (steps with a picture after each, what the Hub is like)
    'mock': (['', 'right', 'touch 60 230', '158', 'right', 'touch 100 147', 'touch 100 100', 'down\ndown\nok', 'down\nok'], {}),
    'upnext': (['touch 200 210'], {}),
    'artists': (['right\nright\ndown\ndown\ndown\nok', 'ok'], {}),
    'playing': (['', 'down'], {'players': [dict(house()[0], state=PLAYING, shuffle=1)] + house()[1:]}),
    'empty': (['', 'right'], {'pick': 'o4'}),
    'elsewhere': ([''], {'pick': 'o4', 'on': 'Living Room'}),
    'missing': ([''], {'pick': '', 'want': 'Living Room'}),
    'nospeaker': ([''], {'players': [], 'pick': ''}),
    'long': (['', 'right', 'chdown'], {'players': long_names()}),
    'denied': ([''], {'refuse': {'now': (403, 'x')}}),
    **{'why%d' % i: ([''], {'refuse': {'now': (400, x)}}) for i, x in enumerate(("Spotify's daily limit is used up. Next try at 11:04 AM", 'Spotify asks for a break. Next try at 11:04 AM', "Sign in to Spotify first: Connect, in the device's settings",
        "Sign in to Spotify again: Connect, in the device's settings", 'The Hub has asked Spotify enough for today', 'The Hub cannot reach api.spotify.com', 'Asking Spotify'))},
}


def run(name, keys, attrs):
    a = App(HERE + '/build/hng_emu', HERE + '/build/spotify-host', os.path.join(OUT, name), **attrs)
    a.ready()
    for i, k in enumerate(keys):
        a.do(*(k.split('\n') if k else []), wait=.7)
        png('%s/%s-%d.png' % (OUT, name, i + 1), 240, 320, a.frame()[15:])
    return a.end()


if __name__ == '__main__':
    with ThreadPoolExecutor(7) as ex:
        for j in [ex.submit(run, n, *c) for n, c in CASES.items()]:
            j.result()
    shots = [(n, i + 1) for n, c in CASES.items() for i in range(len(c[0]))]
    sheet = ''.join('<div><img src="%s-%d.png">%s %d</div>' % (n, i, n, i) for n, i in shots)
    open(OUT + '/index.html', 'w').write('<style>body{background:#1B1E24;color:#fff;font:14px sans-serif;margin:10px;display:flex;flex-wrap:wrap;gap:10px;width:1510px}div{width:240px}img{display:block}</style>' + sheet)
