#!/usr/bin/env python3
"""test_app.py <work dir> [case ...]: builds the app with memory checks and works it in the emulator, as the remote and the Hub would."""
import os, random, subprocess, sys, time
from concurrent.futures import ThreadPoolExecutor
HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.abspath(sys.argv[1])
SDK = os.environ.get('SDK', HERE + '/../../sdk')
COMMON = HERE + '/../common'
os.makedirs(OUT, exist_ok=True)
sys.path.insert(0, HERE + '/tests')
from fake_hub import ALBUMS, App, PARTS, PAUSED, PLAYING, STOPPED, VIOLET, house, near, player  # noqa: E402
APP, EMU = OUT + '/spotify', OUT + '/hng_emu'
subprocess.run(['gcc', '-g', '-O1', '-Wall', '-Wextra', '-Werror', '-fsanitize=address,undefined', '-fno-sanitize-recover=undefined', '-I', SDK, '-I', COMMON, HERE + '/src/spotify.c', COMMON + '/jpeg.c', '-o', APP, '-lm'], check=True)
subprocess.run(['gcc', '-O1', '-I', SDK, COMMON + '/tests/hng_emu.c', '-o', EMU], check=True)
results = []
COVER, CLOCKLESS = (10, 38, 102, 130), (0, 36, 240, 268)
NIGHT = (11, 9, 30)


def check(a, what, ok):
    results.append((a.name, what, bool(ok)))


def acts(a):
    """What the user made happen: everything but the questions that only read"""
    return [(c[1], c[2]) for c in a.calls if c[1] in ('pick', 'set') or c[1] == 'open']


def left(a, t=3):
    return a.until(lambda: a.p.poll() is not None, t)


def playing(a):
    a.ready()
    check(a, 'it starts on Playing', a.tab() == 0)
    check(a, 'the cover is there: its sun and its corner', near(a.px(72, 70), (246, 234, 214), 24) and near(a.px(14, 48), (242, 165, 65), 40))
    check(a, 'in short parts, each asked for once', [c['at'] for c in a.of('cover')] == [180 * i for i in range(PARTS['square'])])
    check(a, 'the bar is a third full', near(a.px(60, 154), VIOLET) and not near(a.px(120, 154), VIOLET))
    one = a.area(*CLOCKLESS)
    a.do(wait=2.5)
    check(a, 'paused, the time stands still', a.area(*CLOCKLESS) == one)
    check(a, 'unchanged, only the sequence number is asked for', len(a.of('now')) >= 2 and a.of('now')[0] == {'seq': -1} and a.of('now')[-1] == {'seq': 7})
    n = len(a.of('now'))
    a.do(wait=4)
    check(a, 'what plays is asked for about every 2 s', 1 <= len(a.of('now')) - n <= 3)
    check(a, 'nothing was made to happen', not acts(a))
    a.change(title='Someone You Loved')
    a.until(lambda: a.area(*CLOCKLESS) != one)
    check(a, 'another title shows by itself', a.area(*CLOCKLESS) != one)
    check(a, 'and the same cover is not fetched again', len(a.of('cover')) == PARTS['square'])
    a.change(img='wide')
    a.until(lambda: len(a.of('cover')) == PARTS['square'] + PARTS['wide'], 12)
    a.do(wait=.6)
    check(a, 'another cover is', a.of('cover')[-1]['key'] == 'wide')
    check(a, 'a wide one is in the middle of its square', not near(a.px(14, 44), (242, 165, 65), 40) and near(a.px(12, 58), (242, 165, 65), 40))


def player_off(a):
    """The activity has just started, its player has not: the player's name, then what it plays"""
    a.until(lambda: a.of('now'))
    a.do(wait=.6)
    one, name = a.area(*CLOCKLESS), a.area(30, 0, 150, 34)
    a.want = 'Office'
    a.seq += 1
    a.until(lambda: a.area(*CLOCKLESS) != one)
    check(a, 'its player is not there yet: that is not "no player"', a.area(*CLOCKLESS) != one and a.area(30, 0, 150, 34) != name)
    wait = a.area(30, 0, 150, 34)
    a.want, a.pick = '', 'o2'
    a.seq += 1
    a.until(lambda: a.of('cover'))
    a.do(wait=.6)
    check(a, 'it comes: what plays there', a.area(30, 0, 150, 34) == wait and a.of('cover'))


def runs(a):
    a.ready()
    a.silent = {'now'}
    a.do(wait=.3)
    one = a.area(8, 146, 60, 164)
    a.do(wait=2.3)
    check(a, 'playing, the time runs between the questions', a.area(8, 146, 60, 164) != one)


def busy_cover(a):
    n = PARTS['busy']
    a.until(lambda: len(a.of('cover')) >= n, 25)
    a.do(wait=1.5)
    at = [c['at'] for c in a.of('cover')]
    check(a, 'a bigger cover comes in more parts, once', at == [180 * i for i in range(n)])
    when = [c[0] for c in a.calls if c[1] == 'cover']
    check(a, 'with a pause after each', min(y - x for x, y in zip(when, when[1:])) >= .39)
    every = [(c[0], c[1]) for c in a.calls]
    check(a, 'for everything the app asks by itself', all(y[0] - x[0] >= .44 for x, y in zip(every, every[1:]) if x[1] == 'cover') and len({k for _, k in every}) == 2)
    check(a, 'and it shows', not near(a.px(24, 72), a.px(56, 72), 2) or not near(a.px(72, 100), a.px(30, 50), 2))


def shown(a):
    return near(a.px(72, 70), (246, 234, 214), 24) and near(a.px(14, 48), (242, 165, 65), 40)


def slow_radio(a):
    """The radio as it was measured on the Hub: the cover comes, nothing is lost and others get their turn"""
    t0 = time.time()
    a.until(lambda: a.of('now'))
    a.do(wait=.5)
    check(a, 'the cover comes', a.until(lambda: a.tab() == 0 and shown(a), 45))
    a.took = time.time() - t0
    check(a, 'no answer is given up', not a.lost)
    check(a, 'the radio is never held for 2 s', a.held() < 2)
    a.do('right')
    check(a, 'the players, all of them', a.until(lambda: len(a.of('players')) > 1 and a.of('players')[-1].get('seq') == a.seq, 30) and a.tab() == 1)
    a.do('touch 200 290', 'touch 100 147')
    check(a, 'a list', a.until(lambda: a.of('page'), 20) and not a.lost)
    a.do('touch 100 100', wait=8)
    check(a, 'and an album in it', a.level == [ALBUMS[1][0]] and not a.lost)
    print('   %s: %d bytes/s, cover shown after %.1f s in %d parts, radio held %.1f s at most, sizes %s' % (a.name, a.rate, a.took, len(a.of('cover')), a.held(), a.sizes))


def action_first(a):
    """What the user does goes before the next part"""
    a.until(lambda: len(a.of('cover')) == 2, 20)
    a.do('touch 40 210', wait=0)
    a.until(lambda: a.of('set'), 8)
    k = [c[1] for c in a.calls]
    check(a, 'shuffle is not kept waiting by the cover', 'set' in k and k[:k.index('set')].count('cover') <= 2)
    check(a, 'and the cover goes on where it was', a.until(lambda: shown(a), 45) and len(a.of('cover')) == PARTS['square'])


def lost_part(a):
    a.until(lambda: len(a.of('cover')) == 2, 9)
    a.silent = {'cover'}
    a.until(lambda: len(a.of('cover')) == 3, 5)
    a.do(wait=1)
    a.silent = set()
    check(a, 'a part that is lost is asked for again, only that one', a.until(lambda: shown(a), 30) and len(a.of('cover')) == PARTS['square'] + 1 and a.of('cover')[2] == a.of('cover')[3])
    check(a, 'and the Hub is not said to be out of reach', a.tab() == 0)


def cover_out(a):
    """Questions for the cover get no answer at all, the others do"""
    a.ready(False)
    a.silent = {'cover'}
    a.do(wait=16)
    check(a, 'two of them: the page stays', len(a.of('cover')) >= 2 and a.tab() == 0)
    check(a, 'what plays is still asked for', len(a.of('now')) >= 3)


def cover_never(a):
    a.until(lambda: len(a.of('cover')) == 4, 45)
    check(a, 'after four tries it is left', len(a.of('cover')) == 4)
    a.do(wait=6)
    check(a, 'for good', len(a.of('cover')) == 4 and a.tab() == 0)
    a.refuse = {}
    a.change(title='Another Track')
    a.do(wait=3)
    check(a, 'the same cover on another track: still', len(a.of('cover')) == 4)
    a.pick = 'o2'
    a.seq += 1
    check(a, 'another player: once more', a.until(lambda: shown(a), 25))


def barred(a):
    """The Hub could not look the app up for a moment, as its versions so far put it"""
    a.ready()
    for r in ((403, 'install the app through the Hub to use plugin.call'), (503, 'the Hub is busy with the remote: try again')):
        a.refuse = {k: r for k in ('now', 'players', 'cover', 'page', 'open', 'set', 'pick')}
        n = len(a.of('now'))
        a.do(wait=9)
        check(a, '%d after it worked: the page stays' % r[0], a.tab() == 0 and near(a.px(72, 70), (246, 234, 214), 24))
        check(a, 'and it asks again every 2 s', 3 <= len(a.of('now')) - n <= 6)
        a.do('touch 40 210')
        check(a, 'an action says so', a.toast() and a.tab() == 0)
        a.refuse = {}
        a.do(wait=6)
        check(a, 'then all goes on', a.tab() == 0 and a.of('now')[-1] == {'seq': a.seq})
    a.refuse = {'now': (403, 'install the app through the Hub to use plugin.call')}
    a.do(wait=20)
    check(a, 'still there after 20 s', a.tab() == 0)
    check(a, 'one that stays is believed', a.until(lambda: a.tab() is None, 20))
    a.refuse = {}
    check(a, 'until it works', a.until(lambda: a.tab() == 0, 8))


def barred_start(a):
    a.until(lambda: a.of('now'))
    a.do(wait=.5)
    ask = a.area(0, 100, 240, 280)
    a.do(wait=1)
    check(a, 'refused at the start: it still asks', a.area(0, 100, 240, 280) == ask)
    a.do(wait=5)
    one = a.area(0, 100, 240, 280)
    a.refuse = {'now': (403, 'plugin.call needs the permission plugin.call')}
    a.do(wait=6)
    two = a.area(0, 100, 240, 280)
    check(a, 'it stays: the two reasons have two texts', len({ask, one, two}) == 3 and a.tab() is None)


def many_players(a):
    a.ready()
    a.do('right')
    a.until(lambda: a.of('players') and a.of('players')[-1].get('seq') == a.seq, 12)
    check(a, 'the players come in parts', [p.get('from', 0) for p in a.of('players')[:3]][0] == 0 and any(p.get('from') for p in a.of('players')))
    check(a, 'one after the other, none twice', (lambda f: f == sorted(set(f)))([p['from'] for p in a.of('players') if 'from' in p]))
    for _ in range(19):
        a.line('down')
        time.sleep(.05)
    a.do('ok', 'ok', wait=1)
    check(a, 'the last of 20 is there', a.of('pick') == [{'id': 'p19'}])


def players_change(a):
    """Another track while the parts come: from the start"""
    a.ready()
    a.lag = .4
    a.do('right', wait=0)
    a.until(lambda: any('from' in p for p in a.of('players')))
    a.players.insert(1, player('p99', 'A New One'))
    a.change('p3', title='Other')
    a.lag = 0
    a.until(lambda: a.of('players')[-1].get('seq') == a.seq, 12)
    a.do('down', 'ok', 'ok', wait=1)
    check(a, 'the list is the new one, whole', a.of('pick') == [{'id': 'p99'}])


def cover_waits(a):
    a.ready()
    a.silent = {'cover'}
    a.change(img='wide')
    a.until(lambda: len(a.of('cover')) == PARTS['square'] + 1)
    a.do(wait=.4)
    check(a, 'while the next cover comes the old one is gone', not near(a.px(72, 70), (246, 234, 214), 40))
    a.silent = set()
    a.until(lambda: len(a.of('cover')) > PARTS['square'] + PARTS['wide'], 25)
    a.do()
    check(a, 'the next cover', near(a.px(12, 58), (242, 165, 65), 40))
    a.change(img='')
    n = len(a.of('now'))
    a.until(lambda: len(a.of('now')) > n + 1)
    a.do()
    check(a, 'music without a cover does not get the last one', not near(a.px(56, 72), (208, 80, 106), 60) and near(a.px(56, 72), a.px(24, 72), 40))


def bad_cover(a):
    a.ready()
    a.do(wait=13 if a.refuse else 5)
    n = len(a.of('cover'))
    a.do(wait=4)
    check(a, 'a cover that is none is not asked for for ever', n == len(a.of('cover')) <= 4)
    check(a, 'and the app lives', a.p.poll() is None and a.tab() == 0)


def tiles(a):
    a.ready()
    a.do('ok')
    check(a, 'OK without a tile does nothing', not acts(a))
    a.do('down', 'ok')
    check(a, 'Down and OK: shuffle on', acts(a) == [('set', {'shuffle': 1})])
    a.do('ok')
    check(a, 'then off', acts(a)[-1] == ('set', {'shuffle': 0}))
    a.do('right', 'ok')
    check(a, 'Right and OK: repeat goes from All to One', acts(a)[-1] == ('set', {'repeat': 2}))
    a.do('ok')
    check(a, 'then Off', acts(a)[-1] == ('set', {'repeat': 0}))
    a.do('ok')
    check(a, 'then All', acts(a)[-1] == ('set', {'repeat': 1}))
    a.do('up', 'right')
    check(a, 'Up leaves the tiles: Right is the next tab', a.tab() == 1)
    a.do('left', 'touch 40 210')
    check(a, 'a tap on Shuffle', acts(a)[-1] == ('set', {'shuffle': 1}))
    n = len(acts(a))
    a.do('touch 60 90', 'touch 120 155')
    check(a, 'a tap on the cover or the bar does nothing', len(acts(a)) == n)


def up_next(a):
    a.ready()
    a.do('down', 'right', 'right', 'right', 'ok', wait=.8)
    check(a, 'the last tile opens what is up next', acts(a) == [('open', {'h': 'queue', 'player': 'o1', 'at': 0, 'n': 6})])
    check(a, 'on the Playing tab, from the top', a.tab() == 0 and a.sel() == 0)
    a.do('ok', 'touch 100 100', wait=.8)
    check(a, 'it is only to look at', len(acts(a)) == 1 and not a.played)
    a.do('chdown', wait=1)
    check(a, 'and goes on below', a.sel() == 4 and a.of('page'))
    a.do('158')
    check(a, 'Back is what plays, not out of the app', a.p.poll() is None and a.tab() == 0 and a.until(lambda: a.sel() is None))
    a.do('touch 200 210', wait=.8)
    a.do('swipe 200 100 60 100')
    check(a, 'a swipe to the side leaves it', a.tab() == 1)
    a.do('left', wait=.8)
    check(a, 'and Playing is what plays again', shown(a))
    a.do('touch 200 210', wait=.8)
    a.do('touch 40 290', wait=.8)
    check(a, 'a tap on its own tab closes it too', shown(a))
    a.do('touch 200 290')
    check(a, 'Browse is its menu', a.sel() == 0)


def silent(a):
    """Nothing plays on this speaker"""
    a.ready(False)
    a.do('touch 200 210', 'touch 40 210', 'touch 120 210')
    check(a, 'nothing to shuffle, to repeat or to look at', not acts(a) and a.tab() == 0)


def elsewhere(a):
    a.ready(False)
    one = a.area(112, 60, 236, 130)
    a.on = 'Office'
    a.seq += 1
    a.until(lambda: a.area(112, 60, 236, 130) != one)
    two = a.area(112, 60, 236, 130)
    check(a, 'the music is on another speaker: it says so', two != one)
    a.on = ''
    a.change(title='Sorrow', state=PLAYING, len=99, at=3)
    a.until(lambda: a.area(112, 60, 236, 130) != two)
    check(a, 'and no more when it has come', a.area(112, 60, 236, 130) not in (one, two))


def asking(a):
    """The first question may take Spotify longer than the Hub waits"""
    a.do(wait=3)
    check(a, 'it goes on asking, soon', len(a.of('now')) >= 4 and a.tab() is None)
    a.refuse = {}
    check(a, 'and shows what plays', a.until(lambda: a.tab() == 0, 2))


def menu(a):
    a.ready()
    a.do('touch 200 290', 'down', 'down', 'down', 'down', 'down', 'down')
    check(a, 'Top Songs, the sixth, scrolls in and is the last', a.sel() == 4)
    a.do('ok')
    check(a, 'OK opens it', acts(a)[-1][1]['h'] == 'top')
    a.do('158')
    check(a, 'Back is on it', a.sel() == 4)
    a.do('touch 100 50')
    check(a, 'a tap picks the row that is there', acts(a)[-1][1]['h'] == 'liked')
    a.do('158', 'swipe 100 60 100 160')
    a.do('touch 100 50')
    check(a, 'a finger down scrolls back', acts(a)[-1][1]['h'] == 'playlists')


def song(a):
    a.ready()
    a.do('touch 200 290', 'touch 100 100')
    a.do('touch 100 100')
    check(a, 'a song opens its page first, its name goes along', not a.played and a.level == ['FIP "Paris"'] and a.sel(62) == 0 and acts(a)[-1][1]['t'] == 'FIP "Paris"')
    a.do('ok')
    check(a, 'Play Now, and Playing comes', a.played == ['Play Now'] and a.tab() == 0 and a.toast())


def refused_set(a):
    a.ready()
    one = a.area(*CLOCKLESS)
    a.do('touch 40 210', wait=.3)
    check(a, 'refused: it says why', a.toast())
    a.until(lambda: a.area(*CLOCKLESS) == one)
    check(a, 'and shows what is really set', a.area(*CLOCKLESS) == one)


def players(a):
    a.ready()
    a.do('right')
    check(a, 'Right: Speakers, the chosen one has the frame', a.tab() == 1 and a.sel() == 0)
    a.do('down', 'down', 'down')
    check(a, 'Down', a.sel() == 3)
    a.do('ok')
    check(a, 'OK opens the player and does nothing', a.sel() == 0 and not acts(a))
    a.do('down', 'touch 100 100')
    check(a, 'there is one thing to do there', a.sel() == 0 and not acts(a))
    a.do('ok')
    check(a, 'Control This Speaker', acts(a) == [('pick', {'id': 'o4'})])
    check(a, 'then Playing shows it, empty', a.tab() == 0 and a.pick == 'o4')
    a.do('right')
    check(a, 'back on Speakers the frame is on the chosen one', a.sel() == 0)
    a.do('touch 100 235', 'touch 100 50')
    check(a, 'by touch too', acts(a)[-1] == ('pick', {'id': 'o5'}) and not a.played)


def player_order(a):
    a.ready()
    a.do('right', 'down', 'down')
    a.players.insert(1, player('o9', 'Bathroom'))
    a.change('o3', title='Money')
    a.until(lambda: a.sel() == 3, 5)
    check(a, 'the frame stays on its player when another one comes', a.sel() == 3)
    a.do('chdown')
    check(a, 'Channel down: a page', a.sel() == 4)
    a.do('chup', 'chup')
    check(a, 'Channel up: the top', a.sel() == 0)
    n = len(a.of('players'))
    a.do('left', wait=3.5)
    check(a, 'on another tab the players are not asked for', len(a.of('players')) == n)


def browse(a):
    a.ready()
    a.do('right', 'right')
    check(a, 'Browse: a menu, without a question', a.tab() == 2 and a.sel() == 0 and not acts(a))
    a.do('up')
    check(a, 'Up stops at the first', a.sel() == 0)
    a.do('down', 'down', 'ok')
    check(a, 'Albums from the top', acts(a) == [('open', {'h': 'albums', 'player': 'o1', 'at': 0, 'n': 6})])
    a.do('down', 'ok')
    check(a, 'an album', acts(a)[-1] == ('open', {'h': 'albums', 'player': 'o1', 'at': 0, 'n': 6, 'key': '0:1', 't': 'Kind of Blue', 'row': 1}))
    check(a, 'its actions, below the player they are for', a.sel(62) == 0)
    a.do('down', 'down', 'ok')
    check(a, 'its songs', a.level == ['Kind of Blue', 'Songs'] and a.sel() == 0)
    a.do('158')
    check(a, 'Back is a level up, on the row that was picked', acts(a)[-1][1].get('back') == 1 and a.sel(62) == 2 and a.level == ['Kind of Blue'])
    a.do('412')
    check(a, 'the Elite\'s Back too: on the album that was picked', a.level == [] and a.sel() == 1)
    a.do('touch 20 18')
    check(a, 'the arrow: the menu, on Albums', a.tab() == 2 and a.sel() == 2 and a.p.poll() is None)
    check(a, 'nothing played', not a.played)
    a.do('158', wait=0)
    check(a, 'and Back leaves the app', left(a))


def play(a):
    a.ready()
    a.do('touch 200 290', 'touch 100 147', 'touch 100 100')
    check(a, 'taps down to the actions', a.sel(62) == 0 and not a.played)
    a.do('touch 100 80')
    check(a, 'Play Now, once', a.played == ['Play Now'])
    check(a, 'then Playing, with a note', a.tab() == 0 and a.toast())
    a.do('touch 200 290')
    check(a, 'Browse is still on the album', a.level == [] and a.sel() == 1)
    a.do('ok', 'touch 100 135')
    check(a, 'Shuffle, by a finger on its lower half', a.played == ['Play Now', 'Shuffle'])
    check(a, 'then Playing too', a.tab() == 0 and a.toast())
    a.do('touch 200 290', 'ok')
    a.do('down', 'down', 'ok')
    a.do('ok')
    a.do('down', 'ok')
    check(a, 'Add to Queue stays in the list', a.played[2:] == ['Add to Queue'] and a.tab() == 2 and a.toast() and a.level == ['Kind of Blue', 'Songs'])
    a.do('touch 200 290')
    check(a, 'a tap on the tab: its menu', a.sel() == 2)


def play_error(a):
    a.ready()
    a.do('touch 200 290', 'touch 100 147', 'touch 100 100')
    a.refuse['open'] = (400, 'Spotify refuses: it does not say why')
    a.do('touch 100 80')
    check(a, 'the reason, and the actions stay', a.toast() and a.tab() == 2 and a.sel(62) == 0 and not a.played)


def lists_forgotten(a):
    """The plugin was started again: it has no list open any more"""
    a.ready()
    a.do('touch 200 290', 'touch 100 147')
    a.lists_of = None
    a.do('ok')
    check(a, 'the menu, with the reason', a.toast() and a.sel() == 2 and a.tab() == 2)
    a.do('ok')
    check(a, 'and the list opens again', a.lists_of == ('albums', 'o1') and a.sel() == 0)


def play_silent(a):
    a.ready()
    a.do('touch 200 290', 'touch 100 147', 'touch 100 100')
    a.silent = {'open'}
    n = len(a.of('open'))
    a.do('touch 100 80', 'touch 100 80', 'ok', 'ok', wait=7.5)
    check(a, 'without an answer an action is not sent again', len(a.of('open')) == n + 1)
    check(a, 'the app goes on', a.p.poll() is None and a.tab() == 2)


def slow_down(a):
    a.ready()
    a.do('touch 200 290', 'touch 100 147', 'touch 100 100')
    a.refuse['open'] = (429, 'too many calls')
    n = len(a.of('open'))
    a.do('touch 100 80', wait=.3)
    check(a, 'the Hub says slow down: nothing reached the plugin', len(a.of('open')) == n + 1 and not a.played)
    del a.refuse['open']
    a.do(wait=1.5)
    check(a, 'so it is asked again, once', a.played == ['Play Now'])


def headers(a):
    a.ready()
    a.do('touch 200 290', 'down', 'down', 'down', 'down', 'down', 'ok')
    check(a, 'a song that is gone cannot be picked: the frame is below it', a.sel() == 1)
    n = len(acts(a))
    a.do('up', 'ok', 'touch 100 50')
    check(a, 'nor with OK or a finger', len(acts(a)) == n)
    a.do('158', 'touch 100 147', 'touch 100 100')
    check(a, 'a list without anything to pick is no trap', a.level == ['Nobody'] and a.h == 'artists' and a.p.poll() is None)
    a.do('158')
    check(a, 'and Back is on the row before', a.sel() == 1 and a.level == [])


def empty_list(a):
    a.ready()
    a.do('touch 200 290', 'touch 100 235')
    check(a, 'an empty list', a.sel() is None and a.tab() == 2)
    a.do('ok', 'down', 'chdown', 'swipe 100 200 100 60')
    check(a, 'nothing to pick in it', len(acts(a)) == 1 and a.p.poll() is None)
    a.do('158')
    check(a, 'and back', a.sel() == 4)


def long_list(a):
    a.ready()
    a.do('touch 200 290', 'touch 100 147')
    a.do(wait=.8)
    a.do('chdown', wait=.9)
    check(a, 'the rows after those on the screen come already', a.sel() == 4 and [p['at'] for p in a.of('page')][-1] == 10)
    for _ in range(7):
        a.do('chdown', wait=.9)
    a.do(wait=1.5)
    check(a, 'eight pages on', a.sel() == 4)
    at = [p['at'] for p in a.of('page')]
    check(a, 'what comes next is fetched before it shows', max(at) >= 40)
    if max(at) < 41:
        print('   long_list', at)
    check(a, 'no row is fetched twice', at == sorted(set(at)) and len(at) <= 16)
    a.do('ok')
    check(a, 'the right album opens', a.level == [ALBUMS[40][0]])
    a.do('158')
    a.do(wait=1)
    check(a, 'Back: the same row again', a.level == [] and a.of('open')[-1]['at'] == 38)
    a.do('ok')
    check(a, 'and it is the one', a.level == [ALBUMS[40][0]])
    a.do('158')
    a.do('swipe 100 230 100 46')
    a.do(wait=1)
    a.do('ok')
    check(a, 'a finger up of 4 rows: 4 rows on', a.level == [ALBUMS[44][0]])
    a.do('158')
    a.do('swipe 100 46 100 240')
    a.do(wait=1)
    a.do('touch 100 50')
    check(a, 'a finger down: 4 rows back, the top one', a.level and a.level[0] == ALBUMS[36][0])
    check(a, 'the Hub never had to slow it down', a.slowed == 0)


def far(a):
    """Past what is kept, and back"""
    a.ready()
    a.do('touch 200 290', 'touch 100 147')
    for _ in range(125):
        a.line('chdown')
        time.sleep(.02)
    a.do(wait=2)
    a.do('ok')
    check(a, 'the last album of 600', a.level == ['Album 600'])
    a.do('158')
    for _ in range(125):
        a.line('chup')
        time.sleep(.02)
    a.do(wait=2)
    a.do('ok')
    check(a, 'and the first', a.level == ['Brothers in Arms'])
    check(a, 'pages that flew by are not asked for, and the Hub never has to slow it down', len(a.of('page')) < 60 and a.slowed == 0)


def list_changed(a):
    a.ready()
    a.do('touch 200 290', 'touch 100 147')
    a.pick = 'o2'
    a.do('ok')
    check(a, 'another player was chosen meanwhile: nothing opens for the wrong one', a.level == [] and a.toast() and a.sel() == 2)


def hub_gone(a):
    a.ready()
    a.silent = {'now', 'players', 'cover', 'open', 'page', 'set', 'pick'}
    a.do(wait=17)
    check(a, 'the Hub is silent: it says so', a.tab() is None)
    n = len(a.calls)
    a.do(wait=5)
    check(a, 'and it asks seldom', len(a.calls) - n <= 1)
    a.silent = set()
    check(a, 'until it answers', a.until(lambda: a.tab() == 0, 12))


def reasons(a):
    a.until(lambda: a.of('now'))
    seen, heads = {a.frame()}, []
    a.do(wait=.6)
    seen.add(a.area(0, 100, 240, 280))
    a.until(lambda: len(a.of('now')) > 3, 9)
    a.do(wait=.3)
    seen.add(a.area(0, 100, 240, 280))
    for r in ((404, 'no service'), (503, 'plugin not running'), (504, 'no answer'), (400, 'The Hub cannot reach api.spotify.com'), (400, "Spotify's limit is used up. Next try at 11:04 AM"), (400, 'Spotify asks for a break. Next try at 11:04 AM'),
              (400, 'Sign in to Spotify first: Connect, in the device\'s settings'), (400, 'Sign in to Spotify again: Connect, in the device\'s settings'), (400, 'The Hub has asked Spotify enough for today'),
              (403, 'the plugin spotify takes no questions from apps')):
        a.refuse['now'] = r
        n = len(a.of('now'))
        a.until(lambda: len(a.of('now')) > n, 7)
        a.do(wait=.4)
        seen.add(a.area(0, 100, 240, 280))
        heads.append(a.area(0, 150, 240, 176))
    check(a, 'every reason has its text', len(seen) == 13)
    check(a, 'and its heading; only the two waits have the same one', len(set(heads[3:9])) == 5 and heads[4] == heads[5])
    a.do('down', 'ok', 'touch 40 210', 'touch 100 50')
    check(a, 'nothing can be picked', not acts(a) and a.p.poll() is None)
    a.refuse = {}
    check(a, 'when it works again the app goes on by itself', a.until(lambda: a.tab() == 0, 8))


def leave(a, how):
    a.ready()
    a.do('touch 120 150', 'up')
    check(a, 'other touches and keys stay in the app', a.p.poll() is None)
    a.do(how, wait=0)
    check(a, '%s leaves the app' % how, left(a))


def ends(a, page):
    a.ready()
    a.do('left')
    if not page:
        check(a, 'from the Apps list Left stops at the first tab', a.p.poll() is None and a.tab() == 0)
        a.do('swipe 200 100 60 100', 'swipe 200 100 60 104', 'swipe 200 100 60 100')
        check(a, 'a swipe goes on, to the last tab', a.tab() == 2 and a.p.poll() is None)
        a.do('swipe 60 100 200 100')
        check(a, 'and back', a.tab() == 1)
        a.do('swipe 100 100 110 104')
        check(a, 'a slip of the finger is a tap', a.sel() == 0 and a.tab() == 1)
    else:
        check(a, 'as a page of the remote, Left on the first tab goes to the page before', left(a))
        a.err.seek(0)
        check(a, 'to the previous page', 'to the previous page' in a.err.read())


def ends_next(a):
    a.ready()
    a.do('right', 'right', 'swipe 200 100 60 100', wait=0)
    check(a, 'past the last tab', left(a))
    a.err.seek(0)
    check(a, 'to the next page', 'to the next page' in a.err.read())


def old_touch(a):
    """Older remote software: only where the finger left the screen"""
    a.ready()
    a.do('finger up 120 290')
    check(a, 'a tap on a tab', a.tab() == 1)
    a.do('finger up 100 235', 'finger up 100 50')
    check(a, 'on rows it can be the end of a swipe: nothing is picked', not acts(a) and a.sel() == 0)
    a.do('finger up 30 290', 'finger up 40 210')
    check(a, 'nor a tile', a.tab() == 0 and not acts(a))
    a.do('finger up 20 18', wait=0)
    check(a, 'the arrow leaves', left(a))


def frames(a):
    a.ready()
    one = a.area(*CLOCKLESS)
    for k in range(15):
        a.do('right', 'right', 'left', 'left', wait=.03 * (k % 4))
    a.do(wait=2)
    check(a, 'hurried keys never freeze the pages', a.area(*CLOCKLESS) == one and a.tab() == 0)


def dropped(a):
    a.ready()
    a.do(wait=2)
    for k in range(4):
        a.do('right', wait=2)
        two = a.tab()
        a.do('left', wait=2)
        check(a, 'a frame that is lost does not stop the app (%d)' % k, (two, a.tab()) == (1, 0))


def sleeps(a):
    a.ready()
    a.do('pause', wait=1)
    a.change(title='While It Slept')
    n = len(a.calls)
    a.do(wait=2)
    check(a, 'the screen is off: no questions', len(a.calls) == n)
    one = a.area(*CLOCKLESS)
    a.do('resume', wait=1)
    check(a, 'on again: it asks at once', len(a.calls) > n and a.area(*CLOCKLESS) != one)


def sleeps_asking(a):
    """The answer to an action comes while the app stands still"""
    a.ready()
    a.do('touch 200 290', 'touch 100 147', 'touch 100 100')
    a.lag = 1
    a.do('touch 100 80', wait=.2)
    a.do('pause', wait=1.5)
    a.lag = 0
    a.do('resume', wait=1.5)
    check(a, 'the action is not done twice', a.played == ['Play Now'])
    a.do('touch 40 290')
    a.do('touch 40 210')
    check(a, 'and the app takes the next one', acts(a)[-1] == ('set', {'shuffle': 1}))


def albums_menu(a):
    """To the menu of lists with Albums in the frame; what that looks like"""
    a.ready()
    a.do('touch 200 290', 'touch 100 147', '158')
    return a.area(0, 36, 240, 240)


def opens_again(a, menu):
    check(a, 'the menu of lists is there again', a.until(lambda: a.area(0, 36, 240, 240) == menu, 3))
    n = len(acts(a))
    a.do('ok', wait=1)
    check(a, 'and the list opens at the first try', len(acts(a)) == n + 1 and a.level == [] and a.area(0, 36, 240, 240) != menu and not a.toast())


def sleeps_opening(a):
    """The screen goes off while the first page of a list is on its way"""
    menu = albums_menu(a)
    a.lag = 1
    a.do('ok', wait=.2)
    a.do('pause', wait=1.5)
    a.lag = 0
    a.do('resume')
    check(a, 'it says that no answer came', a.toast())
    a.do(wait=3)
    opens_again(a, menu)


def went_on(a, lose):
    """The plugin opened an album and is a level on, but the app did not hear of it"""
    menu = albums_menu(a)
    a.do('ok', wait=1)
    n = len(a.of('page'))
    lose()
    check(a, 'the plugin is a level on', a.level == [ALBUMS[1][0]] and not a.played)
    check(a, 'the app says why', a.toast())
    a.do(wait=3)
    check(a, 'no rows of the other level come into the old list', len(a.of('page')) == n)
    opens_again(a, menu)


def open_lost(a):
    def lose():
        a.deaf = {'open'}
        n = len(a.of('open'))
        a.do('touch 100 100')
        a.until(a.toast, 12)
        check(a, 'it is asked once', len(a.of('open')) == n + 1)
        a.deaf = set()
    went_on(a, lose)


def open_lost_asleep(a):
    def lose():
        a.lag = 1
        a.do('touch 100 100', wait=.2)
        a.do('pause', wait=1.5)
        a.lag = 0
        a.do('resume')
    went_on(a, lose)


def open_too_late(a, code, why):
    def lose():
        a.late = {'open': (code, why)}
        a.do('touch 100 100')
        a.late = {}
    went_on(a, lose)


def open_busy(a):
    """The Hub did not pass it on: the list stays where it is"""
    menu = albums_menu(a)
    a.do('ok', wait=1)
    a.refuse['open'] = (503, 'the Hub is busy with the remote: try again')
    a.do('touch 100 100')
    check(a, 'it says so', a.toast())
    del a.refuse['open']
    a.do(wait=3)
    check(a, 'the list is still there', a.area(0, 36, 240, 240) != menu)
    a.do('touch 100 100', wait=1)
    check(a, 'and the album opens now', a.level == [ALBUMS[1][0]] and a.sel(62) == 0)


def clock_left(a):
    """Where the clock begins, from the left"""
    f, y0, y1 = a.frame(), 10, 26
    return next((x for x in range(150, 236) if any(sum(a.px(x, y, f)) > 330 for y in range(y0, y1))), None)


def clock_24(a):
    a.ready()
    b = App(EMU, APP, a.dir + '_en')
    try:
        b.ready()
        here, there = clock_left(a), clock_left(b)
    finally:
        b.end()
    check(a, 'in another language 16:31 has no PM, and is shorter', here and there and here > there + 10)
    a.clock = 5 * 60
    a.change(title='After Midnight')
    a.do(wait=3)
    check(a, 'five past midnight is 0:05, shorter still', clock_left(a) > here)


def clock_en(a):
    a.ready()
    b = App(EMU, APP, a.dir + '_de', env={'HNG_LANG': 'de'})
    try:
        b.ready()
        here, there = clock_left(a), clock_left(b)
    finally:
        b.end()
    check(a, 'English of a country has the PM too', here and there and there > here + 10)


def logo(a):
    """Spotify's logo is on every page: in the title bar, on Playing at the time"""
    def white(x0, x1, y0, f):
        return sum(min(a.px(x, y, f)) > 240 for y in range(y0, y0 + 21) for x in range(x0, x1))

    def bar():
        f = a.frame()
        clock = next(x for x in range(162, 236) if any(sum(a.px(x, y, f)) > 330 for y in range(10, 26)))
        return 150 < white(clock - 33, clock - 11, 7, f) < 240 and not white(clock - 9, clock, 7, f)
    a.ready()
    check(a, 'Playing has it at the time only', not bar() and white(207, 228, 144, a.frame()) > 150)
    for what, keys in (('Speakers', ['right']), ('a speaker', ['touch 60 230']), ('Browse', ['158', 'right']), ('a list', ['touch 100 147']), ('an album', ['touch 100 100']), ('Queue', ['touch 40 290', 'touch 200 210'])):
        a.do(*keys, wait=.7)
        check(a, what + ' has it before the clock', bar())


def too_old(a):
    a.until(lambda: a.of('now'))
    a.do(wait=.6)
    ask, n = a.area(0, 100, 240, 280), len(a.of('now'))
    a.refuse, a.silent = {'now': (403, 'the plugin spotify takes no questions from apps')}, set()
    a.until(lambda: len(a.of('now')) > n, 12)
    a.do(wait=.6)
    check(a, 'a plugin that takes no questions is told at its first refusal', len(a.of('now')) == n + 1 and a.area(0, 100, 240, 280) != ask and a.tab() is None)


def monkey(a):
    a.ready()
    rnd = random.Random(5)
    for _ in range(420):
        k = rnd.choice(['up', 'down', 'down', 'left', 'right', 'ok', 'ok', 'chup', 'chdown', 'touch', 'touch', 'swipe', 'other', 'pick', 'refuse', 'late'])
        if k == 'touch':
            a.line('touch %d %d' % (rnd.randrange(57, 240), rnd.randrange(320)))
        elif k == 'swipe':
            a.line('swipe %d %d %d %d' % tuple(rnd.randrange(m) for m in (240, 320, 240, 320)))
        elif k == 'other':
            a.change(title=rnd.choice(['', '\u6625', 'x' * 72, 'A "quoted" \\ one']), state=rnd.randrange(3), len=rnd.choice([-1, 0, 5, 99999]), img=rnd.choice(['', 'square', 'wide', 'busy', 'no']), at=rnd.choice([-1, 0, 7]))
        elif k == 'pick':
            a.pick = rnd.choice(['o1', 'o2', 'o3', 'o4', 'o5'])
            a.seq += 1
        elif k == 'refuse':
            a.refuse = {rnd.choice(['open', 'page', 'players', 'set', 'cover']): (rnd.choice([400, 429, 504]), 'So it is')} if rnd.random() < .5 else {}
        elif k == 'late':
            a.lag = rnd.choice([0, 0, .1, .4])
        else:
            a.line(k)
        time.sleep(rnd.choice([.005, .02, .06]))
    a.refuse, a.lag = {}, 0
    a.do('touch 40 290', wait=3)
    check(a, 'hurried, late and refused: it still works', a.until(lambda: a.tab() == 0, 9) and a.p.poll() is None)


LIVE = [dict(house()[0], state=PLAYING)] + house()[1:]
one = lambda **f: [dict(house()[0], **f)]
HOUSE20 = [player('p%d' % i, 'Player %02d' % i, PLAYING, 'A Title That Is Rather Long %d' % i) for i in range(20)]
CASES = {
    'slow_200': (slow_radio, {'rate': 200}), 'slow_450': (slow_radio, {'rate': 450}), 'action_first': (action_first, {'rate': 450}), 'lost_part': (lost_part, {}),
    'cover_out': (cover_out, {'silent': {'cover'}}), 'cover_never': (cover_never, {'refuse': {'cover': (504, 'x')}}), 'barred': (barred, {}), 'barred_start': (barred_start, {'refuse': {'now': (403, 'install the app through the Hub to use plugin.call')}}),
    'many_players': (many_players, {'players': HOUSE20, 'pick': 'p0'}), 'players_change': (players_change, {'players': HOUSE20, 'pick': 'p0'}),
    'playing': (playing, {}), 'player_off': (player_off, {'pick': 'none'}), 'runs': (runs, {'players': LIVE}), 'busy_cover': (busy_cover, {'players': one(img='busy'), 'lag': .05}), 'cover_waits': (cover_waits, {}), 'bad_cover': (bad_cover, {'players': one(img='no')}),
    'refused_cover': (bad_cover, {'refuse': {'cover': (400, 'Spotify has no such picture')}}),
    'tiles': (tiles, {}), 'refused_set': (refused_set, {'refuse': {'set': (400, 'x')}}), 'players': (players, {}), 'player_order': (player_order, {}),
    'up_next': (up_next, {}), 'silent': (silent, {'pick': 'o4'}), 'elsewhere': (elsewhere, {'pick': 'o4'}), 'asking': (asking, {'refuse': {'now': (400, 'Asking Spotify')}}), 'menu': (menu, {}), 'song': (song, {}), 'lists_forgotten': (lists_forgotten, {}),
    'browse': (browse, {}), 'play': (play, {}), 'play_error': (play_error, {}), 'play_silent': (play_silent, {}),
    'slow_down': (slow_down, {}), 'headers': (headers, {}), 'empty_list': (empty_list, {}), 'long_list': (long_list, {}), 'far': (far, {}), 'list_changed': (list_changed, {}),
    'hub_gone': (hub_gone, {}), 'reasons': (reasons, {'refuse': {'now': (403, 'x')}}), 'back': (lambda a: leave(a, '158'), {}), 'elite_back': (lambda a: leave(a, '412'), {}),
    'arrow': (lambda a: leave(a, 'touch 20 18'), {}), 'ends': (lambda a: ends(a, False), {}), 'ends_page': (lambda a: ends(a, True), {'env': {'EMU_ENTRY': 'page'}}),
    'ends_next': (ends_next, {'env': {'EMU_ENTRY': 'page'}}), 'old_touch': (old_touch, {}), 'frames': (frames, {}), 'dropped': (dropped, {'env': {'EMU_LOSE': '1'}}),
    'sleeps': (sleeps, {}), 'sleeps_asking': (sleeps_asking, {}), 'sleeps_opening': (sleeps_opening, {}), 'open_lost': (open_lost, {}), 'open_lost_asleep': (open_lost_asleep, {}),
    'open_slow': (lambda a: open_too_late(a, 400, 'Spotify is slow: try again'), {}), 'open_no_reply': (lambda a: open_too_late(a, 504, 'no reply from the plugin'), {}), 'open_busy': (open_busy, {}),
    'clock_24': (clock_24, {'env': {'HNG_LANG': 'de'}}), 'clock_en': (clock_en, {'env': {'HNG_LANG': 'en_US'}}), 'logo': (logo, {}), 'too_old': (too_old, {'silent': {'now'}}), 'monkey': (monkey, {}),
}


def run(name):
    fn, attrs = CASES[name]
    a = App(EMU, APP, OUT + '/' + name, **attrs)
    a.name = name
    try:
        fn(a)
    except Exception as e:  # noqa: BLE001
        results.append((name, 'the test itself: %r' % e, False))
    err = a.end()
    well = not any(w in err for w in ('ERROR', 'runtime error', 'no message for', 'signal'))
    check(a, 'no memory error, always a heartbeat', well)
    if not well:
        print(name, err[-1500:])


names = sys.argv[2:] or list(CASES)
with ThreadPoolExecutor(int(os.environ.get('JOBS') or min(12, 2 * len(os.sched_getaffinity(0))))) as ex:
    list(ex.map(run, names))
bad = [r for r in results if not r[2]]
for n, what, ok in results:
    if not ok or os.environ.get('V'):
        print('%s %s: %s' % ('PASS' if ok else 'FAIL', n, what))
print('%d of %d checks passed' % (len(results) - len(bad), len(results)))
sys.exit(bool(bad))
