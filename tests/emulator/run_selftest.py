"""Self-test for run.sh, nothing emulated: K2_BOOT_E_STALL's and _ZMOTION's wiring, teardown, kill, environment
allowlist, the forms of K2_BOOT_USERDATA, _SILENT, _PROCD, _TTYS4, _SRAM_FILL, _PAGE_FILL, _485C, K2_PODMAN_NAME,
_MEMORY, _SHARES and _SWAP, the cidfile under TMPDIR, K2_BOOT_CFS=filament refused, the input check without
K2_BOOT_PROBE over every gates input, the halt wait, cold_ext's frame as its terminal reads it. Each case runs run.sh
on stubs recording what reaches them, its group killed at RUN_LIMIT and after; a check counts rather than times,
unless a deadline is the claim. A mutant fails its named case. usage: python3 tests/emulator/run_selftest.py"""
import contextlib, dataclasses, hashlib, os, re, shutil, signal, subprocess, sys, tempfile, time
from pathlib import Path

HERE = Path(__file__).resolve().parent
RUN = HERE / 'run.sh'
EMPTY = HERE / 'gcode/empty.gcode'
INPUTS = HERE / 'inputs_without_probe.txt'
REPO = HERE.parents[1]
sys.path.insert(0, str(HERE))
from run_c_check import BOOT_FRAME  # noqa: E402
GCODE_PATH = re.compile(r'[\w.${}-]+/[\w./${}-]+\.gcode')  # a repository path, its ${M} still in it
REACHED = '#!/bin/sh\necho "$0" >> "$K2_TEST_DIR/reached"\nexit 99\n'  # a stand-in that records being started
RUN_LIMIT = 210  # s: 3.5 times the slowest case (61 s, the Renode that ignores TERM), so only a hang reaches it
# each stub's environment names, read NUL-delimited as run.sh reads them, so a value's newline cannot pass as a name
NAMES_OF_ENV = r'''while IFS= read -r -d '' v; do printf '%s\n' "${v%%=*}"; done < /proc/$$/environ'''
RENODE = r'''#!/bin/bash
''' + NAMES_OF_ENV + r''' >> "$K2_TEST_DIR/renode.env"
e=${*: -1}
name=$(printf '%s' "$e" | cut -d'"' -f2)
# the TERM ignored as two Renodes did (vc_1, vc_2); SIG_IGN holds across the exec below
[ "$name" != "$K2_TEST_IGNORE_TERM" ] || { trap '' TERM; echo $$ > "$K2_TEST_DIR/ignoring.pid"; }
printf '%s\n' "$e" >> "$K2_TEST_DIR/renode.rec"
for p in $(printf '%s' "$e" | grep -o '@[^ ;"]*\.pty' | cut -c2-); do : > "$p"; done
log=$(printf '%s' "$e" | grep -o '\$log=@[^;]*' | cut -d@ -f2)
[ -z "$log" ] || printf '%s\n' 'motor_x/usart3: receiver polled' 'motor_y/usart3: receiver polled' \
  'motor_e/usart3: receiver polled' 'usart3: receiver polled' 'usart1: receiver armed' > "$log"
# K2_TEST_NO_Z: the z and z1 boards never poll and every machine ends here; run.sh's waits give up only once each of
# its Renodes is gone (bash's kill -0 succeeds while one lives)
[ -z "$K2_TEST_NO_Z" ] || exit 0
[ -z "$log" ] || printf '%s\n' 'motor_z/usart3: receiver polled' 'motor_z1/usart3: receiver polled' >> "$log"
# K2_BOOT_485C's bus process, its log named by logFile: every board polls its receiver and halts at its expiry, or
# under K2_TEST_HALTED only the boards it names halt
bus=$(printf '%s' "$e" | grep -o 'logFile @[^;]*' | cut -d@ -f2)
[ -z "$bus" ] || for m in mot81 mot82 mot83 mot84 mote; do
  printf '%s/usart3: receiver polled\n' "$m"
  [[ " ${K2_TEST_HALTED-mot81 mot82 mot83 mot84 mote} " != *" $m "* ]] ||
    printf '%s/iwdg: core halted at the reset\n' "$m"
done > "$bus"
# K2_TEST_SQUAT: this machine ends once run.sh waits in podman, and a squatter (a sleep any signal ends) takes its PID
# as soon as bash has reaped it, ns_last_pid naming the next PID in this namespace; podman waits for the squatter
if [ "$name" = "$K2_TEST_SQUAT" ]; then
  (exec < /dev/null
   while kill -0 $$ 2>/dev/null; do sleep 0.05; done
   until [ "$squatter" = $$ ]; do
     [ -z "$squatter" ] || kill "$squatter"
     echo $(($$ - 1)) > /proc/sys/kernel/ns_last_pid
     sleep infinity & squatter=$!
   done
   echo "$squatter" > "$K2_TEST_DIR/squatter.pid") &
  until [ -e "$K2_TEST_DIR/podman.rec" ]; do sleep 0.05; done
  exit 0
fi
# the monitor echoes each command; a BaudRate read gives 0x104's rate at 60 MHz, GetTimeSourceInfo ends with Quantum.
# Only the first read waits: a monitor answers in order, so every later answer comes after it as well. A boot_key read
# answers 0.1 s late, so a wait that ends at the time read's Quantum misses it
late=${K2_TEST_ANSWER_DELAY:-0}
while read -r command; do
  date +%s.%N >> "$K2_TEST_DIR/reads.rec"
  [ -z "$K2_TEST_SILENT" ] || continue
  echo "$command"
  case $command in
    *BaudRate) sleep "$late"; late=0; echo 0x00038571 ;;
    *'ReadWord 0x20001EC0') sleep 0.1; echo 0x8567 ;;
    *'mach set "'*) machine=$(printf '%s' "$command" | cut -d'"' -f2) ;;
    *'DumpBinary @'*) file=${command#*@}; printf '%s %s\n' "$machine" "$command" > "${file%% *}" ;;
    *GetTimeSourceInfo) sleep "$late"; late=0
      # the bus process logs on after the halts: a line at its first time read, inside the log size read after it
      [ -z "$bus" ] || [ -n "$timed" ] || { echo 'mot84/usart3: logged at the first time read' >> "$bus"; timed=1; }
      echo 'Elapsed Virtual Time: 00:00:07.383900000'
      echo 'Quantum: 00:00:00.000010000'
      echo answered >> "$K2_TEST_DIR/events.rec" ;;
  esac
done
# its FIFO closed, a Renode that ignored TERM lives on, as those two did for minutes
[ "$name" != "$K2_TEST_IGNORE_TERM" ] || exec sleep infinity
'''
# run.sh's teardown polls its consoles with tail -c: each such call is counted, then the real tail runs
TAIL = f'''#!/bin/bash
[ "$1" != -c ] || echo poll >> "$K2_TEST_DIR/events.rec"
exec {shutil.which('tail')} "$@"
'''
PODMAN = r'''#!/bin/bash
''' + NAMES_OF_ENV + r''' >> "$K2_TEST_DIR/podman.env"
printf '%s\n' "$*" >> "$K2_TEST_DIR/podman.rec"
echo "$PPID" >> "$K2_TEST_DIR/podman.ppid"
printf '%s' "$K2_TEST_NEWLINE" > "$K2_TEST_DIR/newline"
[ -z "$K2_TEST_SQUAT" ] || until [ -s "$K2_TEST_DIR/squatter.pid" ]; do sleep 0.05; done
'''
# K2_TEST_PAGE_SWAP's cp: the page dir changed after run.sh's page check (stray: a page added at the image copy, before
# the page copies; size: mot81.bin copied as 1279 bytes; link: mot81.bin now a symlink, which -P copies as one and
# plain cp as its target's 1280 bytes); other copies are cp's
PAGE_STRAY = 'mot85.bin'
CP_SWAP = r'''#!/bin/bash
src=${@: -2:1} dst=${@: -1}
if [ "$K2_TEST_PAGE_SWAP" = stray ]; then
  [[ $dst != */images/motor.bin ]] || head -c 1280 /dev/zero > "$K2_BOOT_PAGE_FILL/''' + PAGE_STRAY + r'''"
  PATH=${PATH#*:} exec cp "$@"
fi
[[ $src == */mot81.bin ]] || PATH=${PATH#*:} exec cp "$@"
if [ "$K2_TEST_PAGE_SWAP" = size ]; then head -c 1279 /dev/zero > "$dst"
elif [[ " $* " == *' -P '* ]]; then ln -s "$src" "$dst"
else head -c 1280 /dev/zero > "$dst"; fi
'''
# K2_TEST_HALTED's sleep: stop()'s halt-wait sleeps (0.5 s) counted, each logging every board's halt, so the wait ends
# without a clock; any other sleep the real one
SLEEP_HALTS = f'''#!/bin/bash
[ "$1" = 0.5 ] || exec {shutil.which('sleep')} "$@"
echo 0.5 >> "$K2_TEST_DIR/halt_sleeps"
printf '%s/iwdg: core halted at the reset\\n' mot81 mot82 mot83 mot84 mote >> "$K2_TEST_DIR/out/bus.renode.log"
'''
# K2_TEST_SQUAT's run.sh, in a PID namespace of its own: its PID 1 runs run.sh as a child, then writes whether the
# squatter outlived it (alive, no zombie); PID 1's exit ends every process in the namespace, the squatter with it
SQUAT = ['unshare', '--user', '--map-root-user', '--pid', '--fork', '--mount-proc', '--', 'bash', '-c', r'''"$@"
status=$?
{ read -r s < "/proc/$(cat "$K2_TEST_DIR/squatter.pid")/stat"; } 2>/dev/null && set -- ${s##*) } && [ "$1" != Z ] &&
  echo alive > "$K2_TEST_DIR/squatter.state"
exit $status''', 'squat']
STANDALONE = {'K2_BOOT_LIVE': '1', 'K2_BOOT_RS485': '1'}
PAIR = {**STANDALONE, 'K2_BOOT_PROBE': '1'}
SENSORLESS = {**PAIR, 'K2_BOOT_SENSORLESS': '1'}
ZMOTION = {**SENSORLESS, 'K2_BOOT_ZMOTION': '1'}
FLAG = {'K2_BOOT_E_STALL': '1'}
OWN_TMPDIR = 'own'  # a TMPDIR value run() swaps for a dir of its own under the case's scratch, never /tmp
INCLUDE, TERMINAL = 'include @motor_e_stall.resc;', 'include @BlockPtyTerminal.cs;'
VARS = ('$mote_image=@', 'mot0_022_C30-mot2_002_081.bin;', '$mote_pty=@', '/mote.pty;', '$mote_scenario=@',
        '/scenarios/motor_e.resc;')


@dataclasses.dataclass(frozen=True)
class Run:
    """What one run of run.sh did, as its stubs and its run dir recorded it; None where nothing was written."""
    ended: bool  # within RUN_LIMIT
    code: int
    output: str
    machines: dict[str, str]  # each Renode -e string, by machine name
    links: str | None
    out_made: bool
    out_names: list[str]
    after_first_read: float  # s from the first teardown read to run.sh's end
    polls_after: int | None  # run.sh's console polls after the last answer
    renode_env: set[str] | None
    podman_env: set[str] | None
    env_txt: list[str] | None
    given_names: set[str]  # what this process passed: HOME and LANG
    podman: list[str] | None
    podman_ppid: list[str] | None  # the stand-in podman's $PPID, run.sh's pid
    slot_txt: list[str] | None
    clock_txt: list[str] | None
    kill_txt: list[str] | None
    ignoring_pid: list[str] | None
    group_outlived: bool
    squatter_pid: list[str] | None
    squatter_alive: bool
    podman_newline: str | None
    images_txt: list[str] | None
    boot_key: list[str] | None
    bus_log_size: int | None
    flashes: dict[str, str]  # each flash_<board>.bin's text: the stub writes the machine selected and the command
    srams: dict[str, str]  # each sram_<board>.bin's text, as flashes
    fill_txt: list[str] | None
    page_txt: list[str] | None
    halt_sleeps: int  # stop()'s halt-wait sleeps, as K2_TEST_HALTED's stub sleep counts them
    tmpdir: str | None  # the TMPDIR the case gave run.sh
    ran_from: Path


def run(env, script=RUN, gcode: 'Path | tuple[str, str]' = EMPTY) -> Run:
    """script run on gcode (a path, or (file name, text) written for the run) under env and the stubs, from a scratch
    dir with a used unit's stand-in userdata; run.sh gets PATH, HOME and LANG from this process, nothing else of it."""
    with tempfile.TemporaryDirectory() as tmp:
        tmp = Path(tmp).resolve()
        if env.get('TMPDIR') == OWN_TMPDIR:
            env = {**env, 'TMPDIR': tempfile.mkdtemp(dir=tmp)}
        if not isinstance(gcode, Path):
            name, text = gcode
            (tmp / 'input').mkdir()
            gcode = tmp / 'input' / name
            gcode.write_text(text)
        # renode_stub, not renode, so a host watch that counts processes named renode sees real Renode alone
        for name, text in (('renode_stub', RENODE), ('podman', PODMAN), ('tail', TAIL),
                           *((('cp', CP_SWAP),) if 'K2_TEST_PAGE_SWAP' in env else ()),
                           *((('sleep', SLEEP_HALTS),) if 'K2_TEST_HALTED' in env else ())):
            (tmp / name).write_text(text)
            (tmp / name).chmod(0o755)
        (tmp / 'unit/config').mkdir(parents=True)
        (tmp / 'unit/config/z_pos.json').write_text('{"z_pos": 0.0}')
        (tmp / 'record').mkdir()
        for line in ('rs485', 'extruder'):
            (tmp / f'record/{line}.log').write_text('1.0 klippy f78104000e0280\n')
        base = {k: os.environ[k] for k in ('HOME', 'LANG') if k in os.environ}
        # a session of its own, so the kill reaches run.sh and every stub it started, and nothing else
        with subprocess.Popen([*(SQUAT if 'K2_TEST_SQUAT' in env else []),
                               'bash', script, tmp / 'out', gcode], cwd=tmp,
                              stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, start_new_session=True,
                              env={**base, **env, 'PATH': f'{tmp}:{os.environ["PATH"]}',
                                   'K2_RENODE': str(tmp / 'renode_stub'), 'K2_TEST_DIR': str(tmp)}) as proc:
            try:
                stdout, stderr = proc.communicate(timeout=RUN_LIMIT)
                ended = True
            except subprocess.TimeoutExpired:
                with contextlib.suppress(ProcessLookupError):  # the group ended between the timeout and the kill
                    os.killpg(proc.pid, signal.SIGKILL)
                stdout, stderr = proc.communicate()  # reaps run.sh and keeps the output it wrote before the kill
                ended = False
        end = time.time()
        try:  # a process of run.sh's group alive after it returned: a stub it did not end
            os.killpg(proc.pid, 0)
            left = True
        except ProcessLookupError:
            left = False
        with contextlib.suppress(ProcessLookupError):
            os.killpg(proc.pid, signal.SIGKILL)
        if env.get('K2_TEST_PAGE_SWAP') == 'stray':  # the stub's added page, out of the shared dir before the next run
            (Path(env['K2_BOOT_PAGE_FILL']) / PAGE_STRAY).unlink(missing_ok=True)

        def lines(name):
            return (tmp / name).read_text().splitlines() if (tmp / name).exists() else None
        strings = lines('renode.rec') or []
        machines = {s.split('"')[1]: s for s in strings if s.startswith('$name="')}
        machines.update({'bus': s for s in strings if s.startswith('path add @')})
        reads = lines('reads.rec')
        first = min(map(float, reads)) if reads else end
        events = lines('events.rec') or []
        last = max((i for i, event in enumerate(events) if event == 'answered'), default=None)
        renode_env, podman_env = lines('renode.env'), lines('podman.env')
        return Run(ended=ended, code=proc.returncode, output=stdout + stderr, machines=machines,
                   links=(tmp / 'out/links.txt').read_text() if (tmp / 'out/links.txt').exists() else None,
                   out_made=(tmp / 'out').exists(),
                   out_names=sorted(p.name for p in (tmp / 'out').iterdir()) if (tmp / 'out').exists() else [],
                   after_first_read=end - first,
                   polls_after=None if last is None else events[last + 1:].count('poll'),
                   renode_env=None if renode_env is None else set(renode_env),
                   podman_env=None if podman_env is None else set(podman_env),
                   env_txt=lines('out/env.txt'), given_names=set(base), podman=lines('podman.rec'),
                   podman_ppid=lines('podman.ppid'),
                   slot_txt=lines('out/slot.txt'), clock_txt=lines('out/clock.txt'),
                   kill_txt=lines('out/renode_kill.txt'),
                   ignoring_pid=lines('ignoring.pid'), group_outlived=left, squatter_pid=lines('squatter.pid'),
                   squatter_alive=(tmp / 'squatter.state').exists(),
                   podman_newline=(tmp / 'newline').read_text() if (tmp / 'newline').exists() else None,
                   images_txt=lines('out/images.txt'), boot_key=lines('out/boot_key.txt'),
                   bus_log_size=(tmp / 'out/bus.renode.log').stat().st_size
                   if (tmp / 'out/bus.renode.log').exists() else None,
                   flashes={p.name: p.read_text() for p in (tmp / 'out').glob('flash_*.bin')},
                   srams={p.name: p.read_text() for p in (tmp / 'out').glob('sram_*.bin')},
                   fill_txt=lines('out/fill.txt'), page_txt=lines('out/page.txt'),
                   halt_sleeps=len(lines('halt_sleeps') or []), tmpdir=env.get('TMPDIR'), ran_from=tmp)


def wired(host):
    """The checks for motor e inside `host`'s process, with BlockPtyTerminal.cs included `terminals` times there."""
    def check(result, terminals):
        machines = result.machines
        e = machines.get(host, '')
        return [(f'{host} includes motor_e_stall.resc', INCLUDE in e),
                (f"{host} sets motor e's image, PTY and scenario", all(v in e for v in VARS)),
                (f'{host} includes BlockPtyTerminal.cs {terminals} time(s)', e.count(TERMINAL) == terminals),
                ('no motor e process of its own', 'mote' not in machines)]
    return check


def apart(result, _):
    return [('nothing includes motor_e_stall.resc', not any('motor_e_stall' in s for s in result.machines.values())),
            ('motor e in a process of its own', 'mote' in result.machines)]


def zmotion(result, _):
    """The z and z1 boards in mcu's process: zmotion.resc right after sensorless.resc, each board's PTY and scenario,
    each PTY passed to podman under its own device name, no process of their own."""
    out, mcu, line = f'{result.ran_from}/out', result.machines.get('mcu', ''), ' '.join(result.podman or [])
    scenarios = (r'\$motor_z_scenario=@[^;]*/scenarios/motor_83\.resc;',
                 r'\$motor_z1_scenario=@[^;]*/scenarios/motor_84\.resc;')
    return [('mcu includes zmotion.resc right after sensorless.resc',
             'include @sensorless.resc; include @zmotion.resc;' in mcu),
            ("mcu sets z's and z1's PTY", f'$motor_z_pty=@{out}/mot83.pty;' in mcu
             and f'$motor_z1_pty=@{out}/mot84.pty;' in mcu),
            ("mcu sets z's and z1's scenario", all(re.search(s, mcu) for s in scenarios)),
            ('no mot83 or mot84 process of its own', not {'mot83', 'mot84'} & set(result.machines)),
            ('podman gets mot83.pty as /dev/mot83 and mot84.pty as /dev/mot84',
             f'{out}/mot83.pty:/dev/mot83 ' in line and f'{out}/mot84.pty:/dev/mot84 ' in line),
            ('the ports name the four boards once each',
             'K2_BOOT_RS485_PORTS= /dev/mot81 /dev/mot82 /dev/mot83 /dev/mot84 ' in line)]


def before_podman(result, _):
    return [('podman never started', result.podman is None)]


LINKS = 'mcu usart2 230769\nnozzle_mcu usart2 230769\nnozzle_mcu usart3 230769\n'
# a standalone run dir after the stubs: the names run.sh left before it awaited the answers, silent monitors or not;
# without K2_SLOT_KLIPPY_CPU, no slot.txt
NAMES = sorted(['clock.txt', 'env.txt', 'links.txt', 'nozzle_mcu.transparent.pty'] + [
    f'{m}.{s}' for m in ('mcu', 'mot81', 'mot82', 'mot83', 'mot84', 'mote', 'nozzle_mcu')
    for s in ('pty', 'renode.console', 'renode.in', 'renode.log')])


def answered(result, _):
    most = len(result.machines) + 1  # each console's one confirming poll, and one that straddled the last answer
    return [('links.txt holds every BaudRate read', result.links == LINKS),
            (f'run.sh stopped polling once the answers were in: {result.polls_after} polls after the last (at most '
             f'{most})', result.polls_after is not None and result.polls_after <= most)]


def silent(result, _):
    return [('links.txt empty', result.links == ''),
            (f'the run dir holds {len(NAMES)} names', result.out_names == NAMES),
            (f'run.sh killed Renode at the 10 s deadline ({result.after_first_read:.1f} s after the first read)',
             9 <= result.after_first_read < 15)]


def killed(result, _):
    """nozzle_mcu's stub ignores TERM: run.sh kills it by the PID it holds once its 60 s are out, and names it."""
    pid = result.ignoring_pid[0] if result.ignoring_pid else '?'
    line = f'Renode nozzle_mcu pid {pid}: alive 60 s after TERM, killed'
    return [(f'renode_kill.txt is {line!r} alone', result.kill_txt == [line]),
            ('run.sh printed it', line in result.output),
            # bash's SECONDS counts whole seconds, so run.sh's 60 s can end up to 1 s early
            (f'the KILL after the 60 s wait ({result.after_first_read:.1f} s after the first read)',
             result.after_first_read >= 59),
            ("nothing of run.sh's group left once it returned", not result.group_outlived)]


def squatted(result, _):
    """nozzle_mcu's stub ends and a squatter takes its PID before the teardown: run.sh signals and waits for none."""
    return [("a squatter on nozzle_mcu's PID before the teardown", result.squatter_pid is not None),
            ('the squatter alive after run.sh returned', result.squatter_alive),
            # a wait on the squatter takes the monitors' 10 s or the TERM's 60 s, and bash's SECONDS ends either up
            # to 1 s early
            (f'run.sh ended {result.after_first_read:.1f} s after the first read, waiting on nothing',
             result.after_first_read < 5)]


# names the allowlist drops: the three found in real runs, and two it passed before (LOGNAME, COLORTERM)
PLANTED = {'GITHUB_TOKEN': 'planted', 'OPENWEBUI_API_KEY': 'planted', 'SSH_AUTH_SOCK': '/planted', 'LOGNAME': 'planted',
           'COLORTERM': 'truecolor'}
# every allowlist name besides PATH and HOME, and a K2_ value whose newline would fake a planted name to a line reader
KEPT = {'USER': 'k2', 'XDG_RUNTIME_DIR': '/run/k2', 'CONTAINERS_STORAGE_CONF': '/k2.conf', 'DBUS_SESSION_BUS_ADDRESS': 'unix:path=/run/k2/bus', 'TERM': 'dumb',
        'LANGUAGE': 'en', 'LC_TIME': 'C', 'TZ': 'UTC', 'TMPDIR': '/test-unused', 'PYTHONHASHSEED': '0',
        'K2_TEST_NEWLINE': 'a\nGITHUB_TOKEN=x'}


def filtered(result, _):
    kept = set(KEPT) | set(STANDALONE) | result.given_names | {'PATH', 'K2_RENODE', 'K2_TEST_DIR'}
    seen = [('renode', result.renode_env), ('podman', result.podman_env),
            ('env.txt', None if result.env_txt is None else set(result.env_txt))]
    return ([(f'{where} lacks {" ".join(sorted(PLANTED))}', got is not None and not got & set(PLANTED))
             for where, got in seen]
            + [(f'{where} has the {len(kept)} names kept', got is not None and kept <= got) for where, got in seen]
            + [("env.txt is the stubs' names, sorted, bar bash's _",
                None not in (result.renode_env, result.podman_env)
                and result.env_txt == sorted(result.renode_env - {'_'}) == sorted(result.podman_env - {'_'})),
               ('K2_TEST_NEWLINE arrived whole', result.podman_newline == KEPT['K2_TEST_NEWLINE'])])


# CPU lists under 16: run.sh takes only CPUs the host has, and the selftest runs on hosts of 16 CPUs or more
SLOT2 = {'K2_SLOT_HELD': '2', 'K2_SLOT_KLIPPY_CPU': '2', 'K2_SLOT_CPUS': '0,6-7,11-13'}


def slotted(result, _):
    return [('podman passes K2_SLOT_KLIPPY_CPU into the container',
             result.podman is not None and all(' -e K2_SLOT_KLIPPY_CPU ' in line for line in result.podman)),
            (f'slot.txt {result.slot_txt}', result.slot_txt == ['slot 2 klippy CPU 2 cpus 0,6-7,11-13'])]


# a POSIX TZ string, no zone file needed: 5 h 30 min east of UTC
CLOCK_TZ = {'TZ': 'XYZ-5:30'}


def clocked(result, _):
    want = [f'host {os.uname().nodename} offset +0530']
    return [(f'clock.txt {result.clock_txt} (want {want})', result.clock_txt == want)]


def refused(result, _):
    return [('no Renode started', result.renode_env is None)]


def unmade(result, _):
    return [('no Renode started', result.renode_env is None), ('no run dir made', not result.out_made)]


NOT_NAMED = 'is not named in tests/emulator/inputs_without_probe.txt as homing no Z: it needs K2_BOOT_PROBE'
HOMES_Z = ('g28.gcode', 'G28\n')


def seeds(result):
    """podman's userdata arguments: whether K2_BOOT_USERDATA reached the container, and its /seed-userdata mounts."""
    lines = result.podman or []
    return (any(' -e K2_BOOT_USERDATA ' in line for line in lines),
            [word for line in lines for word in line.split() if word.endswith(':/seed-userdata:ro')])


def seeded(result, _):
    passed, mounts = seeds(result)
    want = f'{result.ran_from}/unit/config:/seed-userdata:ro'
    return [('podman passes K2_BOOT_USERDATA', passed), (f'one mount, {want}', mounts == [want])]


def unseeded(result, _):
    passed, mounts = seeds(result)
    return [('podman passes K2_BOOT_USERDATA', passed), ('no /seed-userdata mount', mounts == [])]


def started(result):
    """{machine: whether its Renode string ends by starting the emulation}."""
    return {name: string.rstrip().endswith(' start') for name, string in result.machines.items()}


def all_started(result, _):
    on = started(result)
    return [(f'all {len(on)} machines started', len(on) > 1 and all(on.values()))]


def silenced(result, _):
    on = started(result)
    return [('mcu loaded, never started', on.get('mcu') is False),
            ('every other machine started', len(on) > 1 and all(v for name, v in on.items() if name != 'mcu'))]


def procd_passed(result, _):
    return [('podman passes K2_BOOT_PROCD into the container',
             result.podman is not None and all(' -e K2_BOOT_PROCD ' in line for line in result.podman))]


def slot_cpus_passed(result, _):
    start = ' /usr/bin/taskset 0xf700 /bin/sh /harness/entry.sh'  # 8-10,12-14 and klippy's 15
    return [("podman passes K2_SLOT_CPUS and starts entry.sh under taskset on the slot's CPUs and klippy's",
             result.podman is not None and all(' -e K2_SLOT_CPUS ' in line and line.endswith(start)
                                               for line in result.podman))]


def ttys4_passed(result, _):
    return [('podman passes K2_BOOT_TTYS4 into the container',
             result.podman is not None and all(' -e K2_BOOT_TTYS4 ' in line for line in result.podman))]


def bus_played(result, _):
    lines = result.podman or []
    return [(f'podman gets {part}', bool(lines) and all(f' {part} ' in line for line in lines)) for part in (
        f'-v {result.ran_from}/record/rs485.log:/bus_record/rs485.log:ro',
        f'-v {result.ran_from}/record/extruder.log:/bus_record/extruder.log:ro',
        '-e K2_BOOT_RS485_PORTS=raw:/dev/played_rs485',
        '-e K2_BOOT_EXTRUDER_LINK=raw:/dev/nozzle_transparent raw:/dev/played_extruder')]


def podman_optioned(result, _):
    lines = result.podman or []
    return [('podman gets both options', bool(lines) and all(' --cap-add NET_ADMIN ' in line for line in lines))]


def plain_system(result, _):
    lines = result.podman or []
    return [("podman starts the image with linux/'s own script",
             bool(lines) and all(line.endswith(' sha256:0f bash /system/emulated_boot.sh') for line in lines)),
            ("no root filesystem and no message tables of stock's",
             bool(lines) and not any(' --rootfs ' in line or ':/dict:' in line for line in lines))]


def plain_system_pinned(result, _):
    start = ' sha256:0f /usr/bin/taskset 0xf700 bash /system/emulated_boot.sh'  # as slot_cpus_passed
    return [("podman starts the image's script under taskset on the slot's CPUs and klippy's",
             bool(result.podman) and all(line.endswith(start) for line in result.podman))]


def podman_limited(result, _):
    lines, ppids = result.podman or [], result.podman_ppid or []
    name = f'--name k2gate_b_{ppids[0]}' if len(ppids) == 1 else None
    return [("podman's --name is k2gate_b_<run.sh's pid>", bool(lines) and name is not None
             and all(f' {name} ' in f' {line} ' for line in lines)),
            ('podman gets --memory 2g', bool(lines) and all(' --memory 2g ' in f' {line} ' for line in lines))]


def podman_weighted(result, _):
    lines = result.podman or []
    return [(f'podman gets {flag}', bool(lines) and all(f' {flag} ' in f' {line} ' for line in lines))
            for flag in ('--memory 4g', '--cpu-shares 2', '--memory-swap 4g')]


def podman_unlimited(result, _):
    lines = result.podman or []
    return [('podman unnamed, uncapped and unweighted', bool(lines)
             and not any(f' {flag} ' in f' {line} ' for line in lines
                         for flag in ('--name', '--memory', '--cpu-shares', '--memory-swap')))]


def cid_under(directory=None):
    """The check that run.sh's cidfile lies under directory, or under the TMPDIR the case gave run.sh."""
    def check(result, _):
        under = directory or result.tmpdir
        lines = result.podman or []
        return [(f'the cidfile under {under}', bool(lines)
                 and all(f' --cidfile {under}/k2boot.' in f' {line} ' for line in lines))]
    return check


# run (c)'s image knobs: two of this folder's files as the images, both set, so no stock image is copied
IMAGES = {'K2_BOOT_MOTOR_IMAGE': str(HERE / 'renode/iwdg.repl'),
          'K2_BOOT_MOTE_IMAGE': str(HERE / 'renode/bus_board.resc')}
SUMS = {k: hashlib.sha256(Path(v).read_bytes()).hexdigest() for k, v in IMAGES.items()}


def copies(result, layout):
    """Each process holding a motor board, and the extruder board's, names the copy as its image; images.txt sums
    each board's copy."""
    out = f'{result.ran_from}/out/images'
    motor, mote = f'@{out}/motor.bin;', f'@{out}/mote.bin;'
    holders = {'own': ['mot81', 'mot82', 'mot83', 'mot84'], 'bus': ['bus'], 'pair': ['mcu', 'mot83', 'mot84'],
               'zpair': ['mcu']}[layout]
    want = sorted(f'{m} {out}/{"mote" if m == "mote" else "motor"}.bin '
                  f'{SUMS["K2_BOOT_MOTE_IMAGE" if m == "mote" else "K2_BOOT_MOTOR_IMAGE"]}'
                  for m in ('mot81', 'mot82', 'mot83', 'mot84', 'mote'))
    return [(f'{", ".join(holders)} load the motor copy', all(motor in result.machines.get(h, '') for h in holders)),
            ('the extruder board loads the extruder copy',
             mote in result.machines.get('bus' if layout == 'bus' else 'mote', '')),
            ('images.txt names each board and sums its copy', sorted(result.images_txt or []) == want)]


def bus(result, cold):
    string = result.machines.get('bus', '')
    gd32 = {'mcu', 'nozzle_mcu'} & set(result.machines)
    out = f'{result.ran_from}/out'
    links = [word in line for line in result.podman or [] for word in (
        f'--device {out}/mcu.pty:/dev/ttyS2.renode', f'--device {out}/nozzle_mcu.pty:/dev/ttyS3.renode',
        f'--device {out}/nozzle_mcu.transparent.pty:/dev/nozzle_transparent',
        '-e K2_BOOT_EXTRUDER_LINK=raw:/dev/nozzle_transparent /dev/mote')]
    return [('one bus process builds the five boards', string.count('include @bus_board.resc;') == 5),
            ('no board in a process of its own', not {'mot81', 'mote'} & set(result.machines)),
            ('cold: no GD32 MCU; warm: both' if cold else 'warm: both GD32 MCUs', gd32 == (set() if cold else
                                                                                         {'mcu', 'nozzle_mcu'})),
            ('cold: podman gets no GD32 PTY, transparent link or extruder link' if cold else
             'warm: podman gets both GD32 PTYs, the transparent link and the extruder link',
             bool(links) and (not any(links) if cold else all(links))),
            ('podman passes K2_BOOT_485C', all(' -e K2_BOOT_485C ' in line for line in result.podman or [''])),
            ('boot_key.txt reads every board after the halts', result.boot_key == [
                f'{m} 0x8567 {result.bus_log_size} 7.383900' for m in ('mot81', 'mot82', 'mot83', 'mot84', 'mote')]),
            ("each bus board's own flash dumped whole at the read", result.flashes == {
                f'flash_{m}.bin': f'{m} sysbus.flash DumpBinary @{result.ran_from}/out/flash_{m}.bin 0 0x78000\n'
                for m in ('mot81', 'mot82', 'mot83', 'mot84', 'mote')}),
            ('without K2_BOOT_SRAM_FILL or K2_BOOT_PAGE_FILL no load, SRAM dump, fill.txt or page.txt',
             'sysbus LoadBinary' not in string and not result.srams and result.fill_txt is None
             and result.page_txt is None)]


# K2_BOOT_SRAM_FILL's input, 131072 bytes, not one repeated byte, and a symlink to it; removed when the self-test ends
FILLS = tempfile.TemporaryDirectory()
FILL, FILL_LINK = Path(FILLS.name) / 'sram.bin', Path(FILLS.name) / 'link.bin'
FILL.write_bytes(bytes(range(256)) * 512)
FILL_LINK.symlink_to(FILL)
FILL_SUM = hashlib.sha256(FILL.read_bytes()).hexdigest()
# the same fill by a relative path from a case's scratch dir, run.sh's working directory: both lie in one temp dir
FILL_RELATIVE = str(Path('..', Path(FILLS.name).name, 'sram.bin'))


def filled(result, _):
    """Every bus board, each selected, loads the fill copy into its SRAM once all are built, right before start;
    fill.txt sums the copy; each board's SRAM dumped at the read."""
    copy = f'{result.ran_from}/out/images/sram.bin'
    boards = ('mot81', 'mot82', 'mot83', 'mot84', 'mote')
    loads = ''.join(f' mach set "{m}"; sysbus LoadBinary @{copy} 0x20000000;' for m in boards)
    return [('each board loads the copy into its SRAM after the last build, before start',
             result.machines.get('bus', '').endswith(f'include @bus_board.resc;{loads} start')),
            ('fill.txt sums the copy', result.fill_txt == [f'sram {copy} {FILL_SUM}']),
            ("each board's own SRAM dumped whole at the read", result.srams == {
                f'sram_{m}.bin': f'{m} sysbus.sram DumpBinary @{result.ran_from}/out/sram_{m}.bin 0 0x20000\n'
                for m in boards})]


# K2_BOOT_PAGE_FILL's inputs beside the fill: pages for mot81 and mot83 only, and one refused dir per rule
PAGES = Path(FILLS.name) / 'pages'
PAGED = ('mot81', 'mot83')
PAGES.mkdir()
for i, board in enumerate(PAGED):
    (PAGES / f'{board}.bin').write_bytes(bytes([i + 1]) * 1280)
PAGE_SUMS = {m: hashlib.sha256((PAGES / f'{m}.bin').read_bytes()).hexdigest() for m in PAGED}
PAGES_RELATIVE = str(Path('..', Path(FILLS.name).name, 'pages'))
PAGES_LINK = Path(FILLS.name) / 'pages_link'
PAGES_LINK.symlink_to(PAGES)
REFUSED_PAGES = {}  # rule: a dir that breaks it alone
for rule, name, make in (('short', 'mot81.bin', lambda p: p.write_bytes(bytes(1279))),
                         ('named', 'mot85.bin', lambda p: p.write_bytes(bytes(1280))),
                         ('file_link', 'mot81.bin', lambda p: p.symlink_to(PAGES / 'mot81.bin')),
                         ('empty', None, None)):
    REFUSED_PAGES[rule] = Path(FILLS.name) / f'pages_{rule}'
    REFUSED_PAGES[rule].mkdir()
    if make:
        make(REFUSED_PAGES[rule] / name)


def paged(result, _):
    """Each board with a page, and no other, loads its copy at 0x08022B00 once all are built, right before start;
    page.txt sums each copy."""
    out = f'{result.ran_from}/out/images'
    loads = ''.join(f' mach set "{m}"; sysbus LoadBinary @{out}/page_{m}.bin 0x08022B00;' for m in PAGED)
    return [('each board with a page loads its copy into its flash after the last build, before start',
             result.machines.get('bus', '').endswith(f'include @bus_board.resc;{loads} start')),
            ('page.txt sums each copy',
             sorted(result.page_txt or []) == [f'{m} {out}/page_{m}.bin {PAGE_SUMS[m]}' for m in PAGED])]


def bus_untimed(result, _):
    """The time and size fields only: the answers' wait may end at the late time answer, before the reads' values."""
    late = len('mot84/usart3: logged at the first time read\n')  # the stub's bus line at the time answer
    fields = [(f[0], f[2], f[3]) for f in (line.split() for line in result.boot_key or []) if len(f) == 4]
    return [("boot_key.txt: the time 'none' past its wait, the size from before the late answer", fields == [
        (m, str((result.bus_log_size or 0) - late), 'none') for m in ('mot81', 'mot82', 'mot83', 'mot84', 'mote')])]


def no_new_files(result, _):
    names = set(result.out_names)
    return [('no images/, images.txt or boot_key.txt', not names & {'images', 'images.txt', 'boot_key.txt'})]


RUNC_COLD = "K2_BOOT_485C=cold: the bus boards in one process on the knobs' copies, no GD32, boot_key read"
RUNC_UNTIMED = 'K2_BOOT_485C=cold, the time read answered 11 s late, past its 10 s wait: no time in boot_key.txt'
RUNC_COLD_EXT = "K2_BOOT_485C=cold_ext: as cold, the bus boards in one process, no GD32, boot_key read"
RUNC_HALT_WAIT = "K2_BOOT_485C=cold_ext, only the extruder board's halt logged: the halt wait ends without a sleep"
RUNC_HALT_LATE = "K2_BOOT_485C=cold_ext, the extruder board's halt logged late: the halt wait sleeps until it is"
PODMAN_WEIGHTED = 'K2_PODMAN_SHARES and K2_PODMAN_SWAP reach the klippy podman beside K2_PODMAN_MEMORY'
PODMAN_OPTIONED = 'K2_PODMAN_OPTIONS reach the klippy podman, split at blanks'
PLAYED = 'K2_BOOT_BUS_RECORD: both bus logs and the played ports reach the container'
PLAYED_TOO_MUCH = 'K2_BOOT_BUS_RECORD beside K2_BOOT_RS485, refused'
PLAYED_NOTHING = 'K2_BOOT_BUS_RECORD a folder without bus logs, refused'
RUNC_FILL = 'K2_BOOT_SRAM_FILL under K2_BOOT_485C=cold: each bus board on the fill copy before start, summed, dumped'
FILL_REFUSED = 'K2_BOOT_SRAM_FILL needs K2_BOOT_485C and is an absolute path to a regular 131072-byte file'
FILL_COLD = {**STANDALONE, **IMAGES, 'K2_BOOT_485C': 'cold'}
RUNC_PAGE = 'K2_BOOT_PAGE_FILL under K2_BOOT_485C=cold: each board with a page on its copy before start, summed'
PAGE_REFUSED = 'K2_BOOT_PAGE_FILL needs K2_BOOT_485C and is an absolute path to a directory, not a symlink'
PAGE_SWAPPED = 'K2_BOOT_PAGE_FILL: mot81 changed between its check and its copy'
PAGE_ADDED = 'K2_BOOT_PAGE_FILL: a page added after the check, not copied: page.txt and the loads as without it'
SLOT_CPUS = "K2_SLOT_CPUS: entry.sh starts on the slot's CPUs and klippy's, which pin_helpers.sh gets"
SLOT_CPUS_REFUSED = 'K2_SLOT_CPUS outside its pattern, refused'
SLOT_CPUS_LACKED = 'K2_SLOT_CPUS naming a CPU this host lacks, refused'
SLOT_CPUS_DOWNWARD = 'K2_SLOT_CPUS with a range downward, refused'
SLOT_CPUS_ZERO = 'K2_SLOT_CPUS with a leading zero, refused'
PLAIN_PINNED = "K2_BOOT_SYSTEM with K2_SLOT_CPUS: the plain Linux starts on the slot's CPUs and klippy's"
CLOCKED = "standalone under TZ XYZ-5:30: clock.txt names this host and offset +0530"
ZMOTION_PAIR = "PROBE pair with ZMOTION: z and z1 in mcu's process, under their device names"
ZMOTION_REFUSED = 'K2_BOOT_ZMOTION without K2_BOOT_SENSORLESS, refused, nothing made'
ZMOTION_WAIT = 'ZMOTION, the machines end before z or z1 polls its receiver: run.sh ends, podman never started'
ZMOTION_IMAGES = 'the image knobs under ZMOTION: mcu loads the motor copy for all four boards'
CASES = [  # (name, environment, exit status, a line run.sh must print, the string checks, BlockPtyTerminal count)
    ('standalone, no flag', STANDALONE, 0, None, apart, 0),
    ('standalone, flagged', {**STANDALONE, **FLAG}, 0, None, wired('nozzle_mcu'), 1),
    ('PROBE pair, no flag', PAIR, 0, None, apart, 0),
    ('PROBE pair, flagged', {**PAIR, **FLAG}, 0, None, wired('mcu'), 1),
    ('PROBE pair with SENSORLESS, flagged: sensorless.resc brings BlockPtyTerminal.cs', {**SENSORLESS, **FLAG}, 0,
     None, wired('mcu'), 0),
    (ZMOTION_PAIR, ZMOTION, 0, None, zmotion, 0),
    (ZMOTION_REFUSED, {**PAIR, 'K2_BOOT_ZMOTION': '1'}, 2, 'K2_BOOT_ZMOTION needs K2_BOOT_SENSORLESS', unmade, 0),
    (ZMOTION_WAIT, {**ZMOTION, 'K2_TEST_NO_Z': '1'}, 1, None, before_podman, 0),
    ('flag other than 1', {**STANDALONE, 'K2_BOOT_E_STALL': '2'}, 2, 'K2_BOOT_E_STALL is 1', None, 0),
    ('flag without K2_BOOT_RS485', {'K2_BOOT_LIVE': '1', **FLAG}, 2,
     'K2_BOOT_E_STALL needs K2_BOOT_LIVE and K2_BOOT_RS485', None, 0),
    ('flag without K2_BOOT_LIVE', {'K2_BOOT_RS485': '1', **FLAG}, 2,
     'K2_BOOT_E_STALL needs K2_BOOT_LIVE and K2_BOOT_RS485', None, 0),
    ('standalone, each monitor read answered 1.5 s late (1 s loses one)',
     {**STANDALONE, 'K2_TEST_ANSWER_DELAY': '1.5'}, 0, None, answered, 0),
    ('PROBE pair, nozzle_mcu read in mcu\'s process, each read answered 1.5 s late',
     {**PAIR, 'K2_TEST_ANSWER_DELAY': '1.5'}, 0, None, answered, 0),
    ('standalone, monitors that never answer', {**STANDALONE, 'K2_TEST_SILENT': '1'}, 0, None, silent, 0),
    ('standalone, nozzle_mcu ignores TERM (vc_1, vc_2)', {**STANDALONE, 'K2_TEST_IGNORE_TERM': 'nozzle_mcu'}, 0, None,
     killed, 0),
    ("standalone, nozzle_mcu's PID held by another process once bash reaped it",
     {**STANDALONE, 'K2_TEST_SQUAT': 'nozzle_mcu'}, 0, None, squatted, 0),
    ('standalone, planted names in the environment', {**STANDALONE, **PLANTED, **KEPT}, 0, None, filtered, 0),
    ('standalone in slot 2', {**STANDALONE, **SLOT2}, 0, None, slotted, 0),
    (CLOCKED, {**STANDALONE, **CLOCK_TZ}, 0, None, clocked, 0),
    ('klippy CPU with a leading zero', {**STANDALONE, **SLOT2, 'K2_SLOT_KLIPPY_CPU': '02'}, 2,
     "K2_SLOT_KLIPPY_CPU is one of this host's CPU numbers", None, 0),
    ('klippy CPU this host lacks', {**STANDALONE, **SLOT2, 'K2_SLOT_KLIPPY_CPU': '4096'}, 2,
     "K2_SLOT_KLIPPY_CPU is one of this host's CPU numbers", None, 0),
    ('the cut stand-in\'s K2_BOOT_CFS=filament, refused',
     {**STANDALONE, 'K2_BOOT_CFS': 'filament', 'K2_BOOT_TOOLHEAD': 'empty', 'K2_BOOT_USERDATA': '1'}, 2,
     'K2_BOOT_CFS=filament went with the cut stand-in: use K2_BOOT_CFS=filament_a with K2_BOOT_CUTTER=1', refused, 0),
    ("K2_BOOT_USERDATA a used unit's directory: its config/ mounted", {**STANDALONE, 'K2_BOOT_USERDATA': 'unit'}, 0,
     None, seeded, 0),
    ('K2_BOOT_USERDATA=1: the empty dirs alone, as before', {**STANDALONE, 'K2_BOOT_USERDATA': '1'}, 0, None, unseeded,
     0),
    ('K2_BOOT_USERDATA a directory without config/, refused', {**STANDALONE, 'K2_BOOT_USERDATA': 'unit/config'}, 2,
     'K2_BOOT_USERDATA is 1 or a directory with config/', refused, 0),
    ('standalone: every machine started (K2_BOOT_SILENT unset)', STANDALONE, 0, None, all_started, 0),
    ('K2_BOOT_SILENT=mcu: mcu loaded, never started', {**STANDALONE, 'K2_BOOT_SILENT': 'mcu'}, 0, None, silenced, 0),
    ('K2_BOOT_SILENT other than mcu, refused', {**STANDALONE, 'K2_BOOT_SILENT': 'nozzle_mcu'}, 2,
     'K2_BOOT_SILENT is mcu', refused, 0),
    ('K2_BOOT_SILENT in the PROBE pair, refused', {**PAIR, 'K2_BOOT_SILENT': 'mcu'}, 2,
     'K2_BOOT_SILENT needs K2_BOOT_LIVE, without K2_BOOT_PROBE', refused, 0),
    ('K2_BOOT_PROCD=1 reaches the container', {**STANDALONE, 'K2_BOOT_PROCD': '1'}, 0, None, procd_passed, 0),
    ('K2_BOOT_PROCD other than 1, refused', {**STANDALONE, 'K2_BOOT_PROCD': 'yes'}, 2, 'K2_BOOT_PROCD is 1', refused,
     0),
    (SLOT_CPUS, {**STANDALONE, 'K2_SLOT_CPUS': '8-10,12-14', 'K2_SLOT_KLIPPY_CPU': '15'}, 0, None, slot_cpus_passed, 0),
    (SLOT_CPUS_REFUSED, {**STANDALONE, 'K2_SLOT_CPUS': '8-'}, 2, 'K2_SLOT_CPUS is a CPU list', refused, 0),
    (SLOT_CPUS_LACKED, {**STANDALONE, 'K2_SLOT_CPUS': '1,4096'}, 2, 'K2_SLOT_CPUS is a CPU list', refused, 0),
    (SLOT_CPUS_DOWNWARD, {**STANDALONE, 'K2_SLOT_CPUS': '3-1'}, 2, 'K2_SLOT_CPUS is a CPU list', refused, 0),
    (SLOT_CPUS_ZERO, {**STANDALONE, 'K2_SLOT_CPUS': '01'}, 2, 'K2_SLOT_CPUS is a CPU list', refused, 0),
    ('without K2_BOOT_PROBE, an input named in inputs_without_probe.txt runs', STANDALONE, 0, None, all_started, 0,
     HERE / 'gcode/thermal_heat.gcode'),
    ('without K2_BOOT_PROBE, an input not named there: refused, nothing made', STANDALONE, 2, NOT_NAMED, unmade, 0,
     HOMES_Z),
    ('without K2_BOOT_PROBE, a named file changed: refused', STANDALONE, 2, NOT_NAMED, unmade, 0,
     ('empty.gcode', 'G28\n')),
    ("without K2_BOOT_PROBE, a named file's content under another name: refused", STANDALONE, 2, NOT_NAMED, unmade, 0,
     ('other.gcode', '')),
    ('with K2_BOOT_PROBE, an input not named there runs', PAIR, 0, None, all_started, 0, HOMES_Z),
    ('K2_BOOT_TTYS4=1 reaches the container', {**STANDALONE, 'K2_BOOT_TTYS4': '1'}, 0, None, ttys4_passed, 0),
    (PLAYED, {'K2_BOOT_LIVE': '1', 'K2_BOOT_BUS_RECORD': 'record'}, 0, None, bus_played, 0),
    (PLAYED_TOO_MUCH, {**STANDALONE, 'K2_BOOT_BUS_RECORD': 'record'}, 2, 'K2_BOOT_BUS_RECORD needs K2_BOOT_LIVE', refused, 0),
    (PLAYED_NOTHING, {'K2_BOOT_LIVE': '1', 'K2_BOOT_BUS_RECORD': 'unit'}, 2, 'K2_BOOT_BUS_RECORD needs K2_BOOT_LIVE', refused, 0),
    (PODMAN_OPTIONED, {**STANDALONE, 'K2_PODMAN_OPTIONS': '--cap-add NET_ADMIN'}, 0, None, podman_optioned, 0),
    ('K2_BOOT_SYSTEM starts the plain Linux', {**STANDALONE, 'K2_BOOT_SYSTEM': 'sha256:0f'}, 0, None, plain_system, 0),
    (PLAIN_PINNED, {**STANDALONE, 'K2_BOOT_SYSTEM': 'sha256:0f', 'K2_SLOT_CPUS': '8-10,12-14', 'K2_SLOT_KLIPPY_CPU': '15'}, 0,
     None, plain_system_pinned, 0),
    ('K2_BOOT_SYSTEM without K2_BOOT_LIVE, refused', {'K2_BOOT_SYSTEM': 'sha256:0f'}, 2, 'K2_BOOT_SYSTEM needs K2_BOOT_LIVE', refused,
     0),
    ('K2_BOOT_TTYS4 other than 1, refused', {**STANDALONE, 'K2_BOOT_TTYS4': 'yes'}, 2, 'K2_BOOT_TTYS4 is 1', refused,
     0),
    ('K2_PODMAN_NAME and K2_PODMAN_MEMORY reach the klippy podman',
     {**STANDALONE, 'K2_PODMAN_NAME': 'k2gate_b', 'K2_PODMAN_MEMORY': '2g'}, 0, None, podman_limited, 0),
    ('K2_PODMAN_* unset: the klippy podman unnamed and uncapped, as before', STANDALONE, 0, None, podman_unlimited, 0),
    ('K2_PODMAN_NAME outside its pattern, refused, nothing made', {**STANDALONE, 'K2_PODMAN_NAME': 'Bad'}, 2,
     'K2_PODMAN_NAME is', unmade, 0),
    ('K2_PODMAN_MEMORY outside its pattern, refused, nothing made', {**STANDALONE, 'K2_PODMAN_MEMORY': '2G'}, 2,
     'K2_PODMAN_MEMORY is', unmade, 0),
    (PODMAN_WEIGHTED, {**STANDALONE, 'K2_PODMAN_MEMORY': '4g', 'K2_PODMAN_SHARES': '2', 'K2_PODMAN_SWAP': '4g'}, 0,
     None, podman_weighted, 0),
    ('K2_PODMAN_SHARES outside its pattern, refused, nothing made', {**STANDALONE, 'K2_PODMAN_SHARES': '0'}, 2,
     'K2_PODMAN_SHARES is', unmade, 0),
    ('K2_PODMAN_SWAP outside its pattern, refused, nothing made',
     {**STANDALONE, 'K2_PODMAN_MEMORY': '4g', 'K2_PODMAN_SWAP': '4G'}, 2, 'K2_PODMAN_SWAP is', unmade, 0),
    ('K2_PODMAN_SWAP without K2_PODMAN_MEMORY, refused, nothing made', {**STANDALONE, 'K2_PODMAN_SWAP': '4g'}, 2,
     'K2_PODMAN_SWAP is <n>[kmg] and needs K2_PODMAN_MEMORY', unmade, 0),
    ('TMPDIR set: the cidfile under it', {**STANDALONE, 'TMPDIR': OWN_TMPDIR}, 0, None, cid_under(), 0),
    ('TMPDIR unset: the cidfile under /tmp, as before', STANDALONE, 0, None, cid_under('/tmp'), 0),
    (RUNC_COLD, {**STANDALONE, **IMAGES, 'K2_BOOT_485C': 'cold'}, 0, None,
     lambda r, _: copies(r, 'bus') + bus(r, True), 0),
    (RUNC_UNTIMED, {**STANDALONE, **IMAGES, 'K2_BOOT_485C': 'cold', 'K2_TEST_ANSWER_DELAY': '11'}, 0, None, bus_untimed,
     0),
    (RUNC_COLD_EXT, {**STANDALONE, **IMAGES, 'K2_BOOT_485C': 'cold_ext'}, 0, None,
     lambda r, _: copies(r, 'bus') + bus(r, True), 0),
    (RUNC_HALT_WAIT, {**STANDALONE, **IMAGES, 'K2_BOOT_485C': 'cold_ext', 'K2_TEST_HALTED': 'mote'}, 0, None,
     lambda r, _: [('the halt wait slept 0 times', r.halt_sleeps == 0)], 0),
    (RUNC_HALT_LATE, {**STANDALONE, **IMAGES, 'K2_BOOT_485C': 'cold_ext', 'K2_TEST_HALTED': 'mot81 mot82 mot83 mot84'},
     0, None, lambda r, _: [('the halt wait slept once, for the extruder board', r.halt_sleeps == 1)], 0),
    ('K2_BOOT_485C=warm: the GD32 MCUs beside the bus process', {**STANDALONE, **IMAGES, 'K2_BOOT_485C': 'warm'}, 0,
     None, lambda r, _: bus(r, False), 0),
    ('the image knobs alone: each board in its own process loads its copy', {**STANDALONE, **IMAGES}, 0, None,
     lambda r, _: copies(r, 'own'), 0),
    ('the image knobs under SENSORLESS: the pair loads the motor copy', {**SENSORLESS, **IMAGES}, 0, None,
     lambda r, _: copies(r, 'pair'), 0),
    (ZMOTION_IMAGES, {**ZMOTION, **IMAGES}, 0, None, lambda r, _: copies(r, 'zpair'), 0),
    ('no run (c) knob: no new file', STANDALONE, 0, None, no_new_files, 0),
    ('K2_BOOT_MOTOR_IMAGE without K2_BOOT_RS485, refused', {'K2_BOOT_LIVE': '1', **IMAGES}, 2,
     'K2_BOOT_MOTOR_IMAGE needs K2_BOOT_RS485 and is an absolute path to a regular file', refused, 0),
    ('K2_BOOT_MOTE_IMAGE a relative path to a file, refused',
     {**STANDALONE, **IMAGES, 'K2_BOOT_MOTE_IMAGE': 'unit/config/z_pos.json'}, 2,
     'K2_BOOT_MOTE_IMAGE needs K2_BOOT_RS485 and is an absolute path to a regular file', refused, 0),
    ('K2_BOOT_485C other than cold, warm or cold_ext, refused', {**STANDALONE, **IMAGES, 'K2_BOOT_485C': 'hot'}, 2,
     'K2_BOOT_485C is cold, warm or cold_ext', refused, 0),
    ('K2_BOOT_485C in the PROBE pair, refused', {**PAIR, **IMAGES, 'K2_BOOT_485C': 'cold'}, 2,
     'K2_BOOT_485C needs K2_BOOT_LIVE and K2_BOOT_RS485, without K2_BOOT_PROBE', refused, 0),
    ('K2_BOOT_485C without K2_BOOT_LIVE, refused', {'K2_BOOT_RS485': '1', **IMAGES, 'K2_BOOT_485C': 'cold'}, 2,
     'K2_BOOT_485C needs K2_BOOT_LIVE and K2_BOOT_RS485', refused, 0),
    (RUNC_FILL, {**FILL_COLD, 'K2_BOOT_SRAM_FILL': str(FILL)}, 0, None,
     lambda r, _: copies(r, 'bus') + filled(r, _), 0),
    ('K2_BOOT_SRAM_FILL without K2_BOOT_485C, refused, nothing made',
     {**STANDALONE, **IMAGES, 'K2_BOOT_SRAM_FILL': str(FILL)}, 2, FILL_REFUSED, unmade, 0),
    ('K2_BOOT_SRAM_FILL a relative path to a file, refused, nothing made',
     {**FILL_COLD, 'K2_BOOT_SRAM_FILL': FILL_RELATIVE}, 2, FILL_REFUSED, unmade, 0),
    ('K2_BOOT_SRAM_FILL a symlink, refused, nothing made', {**FILL_COLD, 'K2_BOOT_SRAM_FILL': str(FILL_LINK)}, 2,
     FILL_REFUSED, unmade, 0),
    ('K2_BOOT_SRAM_FILL not 131072 bytes, refused, nothing made',
     {**FILL_COLD, 'K2_BOOT_SRAM_FILL': IMAGES['K2_BOOT_MOTOR_IMAGE']}, 2, FILL_REFUSED, unmade, 0),
    (RUNC_PAGE, {**FILL_COLD, 'K2_BOOT_PAGE_FILL': str(PAGES)}, 0, None,
     lambda r, _: copies(r, 'bus') + paged(r, _), 0),
    ('K2_BOOT_PAGE_FILL without K2_BOOT_485C, refused, nothing made',
     {**STANDALONE, **IMAGES, 'K2_BOOT_PAGE_FILL': str(PAGES)}, 2, PAGE_REFUSED, unmade, 0),
    ('K2_BOOT_PAGE_FILL a relative path to a dir, refused, nothing made',
     {**FILL_COLD, 'K2_BOOT_PAGE_FILL': PAGES_RELATIVE}, 2, PAGE_REFUSED, unmade, 0),
    ('K2_BOOT_PAGE_FILL a symlink to a dir, refused, nothing made', {**FILL_COLD, 'K2_BOOT_PAGE_FILL': str(PAGES_LINK)},
     2, PAGE_REFUSED, unmade, 0),
    ("K2_BOOT_PAGE_FILL a symlink to a dir written with a trailing '/', refused, nothing made",
     {**FILL_COLD, 'K2_BOOT_PAGE_FILL': f'{PAGES_LINK}/'}, 2, PAGE_REFUSED, unmade, 0),
    ('K2_BOOT_PAGE_FILL: a page cut short between its check and its copy, refused',
     {**FILL_COLD, 'K2_BOOT_PAGE_FILL': str(PAGES), 'K2_TEST_PAGE_SWAP': 'size'}, 2, PAGE_SWAPPED, None, 0),
    ('K2_BOOT_PAGE_FILL: a page turned symlink between its check and its copy, refused',
     {**FILL_COLD, 'K2_BOOT_PAGE_FILL': str(PAGES), 'K2_TEST_PAGE_SWAP': 'link'}, 2, PAGE_SWAPPED, None, 0),
    (PAGE_ADDED, {**FILL_COLD, 'K2_BOOT_PAGE_FILL': str(PAGES), 'K2_TEST_PAGE_SWAP': 'stray'}, 0, None, paged, 0),
    ('K2_BOOT_PAGE_FILL with a page not 1280 bytes, refused, nothing made',
     {**FILL_COLD, 'K2_BOOT_PAGE_FILL': str(REFUSED_PAGES['short'])}, 2, PAGE_REFUSED, unmade, 0),
    ('K2_BOOT_PAGE_FILL with a page named for no board, refused, nothing made',
     {**FILL_COLD, 'K2_BOOT_PAGE_FILL': str(REFUSED_PAGES['named'])}, 2, PAGE_REFUSED, unmade, 0),
    ('K2_BOOT_PAGE_FILL with a page a symlink, refused, nothing made',
     {**FILL_COLD, 'K2_BOOT_PAGE_FILL': str(REFUSED_PAGES['file_link'])}, 2, PAGE_REFUSED, unmade, 0),
    ('K2_BOOT_PAGE_FILL an empty dir, refused, nothing made',
     {**FILL_COLD, 'K2_BOOT_PAGE_FILL': str(REFUSED_PAGES['empty'])}, 2, PAGE_REFUSED, unmade, 0),
]
GATES_PASS = "every tests/klipper/*_gates.sh boot input passes run.sh's probe guard, read-only"


def gate_inputs(gates, root):
    """{gate script: (its boot inputs as paths under root, whether it sets K2_BOOT_PROBE)}, from its lines that are no
    comment: each .gcode path with ${M} as the script's M= gives it."""
    found = {}
    for script in sorted(gates.glob('*_gates.sh')):
        code = [line for line in script.read_text().splitlines() if not line.lstrip().startswith('#')]
        module = next((line[2:] for line in code if re.fullmatch(r'M=\w+', line)), '')
        paths = sorted({path.replace('${M}', module) for line in code for path in GCODE_PATH.findall(line)})
        found[script.name] = ([root / path for path in paths], any('K2_BOOT_PROBE' in line for line in code))
    return found


def guarded(script, gcode):
    """Whether run.sh (script) let gcode past its probe guard with K2_BOOT_PROBE unset, and its output: an out dir that
    exists stops it at its mkdir right after the guard; podman and renode stand-ins record anything later."""
    with tempfile.TemporaryDirectory() as tmp:
        tmp = Path(tmp)
        for name in ('podman', 'renode_stub'):
            (tmp / name).write_text(REACHED)
            (tmp / name).chmod(0o755)
        (tmp / 'out').mkdir()
        done = subprocess.run(['bash', script, tmp / 'out', gcode], cwd=tmp, capture_output=True, text=True,
                              timeout=60, env={'PATH': f'{tmp}:{os.environ["PATH"]}', 'K2_TEST_DIR': str(tmp),
                                               'K2_RENODE': str(tmp / 'renode_stub')})
        output = done.stdout + done.stderr
        return (done.returncode == 1 and 'File exists' in output and NOT_NAMED not in output
                and not (tmp / 'reached').exists()), output


def gate_check(script=RUN, gates=REPO / 'tests/klipper', root=REPO):
    """(every gate's boot input passes, none sets K2_BOOT_PROBE: the guard applies as read here; the detail)."""
    found, faults = gate_inputs(gates, root), []
    for gate, (paths, probe) in found.items():
        if probe:
            faults.append(f'{gate} sets K2_BOOT_PROBE: teach this test its environment')
        faults += [f'{gate}: {path.relative_to(root)} refused: {output.strip()[-160:]}'
                   for path, (passed, output) in ((path, guarded(script, path)) for path in paths) if not passed]
    inputs = sum(len(paths) for paths, _ in found.values())
    return bool(found) and not faults, f'{len(found)} gates, {inputs} inputs' + ''.join(f'; {f}' for f in faults)


def planted_checks():
    """gate_check() on planted gate scripts: one that sets K2_BOOT_PROBE and one whose input is not named fail it."""
    results = []
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        (root / 'tests/klipper').mkdir(parents=True)
        for path, text in (('input/g28.gcode', 'G28\n'), ('tests/emulator/gcode/empty.gcode', '')):
            (root / path).parent.mkdir(parents=True)
            (root / path).write_text(text)
        for name, text in (('a gate that sets K2_BOOT_PROBE fails the gate check until this test reads its env',
                            'M=x\nexport K2_BOOT_PROBE=1\n'
                            'tests/emulator/run.sh "$OUT/b" tests/emulator/gcode/empty.gcode\n'),
                           ('a gate whose boot input is not named fails the gate check',
                            'M=x\ntests/emulator/run.sh "$OUT/b" input/g28.gcode\n')):
            (root / 'tests/klipper/x_gates.sh').write_text(text)
            passed, detail = gate_check(gates=root / 'tests/klipper', root=root)
            results.append((name, not passed, detail))
    return results


EXT_FRAME = "cold_ext: send_ext, under the host's sh, writes the tool's frame as one chunk in the terminal's form"
EXT_CALL = 'send_ext /out/mote_frame.bin /dev/mote;'


def terminal_chunks(data):
    """BlockPtyTerminal.cs's read loop over data: its chunks as (idle flag set, bytes), and the bytes it still holds."""
    chunks = []
    while len(data) >= 3 and len(data) >= 3 + (length := data[1] | data[2] << 8):
        chunks.append((data[0] != 0, data[3:3 + length]))
        data = data[3 + length:]
    return chunks, data


def ext_frame_check(script=RUN):
    """(entry.sh beside script: its cold_ext send, run on two plain files, keeps the tool's frame and writes it as one
    idle-flagged chunk with nothing held, called once on mote_frame.bin and /dev/mote; the detail)."""
    text = (script.parent / 'entry.sh').read_text()
    defined = [line for line in text.splitlines() if line.startswith('send_ext() {')]
    if len(defined) != 1 or text.count(EXT_CALL) != 1:
        return False, f'{len(defined)} send_ext definitions, {text.count(EXT_CALL)} calls {EXT_CALL!r}'
    with tempfile.TemporaryDirectory() as tmp:
        kept, link = Path(tmp) / 'mote_frame.bin', Path(tmp) / 'mote'
        done = subprocess.run(['sh', '-c', f'{defined[0]}\nsend_ext "$1" "$2"', 'sh', kept, link], capture_output=True,
                              timeout=10)
        written = kept.read_bytes() if kept.is_file() else b''
        chunks, held = terminal_chunks(link.read_bytes() if link.is_file() else b'')
    ok = done.returncode == 0 and written == BOOT_FRAME and chunks == [(True, BOOT_FRAME)] and not held
    return ok, (f'sh exit {done.returncode}, kept {written.hex() or "none"}, chunks '
                f'{[(idle, chunk.hex()) for idle, chunk in chunks]}, held {held.hex() or "none"}')


HALT_LISTS = "run.sh's halt_boards: the motor boards under cold and warm, the extruder board alone under cold_ext"
HALT_WANT = {'cold': 'mot81 mot82 mot83 mot84', 'warm': 'mot81 mot82 mot83 mot84', 'cold_ext': 'mote'}


def halt_list_check(script=RUN):
    """(run.sh's one halt_boards definition, run alone per mode, names the boards HALT_WANT gives; the detail)."""
    defined = [line for line in script.read_text().splitlines() if line.startswith('halt_boards() {')]
    if len(defined) != 1:
        return False, f'{len(defined)} halt_boards definitions'
    named = {mode: subprocess.run(['bash', '-c', f'{defined[0]}\nhalt_boards "$1"', 'bash', mode],
                                  capture_output=True, text=True, timeout=10).stdout.strip() for mode in HALT_WANT}
    return named == HALT_WANT, str(named)


TREE_CHECKS = {GATES_PASS: gate_check, EXT_FRAME: ext_frame_check, HALT_LISTS: halt_list_check}  # on a run.sh's tree


# (the rule, its text in run.sh, the text with the rule taken out, the case that must then fail[, the file, when it is
# not run.sh])
MUTANTS = [
    ('run.sh records its host and UTC offset', 'echo "host $(uname -n) offset $(date +%z)" > "$out/clock.txt"\n', '',
     CLOCKED),
    ('K2_BOOT_USERDATA is 1 or a directory with config/', '|| -d $K2_BOOT_USERDATA/config ]]',
     '|| -n $K2_BOOT_USERDATA ]]', 'K2_BOOT_USERDATA a directory without config/, refused'),
    ("a directory's config/ is mounted", 'mounts+=(-v "$(realpath "$K2_BOOT_USERDATA/config")":/seed-userdata:ro)',
     ':', "K2_BOOT_USERDATA a used unit's directory: its config/ mounted"),
    ('1 mounts nothing', '[[ ${K2_BOOT_USERDATA:-1} = 1 ]] ||', '[[ -z $K2_BOOT_USERDATA ]] ||',
     'K2_BOOT_USERDATA=1: the empty dirs alone, as before'),
    ('K2_BOOT_SILENT holds mcu back', '$5 $([ "$1" = "$K2_BOOT_SILENT" ] || echo start)"', '$5 start"',
     'K2_BOOT_SILENT=mcu: mcu loaded, never started'),
    ('K2_BOOT_SILENT is off by default', '[ "$1" = "$K2_BOOT_SILENT" ]', '[ "$1" = "${K2_BOOT_SILENT:-mcu}" ]',
     'standalone: every machine started (K2_BOOT_SILENT unset)'),
    ('K2_BOOT_SILENT is mcu', "case $K2_BOOT_SILENT in ''|mcu) ;;", 'case $K2_BOOT_SILENT in *) ;;',
     'K2_BOOT_SILENT other than mcu, refused'),
    ('K2_BOOT_SILENT needs K2_BOOT_LIVE, without K2_BOOT_PROBE',
     '[ -z "$K2_BOOT_SILENT" ] || { [ -n "$K2_BOOT_LIVE" ] && [ -z "$K2_BOOT_PROBE" ]; } ||', 'true ||',
     'K2_BOOT_SILENT in the PROBE pair, refused'),
    ('K2_BOOT_PROCD reaches the container', ' -e K2_BOOT_PROCD -e', ' -e', 'K2_BOOT_PROCD=1 reaches the container'),
    ('K2_BOOT_PROCD is 1', "case $K2_BOOT_PROCD in ''|1) ;;", 'case $K2_BOOT_PROCD in *) ;;',
     'K2_BOOT_PROCD other than 1, refused'),
    ('K2_SLOT_CPUS reaches the container', '  mounts+=(-e K2_SLOT_CPUS)\n', '', SLOT_CPUS),
    ("entry.sh starts under the slot's taskset", '  pin=(/usr/bin/taskset "$(printf 0x%x "$mask")")\n',
     '', SLOT_CPUS),
    ("klippy's CPU in that taskset", 'mask=$((1 << ${K2_SLOT_KLIPPY_CPU:-1}))', 'mask=0', SLOT_CPUS),
    ('K2_SLOT_CPUS is a CPU list', '[ -z "$K2_SLOT_CPUS" ] ||\n', '[ -n "$K2_SLOT_CPUS" ] ||\n', SLOT_CPUS_REFUSED),
    ("K2_SLOT_CPUS names this host's CPUs", '[[ -d /sys/devices/system/cpu/cpu$c ]] || return 1', 'true',
     SLOT_CPUS_LACKED),
    ("K2_SLOT_CPUS's ranges run upward", '    ((${part%-*} <= ${part#*-})) || return 1\n', '', SLOT_CPUS_DOWNWARD),
    ('K2_SLOT_CPUS has no leading zero',
     '=~ ^(0|[1-9][0-9]*)(-(0|[1-9][0-9]*))?(,(0|[1-9][0-9]*)(-(0|[1-9][0-9]*))?)*$',
     '=~ ^[0-9]+(-[0-9]+)?(,[0-9]+(-[0-9]+)?)*$', SLOT_CPUS_ZERO),
    ('without K2_BOOT_PROBE the input must be named', 'if [ -z "$K2_BOOT_PROBE" ]; then', 'if false; then',
     'without K2_BOOT_PROBE, an input not named there: refused, nothing made'),
    ("the key holds the input's sha256", 'grep -qxF "${sum%% *} $(basename "$2")"', 'grep -qF " $(basename "$2")"',
     'without K2_BOOT_PROBE, a named file changed: refused'),
    ("the key holds the input's name", 'grep -qxF "${sum%% *} $(basename "$2")"', 'grep -qF "${sum%% *} "',
     "without K2_BOOT_PROBE, a named file's content under another name: refused"),
    ('the Quantum line ends the wait', '''"$out/${names[$i]}.renode.console" 2>/dev/null | grep -a -q 'Quantum: ' ||''',
     '"$out/${names[$i]}.renode.console" 2>/dev/null | false ||',
     'standalone, each monitor read answered 1.5 s late (1 s loses one)'),
    ('the wait outlasts a late answer', 'answered_by=$((SECONDS + 10))', 'answered_by=$((SECONDS + 1))',
     'standalone, each monitor read answered 1.5 s late (1 s loses one)'),
    ('K2_BOOT_TTYS4 reaches the container', ' -e K2_BOOT_TTYS4 \\', ' \\', 'K2_BOOT_TTYS4=1 reaches the container'),
    ('the played ports reach the container', '    -e K2_BOOT_RS485_PORTS=raw:/dev/played_rs485 ', '    ', PLAYED),
    ('K2_BOOT_BUS_RECORD stands alone', '[ -z "$K2_BOOT_RS485" ] && [ -s "$K2_BOOT_BUS_RECORD/rs485.log" ]',
     '[ -s "$K2_BOOT_BUS_RECORD/rs485.log" ]', PLAYED_TOO_MUCH),
    ('K2_BOOT_BUS_RECORD has bus logs', ' && [ -s "$K2_BOOT_BUS_RECORD/rs485.log" ] && [ -s "$K2_BOOT_BUS_RECORD/extruder.log" ]', '',
     PLAYED_NOTHING),
    ('K2_PODMAN_OPTIONS reach podman', 'limits+=("${more[@]}")\n', '', PODMAN_OPTIONED),
    ('K2_BOOT_SYSTEM takes the place of the root filesystem', '[ -z "$K2_BOOT_SYSTEM" ] ||\n  system=(', 'true ||\n  system=(',
     'K2_BOOT_SYSTEM starts the plain Linux'),
    ("the plain Linux starts under the slot's taskset", '"$K2_BOOT_SYSTEM" "${pin[@]}" bash', '"$K2_BOOT_SYSTEM" bash',
     PLAIN_PINNED),
    ('K2_BOOT_SYSTEM needs K2_BOOT_LIVE', '{ [ -n "$K2_BOOT_LIVE" ] && [ $# = 2 ]; } ||', '[ $# = 2 ] ||',
     'K2_BOOT_SYSTEM without K2_BOOT_LIVE, refused'),
    ('K2_BOOT_TTYS4 is 1', "case $K2_BOOT_TTYS4 in ''|1) ;;", 'case $K2_BOOT_TTYS4 in *) ;;',
     'K2_BOOT_TTYS4 other than 1, refused'),
    ('K2_PODMAN_NAME reaches podman', '  limits+=(--name "${K2_PODMAN_NAME}_$$")\n', '',
     'K2_PODMAN_NAME and K2_PODMAN_MEMORY reach the klippy podman'),
    ("the name holds run.sh's pid", '"${K2_PODMAN_NAME}_$$"', '"${K2_PODMAN_NAME}"',
     'K2_PODMAN_NAME and K2_PODMAN_MEMORY reach the klippy podman'),
    ('K2_PODMAN_MEMORY reaches podman', '  limits+=(--memory "$K2_PODMAN_MEMORY")\n', '',
     'K2_PODMAN_NAME and K2_PODMAN_MEMORY reach the klippy podman'),
    ('the limits on the podman line', 'podman run --rm "${limits[@]}" --cidfile', 'podman run --rm --cidfile',
     'K2_PODMAN_NAME and K2_PODMAN_MEMORY reach the klippy podman'),
    ('K2_PODMAN_NAME is checked', '  [[ $K2_PODMAN_NAME =~ ^[a-z0-9][a-z0-9_.-]{0,40}$ ]] || '
     '{ echo "K2_PODMAN_NAME is [a-z0-9][a-z0-9_.-]{0,40}" >&2; exit 2; }\n', '',
     'K2_PODMAN_NAME outside its pattern, refused, nothing made'),
    ('K2_PODMAN_MEMORY is checked', '  [[ $K2_PODMAN_MEMORY =~ ^[1-9][0-9]*[kmg]$ ]] || '
     '{ echo "K2_PODMAN_MEMORY is <n>[kmg]" >&2; exit 2; }\n', '',
     'K2_PODMAN_MEMORY outside its pattern, refused, nothing made'),
    ('the cidfile under TMPDIR', '"${TMPDIR:-/tmp}/k2boot.XXXXXX.cid"', '/tmp/k2boot.XXXXXX.cid',
     'TMPDIR set: the cidfile under it'),
    ('the boards load the copies', '  motor_image=$out/images/motor.bin mote_image=$out/images/mote.bin\n', '',
     RUNC_COLD),
    ('images.txt names each bus board', 'loaded "mot$addr" "$img"', ':', RUNC_COLD),
    ('K2_BOOT_485C reaches the container', ' -e K2_BOOT_485C -e', ' -e', RUNC_COLD),
    ('cold starts no GD32 MCU', '  if [[ $K2_BOOT_485C = cold* ]]; then\n    :\n  elif',
     '  if false; then\n    :\n  elif', RUNC_COLD),
    ('cold_ext starts no GD32 MCU', '  if [[ $K2_BOOT_485C = cold* ]]; then\n    :\n  elif',
     '  if [ "$K2_BOOT_485C" = cold ]; then\n    :\n  elif', RUNC_COLD_EXT),
    ('cold_ext taken', "''|cold|warm|cold_ext)", "''|cold|warm)", RUNC_COLD_EXT),
    ('cold_ext mounts no GD32 PTY', '  [[ $K2_BOOT_485C = cold* ]] || for mcu in',
     '  [ "$K2_BOOT_485C" = cold ] || for mcu in', RUNC_COLD_EXT),
    ('cold_ext mounts no transparent link', '    [[ $K2_BOOT_485C = cold* ]] ||\n      mounts+=(--device',
     '    [ "$K2_BOOT_485C" = cold ] ||\n      mounts+=(--device', RUNC_COLD_EXT),
    ('cold_ext passes no extruder link', '    [[ $K2_BOOT_485C = cold* ]] || mounts+=(-e K2_BOOT_EXTRUDER_LINK=',
     '    [ "$K2_BOOT_485C" = cold ] || mounts+=(-e K2_BOOT_EXTRUDER_LINK=', RUNC_COLD_EXT),
    ('cold_ext waits for the extruder board alone', 'then echo mote; else', 'then echo mot81 mot82 mot83 mot84; else',
     RUNC_HALT_WAIT),
    ('cold and warm wait for the four motor boards', 'else echo mot81 mot82 mot83 mot84; fi', 'else echo mote; fi',
     HALT_LISTS),
    ("cold_ext's frame reaches the link behind the terminal's header",
     r'''{ printf '\001\007\000'; cat "$1"; } > "$2"''', 'cat "$1" > "$2"', EXT_FRAME, 'entry.sh'),
    ('K2_PODMAN_SHARES reaches podman', '  limits+=(--cpu-shares "$K2_PODMAN_SHARES")\n', '', PODMAN_WEIGHTED),
    ('K2_PODMAN_SWAP reaches podman', '  limits+=(--memory-swap "$K2_PODMAN_SWAP")\n', '', PODMAN_WEIGHTED),
    ('K2_PODMAN_SHARES is checked', '  [[ $K2_PODMAN_SHARES =~ ^[1-9][0-9]*$ ]] || '
     '{ echo "K2_PODMAN_SHARES is a positive integer" >&2; exit 2; }\n', '',
     'K2_PODMAN_SHARES outside its pattern, refused, nothing made'),
    ('K2_PODMAN_SWAP is checked', '[[ $K2_PODMAN_SWAP =~ ^[1-9][0-9]*[kmg]$ ]] && [ -n', '[ -n',
     'K2_PODMAN_SWAP outside its pattern, refused, nothing made'),
    ('K2_PODMAN_SWAP needs K2_PODMAN_MEMORY', ' && [ -n "$K2_PODMAN_MEMORY" ] ||', ' ||',
     'K2_PODMAN_SWAP without K2_PODMAN_MEMORY, refused, nothing made'),
    ('every bus board read', 'mot81 mot82 mot83 mot84 mote >&"${holds[$i]}"', 'mot81 >&"${holds[$i]}"', RUNC_COLD),
    ('the time read before the log size', '      echo "emulation GetTimeSourceInfo" >&"${holds[$i]}"\n', '',
     RUNC_COLD),
    ("the answers' wait looks past the time answer",
     'bus_console=${sizes[$i]} sizes[i]=$(stat -c %s "$out/bus.renode.console")', 'bus_console=${sizes[$i]}',
     RUNC_COLD),
    ('a time answered in its wait is kept', " && bus_timed=1 ||", ' ||', RUNC_COLD),
    ("each bus board's flash dumped into the run dir", '"$m" "$out/flash_$m.bin"', '"$m" /dev/null', RUNC_COLD),
    ("each dump selects its own board", '"$m" "$out/flash_$m.bin"', 'mot81 "$out/flash_$m.bin"', RUNC_COLD),
    ('each flash dump reads the flash', 'sysbus.flash DumpBinary @%s 0 0x78000', 'sysbus.sram DumpBinary @%s 0 0x78000',
     RUNC_COLD),
    ('each flash dump whole', 'sysbus.flash DumpBinary @%s 0 0x78000', 'sysbus.flash DumpBinary @%s 0 0x5000',
     RUNC_COLD),
    ("a time answered past its wait is 'none'", '(vt == "" || timed == "" ? "none" : vt)', '(vt == "" ? "none" : vt)',
     RUNC_UNTIMED),
    ('K2_BOOT_485C needs K2_BOOT_LIVE', '[ -n "$K2_BOOT_LIVE" ] && [ -n "$K2_BOOT_RS485" ] && [ -z "$K2_BOOT_PROBE',
     '[ -n "$K2_BOOT_RS485" ] && [ -z "$K2_BOOT_PROBE', 'K2_BOOT_485C without K2_BOOT_LIVE, refused'),
    ('an image knob needs K2_BOOT_RS485', '{ [ -n "$K2_BOOT_RS485" ] && [[ ${!var} = /* ]]', '{ [[ ${!var} = /* ]]',
     'K2_BOOT_MOTOR_IMAGE without K2_BOOT_RS485, refused'),
    ('an image knob is an absolute path', '[[ ${!var} = /* ]] && ', '',
     'K2_BOOT_MOTE_IMAGE a relative path to a file, refused'),
    ('K2_BOOT_485C is cold, warm or cold_ext', "case $K2_BOOT_485C in ''|cold|warm|cold_ext) ;;",
     'case $K2_BOOT_485C in *) ;;', 'K2_BOOT_485C other than cold, warm or cold_ext, refused'),
    ('K2_BOOT_485C refused with K2_BOOT_PROBE', '$K2_BOOT_PROBE$K2_BOOT_SCALE', '$K2_BOOT_SCALE',
     'K2_BOOT_485C in the PROBE pair, refused'),
    ('the fill applied: each bus board loads it', ' sysbus LoadBinary @$sram_fill 0x20000000;', '', RUNC_FILL),
    ('the fill loaded before start', 'process bus "$bus$fill start" mote', 'process bus "$bus start$fill" mote',
     RUNC_FILL),
    ('each fill load selects its own board', 'fill="$fill mach set \\"mot$addr\\"; sysbus LoadBinary @$sram_fill',
     'fill="$fill mach set \\"mot81\\"; sysbus LoadBinary @$sram_fill', RUNC_FILL),
    ('the boards load the fill copy', '  sram_fill=$out/images/sram.bin\n', '  sram_fill=$K2_BOOT_SRAM_FILL\n',
     RUNC_FILL),
    ('fill.txt sums the copy', '> "$out/fill.txt"', '> /dev/null', RUNC_FILL),
    ("each bus board's SRAM dumped into the run dir", '"$m" "$out/sram_$m.bin"', '"$m" /dev/null', RUNC_FILL),
    ('each SRAM dump reads the sram', 'sysbus.sram DumpBinary @%s 0 0x20000', 'sysbus.flash DumpBinary @%s 0 0x20000',
     RUNC_FILL),
    ('each SRAM dump whole', 'sysbus.sram DumpBinary @%s 0 0x20000', 'sysbus.sram DumpBinary @%s 0 0x5000', RUNC_FILL),
    ('no SRAM load without the knob', '[ -z "$sram_fill" ] || for addr in', 'for addr in', RUNC_COLD),
    ('no SRAM dump without the knob', '[ -z "$sram_fill" ] || for m in', 'for m in', RUNC_COLD),
    ('K2_BOOT_SRAM_FILL needs K2_BOOT_485C', '{ [ -n "$K2_BOOT_485C" ] && [[ $K2_BOOT_SRAM_FILL',
     '{ [[ $K2_BOOT_SRAM_FILL', 'K2_BOOT_SRAM_FILL without K2_BOOT_485C, refused, nothing made'),
    ('K2_BOOT_SRAM_FILL is an absolute path', '[[ $K2_BOOT_SRAM_FILL = /* ]] &&\n  ', '',
     'K2_BOOT_SRAM_FILL a relative path to a file, refused, nothing made'),
    ('K2_BOOT_SRAM_FILL is not a symlink', '[ ! -L "$K2_BOOT_SRAM_FILL" ] &&\n  ', '',
     'K2_BOOT_SRAM_FILL a symlink, refused, nothing made'),
    ('K2_BOOT_SRAM_FILL is 131072 bytes', ' &&\n  [ "$(stat -L -c %s "$K2_BOOT_SRAM_FILL")" = 131072 ]', '',
     'K2_BOOT_SRAM_FILL not 131072 bytes, refused, nothing made'),
    ('the page applied: each board with a page loads it',
     ' sysbus LoadBinary @$out/images/page_mot$addr.bin 0x08022B00;', '', RUNC_PAGE),
    ('the page loaded before start', 'process bus "$bus$fill start" mote', 'process bus "$bus start$fill" mote',
     RUNC_PAGE),
    ('each page load selects its own board', 'fill="$fill mach set \\"mot$addr\\"; sysbus LoadBinary @$out/images/page',
     'fill="$fill mach set \\"mot81\\"; sysbus LoadBinary @$out/images/page', RUNC_PAGE),
    ('a board without a page loads none', '[ ! -e "$out/images/page_mot$addr.bin" ] ||\n          ', '', RUNC_PAGE),
    ('the boards load the page copies', '@$out/images/page_mot$addr.bin 0x08022B00',
     '@$K2_BOOT_PAGE_FILL/mot$addr.bin 0x08022B00', RUNC_PAGE),
    ('page.txt sums each copy', '>> "$out/page.txt"', '>> /dev/null', RUNC_PAGE),
    ('K2_BOOT_PAGE_FILL needs K2_BOOT_485C', '{ [ -n "$K2_BOOT_485C" ] && [ ! -L "$K2_BOOT_PAGE_FILL" ]',
     '{ [ ! -L "$K2_BOOT_PAGE_FILL" ]', 'K2_BOOT_PAGE_FILL without K2_BOOT_485C, refused, nothing made'),
    ('K2_BOOT_PAGE_FILL is not a symlink', ' && [ ! -L "$K2_BOOT_PAGE_FILL" ]', '',
     'K2_BOOT_PAGE_FILL a symlink to a dir, refused, nothing made'),
    ('K2_BOOT_PAGE_FILL in its plain form',
     ' &&\n    [ "$K2_BOOT_PAGE_FILL" = "$(realpath -s -- "$K2_BOOT_PAGE_FILL" 2> /dev/null)" ]', '',
     "K2_BOOT_PAGE_FILL a symlink to a dir written with a trailing '/', refused, nothing made"),
    ('each page is 1280 bytes', ' && [ "$(stat -L -c %s "$1")" = 1280 ]', '',
     'K2_BOOT_PAGE_FILL with a page not 1280 bytes, refused, nothing made'),
    ('each page is named for a board', '[[ ${f##*/} =~ ^(mot8[1-4]|mote)\\.bin$ ]] && ', '',
     'K2_BOOT_PAGE_FILL with a page named for no board, refused, nothing made'),
    ('no page is a symlink', ' && [ ! -L "$1" ]', '', 'K2_BOOT_PAGE_FILL with a page a symlink, refused, nothing made'),
    ('each page copy held to the page rules',
     '  page_file_ok "$page" ||\n    { echo "K2_BOOT_PAGE_FILL: ${board%.bin} changed between its check and its copy" '
     '>&2; exit 2; }\n', '', 'K2_BOOT_PAGE_FILL: a page cut short between its check and its copy, refused'),
    ('a page copy keeps a link a link', 'cp -P "$f" "$page"', 'cp "$f" "$page"',
     'K2_BOOT_PAGE_FILL: a page turned symlink between its check and its copy, refused'),
    ('the copies are the pages checked', 'for f in "${pages[@]}"; do', 'for f in "$K2_BOOT_PAGE_FILL"/*; do',
     PAGE_ADDED),
    ('K2_BOOT_ZMOTION needs K2_BOOT_SENSORLESS', '[ -z "$K2_BOOT_ZMOTION" ] || [ -n "$K2_BOOT_SENSORLESS" ] ||',
     'true ||', ZMOTION_REFUSED),
    ('zmotion.resc in the pair', '      sensorless="$sensorless include @zmotion.resc;"\n', '', ZMOTION_PAIR),
    ("z's and z1's PTYs under their own names", '\\$motor_z_pty=@$out/mot83.pty; \\$motor_z1_pty=@$out/mot84.pty;',
     '\\$motor_z_pty=@$out/mot84.pty; \\$motor_z1_pty=@$out/mot83.pty;', ZMOTION_PAIR),
    ("z's and z1's scenarios",
     '\\$motor_z_scenario=@$here/scenarios/motor_83.resc; \\$motor_z1_scenario=@$here/scenarios/motor_84.resc;',
     '\\$motor_z_scenario=@$here/scenarios/motor_84.resc; \\$motor_z1_scenario=@$here/scenarios/motor_83.resc;',
     ZMOTION_PAIR),
    ('z and z1 in the pair, no process of their own',
     '[ -z "$K2_BOOT_ZMOTION" ] || boards=\'\' in_pair="81 82 83 84"', ':', ZMOTION_PAIR),
    ('images.txt names z and z1 under ZMOTION', '      loaded mot83 "$motor_image"\n', '', ZMOTION_IMAGES),
    ("run.sh waits for z's and z1's receivers", ' ${K2_BOOT_ZMOTION:+z z1}', '', ZMOTION_WAIT),
    ("the rack's boot input named", 'a3dce20d44cadf450c99885a47845e2bb08565d84c1212e0ab3edf8bd7b159c3 '
     'filament_rack_wrapper_boot.gcode\n', '', GATES_PASS, 'inputs_without_probe.txt'),
]


def data_checks():
    """inputs_without_probe.txt read as run.sh reads it: each entry '<sha256> <file name>' with a reason under it, and
    an entry for a file of this repository's gcode folders at that file's sha256 now (a changed file needs a new
    entry)."""
    lines = [line for line in INPUTS.read_text().splitlines() if line and not line.startswith('#')]
    entries = [(i, line.split(' ')) for i, line in enumerate(lines) if not line[0].isspace()]
    shaped = all(len(words) == 2 and re.fullmatch(r'[0-9a-f]{64}', words[0]) and '/' not in words[1]
                 for _, words in entries)
    reasoned = all(i + 1 < len(lines) and lines[i + 1][0].isspace() for i, _ in entries)
    stale = [name for digest, name in (words for _, words in entries)
             for path in (HERE / 'gcode' / name, HERE.parent / 'emulator_runs/gcode' / name)
             if path.is_file() and hashlib.sha256(path.read_bytes()).hexdigest() != digest]
    return [('inputs_without_probe.txt: each entry a sha256 and a file name, with its reason under it',
             bool(entries) and shaped and reasoned, f'{len(entries)} entries'),
            ("inputs_without_probe.txt: each repository file's entry at its sha256 now", not stale,
             f'stale: {stale}')]


# the stock config's z and z1 pins (printer.cfg:86-88 'step_pin: PB6', 'dir_pin: PB5', 'enable_pin: !PA9', :99-101
# 'PB15', 'PA1', '!PA9'; motor_control.cfg 'motor_z_stall: PB13', 'motor_z1_stall: PA10') on sensorless.resc's board
# side: {connector: (board, its pin, mcu's pin, whether mcu's pin is the source)}
Z_WIRES = {'z_step': ('motor_z', 'gpioPortB 4', 'gpioPortB 6', True),
           'z_dir': ('motor_z', 'gpioPortB 8', 'gpioPortB 5', True),
           'z1_step': ('motor_z1', 'gpioPortB 4', 'gpioPortB 15', True),
           'z1_dir': ('motor_z1', 'gpioPortB 8', 'gpioPortA 1', True),
           'z_enable': ('motor_z', 'gpioPortB 5', 'gpioPortA 9', True),
           'z1_enable': ('motor_z1', 'gpioPortB 5', 'gpioPortA 9', True),
           'z_stall': ('motor_z', 'gpioPortB 3', 'gpioPortB 13', False),
           'z1_stall': ('motor_z1', 'gpioPortB 3', 'gpioPortA 10', False)}
# zplant.repl: mcu's pins to ZPlant.cs's inputs (0-3 step and dir of z then z1, 4 enable, 5-6 the stall lines)
Z_INPUTS = {'gpioPortB 6': '0', 'gpioPortB 5': '1', 'gpioPortB 15': '2', 'gpioPortA 1': '3', 'gpioPortA 9': '4',
            'gpioPortB 13': '5', 'gpioPortA 10': '6'}
Z_MACHINES = {'motorZ': 'motor_z', 'motorZ1': 'motor_z1'}
ZRESC, ZREPL = HERE / 'renode/zmotion.resc', HERE / 'renode/zplant.repl'
Z_PLANTED = [  # (what is broken, the file, its text, the text broken)
    ("z's step from mcu's PB7", ZRESC, 'z_step SelectSourcePin sysbus.gpioPortB 6',
     'z_step SelectSourcePin sysbus.gpioPortB 7'),
    ("z's stall line driven by mcu", ZRESC, '\nz_stall SelectSourcePin sysbus.gpioPortB 3\n',
     '\nz_stall SelectDestinationPin sysbus.gpioPortB 3\n'),
    ('z1 never created', ZRESC, 'mach create "motor_z1"', 'mach set "motor_z1"'),
    ("z1's dir connected on mcu's port B, its pin on port A", ZRESC, 'connector Connect sysbus.gpioPortA z1_dir',
     'connector Connect sysbus.gpioPortB z1_dir'),
    ("PA9 on the plant's z1 dir input", ZREPL, '9 -> zplant@4', '9 -> zplant@3'),
    ("the plant's z1 on z's board", ZREPL, 'motorZ1: "motor_z1"', 'motorZ1: "motor_z"'),
    ("z's PB4 and PB8 lows below its @motor_xy.repl", ZRESC,
     'from there\ngpioPortB OnGPIO 4 false\ngpioPortB OnGPIO 8 false\nmachine LoadPlatformDescription @motor_xy.repl\n',
     'from there\nmachine LoadPlatformDescription @motor_xy.repl\n'
     'gpioPortB OnGPIO 4 false\ngpioPortB OnGPIO 8 false\n'),
    ("z1's strap block below its @motor_xy.repl, as before the straps were set before TIM3's wiring", ZRESC,
     'include $motor_z1_scenario\ngpioPortB OnGPIO 4 false\ngpioPortB OnGPIO 8 false\n'
     'machine LoadPlatformDescription @motor_xy.repl\n',
     'machine LoadPlatformDescription @motor_xy.repl\n'
     'include $motor_z1_scenario\ngpioPortB OnGPIO 4 false\ngpioPortB OnGPIO 8 false\n')]


def z_order(resc):
    """Per Z board, in its section ('mach create' to the next 'mach create' or 'mach set'): its scenario include, then
    PB4 and PB8 low, all before its '@motor_xy.repl', so the straps' rise never reaches TIM3, by the fix
    "set the z boards straps before tim3 is wired"."""
    lines, faults = resc.splitlines(), []
    for board in Z_MACHINES.values():
        head = f'mach create "{board}"'
        rest = lines[lines.index(head) + 1:] if head in lines else []
        end = next((i for i, line in enumerate(rest) if line.startswith(('mach create ', 'mach set '))), len(rest))
        want = (f'include ${board}_scenario', 'gpioPortB OnGPIO 4 false', 'gpioPortB OnGPIO 8 false',
                'machine LoadPlatformDescription @motor_xy.repl')
        at = [rest[:end].index(line) if line in rest[:end] else -1 for line in want]
        if -1 in at or not (at[0] < min(at[1], at[2]) and max(at[1], at[2]) < at[3]):
            faults.append(f'{board}: scenario, PB4 low, PB8 low, @motor_xy.repl at section lines {at}, want the '
                          'scenario first and @motor_xy.repl last')
    return faults


def z_wiring(resc, repl):
    """The faults of zmotion.resc's connectors against Z_WIRES (an end on a machine the script does not create, or on a
    port its connector is not connected to, is one), of its strap order (z_order) and of zplant.repl's inputs and boards
    against Z_INPUTS."""
    created, machine, connected, ends, faults = {'mcu'}, '', set(), {}, z_order(resc)
    for words in (line.split() for line in resc.splitlines()):
        if len(words) == 3 and words[0] == 'mach' and words[1] in ('create', 'set'):
            machine = words[2].strip('"')
            if words[1] == 'create':
                created.add(machine)
        elif len(words) == 4 and words[:2] == ['connector', 'Connect']:
            connected.add((words[3], machine, words[2]))
        elif len(words) == 4 and words[1] in ('SelectSourcePin', 'SelectDestinationPin'):
            if (words[0], machine, words[2]) not in connected:
                faults.append(f'{words[0]}: a pin on {machine} {words[2]}, which it is not connected to')
            ends.setdefault(words[0], []).append(
                (machine, f'{words[2].removeprefix("sysbus.")} {words[3]}', words[1] == 'SelectSourcePin'))
    faults += [f'{name}: an end on {m}, a machine the script does not create'
               for name, got in ends.items() for m, _, _ in got if m not in created]
    for name, (board, pin, mcu_pin, from_mcu) in Z_WIRES.items():
        want, got = sorted([(board, pin, not from_mcu), ('mcu', mcu_pin, from_mcu)]), sorted(ends.pop(name, []))
        if got != want:
            faults.append(f'{name}: {got}, want {want}')
    faults += [f'{name}: no stock wire' for name in ends]
    section, inputs, boards = '', {}, {}
    for words in (line.split() for line in repl.splitlines()):
        if len(words) == 1 and words[0].endswith(':'):
            section = words[0][:-1]
        elif len(words) == 3 and words[1] == '->' and words[2].startswith('zplant@'):
            inputs[f'{section} {words[0]}'] = words[2].removeprefix('zplant@')
        elif len(words) == 2 and words[0].endswith(':') and words[0][:-1] in Z_MACHINES:
            boards[words[0][:-1]] = words[1].strip('"')
    if inputs != Z_INPUTS:
        faults.append(f'zplant.repl inputs {inputs}, want {Z_INPUTS}')
    if boards != Z_MACHINES:
        faults.append(f'zplant.repl boards {boards}, want {Z_MACHINES}')
    return faults


def z_wiring_checks():
    """z_wiring() on the files, then on each Z_PLANTED break, which must fail it."""
    texts = {ZRESC: ZRESC.read_text(), ZREPL: ZREPL.read_text()}
    faults = z_wiring(texts[ZRESC], texts[ZREPL])
    results = [('zmotion.resc and zplant.repl wire z and z1 as the stock config', not faults,
                f'{len(Z_WIRES)} connectors, {len(Z_INPUTS)} plant inputs' + ''.join(f'; {f}' for f in faults))]
    for name, file, text, broken in Z_PLANTED:
        planted = {**texts, file: texts[file].replace(text, broken)}
        caught = z_wiring(planted[ZRESC], planted[ZREPL])
        results.append((f'planted, {name}: the wiring check fails', texts[file].count(text) == 1 and bool(caught),
                        '; '.join(caught) or 'no fault'))
    return results


def judge(case, script=RUN):
    """The case's checks on `script`: (all passed, the checks joined for its printed line)."""
    _, env, status, line, checks, terminals, *gcode = case
    result = run(env, script, *gcode)
    results = [(f'run.sh {"ended" if result.ended else "did not end"} within {RUN_LIMIT} s', result.ended),
               (f'exit {result.code} (want {status})', result.code == status)]
    if line:
        results.append((f'prints {line!r}', line in result.output))
    if 'K2_TEST_IGNORE_TERM' not in env:
        results.append(('no renode_kill.txt', result.kill_txt is None))
    if checks:
        results += checks(result, terminals)
    return all(good for _, good in results), '; '.join(f'{text}{"" if good else " (FAIL)"}' for text, good in results)


@contextlib.contextmanager
def mutated(file, text, without):
    """run.sh in a mirror of tests/emulator with text replaced by without in file (run.sh or a file beside it): links to
    the rest, run.sh and the mutated file as copies, since run.sh finds its files beside its own realpath ($here)."""
    with tempfile.TemporaryDirectory() as mirror:
        for path in HERE.iterdir():
            (Path(mirror) / path.name).symlink_to(path)
        for each in {'run.sh', file}:
            (Path(mirror) / each).unlink()
            kept = (HERE / each).read_text()
            (Path(mirror) / each).write_text(kept.replace(text, without) if each == file else kept)
        yield Path(mirror) / 'run.sh'


if __name__ == '__main__':
    failed = 0
    for name, ok, detail in [*data_checks(), *z_wiring_checks(), (GATES_PASS, *gate_check()), *planted_checks(),
                             (EXT_FRAME, *ext_frame_check()), (HALT_LISTS, *halt_list_check())]:
        failed += not ok
        print(f'{"ok  " if ok else "FAIL"} {name}: {detail}')
    for case in CASES:
        ok, text = judge(case)
        failed += not ok
        print(f'{"ok  " if ok else "FAIL"} {case[0]}: {text}')
    for rule, text, without, name, *named in MUTANTS:
        file = named[0] if named else 'run.sh'
        with mutated(file, text, without) as script:
            passed, seen = (TREE_CHECKS[name](script) if name in TREE_CHECKS
                            else judge(next(case for case in CASES if case[0] == name), script))
        ok = (HERE / file).read_text().count(text) == 1 and not passed
        failed += not ok
        print(f'{"ok  " if ok else "FAIL"} mutant {rule!r}: case {name!r} fails under it ({seen})')
    sys.exit(failed > 0)
