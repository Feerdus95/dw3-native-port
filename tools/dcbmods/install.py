"""Makes WarGreymon's Digital Card Battle attacks from the player's own discs: usage python install.py DCB_IMAGE DATA_DIR

DCB_IMAGE is Digimon Digital Card Battle (USA, SLUS-01328) as .bin, .cue or .iso; DATA_DIR the port's data folder, with files/0506.bin from the DW3
disc. Writes custom/0506.bin and mods/7130-7132.bin there. Standard library only: the launcher runs it on Python's embeddable package.
Exit codes: 0 done, 2 not that disc, 3 no files/0506.bin, 1 anything else (DATA_DIR/wargreymon_install.log says what)."""
import os, shutil, struct, sys, traceback

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))      # the embeddable package doesn't add the script's folder
import wargreymon

WANTED = {'F': ('173',), 'E': ('1105', '1106', '1107')}
OUTPUT = {'0506.bin': 'custom', '7130.bin': 'mods', '7131.bin': 'mods', '7132.bin': 'mods'}


class WrongDisc(Exception):
    pass


def image_of(path):
    """a .cue's first FILE, else PATH itself"""
    if not path.lower().endswith('.cue'):
        return path
    for line in open(path, encoding='utf-8', errors='replace'):
        if line.strip().upper().startswith('FILE') and line.count('"') >= 2:
            return os.path.join(os.path.dirname(path), line.split('"')[1])
    raise WrongDisc('the .cue names no file')


class Disc:
    """ISO 9660's root folder, of an image with 2048-byte sectors or raw 2352-byte ones"""
    def __init__(self, path):
        self.f = open(path, 'rb')
        raw = self.f.read(12) == b'\0' + b'\xff' * 10 + b'\0'
        self.size, self.skip = (2352, 24) if raw else (2048, 0)
        pvd = self.read(16, 2048)
        if pvd[1:6] != b'CD001':
            raise WrongDisc('not a disc image')
        lba, length = struct.unpack_from('<I4xI', pvd, 156 + 2)
        data = self.read(lba, length)
        self.files = {}
        at = 0
        while at < len(data):
            n = data[at]
            if not n:      # records don't cross sectors
                at = (at // 2048 + 1) * 2048
                continue
            name = data[at + 33:at + 33 + data[at + 32]].split(b';')[0].decode('latin1')
            self.files[name] = struct.unpack_from('<I4xI', data, at + 2)
            at += n

    def read(self, lba, length):
        out = bytearray()
        for sector in range(lba, lba + (length + 2047) // 2048):
            self.f.seek(sector * self.size + self.skip)
            out += self.f.read(2048)
        return bytes(out[:length])


def drv_entries(data, names):
    """{name: bytes} of the NAMES in a DCB .DRV's root folder (entries of 32 bytes: key, sector, size, name)"""
    out = {}
    for at in range(0, len(data) - 31, 32):
        key, sector, size = struct.unpack_from('<iii', data, at)
        if key == 0:
            break
        name = data[at + 16:at + 32].split(b'\0')[0].decode('latin1')
        if name in names:
            out[name] = data[sector * 2048:sector * 2048 + size]
    return out


def extract(image, tmp):
    disc = Disc(image_of(image))
    if 'SLUS_013.28' not in disc.files:
        raise WrongDisc('not Digimon Digital Card Battle (USA)')
    for drive, names in WANTED.items():
        found = drv_entries(disc.read(*disc.files[drive + '.DRV']), names)
        if len(found) != len(names):
            raise WrongDisc('%s.DRV lacks %s' % (drive, sorted(set(names) - set(found))))
        os.makedirs(os.path.join(tmp, drive), exist_ok=True)
        for name, data in found.items():
            with open(os.path.join(tmp, drive, name), 'wb') as f:
                f.write(data)


VERSION = 2     # wg_install.c's WG_VERSION: raise both when the files made here change


def install(image, data):
    source = os.path.join(data, 'files', '0506.bin')
    if not os.path.isfile(source):
        return 3
    tmp = os.path.join(data, '.wargreymon-tmp')
    shutil.rmtree(tmp, ignore_errors=True)
    try:
        extract(image, tmp)
        wargreymon.build(source, os.path.join(tmp, 'F', '173'), os.path.join(tmp, 'out', '0506.bin'))
        for name, folder in OUTPUT.items():      # only once all four are made
            os.makedirs(os.path.join(data, folder), exist_ok=True)
            os.replace(os.path.join(tmp, 'out', name), os.path.join(data, folder, name))
        with open(os.path.join(data, 'wargreymon.ver'), 'w') as f:
            f.write(str(VERSION))
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    return 0


def main():
    if len(sys.argv) != 3:
        print(__doc__)
        return 1
    image, data = sys.argv[1:]
    log = os.path.join(data, 'wargreymon_install.log')
    try:
        code = install(image, data)
    except Exception as e:
        with open(log, 'w', encoding='utf-8') as f:
            f.write(traceback.format_exc())
        return 2 if isinstance(e, WrongDisc) else 1
    if os.path.exists(log):
        os.remove(log)
    return code


if __name__ == '__main__':
    sys.exit(main())
