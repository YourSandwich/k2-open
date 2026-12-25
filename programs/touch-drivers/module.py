"""Reads the kernel modules of the touch panels.
usage: module.py firmware TLSC6X.ko       prints the programs for the touch chip that Creality's driver carries, as C
       module.py compare STOCK.ko OURS.ko compares every section that the kernel loads; exit 0 equal, 1 different, 2 not readable
"""
import re, struct, sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'firmware/main_and_nozzle'))
from objcmp import ElfError, Obj, STT_SECTION  # noqa: E402

FIRMWARE = {'fw_burn_bin': '', 'fw_fcode_burn': '', 'tlsc6x_gesture_binlib': '', 'tlsc6x_boot_bin': 'const '}
SHT_REL = 9
NOT_LOADED = re.compile(r'|\.(symtab|strtab|shstrtab|comment|note\.gnu\.build-id)')
SRCVERSION = re.compile(rb'\0srcversion=[0-9A-F]+')  # modpost's checksum over the text of the source files


def firmware(path):
    module = Obj(path)
    symbols = {s['name']: s for s in module.syms if s['name'] in FIRMWARE}
    if missing := FIRMWARE.keys() - symbols.keys():
        raise ElfError(f'{path}: no {", ".join(sorted(missing))}')
    for name, const in FIRMWARE.items():
        s = symbols[name]
        body = module.secs[s['shndx']]['body'][s['value']:s['value'] + s['size']]
        if not body or len(body) != s['size']:
            raise ElfError(f'{path}: {name} is outside its section')
        rows = (body[i:i + 16] for i in range(0, len(body), 16))
        print(f'{const}unsigned char {name}[] = {{', *('\t' + ' '.join(f'0x{b:02x},' for b in row) for row in rows), '};', sep='\n')


def loaded(path):
    """name -> (size, bytes, relocations by the names of their targets) of each section"""
    module, relocations, found = Obj(path), {}, {}
    for s in module.secs:
        if s['type'] == SHT_REL:
            rows = []
            for offset, info in struct.iter_unpack('<II', s['body']):
                target = module.syms[info >> 8]
                name = module.secs[target['shndx']]['name'] if target['type'] == STT_SECTION else target['name']
                rows.append((offset, info & 255, name))
            relocations[s['info']] = rows
    for i, s in enumerate(module.secs):
        if s['type'] != SHT_REL and not NOT_LOADED.fullmatch(s['name']):
            body = SRCVERSION.sub(b'\0srcversion=', s['body']) if s['name'] == '.modinfo' else s['body']
            found[s['name']] = s['size'], body, relocations.get(i, [])
    return found


def compare(stock_path, our_path):
    stock, ours = loaded(stock_path), loaded(our_path)
    different = [name for name in sorted(stock.keys() | ours.keys()) if stock.get(name) != ours.get(name)]
    for name in different:
        print(f'{name}: {stock[name][0] if name in stock else "no"} bytes, ours {ours[name][0] if name in ours else "no"}')
    print(f'{Path(our_path).name}: {len(stock) - len(stock.keys() & set(different))} of {len(stock)} sections equal, '
          f'{sum(size for size, _, _ in stock.values())} bytes and {sum(len(r) for _, _, r in stock.values())} relocations')
    return 1 if different or not stock else 0


if __name__ == '__main__':
    try:
        match sys.argv[1:]:
            case ['firmware', path]:
                firmware(path)
            case ['compare', stock_path, our_path]:
                sys.exit(compare(stock_path, our_path))
            case _:
                print(__doc__, file=sys.stderr)
                sys.exit(2)
    except (ElfError, OSError, IndexError) as error:
        print(error, file=sys.stderr)
        sys.exit(2)
