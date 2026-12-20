"""One unattended race on the PS Vita through vwagent: the menus by key script (pointer steps, keyq.h), the
race by the test autopilot, screenshots on the way, then the game closed and its log fetched.

  python -I tools/vita/race.py PREFIX [--shots 30,60,...] [--secs 200] [--prof] [--keys SCRIPT]

Writes PREFIX1.png.., PREFIX.log. The Vita is shared: agree the turn with the other sessions first; this takes
vwagent's ownership lease as `nfs4` for the run and refuses to start while another title runs.
"""
import argparse
import os
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, 'C:/Projects/VitaWorks/vwagent/host')
import console  # noqa: E402
from vwa import Agent  # noqa: E402

TITLE = console.TITLE_ID
USER = console.DATA + '/USER/'
RACE = ('35:01,50:m0.11/0.413,52:p0.11/0.413,62:m0.50/0.408,64:p0.50/0.408,74:1c,86:m0.55/0.965,88:p0.55/0.965,'
        '95:206+600')


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('prefix')
    ap.add_argument('--shots', default='25,48,60,72,84,120,150,180,210,240')
    ap.add_argument('--secs', type=float, default=250)
    ap.add_argument('--prof', action='store_true')
    ap.add_argument('--keys', default=RACE)
    ap.add_argument('--touch', default='', help='touches: T:X,Y;... (seconds after launch, 960x544 screen)')
    a_ = ap.parse_args()
    a = Agent(console.HOST)
    print(a.ping())
    with a.control('nfs4', 120), a.screen_on_lease():
        others = [t for t in a.running() if t != TITLE]
        if others:
            raise SystemExit('running already, not touched: ' + ', '.join(others))
        a.raw('screen on')
        time.sleep(1.5)
        if a.lock_screen_showing():
            a.unlock()
        for name in ('nfs4.log', 'prof', 'keys.txt'):
            if a.exists(USER + name):
                a.rm(USER + name)
        a.mkdir(console.DATA) if not a.exists(console.DATA) else None
        a.mkdir(USER.rstrip('/')) if not a.exists(USER.rstrip('/')) else None
        a.put(a_.keys.encode(), USER + 'keys.txt')
        if a_.prof:
            a.put(b'', USER + 'prof')
        t0 = time.time()
        try:
            try:
                print(a.launch(TITLE))
            except Exception as e:
                print('launch:', type(e).__name__, e)
            todo = [(float(x), None) for x in a_.shots.split(',') if x]
            for x in a_.touch.split(';'):
                if x:
                    t, xy = x.split(':')
                    todo.append((float(t), [int(v) for v in xy.split(',')]))
            i = -1
            for t, xy in sorted(todo, key=lambda e: e[0]):
                time.sleep(max(0.0, t - (time.time() - t0)))
                if xy:
                    print('touch', xy, a.touch(*xy))
                    continue
                i += 1
                st = a.state()
                if a.crashed(st) == TITLE or st.get('foreground') != TITLE:
                    print('%.0f s: not on screen (%s, crashed %s)' % (time.time() - t0, st.get('foreground'), a.crashed(st)))
                a.screenshot_png('%s%d.png' % (a_.prefix, i + 1))
                if a.crashed(st) == TITLE:
                    break
            else:
                time.sleep(max(0.0, a_.secs - (time.time() - t0)))
        finally:
            try:
                if a.app_status(TITLE) != 'exited':
                    print(a.close(TITLE))
            finally:
                for name in ('prof', 'keys.txt'):
                    if a.exists(USER + name):
                        a.rm(USER + name)
                if a.exists(USER + 'nfs4.log'):
                    open(a_.prefix + '.log', 'wb').write(a.get(USER + 'nfs4.log'))
    print('done, lease released')


if __name__ == '__main__':
    main()
