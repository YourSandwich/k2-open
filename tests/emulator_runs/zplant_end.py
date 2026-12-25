"""The Z plant's end per board under K2_BOOT_ZMOTION (tests/emulator/renode/ZPlant.cs's exit lines in mcu.renode.log):
Z3 edges = TIM3 count + skipped; Z3b |rotor - (count - held)| <= 0.01 step once the board has been still 0.1 virtual s,
else UNREAD; Z3c max |ctrl+0x124| from the first enable on <= --bound (rad, at most 0.007), the span before it printed
alone; Z6mode the mode word 2; Z4 z less z1 edges = --z4, the stock arm's figure. A row without its line or reference
is UNREAD. Exit 0 only with every row PASS, 1 otherwise, 2 refused.
usage: zplant_end.py MCU_RENODE_LOG [--bound RAD] [--z4 EDGES]"""
import argparse, math, os, re, stat, sys

CAP = 256 << 20
STILL, NEAR, MOST = 0.1, 0.01, 0.007  # virtual s since the last edge, steps, rad: the paper's Z3b and Z3c
F = r'[^\s,]+'
END = re.compile(rf'\.zplant: (?P<board>z1?): edges (?P<edges>-?\d{{1,18}}), TIM3 count (?P<count>-?\d{{1,18}}), '
                 rf'skipped (?P<skipped>-?\d{{1,18}}), held (?P<held>-?\d{{1,18}}), rotor (?P<rotor>{F}), '
                 rf'target -?\d{{1,18}}, (?P<since>{F}) s since its last edge, first enable at (?P<enable>{F}) s, '
                 rf'\|ctrl\+0x124\| before it (?P<before>{F}) rad at (?P<before_at>{F}) s over \d{{1,18}} syncs, '
                 rf'after it (?P<after>{F}) rad at (?P<after_at>{F}) s over (?P<syncs>\d{{1,18}}) syncs, '
                 r'mode (?P<mode>\d{1,5})')
ROWS = ('Z3', 'Z3b', 'Z3c', 'Z6mode')


class Refused(Exception):
    pass


def text(path):
    try:
        fd = os.open(path, os.O_RDONLY | os.O_NONBLOCK | os.O_NOFOLLOW)
    except OSError as e:
        raise Refused(f'{path}: {e.strerror}') from None
    with os.fdopen(fd, 'rb') as f:
        if not stat.S_ISREG(os.fstat(fd).st_mode):
            raise Refused(f'{path}: not a regular file')
        data = f.read(CAP + 1)
    if len(data) > CAP:
        raise Refused(f'{path}: over {CAP} bytes')
    return data.decode('utf-8', 'replace')


def num(field):
    """A printed field as a float (NaN and the infinities included), None where it is no number."""
    try:
        return float(field)
    except ValueError:
        return None


def board_rows(board, found, bound):
    """(row, board, verdict, detail) for Z3, Z3b, Z3c and Z6mode from the board's exit lines."""
    if len(found) != 1:
        return [(row, board, 'UNREAD', f'{len(found)} exit lines, want 1') for row in ROWS]
    m = found[0]
    edges, count, skipped, held = (int(m[k]) for k in ('edges', 'count', 'skipped', 'held'))
    rows = [('Z3', board, 'PASS' if edges == count + skipped else 'FAIL',
             f'edges {edges}, TIM3 count {count}, skipped {skipped}')]
    since, rotor = num(m['since']), num(m['rotor'])
    if since is None or not since >= STILL or rotor is None:
        rows.append(('Z3b', board, 'UNREAD', f"{m['since']} s since its last edge (want {STILL}), rotor {m['rotor']}"))
    else:
        err = abs(rotor - (count - held))
        rows.append(('Z3b', board, 'PASS' if err <= NEAR else 'FAIL',
                     f'|rotor {m["rotor"]} - (count {count} - held {held})| = {err:.4f} step (at most {NEAR})'))
    enable, after = num(m['enable']), num(m['after'])
    seen = (f"{m['after']} rad at {m['after_at']} s over {m['syncs']} syncs from the first enable at {m['enable']} s; "
            f"before it {m['before']} rad at {m['before_at']} s, not judged")
    if int(m['syncs']) == 0 or enable is None or math.isnan(enable) or after is None or bound is None:
        rows.append(('Z3c', board, 'UNREAD', f'{seen}; bound {bound}'))
    else:
        rows.append(('Z3c', board, 'PASS' if after <= bound else 'FAIL', f'{seen}; bound {bound} rad'))
    rows.append(('Z6mode', board, 'PASS' if int(m['mode']) == 2 else 'FAIL', f"mode {m['mode']} (want 2)"))
    return rows


def bound_rad(field):
    value = num(field)
    if value is None or not 0 < value <= MOST:
        raise argparse.ArgumentTypeError(f'a bound in (0, {MOST}] rad')
    return value


def main(argv):
    parser = argparse.ArgumentParser(prog='zplant_end.py')
    parser.add_argument('log')
    parser.add_argument('--bound', type=bound_rad)
    parser.add_argument('--z4', type=int)
    args = parser.parse_args(argv)
    try:
        log = text(args.log)
    except Refused as e:
        print(f'zplant_end: {e}')
        return 2
    found = {'z': [], 'z1': []}
    for m in END.finditer(log):
        found[m['board']].append(m)
    rows = [row for board in ('z', 'z1') for row in board_rows(board, found[board], args.bound)]
    if len(found['z']) != 1 or len(found['z1']) != 1 or args.z4 is None:
        rows.append(('Z4', 'pair', 'UNREAD', f"{len(found['z'])} / {len(found['z1'])} exit lines, --z4 {args.z4}"))
    else:
        figure = int(found['z'][0]['edges']) - int(found['z1'][0]['edges'])
        rows.append(('Z4', 'pair', 'PASS' if figure == args.z4 else 'FAIL',
                     f'z less z1 edges {figure} (want {args.z4})'))
    for row, board, verdict, detail in rows:
        print(f'{row} {board} {verdict}: {detail}')
    passed = sum(verdict == 'PASS' for _, _, verdict, _ in rows)
    unread = sum(verdict == 'UNREAD' for _, _, verdict, _ in rows)
    print(f'zplant_end: rows {len(rows)}, PASS {passed}, FAIL {len(rows) - passed - unread}, UNREAD {unread}')
    return 0 if passed == len(rows) == 9 else 1


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
