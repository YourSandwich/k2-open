"""Counts how often a masked range's words appear in run logs, without ever writing them: every 4-byte window of
[LO, HI] of the image (little-endian, as a load reads it) as 8 lowercase hex digits, searched in each file; all-zero
and all-one words are left out, as every log holds them. Prints only counts. usage: python3 -I mask_check.py IMAGE BASE LO HI FILE...   (exit 0 none found, 1 found, 2 bad input)"""
import sys


def main() -> int:
    if len(sys.argv) < 6:
        print("usage: mask_check.py IMAGE BASE LO HI FILE...", file=sys.stderr)
        return 2
    try:
        base, lo, hi = (int(v, 16) for v in sys.argv[2:5])
        with open(sys.argv[1], "rb") as f:
            img = f.read(16 << 20)
    except (ValueError, OSError) as e:
        print(f"mask_check: {type(e).__name__}", file=sys.stderr)
        return 2
    if not base <= lo <= hi < base + len(img) or hi - lo < 3:
        print("mask_check: the range is not 4 or more bytes inside the image", file=sys.stderr)
        return 2
    key = img[lo - base:hi - base + 1]
    words = {f"{int.from_bytes(key[i:i + 4], 'little'):08x}" for i in range(len(key) - 3)} - {"00000000", "ffffffff"}
    found = 0
    for path in sys.argv[5:]:
        try:
            with open(path, encoding="utf-8", errors="replace") as f:
                text = f.read(64 << 20).lower()
        except OSError as e:
            print(f"{path}: unreadable ({type(e).__name__})")
            found += 1
            continue
        hits = sum(text.count(w) for w in words)
        found += hits
        print(f"{path}: {hits} of {len(words)} words found")
    print(f"mask_check: {found} found in {len(sys.argv) - 5} files")
    return 1 if found else 0


if __name__ == "__main__":
    sys.exit(main())
