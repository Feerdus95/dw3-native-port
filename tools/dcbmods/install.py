"""Makes the Digital Card Battle attacks (WarGreymon's, Phoenixmon's and the other DIGIMON's) from the player's own discs: usage
python install.py DCB_IMAGE DATA_DIR

DCB_IMAGE is Digimon Digital Card Battle (USA, SLUS-01328) as .bin, .cue or .iso; DATA_DIR the port's data folder, with files/0506.bin from the DW3
disc. Writes custom/0506.bin and mods/7130-7132.bin there, Phoenixmon's custom/0682.bin and mods/7133-7138.bin, and so on a Digimon (its model in
custom, six effect files in mods, up to 7180.bin). Standard library only: the launcher runs it on Python's embeddable package.
Exit codes: 0 done, 2 not that disc, 3 no files/0506.bin, 4 some Digimon's weren't made and the others' are in place, 1 anything else
(DATA_DIR/wargreymon_install.log says what, and for 4 which ones)."""
import importlib, os, shutil, struct, sys, traceback

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))      # the embeddable package doesn't add the script's folder

# A Digimon a row, WarGreymon first: its converter (a module beside this file), its model file on the DW3 disc and its pak in DCB's F.DRV.
# A converter has build(SRC, PAK, OUT), as wargreymon.py's, and EFFECTS, {script: (pak of E.DRV, effect id, file)}: its effect files are made
# beside OUT; IMPACTS, when it has it, is more of the same (the effects over the one that is hit). One that needs other things says so:
# DISC, {drive: names} for what it reads of the disc, and FILES, {name: folder of DATA_DIR} for what it makes in OUT's folder
DIGIMON = (('wargreymon', '0506.bin', '173'), ('phoenixmon', '0682.bin', '059'), ('imperialdramon', '0503.bin', '181'),
           ('omnimon', '0604.bin', '180'), ('metalgarurumon', '0550.bin', '174'), ('seraphimon', '1104.bin', '184'),
           ('rosemon', '1739.bin', '172'), ('grankuwagamon', '0508.bin', '182'), ('diaboromon', '1057.bin', '179'))


class WrongDisc(Exception):
    pass


class SomeFailed(Exception):
    """some Digimon's attacks weren't made: its text names them, with what went wrong"""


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


def extract(disc, wanted, tmp):
    for drive, names in wanted.items():
        found = drv_entries(disc.read(*disc.files[drive + '.DRV']), names)
        if len(found) != len(names):
            raise WrongDisc('%s.DRV lacks %s' % (drive, sorted(set(names) - set(found))))
        os.makedirs(os.path.join(tmp, drive), exist_ok=True)
        for name, data in found.items():
            with open(os.path.join(tmp, drive, name), 'wb') as f:
                f.write(data)


VERSION = 7     # wg_install.c's WG_VERSION: raise both when the files made here change


def make(disc, data, tmp, name, model, pak):
    """one Digimon's files into DATA"""
    here = os.path.dirname(os.path.abspath(__file__))
    for known, module in list(sys.modules.items()):      # a build leaves its mark in the converter's modules (a second one in the same run
        if known not in ('__main__', __name__) and os.path.dirname(os.path.abspath(getattr(module, '__file__', None) or '')) == here:
            del sys.modules[known]                       # makes other bytes): each Digimon's is made on modules read anew, as if alone
    module = importlib.import_module(name)
    source = os.path.join(data, 'mods', model)      # a mod of the model is the one the attacks are made on: the game reads custom/ in its place
    if not os.path.isfile(source):
        source = os.path.join(data, 'files', model)
    if not os.path.isfile(source):
        raise FileNotFoundError(source)
    effects = [*getattr(module, 'EFFECTS', {}).values(), *getattr(module, 'IMPACTS', {}).values()]
    extract(disc, getattr(module, 'DISC', None) or {'F': (pak,), 'E': tuple(dict.fromkeys(str(e[0]) for e in effects))}, tmp)
    module.build(source, os.path.join(tmp, 'F', pak), os.path.join(tmp, 'out', model))
    output = getattr(module, 'FILES', None) or {model: 'custom', **{'%04d.bin' % e[2]: 'mods' for e in effects}}
    for file, folder in output.items():      # only once all of them are made
        os.makedirs(os.path.join(data, folder), exist_ok=True)
        os.replace(os.path.join(tmp, 'out', file), os.path.join(data, folder, file))


def install(image, data):
    if not os.path.isfile(os.path.join(data, 'files', DIGIMON[0][1])):
        return 3
    tmp = os.path.join(data, '.wargreymon-tmp')
    shutil.rmtree(tmp, ignore_errors=True)
    made, failed = [], []
    try:
        disc = Disc(image_of(image))
        if 'SLUS_013.28' not in disc.files:
            raise WrongDisc('not Digimon Digital Card Battle (USA)')
        for name, model, pak in DIGIMON:      # each on its own: one that can't be made doesn't keep the others from it
            try:
                make(disc, data, tmp, name, model, pak)
                made.append(name)
            except Exception as e:
                if isinstance(e, ModuleNotFoundError) and e.name == name:
                    print('skipped (no converter here):', name)
                    continue      # this copy of the converter doesn't have that Digimon: the others are made without it
                failed.append('%s\n%s' % (name, traceback.format_exc()))
        print('made:', ', '.join(made) or 'none')
        if failed:      # the others are in place; without the version, the launcher offers to make them again
            text = 'not made: %s\nmade: %s\n\n%s' % (', '.join(f.split('\n')[0] for f in failed), ', '.join(made) or 'none', '\n'.join(failed))
            raise (SomeFailed if made else RuntimeError)(text)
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
            f.write(str(e) if isinstance(e, SomeFailed) else traceback.format_exc())
        return 2 if isinstance(e, WrongDisc) else 4 if isinstance(e, SomeFailed) else 1
    if os.path.exists(log):
        os.remove(log)
    return code


if __name__ == '__main__':
    sys.exit(main())
