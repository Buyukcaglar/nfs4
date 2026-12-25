"""Imports a Need for Speed: High Stakes / Road Challenge PC disc (any release) as game data for the port.

usage:
  python -I tools/import_disc.py import <src>... [--name SHORT] [--language LANG] [--keep-image] [--replace]
                                        [--patch PATCH] [--out DIR]
  python -I tools/import_disc.py compare <game folder> [--ref DIR]       (default ref: _work/game)
  python -I tools/import_disc.py cars <src>... --game <game folder> [--replace]
  python -I tools/import_disc.py language <game folder> <english|british|german|french|spanish|italian|swedish>

<src> is a .7z holding a BIN/CUE (or an ISO), a .cue, a .bin, a CloneCD .ccd or .img, an .iso, or a folder
(every .7z/.cue/.ccd/.iso in it). Each source gets its own new folder _work/editions/<short name>/ (from the
release name, e.g. "usa_en-es_oem"; --name overrides it):
  raw/          what the .7z held (removed after a good import unless --keep-image)
  disc/         every file of the disc's ISO9660 filesystem (Joliet names when present), lower case
  game/         the playable folder: the disc's data + savedata with the Modern Patch's files on top, and
                nfs4.ini with Language=<--language, default english>
  edition.json  what the disc is: source, track mode, volume, languages (text, speech), files

cars puts add-on cars into a game folder that is there already. <src> is an archive (.7z, .zip, .rar as far as
the unpacker reads it) or a folder: either laid out as the game folder (Data/..., SaveData/Cars/...), at any
depth, or single car folders, each with its car.viv. EA's old .exe installers are tried as archives, never run;
not every kind can be read. Files of the game itself are kept (--replace overwrites them). The game finds the
cars by itself at its next start.

The data is read, never run: nothing from the disc or the archive is executed, the archive is only unpacked
into the edition's own empty folder, and every name taken from the disc is checked before it becomes a path.
The game program on every disc (nfshs.exe, nfshs.icd) is copy-protected; it is neither used nor unlocked. The
program comes from the Modern Patch, which holds a complete nfs4.exe (version 4.50 of the game).
--patch PATCH   the Modern Patch v0.1.0: its .7z archive or the folder it unpacks to (default _work/patch)
--out DIR       put the edition folders in DIR instead of _work/editions

Never commit or share _work (EA's data).
"""
import argparse
import datetime
import hashlib
import json
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import zipfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
WORK = os.path.join(ROOT, '_work')
EDITIONS = os.path.join(WORK, 'editions')
PATCH = os.path.join(WORK, 'patch')            # the Modern Patch v0.1.0, unpacked
REF_GAME = os.path.join(WORK, 'game')
SEVENZIP = r'C:\Program Files\7-Zip\7z.exe'
SYNC = b'\x00' + b'\xff' * 10 + b'\x00'
LANGS = ('english', 'british', 'german', 'french', 'spanish', 'italian', 'swedish')
TEXT_EXT = {'eng': 'english', 'ger': 'german', 'fre': 'french', 'spa': 'spanish', 'ita': 'italian', 'swe': 'swedish'}
# Written by the game at run time in _work/game (PC test runs): not part of an edition's data.
RUNTIME_FILES = re.compile(r'^savedata/(config/.*|saves/.*|carspecs/.*)$')


def sha256(path):
    h = hashlib.sha256()
    with open(path, 'rb') as f:
        for b in iter(lambda: f.read(1 << 20), b''):
            h.update(b)
    return h.hexdigest()


# ------------------------------------------------------------------ disc image
class Image:
    """User data sectors of a data track: 2048-byte ISO, raw MODE1/2352, raw MODE2/2352 (XA form 1), MODE2/2336."""

    def __init__(self, path, cue_mode=None):
        self.f = open(path, 'rb')
        size = os.path.getsize(path)
        head = self.f.read(16)
        self.f.seek(16 * 2352)
        s16 = self.f.read(16)
        if head[:12] == SYNC or s16[:12] == SYNC:          # raw sectors: the sync pattern decides, not the cue
            self.size, self.mode = 2352, (s16 or head)[15]
            self.offset = 16 if self.mode == 1 else 24
        elif cue_mode == 'MODE2/2336' or (size % 2336 == 0 and size % 2048):
            self.size, self.mode, self.offset = 2336, 2, 8
        else:
            self.size, self.mode, self.offset = 2048, 1, 0
        self.label = '%s/%d' % ('MODE1' if self.mode == 1 else 'MODE2', self.size)
        if cue_mode and cue_mode.upper() != self.label:
            print('  note: cue says %s, the sectors are %s' % (cue_mode, self.label))
        self.form2 = 0

    def read(self, lba, count=1):
        out = []
        for i in range(count):
            self.f.seek((lba + i) * self.size)
            s = self.f.read(self.size)
            if self.size == 2352 and self.mode == 2 and s[18] & 0x20:   # XA form 2: no ISO9660 file data there
                self.form2 += 1
            out.append(s[self.offset:self.offset + 2048])
        return b''.join(out)


def iso_date(b):
    """7-byte directory record date -> POSIX time (UTC)."""
    y, mo, d, h, mi, s, tz = struct.unpack('6Bb', b)
    try:
        t = datetime.datetime(1900 + y, mo, d, h, mi, s, tzinfo=datetime.timezone(datetime.timedelta(minutes=15 * tz)))
        return t.timestamp()
    except (ValueError, OverflowError):
        return None


SAFE_NAME = re.compile(r'^[^\x00-\x1f<>:"/\\|?*]+$')


def safe(name):
    if not SAFE_NAME.match(name) or name in ('.', '..') or name.rstrip(' .') != name:
        raise SystemExit('refusing unsafe name on the disc: %r' % name)
    return name.lower()


class Iso:
    def __init__(self, img):
        self.img = img
        pvd = img.read(16)
        if pvd[1:6] != b'CD001' or pvd[0] != 1:
            raise SystemExit('no ISO9660 primary volume descriptor at sector 16')
        self.volume = pvd[40:72].decode('latin1').strip()
        self.created = pvd[813:830].decode('latin1')
        self.joliet = False
        root = pvd[156:190]
        for lba in range(17, 32):
            vd = img.read(lba)
            if vd[1:6] != b'CD001' or vd[0] == 255:
                break
            if vd[0] == 2 and vd[88:91] in (b'%/@', b'%/C', b'%/E'):
                self.joliet, root = True, vd[156:190]
                break
        self.root = root

    def name(self, raw):
        if self.joliet:
            n = raw.decode('utf-16-be', 'replace')
        else:
            n = raw.decode('latin1')
        n = n.split(';')[0]
        if not self.joliet and n.endswith('.'):
            n = n[:-1]
        return n

    def walk(self, rec=None, path=''):
        """Yields (relative path, is_dir, lba, size, mtime)."""
        rec = rec or self.root
        lba, size = struct.unpack_from('<I', rec, 2)[0], struct.unpack_from('<I', rec, 10)[0]
        data = self.img.read(lba, (size + 2047) // 2048)
        pos, pending = 0, {}
        while pos < size:
            n = data[pos]
            if n == 0:                                       # records never cross a sector: on to the next
                pos = (pos // 2048 + 1) * 2048
                continue
            r = data[pos:pos + n]
            pos += n
            nl = r[32]
            raw = r[33:33 + nl]
            if raw in (b'\x00', b'\x01'):
                continue
            flags = r[25]
            name = safe(self.name(raw))
            rel = path + '/' + name if path else name
            e_lba, e_size = struct.unpack_from('<I', r, 2)[0], struct.unpack_from('<I', r, 10)[0]
            if flags & 2:
                yield rel, True, e_lba, e_size, iso_date(r[18:25])
                yield from self.walk(r, rel)
            elif flags & 0x80 or rel in pending:             # multi-extent file: the parts in order
                pending.setdefault(rel, []).append((e_lba, e_size))
                if not flags & 0x80:
                    yield rel, False, pending.pop(rel), None, iso_date(r[18:25])
            else:
                yield rel, False, [(e_lba, e_size)], e_size, iso_date(r[18:25])

    def extract(self, out):
        n = total = 0
        for rel, is_dir, ext, size, mtime in self.walk():
            dst = os.path.join(out, *rel.split('/'))
            if is_dir:
                os.makedirs(dst, exist_ok=True)
                continue
            os.makedirs(os.path.dirname(dst), exist_ok=True)
            if os.path.exists(dst):
                raise SystemExit('two disc files map to one name (case): ' + rel)
            with open(dst, 'wb') as f:
                for lba, sz in ext:
                    left = sz
                    while left:
                        k = min(left, 512 * 2048)
                        chunk = self.img.read(lba, (k + 2047) // 2048)[:k]
                        f.write(chunk)
                        lba += (k + 2047) // 2048
                        left -= k
                        total += k
            if mtime:
                os.utime(dst, (mtime, mtime))
            n += 1
        return n, total


def parse_cue(path):
    """[(bin path, mode)] for the data tracks of a cue sheet."""
    tracks, cur = [], None
    base = os.path.dirname(path)
    for line in open(path, encoding='latin1'):
        m = re.match(r'\s*FILE\s+"?(.+?)"?\s+\w+\s*$', line, re.I)
        if m:
            name = os.path.basename(m.group(1).replace('\\', '/'))     # only next to the cue
            cur = os.path.join(base, name)
            continue
        m = re.match(r'\s*TRACK\s+(\d+)\s+(\S+)', line, re.I)
        if m and m.group(2).upper() != 'AUDIO':
            tracks.append((cur, m.group(2).upper()))
    return tracks


# ------------------------------------------------------------------ edition
def short_name(src):
    stem = os.path.basename(src)
    stem = re.sub(r'\.(7z|cue|bin|iso|img|ccd)$', '', stem, flags=re.I)
    groups = re.findall(r'\(([^)]*)\)', stem)
    if not groups:
        return re.sub(r'[^a-z0-9]+', '-', stem.lower()).strip('-')
    return '_'.join(re.sub(r'[^a-z0-9]+', '-', g.lower()).strip('-') for g in groups)


def find_data(disc):
    """The folder holding both data (with cars and tracks) and savedata (names are lower case already)."""
    hits = [dp for dp, dn, fn in os.walk(disc) if 'data' in dn and 'savedata' in dn
            and all(os.path.isdir(os.path.join(dp, 'data', d)) for d in ('cars', 'tracks', 'menus'))]
    return min(hits, key=lambda p: p.count(os.sep)) if hits else None


def describe(disc, data, iso, img):
    info = {'volume': iso.volume, 'volume_created': iso.created, 'joliet': iso.joliet, 'track': img.label}
    text = os.path.join(data, 'data', 'text')
    info['text_languages'] = sorted(TEXT_EXT[f.split('.')[-1]] for f in os.listdir(text)
                                    if f.startswith('text.') and f.split('.')[-1] in TEXT_EXT) if os.path.isdir(text) else []
    sp = os.path.join(data, 'data', 'audio', 'speech')
    info['speech_languages'] = sorted(d for d in os.listdir(sp) if os.path.isdir(os.path.join(sp, d))) if os.path.isdir(sp) else []
    info['top_level'] = sorted(os.listdir(disc))
    return info


MODERN_PATCH_EXE = '17a0f96c3bcfb94fc72d31a429ef56e14ec028e4a6ed1f692cdd8efc0b762980'


def unpack(src, out):
    """Unpacks a .7z into the empty folder out: 7-Zip when installed, else the tar that comes with Windows."""
    if os.path.isfile(SEVENZIP):
        cmd, ok = [SEVENZIP, 'x', '-y', '-bd', '-o' + out, '--', src], (0, 1)     # 1: warnings (a short tail)
    else:
        tar = os.path.join(os.environ.get('SystemRoot', r'C:\Windows'), 'System32', 'tar.exe')
        cmd, ok = [tar if os.path.isfile(tar) else 'bsdtar', '-xf', src, '-C', out], (0,)
    r = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace')
    if r.returncode not in ok:
        raise SystemExit('unpacking %s failed (%d):\n%s' % (src, r.returncode, r.stdout[-2000:]))


def patch_folder(src, scratch):
    """The Modern Patch's files: src itself when it is a folder, else its .7z unpacked into scratch."""
    if os.path.isdir(src):
        folder = src
    else:
        if not src.lower().endswith('.7z') or not os.path.isfile(src):
            raise SystemExit('--patch: give the Modern Patch v0.1.0 .7z archive or its unpacked folder: ' + src)
        if os.path.exists(scratch):
            shutil.rmtree(scratch)
        os.makedirs(scratch)
        unpack(src, scratch)
        folder = scratch
    for dp, dn, fn in os.walk(folder):              # the folder that holds nfs4.exe (archives may nest one)
        for f in fn:
            if f.lower() == 'nfs4.exe':
                if sha256(os.path.join(dp, f)) != MODERN_PATCH_EXE:
                    raise SystemExit('%s is not the Modern Patch v0.1.0 nfs4.exe' % os.path.join(dp, f))
                return dp
    raise SystemExit('no nfs4.exe in the Modern Patch at ' + src)


def assemble(data, game, language, patch=PATCH):
    """_work/game's recipe: the disc's data + savedata, the Modern Patch on top (not its Windows renderers:
    the port has its own), nfs4.ini."""
    for top in ('data', 'savedata'):
        shutil.copytree(os.path.join(data, top), os.path.join(game, top))
    for dp, dn, fn in os.walk(patch):
        rel_d = os.path.relpath(dp, patch).lower()
        if rel_d.split(os.sep)[0] == 'drivers':
            continue
        for name in fn:
            dst = os.path.join(game, name.lower()) if rel_d == '.' else os.path.join(game, rel_d, name.lower())
            os.makedirs(os.path.dirname(dst), exist_ok=True)
            shutil.copy2(os.path.join(dp, name), dst)
    set_ini(os.path.join(game, 'nfs4.ini'), Language=language)


CAR_DIRS = ('data/cars/', 'data/feart/vidwall/', 'data/showcase/', 'savedata/cars/')
CAR_EXT = ('.viv', '.qfs', '.fsh', '.bnk')


def car_target(rel, car_dirs):
    """Where a file of an add-on goes in the game folder (lower case, '/'), or None: not a car's file"""
    parts = [p for p in rel.replace(os.sep, '/').lower().split('/') if p]
    if not parts[-1].endswith(CAR_EXT):
        return None
    for i, p in enumerate(parts):
        t = '/'.join(parts[i:])
        if p in ('data', 'savedata') and t.startswith(CAR_DIRS):
            return t
    folder = '/'.join(parts[:-1])
    if folder in car_dirs:                           # a car folder on its own: as the game's downloaded cars
        return 'savedata/cars/%s/%s' % (parts[-2], parts[-1])
    return None


def viv_ok(path):
    """Whether a .viv archive is whole: its magic, and every entry inside the file"""
    d = open(path, 'rb').read()
    if d[:4] != b'BIGF' or len(d) < 16:
        return False
    o = 16
    for _ in range(struct.unpack('>I', d[8:12])[0]):
        e = d.find(b'\0', o + 8)
        if e < 0 or sum(struct.unpack('>II', d[o:o + 8])) > len(d):
            return False
        o = e + 1
    return True


def unpack_cars(src, out):
    """Unpacks an archive (or an installer that is one) into the empty folder out; nothing in it is run"""
    os.makedirs(out)
    if zipfile.is_zipfile(src):                      # a .zip, also behind a self-extractor's program
        with zipfile.ZipFile(src) as z:
            z.extractall(out)                        # drops drive letters, roots and '..'
        return
    try:
        unpack(src, out)
    except SystemExit:
        if not src.lower().endswith('.exe'):
            raise
        raise SystemExit('%s is an installer of a kind this script cannot read. Unpack or install it another way and '
                         'give the folder with its car.viv' % src)


def add_cars(srcs, game, replace=False):
    for need in ('nfs4.exe', 'data', 'savedata'):
        if not os.path.exists(os.path.join(game, need)):
            raise SystemExit('not a game folder (no %s): %s' % (need, game))
    have = {}                                        # the game folder's own spelling of its files
    for dp, dn, fn in os.walk(game):
        for f in fn:
            r = os.path.relpath(os.path.join(dp, f), game).replace(os.sep, '/')
            have[r.lower()] = r
    added, same, kept, bad = [], 0, [], []
    with tempfile.TemporaryDirectory(prefix='nfs4_cars_') as tmp:
        for n, src in enumerate(srcs):
            root = os.path.abspath(src)
            if os.path.isfile(root):
                root = os.path.join(tmp, str(n))
                unpack_cars(os.path.abspath(src), root)
            elif not os.path.isdir(root):
                raise SystemExit('not found: ' + src)
            base = os.path.dirname(root)             # so that a car folder given itself keeps its name
            files = [os.path.relpath(os.path.join(dp, f), base) for dp, dn, fn in os.walk(root) for f in sorted(fn)]
            car_dirs = {os.path.dirname(f).replace(os.sep, '/').lower() for f in files if os.path.basename(f).lower() == 'car.viv'}
            found = 0
            for rel in files:
                dst = car_target(rel, car_dirs)
                if not dst:
                    continue
                found += 1
                if not all(re.fullmatch(r'[a-z0-9_ .-]+', p) and p.strip('.') for p in dst.split('/')):
                    bad.append(dst)
                    continue
                path = os.path.join(base, rel)
                if dst.endswith('.viv') and not viv_ok(path):
                    bad.append(dst)
                    continue
                to = os.path.join(game, *have.get(dst, dst).split('/'))
                if os.path.isfile(to):
                    if sha256(to) == sha256(path):
                        same += 1
                        continue
                    if not replace:
                        kept.append(dst)
                        continue
                os.makedirs(os.path.dirname(to), exist_ok=True)
                shutil.copyfile(path, to + '.part')  # whole or not at all
                os.replace(to + '.part', to)
                have.setdefault(dst, dst)
                added.append(dst)
            if not found:
                raise SystemExit('no add-on cars in ' + src)
    cars = sorted({d.split('/')[2] for d in added if d.endswith('/car.viv')})
    print('%d files added, %d were there already' % (len(added), same))
    print('new cars: %s' % (', '.join(cars) or 'none'))
    for d in kept:
        print('kept the file that was there: %s (--replace overwrites it)' % d)
    for d in bad:
        print('NOT added, damaged or a name the game cannot use: %s' % d)
    if bad:
        sys.exit(1)


def set_ini(path, **kv):
    """Sets keys in nfs4.ini, written as _work/game's: LF line ends, no final line end."""
    lines = open(path, encoding='latin1').read().splitlines()
    for k, v in kv.items():
        for i, line in enumerate(lines):
            if line.split('=')[0].strip().lower() == k.lower():
                lines[i] = '%s=%s' % (k, v)
                break
        else:
            lines.append('%s=%s' % (k, v))
    open(path, 'wb').write('\n'.join(lines).encode('latin1'))


def import_one(src, name=None, language='english', keep_image=False, replace=False, patch=PATCH, out=EDITIONS):
    src = os.path.abspath(src)
    name = name or short_name(src)
    if not re.match(r'^[a-z0-9][a-z0-9_.-]*$', name):
        raise SystemExit('bad short name: ' + name)
    dest = os.path.join(out, name)
    if os.path.exists(dest):
        if not replace:
            print('%s: already imported (%s); --replace to redo' % (name, dest))
            return dest
        shutil.rmtree(dest)
    os.makedirs(dest)
    print('%s <- %s' % (name, src))
    ext = os.path.splitext(src)[1].lower()
    unpacked = []
    if ext == '.7z':
        raw = os.path.join(dest, 'raw')
        os.makedirs(raw)
        unpack(src, raw)
        for dp, dn, fn in os.walk(raw):
            for f in fn:
                p = os.path.join(dp, f)
                if os.path.islink(p):
                    raise SystemExit('archive holds a link: ' + p)
                unpacked.append(p)
        cues = [p for p in unpacked if p.lower().endswith('.cue')]
        isos = [p for p in unpacked if p.lower().endswith('.iso')]
        if len(cues) + len(isos) != 1:
            raise SystemExit('expected one .cue or .iso in the archive, found: %s' % [os.path.basename(p) for p in unpacked])
        image = (cues or isos)[0]
    else:
        image = src
    if image.lower().endswith('.ccd'):                   # CloneCD: the sectors are in the .img beside it
        image = image[:-4] + '.img'
    if image.lower().endswith('.cue'):
        tracks = parse_cue(image)
        if not tracks:
            raise SystemExit('no data track in ' + image)
        bin_path, mode = tracks[0]
    else:
        bin_path, mode = image, None
    img = Image(bin_path, mode)
    iso = Iso(img)
    disc = os.path.join(dest, 'disc')
    os.makedirs(disc)
    n, total = iso.extract(disc)
    print('  %s, volume %r (%s), %d files, %.1f MB%s' % (img.label, iso.volume, 'Joliet' if iso.joliet else 'ISO9660',
                                                         n, total / 1048576, ', %d form-2 sectors' % img.form2 if img.form2 else ''))
    data = find_data(disc)
    if not data:
        archives = [os.path.relpath(os.path.join(dp, f), disc) for dp, dn, fn in os.walk(disc) for f in fn
                    if f.endswith(('.cab', '.z', '.zip', '.lzh', '.hdr'))]
        raise SystemExit('no data + savedata folders on the disc; archives found: %s' % archives)
    info = describe(disc, data, iso, img)
    if language not in info['speech_languages']:
        print('  note: no %s speech on this disc (has %s)' % (language, info['speech_languages']))
    game = os.path.join(dest, 'game')
    assemble(data, game, language, patch)
    info.update({'name': name, 'source': os.path.basename(src), 'source_size': os.path.getsize(src),
                 'source_sha256': sha256(src) if os.path.isfile(src) else None, 'cue_mode': mode,
                 'data_folder': os.path.relpath(data, disc).replace(os.sep, '/'), 'language': language,
                 'imported_utc': datetime.datetime.now(datetime.timezone.utc).strftime('%Y-%m-%dT%H:%M:%SZ'),
                 'game_files': manifest(game)})
    json.dump(info, open(os.path.join(dest, 'edition.json'), 'w'), indent=1)
    print('  text %s, speech %s' % (','.join(info['text_languages']), ','.join(info['speech_languages'])))
    if unpacked and not keep_image:
        for p in unpacked:
            if p.lower().endswith('.cue'):
                shutil.copy2(p, os.path.join(dest, 'source.cue'))
        img.f.close()
        shutil.rmtree(os.path.join(dest, 'raw'))
    print('  game folder: %s' % game)
    return dest


# ------------------------------------------------------------------ compare
def manifest(folder):
    out = {}
    for dp, dn, fn in os.walk(folder):
        for f in fn:
            p = os.path.join(dp, f)
            rel = os.path.relpath(p, folder).replace(os.sep, '/').lower()
            out[rel] = [os.path.getsize(p), sha256(p)]
    return out


def kind(rel):
    for head, k in (('data/audio/speech/', 'speech'), ('data/showcase/audio/', 'speech'), ('data/text/', 'text'),
                    ('data/movies/', 'movie'), ('data/feart/', 'art'), ('data/menus/', 'menu')):
        if rel.startswith(head):
            return k
    return 'other'


def compare(game, ref=REF_GAME, quiet=False):
    a = {k: v for k, v in manifest(ref).items() if not RUNTIME_FILES.match(k)}
    b = {k: v for k, v in manifest(game).items() if not RUNTIME_FILES.match(k)}
    only_ref = sorted(set(a) - set(b))
    only_new = sorted(set(b) - set(a))
    diff = sorted(k for k in set(a) & set(b) if a[k][1] != b[k][1])
    res = {'same': len(set(a) & set(b)) - len(diff), 'differ': diff, 'missing': only_ref, 'extra': only_new}
    if not quiet:
        print('%s vs %s: %d identical, %d differ, %d missing, %d extra' % (game, ref, res['same'], len(diff), len(only_ref), len(only_new)))
        for label, lst in (('differ', diff), ('missing', only_ref), ('extra', only_new)):
            for k in lst:
                print('  %-7s %-6s %s%s' % (label, kind(k), k, '  (%d -> %d bytes)' % (a[k][0], b[k][0]) if label == 'differ' else ''))
    return res


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest='cmd', required=True)
    p = sub.add_parser('import')
    p.add_argument('src', nargs='+')
    p.add_argument('--name')
    p.add_argument('--language', default='english', choices=LANGS)
    p.add_argument('--keep-image', action='store_true')
    p.add_argument('--replace', action='store_true')
    p.add_argument('--patch', default=PATCH, help='Modern Patch v0.1.0: .7z or folder (default _work/patch)')
    p.add_argument('--out', default=EDITIONS, help='folder for the editions (default _work/editions)')
    p = sub.add_parser('cars')
    p.add_argument('src', nargs='+')
    p.add_argument('--game', required=True, help='the game folder (nfs4.exe, data, savedata)')
    p.add_argument('--replace', action='store_true')
    p = sub.add_parser('compare')
    p.add_argument('game')
    p.add_argument('--ref', default=REF_GAME)
    p = sub.add_parser('language')
    p.add_argument('game')
    p.add_argument('language', choices=LANGS)
    a = ap.parse_args()
    if a.cmd == 'compare':
        compare(a.game, a.ref)
        return
    if a.cmd == 'cars':
        add_cars(a.src, os.path.abspath(a.game), a.replace)
        return
    if a.cmd == 'language':
        if not os.path.isfile(os.path.join(a.game, 'nfs4.ini')):
            raise SystemExit('no nfs4.ini in ' + a.game)
        set_ini(os.path.join(a.game, 'nfs4.ini'), Language=a.language)
        if not os.path.isdir(os.path.join(a.game, 'data', 'audio', 'speech', a.language)):
            print('note: no %s speech in this folder: the game speaks English (the Modern Patch falls back)' % a.language)
        print('%s: Language=%s' % (a.game, a.language))
        return
    srcs = []
    for s in a.src:
        if os.path.isdir(s):
            srcs += sorted(os.path.join(s, f) for f in os.listdir(s) if f.lower().endswith(('.7z', '.cue', '.ccd', '.iso')))
        else:
            srcs.append(s)
    if a.name and len(srcs) > 1:
        raise SystemExit('--name needs a single source')
    os.makedirs(a.out, exist_ok=True)
    patch = patch_folder(os.path.abspath(a.patch), os.path.join(os.path.abspath(a.out), '_modern_patch'))
    failed = []
    for s in srcs:
        try:
            import_one(s, a.name, a.language, a.keep_image, a.replace, patch, os.path.abspath(a.out))
        except SystemExit as e:
            print('  FAILED: %s' % e)
            failed.append(s)
    if failed:
        print('%d of %d failed' % (len(failed), len(srcs)))
        sys.exit(1)


if __name__ == '__main__':
    main()
