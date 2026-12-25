# serial_485_queue: surface

You need this page when you replace the RS485 queue in the C library: its functions and their types. In plain words it is on
[RS485 bus](../docs/rs485.md).

Stock `1.1.7.0`: closed `chelper/serial_485_queue.o` and its copy inside `chelper/c_helper.so`.
Build facts are in `msgblock_485.surface.md`. Claims marked *inference* are not established.

## API

| Symbol | `serial_485_queue.h` | cdef | `c_helper.so` | DWARF prototype (line) |
|--------|----------------------|------|---------------|------------------------|
| `serial_485_queue_alloc` | yes | yes | `T 0x7cb0` | `struct serial_485_queue *(int serial_fd, char serial_fd_type)` (260) |
| `serial_485_queue_exit` | yes | yes | `T 0x788c` | `void (struct serial_485_queue *sq)` (307) |
| `serial_485_queue_free` | yes | yes | `T 0x78d0` | `void (struct serial_485_queue *sq)` (318) |
| `serial_485_queue_send` | yes | yes | `T 0x7140` | `void (struct serial_485_queue *sq, uint8_t *msg, int len)` (336) |
| `serial_485_queue_pull` | yes | yes | `T 0x77d0` | `void (struct serial_485_queue *sq, struct pull_message *pqm)` (347) |
| `serial_485_queue_get_stats` | yes | yes | `T 0x3980` | `void (struct serial_485_queue *sq, char *buf, int len)` (374) |
| `serial_485_queue_extract_old` | no | no | `T 0x3838` | `int (struct serial_485_queue *sq, int sentq, struct pull_message *q, int max)` (387) |

`serial_485_queue_extract_old` is exported but in neither the header nor the
cdef, so Python cannot reach it; no stock file names it outside `c_helper.so`
and the `.o`.

Users (`command grep -ral` over the whole stock rootfs, binaries included):
`serial_485_wrapper` (cffi, `serial_485_wrapper.surface.md`) and
`/usr/bin/mcu_util_485`. The latter is a standalone executable ("RS485 MCU fw
update util") that does not load `c_helper.so` and exports no 485 symbols, but
carries the queue's strings (`pipe read`, `Got EOF when reading from device`,
`bytes_write=%u bytes_read=%u bytes_invalid=%u`) with a timestamped log prefix
instead of `errorf`, and `serial_485_queue_alloc fail!`. *Inference*: it embeds
its own variant of this code; not examined.

## Static functions (DWARF, in source order)

| Line | Function | Parameters | Locals / labels |
|------|----------|------------|-----------------|
| 48 | `message_alloc` | - | `qm` |
| 57 | `message_fill` | `uint8_t *data, int len` | `qm` |
| 67 | `message_free` | `struct queue_485_message **qm` | |
| 89 | `debug_queue_alloc` | `struct list_head *root, int count` | `i`, `qm` |
| 111 | `check_wake_receive` | `sq` | |
| 121 | `kick_bg_thread` | `sq` | `ret` |
| 130 | `handle_message` | `sq, double eventtime, int len` | |
| 144 | `input_event` | `sq, double eventtime` | `ret`, `len` |
| 181 | `kick_event` | `sq, double eventtime` | `char dummy[4096]`, `ret` |
| 191 | `do_write` | `sq, void *buf, int buflen` | `ret` |
| 200 | `build_and_send_command` | `sq, uint8_t *buf, double eventtime` | `len`, `uint8_t crc8` |
| 220 | `command_event` | `sq, double eventtime` | `uint8_t buf[512]`, `buflen` |
| 245 | `background_thread` | `void *data` | `sq` |
| 260 | `serial_485_queue_alloc` | | `sq`, `ret`, label `fail` (300) |
| 307 | `serial_485_queue_exit` | | `ret` |
| 347 | `serial_485_queue_pull` | | `ret`, label `exit` (367) |
| 374 | `serial_485_queue_get_stats` | | `struct serial_485_queue stats` |
| 387 | `serial_485_queue_extract_old` | | `count`, `rootp`, `replacement`, `current`, `pos`, `qm`, `pqm` |

`list.h` helpers are inlined (`list_init list_empty list_del __list_add
list_add_after list_add_head list_join_tail`). `sq` is `struct serial_485_queue *`
throughout and `eventtime` is `double`. Return types: `command_event` `double`,
`build_and_send_command` `int`, `message_alloc` / `message_fill` `struct
queue_485_message *`, `background_thread` `void *`, the other statics `void`.
The bytecode has one section per
function and the clones `handle_message.isra.1`, `build_and_send_command.isra.2`,
`do_write.isra.3`, `kick_bg_thread.isra.4`, `input_event.part.5`,
`serial_485_queue_free.part.6`. The fat code keeps `background_thread`,
`kick_event`, `command_event`, `input_event` and the seven exports as separate
functions; the rest is inlined.

## Structures (DWARF; identical to `serial_485_queue.h` field for field)

`struct serial_485_queue`, 4240 bytes:

| Offset | Field | Type |
|--------|-------|------|
| 0 | `pr` | `struct pollreactor *` |
| 4 | `serial_fd` | `int` |
| 8 | `serial_fd_type` | `int` |
| 12 | `pipe_fds` | `int[2]` |
| 20 | `input_buf` | `uint8_t[4096]` |
| 4116 | `need_sync` | `uint8_t` |
| 4120 | `input_pos` | `int` |
| 4124 | `tid` | `pthread_t` |
| 4128 | `lock` | `pthread_mutex_t` (24) |
| 4152 | `cond` | `pthread_cond_t` (48) |
| 4200 | `receive_waiting` | `int` |
| 4204 | `pending_queues` | `struct queue_485_message *` |
| 4208 | `receive_queue` | `struct queue_485_message *` |
| 4212 | `old_sent` | `struct list_head` |
| 4220 | `old_receive` | `struct list_head` |
| 4228 | `bytes_write`, `bytes_read`, `bytes_invalid` | `uint32_t` each |

`struct queue_485_message` (524): `len` int @0, `msg` `uint8_t[512]` @4, `node`
`struct list_node` @516. `struct pull_message` (516): `len` int @0, `msg`
`uint8_t[512]` @4 (matches the cdef). `struct list_node` (8): `next` @0, `prev`
@4. `struct list_head` (8): `root` @0.

Note that `pending_queues` and `receive_queue` are single message pointers, not
lists, and `MAX_PENDING_BLOCKS_485` is 1 (`msgblock_485.h`, "ask and answer
interchangeably").

## Calls (fat-code relocations)

| Function | Calls |
|----------|-------|
| `serial_485_queue_alloc` | `calloc pipe fd_set_non_blocking pollreactor_alloc pollreactor_add_fd pollreactor_add_timer pthread_mutex_init pthread_cond_init pthread_create report_errno` |
| `serial_485_queue_exit` | `pollreactor_do_exit pthread_join report_errno` |
| `serial_485_queue_free` | `pollreactor_is_exit serial_485_queue_exit pthread_mutex_lock pthread_mutex_unlock free pollreactor_free` |
| `serial_485_queue_send` | `pthread_mutex_lock memcpy pthread_mutex_unlock` |
| `serial_485_queue_pull` | `pthread_mutex_lock pollreactor_is_exit pthread_cond_wait memcpy free pthread_mutex_unlock report_errno` |
| `serial_485_queue_get_stats` | `pthread_mutex_lock memcpy pthread_mutex_unlock snprintf` |
| `serial_485_queue_extract_old` | `pthread_mutex_lock memcpy free pthread_mutex_unlock` |
| `background_thread` | `nice pollreactor_run pthread_mutex_lock pthread_cond_signal pthread_mutex_unlock` |
| `input_event` | `read memcpy memmove msgblock_485_check errorf report_errno pollreactor_do_exit pthread_mutex_lock pthread_cond_signal pthread_mutex_unlock` |
| `kick_event` | `read pollreactor_update_timer report_errno` |
| `command_event` | `pthread_mutex_lock memset memcpy msgblock_485_crc8 write free pthread_mutex_unlock report_errno` |
| (unnamed code at `.text` 0) | `calloc` (*inference*: `message_alloc`) |

Open stock sources providing these: `pollreactor.c` (`pollreactor_*`,
`fd_set_non_blocking`), `pyhelper.c` (`errorf`, `report_errno`),
`msgblock_485.o` (`msgblock_485_check`, `msgblock_485_crc8`). The LTO symbol
table omits the libc builtins (`calloc memcpy memset memmove free snprintf`).

## Data

No initialised data (`.data` and `.bss` empty). Strings: `"pipe read"`,
`"write"`, `"."`, `"pipe write"`, `"read"`, `"Got EOF when reading from device"`,
`"init"`, `"pthread_join"`, `"pthread_cond_wait"`,
`"bytes_write=%u bytes_read=%u bytes_invalid=%u"`.
