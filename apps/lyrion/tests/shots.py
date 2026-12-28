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
                   'Sinfonía de los Ángeles y las Estaciones Porteñas 春', 3911, 3725, 'wide', 2, 2, 1234, 5131)] + [player('o%d' % i, 'Player %d with a Very Long Name' % i, i % 3, 'Song %d of Many' % i) for i in range(2, 12)]


CASES = {  # name -> (steps with a picture after each, what the Hub is like)
    'mock': (['', 'right', 'touch 60 230', '158', 'right', 'touch 100 190', 'touch 100 100', '158\n158\ndown\ndown'], {}),
    'queue': (['touch 200 210'], {}),
    'favorite': (['right\nright\nok', 'ok', 'down\ndown\nok'], {}),
    'playing': ([''], {'players': [dict(house()[0], state=PLAYING, shuffle=2)] + house()[1:]}),
    'tiles': (['down', 'right'], {}),
    'wide': ([''], {'pick': 'o3'}),
    'empty': (['', 'right'], {'pick': 'o4'}),
    'off': ([''], {'pick': '', 'want': 'Living Room'}),
    'noplayer': ([''], {'players': [], 'pick': ''}),
    'long': (['', 'right', 'up', 'chdown'], {'players': long_names()}),
    'live': ([''], {'players': [player('o1', 'Living Room', PLAYING, 'We Shall Meet Again', 'Shane Morris', 'Drone Zone 256k MP3', pos=1, tracks=1)]}),
    'denied': ([''], {'refuse': {'now': (403, 'x')}}),
    'notready': ([''], {'refuse': {'now': (400, 'The Hub is not connected to Lyrion')}}),
}


def run(name, keys, attrs):
    a = App(HERE + '/build/hng_emu', HERE + '/build/lyrion-host', os.path.join(OUT, name), **attrs)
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
