"""Per-topic tables of one klippy.log, real or emulated, for comparing boots.

usage: boot_topics.py <klippy.log> [<topic> ...]   (default: every topic)

Times are seconds since the log's first `Start printer` line. Topics:
  identity     the MCUs klippy loaded and klippy's version
  motor        motor_control's discovery and bring-up lines
  flash_param  update_flash_param per stepper: key, parameter id, outcome; and the values the boards returned
  requests     each RS485 request (`retries = r, cmd = <bytes>`; r is the request's retry budget) to its
               `cmd[<bytes>] get response or timeout`: per command (its first four bytes), the count and the wait's
               median and maximum in ms
  auto_addr    auto_addr_wrapper's requests and timeouts, and the address table it logs
  box          GET_BOX_STATE's fields, each distinct value with its count
  unknown      replies Serial_485 could not match, by kind (first five bytes and length): count, first and last
               time, one example
  shapes       every logged message with numbers and bytes masked, by count
"""
import ast, collections, datetime, re, statistics, sys

ENTRY = re.compile(r'^\[(\w+)\] (\d{4}-\d\d-\d\d \d\d:\d\d:\d\d,\d{3}) \[\w+\] \[([^\]]*)\] (.*)$')
START = re.compile(r'Start printer at ')
TOPICS = ('identity', 'motor', 'flash_param', 'requests', 'auto_addr', 'box', 'unknown', 'shapes')


def entries(path):
    """(seconds since Start printer, level, caller, message) per log entry; continuation lines are skipped."""
    start = None
    for line in open(path, errors='replace'):
        if (m := ENTRY.match(line.rstrip('\n'))):
            at = datetime.datetime.strptime(m[2], '%Y-%m-%d %H:%M:%S,%f')
            if start is None and START.search(m[4]):
                start = at
            yield ((at - start).total_seconds() if start else None), m[1], m[3], m[4]


def identity(log):
    for _, _, _, msg in log:
        if msg.startswith(('Loaded MCU', 'Git version', 'Args:')) or 'Start printer at' in msg:
            print(f'  {msg[:200]}')


def motor(log):
    pattern = re.compile(r'motor addr|motors are normal|stall mode change|motor.*(error|fail|initializ)|MOTOR_', re.I)
    for t, _, caller, msg in log:
        if pattern.search(msg) and 'update_flash_param' not in msg and not caller.startswith('webhooks'):
            print(f'  {t:9.3f} [{caller}] {msg[:160]}')


def flash_param(log):
    """value_id is the parameter's id; a board's own value is logged only when read (ids 9, 10, 25), when it is not
    close to the configured one, and as a write's echo (motor_control_wrapper update_flash_param)."""
    stepper, outcome = None, re.compile(r'update_flash_param key:(\S+) value:(\S+) (.*)$')
    board = re.compile(r'stepper:(\d+) key:(\S+) precision:(\S+)\s+value:(\S+) (result_value:.*)$')
    for _, _, _, msg in log:
        if (m := re.search(r'update_flash_param stepper:(\d+)', msg)):
            stepper = m[1]
        elif (m := outcome.search(msg)):
            print(f'  {stepper}\t{m[1]}\tid {m[2]}\t{m[3]}')
        elif (m := board.search(msg)):
            print(f'  {m[1]}\t{m[2]}\tid {m[4]}\tprecision {m[3]} {m[5]}')


def requests(log):
    sent, waits = {}, collections.defaultdict(list)
    for t, _, _, msg in log:
        if (m := re.match(r'retries = \d+, cmd = (.*)$', msg)):
            sent[m[1]] = t
        elif (m := re.match(r'cmd\[(.*)\] get response or timeout$', msg)) and m[1] in sent:
            waits[' '.join(m[1].split()[:4])].append((t - sent.pop(m[1])) * 1000)
    for cmd, ms in sorted(waits.items()):
        print(f'  {cmd:24s} n={len(ms):4d} median={statistics.median(ms):7.1f} ms max={max(ms):7.1f} ms')


def auto_addr(log):
    counts = collections.Counter()
    for _, _, caller, msg in log:
        if caller.startswith('auto_addr_wrapper') or 'mb_addr_table' in msg or 'uniid' in msg.lower():
            counts[re.sub(r'(?<=params: )(\S+ \S+ \S+ \S+).*', r'\1 ...', msg)[:120]] += 1
    for msg, n in counts.most_common():
        print(f'  {n:5d}  {msg}')


def box(log):
    fields = collections.Counter()
    for _, _, _, msg in log:
        if (m := re.match(r'(Tn_data\[\S+|GET_BOX_STATE \S+|state): ?(.*)$', msg)):
            fields[(m[1], m[2][:80])] += 1
    for (field, value), n in sorted(fields.items()):
        print(f'  {n:5d}  {field}: {value}')


def unknown(log):
    kinds = {}
    for t, _, _, msg in log:
        if (m := re.search(r"Serial_485: got \{.*'#msg': (b'.*'|b\".*\"), '#name': '#unknown'", msg)):
            frame = ast.literal_eval(m[1])
            kind = f'{frame[:5].hex(" ")} len {len(frame)}'
            first, _, n, example = kinds.get(kind, (t, t, 0, frame))
            kinds[kind] = (first, t, n + 1, example)
    for kind, (first, last, n, example) in sorted(kinds.items()):
        print(f'  {n:5d}  {kind:22s} {first:9.3f}-{last:9.3f}  {example[:24].hex(" ")}')


def shapes(log):
    counts = collections.Counter()
    for _, level, caller, msg in log:
        shape = re.sub(r'\d+(\.\d+)?', '#', re.sub(r'\\x[0-9a-f]{2}|0x[0-9A-Fa-f]+', '#x', msg))
        counts[(level, re.sub(r':\d+$', '', caller), shape[:110])] += 1
    for (level, caller, shape), n in counts.most_common():
        print(f'  {n:5d}  {level} [{caller}] {shape}')


log = list(entries(sys.argv[1]))
for topic in sys.argv[2:] or TOPICS:
    print(f'== {topic}')
    globals()[topic]([entry for entry in log if entry[0] is not None])
