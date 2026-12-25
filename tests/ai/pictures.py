"""The made-up pictures of tests/ai/pictures_diff.sh, and the comparison of what two sets of the AI programs made of them.

    pictures.py make FOLDER          writes the pictures of each case and FOLDER/cases: name, command line, what its output has to show
    pictures.py compare STOCK OURS   the folders inside.sh wrote; exit 0 all alike, 1 something differs or a case shows nothing

A picture is a PNG, whatever its name says: the programs go by the content. Times and one leftover address are taken out before the comparison.
"""
import difflib
import json
import re
import struct
import sys
import zipfile
import zlib
from pathlib import Path

import numpy as np

WIDTHS = np.array([33.57, 31.97, 30.45, 29.0, 27.55, 26.17, 24.86])  # what the flow test expects of its seven lines, in pixels
FLOW = [('PLA', 'FFFFFF', 0.95, 1.0), ('PLA', '000000', 0.95, 1.04), ('PETG', 'FFFFFF', 0.95, 0.96), ('ABS', 'FF0000', 0.98, 1.0),
        ('ASA', 'FFFFFF', 0.95, 1.08), ('TPU', '00FF00', 0.95, 1.3), ('PVA', 'FFFFFF', 1.06, 1.15), ('BVOH', 'FFFFFF', 0.88, 1.4), ('PC', 'FFFFFF', 0.95, 1.0)]
SCENES = ('plain', 'tangle', 'shapes', 'stripes')
MODES = ('fault', 'ywjc', 'warp', 'blob', 'zwjc', 'waste', 'cuo', 'plate')  # as ai_engine numbers them
FOUND = {'plain': ('zwjc',), 'tangle': ('fault', 'ywjc', 'waste', 'cuo'), 'shapes': (), 'stripes': ('fault',)}  # what stock's networks see in them
USER = 'mnt/UDISK/'
CONFIG = USER + 'creality/userdata/config/'
TIMES = [(re.compile(rb'\b1[0-9]{12}\b'), b'MILLISECONDS'), (re.compile(rb'pipe-20[0-9]{6}'), b'pipe-DAY'), (re.compile(rb'\b[0-9]+ ms\b'), b'SOME ms'),
         (re.compile(rb'platform:[1-9][0-9]+'), b'platform:ADDRESS')]  # stock never sets this number: what lay in memory


def png(image: np.ndarray) -> bytes:
    """Grey (rows, columns) or colour (rows, columns, 3) of 8 bits."""
    rows = np.insert(image.reshape(image.shape[0], -1), 0, 0, axis=1).tobytes()
    size = struct.pack('>IIBBBBB', image.shape[1], image.shape[0], 8, 0 if image.ndim == 2 else 2, 0, 0, 0)
    parts = ((b'IHDR', size), (b'IDAT', zlib.compress(rows, 1)), (b'IEND', b''))
    return b'\x89PNG\r\n\x1a\n' + b''.join(struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data)) for kind, data in parts)


def put(path: Path, data: bytes) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(data)


def to_bytes(image: np.ndarray) -> np.ndarray:
    return np.clip(np.rint(image), 0, 255).astype(np.uint8)


def flow_picture(rng: np.random.Generator, width: float) -> np.ndarray:
    """A printed line of that width between two guide lines, 505 pixels apart."""
    image = rng.normal(70, 4, (1100, 1300))
    across = np.arange(1300)
    for left, right, light in ((598, 602, 100), (1103, 1107, 100), (852.5 - width / 2, 852.5 + width / 2, 90)):
        image += light * np.clip(np.minimum(across - left, right - across) + 0.5, 0, 1)
    return to_bytes(image)


def scene(rng: np.random.Generator, kind: str, rows: int = 720, columns: int = 1280) -> np.ndarray:
    y, x = np.mgrid[:rows, :columns]
    image = np.repeat((60 + 30 * y / rows + rng.normal(0, 5, (rows, columns)))[..., None], 3, axis=2)
    if kind == 'tangle':
        for _ in range(60):
            turn = np.cumsum(rng.normal(0, 0.12, 900)) + rng.uniform(0, 6.3)
            at_x = np.clip(rng.uniform(300, 900) * columns / 1280 + np.cumsum(np.cos(turn)), 3, columns - 4).astype(int)
            at_y = np.clip(rng.uniform(250, 550) * rows / 720 + np.cumsum(np.sin(turn)), 3, rows - 4).astype(int)
            for off in range(-2, 3):
                image[at_y + off, at_x] = image[at_y, at_x + off] = 235 - 20 * abs(off)
    elif kind == 'shapes':
        for _ in range(9):
            middle_x, middle_y, wide, high = rng.uniform((0.12, 0.28, 0.02, 0.035), (0.86, 0.83, 0.11, 0.125)) * (columns, rows, columns, rows)
            inside = np.maximum(abs(x - middle_x) / wide, abs(y - middle_y) / high) < 1 if rng.random() < 0.5 else \
                ((x - middle_x) / wide) ** 2 + ((y - middle_y) / high) ** 2 < 1
            image[inside] = rng.uniform(20, 250, 3)
    elif kind == 'stripes':
        for number in range(9):
            height = 330 + 40 * np.exp(-((x[0] - 180 - number * 120) / rng.uniform(12, 30)) ** 2)
            image += 170 * np.exp(-((y - height) / 5) ** 2)[..., None] * (abs(x - 180 - number * 120) < 45)[..., None]
    return to_bytes(image)


def outlines(rng: np.random.Generator) -> np.ndarray:
    """Eleven tall outlines side by side, which the pressure advance test takes for its marks."""
    y, x = np.mgrid[:1200, :1600]
    image = rng.normal(30, 4, (1200, 1600))
    for middle in range(150, 1500, 130):
        inside = np.minimum(32 - abs(x - middle), rng.uniform(130, 150) - abs(y - 600))  # the distance to the nearest edge
        image[(inside > 0) & (inside <= 6)] = 180
    return to_bytes(image)


def lifted(rng: np.random.Generator) -> np.ndarray:
    """A printed block on a plate with a grid, its two lower corners bent up."""
    y, x = np.mgrid[:720, :1280]
    image = np.repeat((80 + rng.normal(0, 4, (720, 1280)))[..., None], 3, axis=2)
    image[(x % 80 < 2) | (y % 80 < 2)] += 25
    middle_x, middle_y, wide, high = rng.uniform((450, 300, 120, 60), (850, 480, 380, 200))
    block = (abs(x - middle_x) < wide) & (y > middle_y - high) & (y < middle_y + high - 60 * ((x - middle_x) / wide) ** 2)
    image[block] = rng.uniform(90, 250, 3)
    image[np.roll(block, (14, 8), (0, 1)) & ~block] *= 0.35
    image[block & (y % 6 < 2)] *= 0.8
    return to_bytes(image)


def camera_settings() -> str:
    """A camera 900 mm in front of the board with 11 x 8 corners that the cut by G-code expects, in OpenCV's XML."""
    corners = np.array([(j * 15 + 25 - 130, i * 15 + 47.5 - 80) for i in range(8) for j in range(11)]) / 900
    seen = 1000 * corners * (1 - 0.05 * (corners ** 2).sum(axis=1, keepdims=True)) + (640, 360)
    matrices = {'camera_matrix': np.array([[1000, 0, 640], [0, 1000, 360], [0, 0, 1]]), 'distortion_coefficients': np.array([[-0.05, 0, 0, 0, 0]]),
                'first_image_point': seen}
    text = ''.join(f'<{name} type_id="opencv-matrix"><rows>{m.shape[0]}</rows><cols>{m.shape[1]}</cols><dt>d</dt>'
                   f'<data>{" ".join(f"{v:.6f}" for v in m.flat)}</data></{name}>\n' for name, m in matrices.items())
    return f'<?xml version="1.0"?>\n<opencv_storage>\n{text}<image_height>720</image_height>\n<image_width>1280</image_width>\n</opencv_storage>\n'


def make(out: Path) -> None:
    cases = []
    for number, (material, color, ratio, wide) in enumerate(FLOW):
        name = f'flow-{number}-{material}'
        for i, width in enumerate(WIDTHS * wide):
            rng = np.random.default_rng([1, number, i])
            put(out / name / USER / f'flow/{i}.jpg', png(flow_picture(rng, width + rng.normal(0, 0.8))))
        command = f'/usr/bin/EMdetection --path=/mnt/UDISK/flow --material_name={material} --color_value={color} --model_gcode_flow_ratio={ratio} --width=0.42'
        cases.append((name, command, r'^3: '))
    for number, kind in enumerate(SCENES):
        picture = png(scene(np.random.default_rng([2, number]), kind))
        for code, mode in enumerate(MODES):
            found = mode in FOUND[kind]
            name = f'detection-{kind}-{mode}'
            put(out / name / USER / 'picture.jpg', picture)
            cases.append((name, f'/usr/bin/detection /mnt/UDISK/picture.jpg /mnt/UDISK/marked.jpg {mode}', r'^label: ' if found else r'^exit 0'))
            name = f'engine-{kind}-{mode}'
            put(out / name / USER / 'ai_image/main_capture.bmp', picture)
            cases.append((name, f'/usr/bin/ai_engine 0 {code} --user_data_dir=/mnt/UDISK --current_layer=12 --print_id=made-up', f'cnt = {found:d}'))
    picture = png(lifted(np.random.default_rng([9, 8])))
    put(out / 'detection-lifted-warp' / USER / 'picture.jpg', picture)
    cases.append(('detection-lifted-warp', '/usr/bin/detection /mnt/UDISK/picture.jpg /mnt/UDISK/marked.jpg warp', r'^label: '))
    put(out / 'engine-lifted-warp' / USER / 'ai_image/main_capture.bmp', picture)
    cases.append(('engine-lifted-warp', '/usr/bin/ai_engine 0 2 --user_data_dir=/mnt/UDISK', 'cnt = 1'))
    # under 500 KB, so it is copied for the upload and not packed again
    put(out / 'engine-second-camera' / USER / 'ai_image/flowdetect_img/FlowIrImage3.jpg', png(scene(np.random.default_rng([3]), 'tangle', 320, 480)))
    cases.append(('engine-second-camera', '/usr/bin/ai_engine 1 5 --user_data_dir=/mnt/UDISK', 'cnt = 1'))
    plate = scene(np.random.default_rng([5]), 'shapes')
    settings = {'templateImagePath': '/mnt/UDISK/plate.png', 'threshold': 0.8, 'scaleFactor': 0.5}
    for name, picture in (('there', plate), ('missing', scene(np.random.default_rng([6]), 'plain')), ('no-template', plate)):
        for program, place, command in (('detection', 'picture.jpg', '/usr/bin/detection /mnt/UDISK/picture.jpg /mnt/UDISK/marked.jpg plate'),
                                        ('engine', 'ai_image/main_capture.bmp', '/usr/bin/ai_engine 0 7 --user_data_dir=/mnt/UDISK')):
            folder = out / f'{program}-plate-{name}'
            put(folder / USER / place, png(picture))
            if name != 'no-template':
                put(folder / USER / 'plate.png', png(plate[525:700, 731:1008]))
            put(folder / 'usr/lib/yolov5/config/plate_config.json', json.dumps({'platform': {'templateMatching': settings}}).encode())
            cases.append((folder.name, command, 'result value -3' if name == 'no-template' else r'^label: '))
    chute = scene(np.random.default_rng([7]), 'shapes')
    changed = scene(np.random.default_rng([8]), 'tangle')
    for name, before, shows in (('same', chute, 'if_match: 1'), ('changed', changed, 'if_match: 0'), ('other-size', chute[:360], 'pre_img.size')):
        put(out / f'detection-waste-{name}' / USER / 'picture.jpg', png(chute))
        put(out / f'detection-waste-{name}' / USER / 'waste_pre_img.jpg', png(before))
        cases.append((f'detection-waste-{name}', '/usr/bin/detection /mnt/UDISK/picture.jpg /mnt/UDISK/marked.jpg waste', shows))
    sides = ('MINX', 'MINY', 'MINZ', 'MAXX', 'MAXY', 'MAXZ')
    for name, box in (('part', (20, 30, 0.2, 250, 150, 40)), ('no-box', ())):
        put(out / f'engine-cut-{name}' / USER / 'ai_image/main_capture.bmp', png(chute))
        put(out / f'engine-cut-{name}' / USER / 'part.gcode', ''.join(f';{side}:{value}\n' for side, value in zip(sides, box)).encode())
        put(out / f'engine-cut-{name}/blob_opt/parameter.xml', camera_settings().encode())
        cases.append((f'engine-cut-{name}', '/usr/bin/ai_engine 0 3 --user_data_dir=/mnt/UDISK --gcode_path=/mnt/UDISK/part.gcode --z_height=20', r'^z_height=20'))
    for name, draw, shows in (('marks', outlines, r'^End Position = 0'), ('no-marks', lambda rng: scene(rng, 'shapes', 1200, 1600), r'^End Position = -1')):
        folder = out / f'attention-{name}' / USER / 'ai_image/flow_pa_img'
        for i in range(5):
            put(folder / f'FlowIrImage{i}.jpg', png(draw(np.random.default_rng([4, i]))))
        for beside in ('draw', 'labels'):
            (folder / beside).mkdir()
        command = '/usr/bin/yolo_attention --devicepath=/mnt/UDISK/ai_image/flow_pa_img --type=F008 --debug=1 --result=1 --user_data_dir=/mnt/UDISK/'
        cases.append((f'attention-{name}', command, shows))
    common = out / 'common' / CONFIG
    common.mkdir(parents=True)
    (common / 'system_config.json').write_text(json.dumps({'device_info': {'model_str': 'Made Up'}, 'user_info': {'data_collect': 1}}))
    (common / 'system_version.json').write_text(json.dumps({'sys_version': '0.0.0'}))
    (out / 'common' / USER / 'pipe').mkdir()
    put(out / 'common/etc/appetc/alchemistp/config.json', json.dumps({'print_path_new': '/mnt/UDISK/pipe/list.json'}).encode())
    (out / 'cases').write_text(''.join('\t'.join(case) + '\n' for case in cases))


def without_times(data: bytes) -> bytes:
    for pattern, word in TIMES:
        data = pattern.sub(word, data)
    return data


def contents(folder: Path) -> dict[str, bytes]:
    """What a case left, by name; of an archive the names and check sums of what is in it."""
    found = {}
    for path in sorted(p for p in folder.rglob('*') if p.is_file()):
        name = without_times(str(path.relative_to(folder)).encode()).decode()
        if path.suffix == '.zip':
            with zipfile.ZipFile(path) as archive:
                found[name] = '\n'.join(f'{entry.filename} {entry.CRC:08x}' for entry in archive.infolist()).encode()
        else:
            found[name] = without_times(path.read_bytes())
    return found


def compare(stock: Path, ours: Path) -> int:
    differ = empty = 0
    cases = [line.split('\t') for line in (stock / 'cases').read_text().splitlines()]
    for name, _, shows in cases:
        first, second = contents(stock / name), contents(ours / name)
        console = first.get('console', b'').decode(errors='replace')
        if not console or not re.search(shows, console, re.MULTILINE):
            empty += 1
            print(f'{name}: stock does not come to {shows or "an output"!r}')
        wrong = [file for file in sorted(first.keys() | second.keys()) if first.get(file) != second.get(file)]
        differ += bool(wrong)
        for file in wrong:
            print(f'{name}: {file} differs' if file in first and file in second else f'{name}: {file} is in one of them only')
            if file == 'console':
                sides = [text.decode(errors='replace').splitlines() for text in (first[file], second.get(file, b''))]
                print('\n'.join(list(difflib.unified_diff(*sides, 'stock', 'ours', lineterm='', n=1))[:12]))
        if not wrong:
            print(f'{name}: same, {console.count(chr(10))} lines, {len(first) - 1} files')
    print(f'{len(cases)} cases, {differ} differ, {empty} come to nothing')
    return 1 if differ or empty or not cases else 0


if __name__ == '__main__':
    match sys.argv[1:]:
        case ['make', folder]:
            make(Path(folder))
        case ['compare', stock_folder, our_folder]:
            sys.exit(compare(Path(stock_folder), Path(our_folder)))
        case _:
            sys.exit(__doc__)
