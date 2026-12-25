"""tools/import_disc.py cars: the layouts it takes, what it refuses, what it leaves alone (made-up files only).

  python -I tools/tests/test_add_cars.py
"""
import os
import struct
import subprocess
import sys
import tempfile
import zipfile

TOOL = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'import_disc.py')


def viv(text):
    name = b'carp.txt\0'
    off = 16 + 8 + len(name)
    return b'BIGF' + struct.pack('>III', off + len(text), 1, off) + struct.pack('>II', off, len(text)) + name + text


def write(path, data):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    open(path, 'wb').write(data)


def tree(root):
    out = {}
    for dp, dn, fn in os.walk(root):
        for f in fn:
            p = os.path.join(dp, f)
            out[os.path.relpath(p, root).replace(os.sep, '/')] = open(p, 'rb').read()
    return out


def cars(src, game, *more):
    r = subprocess.run([sys.executable, '-I', TOOL, 'cars', src, '--game', game, *more], capture_output=True, text=True)
    return r.returncode, r.stdout + r.stderr


def main():
    with tempfile.TemporaryDirectory() as t:
        n = 0

        def game():
            nonlocal n
            n += 1
            g = os.path.join(t, 'game%d' % n)
            write(g + '/nfs4.exe', b'program')
            write(g + '/Data/Cars/p911/car.viv', viv(b'original'))
            write(g + '/savedata/records.dat', b'records')
            return g, tree(g)

        src = os.path.join(t, 'pack')                 # the game folder's layout, some folders down, and odd files
        write(src + '/All/DATA/CARS/HSV9/Car.viv', viv(b'hsv'))
        write(src + '/All/SaveData/Cars/LSTM/car.viv', viv(b'storm'))
        write(src + '/All/SaveData/Cars/LSTM/Lstm.qfs', b'\x10\xfbpicture')
        write(src + '/All/Data/Cars/p911/car.viv', viv(b'other'))
        write(src + '/All/SaveData/records.dat', b'not a car')
        write(src + '/All/nfs4.exe', b'not a car')
        want = {'Data/Cars/hsv9/car.viv': viv(b'hsv'), 'savedata/cars/lstm/car.viv': viv(b'storm'),
                'savedata/cars/lstm/lstm.qfs': b'\x10\xfbpicture'}
        low = lambda d: {k.lower(): v for k, v in d.items()}

        pack_zip = os.path.join(t, 'pack.zip')
        with zipfile.ZipFile(pack_zip, 'w') as z:
            for k, v in tree(src).items():
                z.writestr(k, v)
        sfx = os.path.join(t, 'setup.exe')            # a self-extractor: a program with a zip behind it
        write(sfx, b'MZ' + bytes(5000) + open(pack_zip, 'rb').read())
        for s in (src, pack_zip, sfx):
            g, before = game()
            rc, out = cars(s, g)
            assert rc == 0 and low(tree(g)) == low({**before, **want}), (s, rc, out)
            assert 'new cars: hsv9, lstm' in out and 'kept the file that was there: data/cars/p911/car.viv' in out, out
            rc, out = cars(s, g)                      # again: nothing changes
            assert rc == 0 and low(tree(g)) == low({**before, **want}) and '0 files added' in out, out
        rc, out = cars(src, g, '--replace')
        assert rc == 0 and tree(g)['Data/Cars/p911/car.viv'] == viv(b'other'), out

        g, before = game()                            # a car folder given itself
        rc, out = cars(src + '/All/SaveData/Cars/LSTM', g)
        assert rc == 0 and len(tree(g)) == len(before) + 2 and 'savedata/cars/lstm/car.viv' in low(tree(g)), out
        one = os.path.join(t, 'loose', 'Fmod')
        write(one + '/car.viv', viv(b'f360'))
        rc, out = cars(os.path.dirname(one), g)       # a folder of car folders
        assert rc == 0 and 'savedata/cars/fmod/car.viv' in low(tree(g)), out

        g, before = game()                            # a cut-off archive is refused, and said
        bad = os.path.join(t, 'bad', 'xxxx')
        write(bad + '/car.viv', viv(b'whole file')[:-3])
        rc, out = cars(bad, g)
        assert rc == 1 and tree(g) == before and 'NOT added' in out, out

        evil = os.path.join(t, 'evil.zip')            # names that point out of the folder stay inside the game
        with zipfile.ZipFile(evil, 'w') as z:
            z.writestr('../../data/cars/../../../out/car.viv', viv(b'x'))
        parent = set(os.listdir(t))
        cars(evil, g)
        assert set(os.listdir(t)) == parent and all(k.lower().startswith(('data/', 'savedata/', 'nfs4.exe')) for k in tree(g))

        junk = os.path.join(t, 'old.exe')             # an installer that is no archive: a message, nothing changed
        write(junk, b'MZ' + bytes(3000))
        g, before = game()
        rc, out = cars(junk, g)
        assert rc == 1 and tree(g) == before and 'cannot read' in out and 'Traceback' not in out, out
        rc, out = cars(src, t)
        assert rc == 1 and 'not a game folder' in out, out
    print('test_add_cars: ok')


if __name__ == '__main__':
    main()
