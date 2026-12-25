// RS485 serial queue: a pollreactor thread, one pending and one received message
// Follows Klipper's klippy/chelper/serialqueue.c, Copyright (C) 2016-2021  Kevin O'Connor <kevin@koconnor.net>
// Mirrors the closed serial_485_queue.o of K2 Plus stock firmware 1.1.8.0 (1.1.7.0 and 1.1.8.2 have the same c_helper.so).
//
// This file may be distributed under the terms of the GNU GPLv3 license.

// Stock's own names; every function here works on raw C pointers, as stock does.
#![allow(non_camel_case_types, unsafe_op_in_unsafe_fn)]

use core::ffi::{c_char, c_int, c_ulong, c_void};
use core::mem::{MaybeUninit, offset_of, size_of};
use core::ptr::{addr_of_mut, null, null_mut};

pub const BUFFER_MAX: usize = 512;
const PR_NOW: f64 = 0.0;
const PR_NEVER: f64 = 9999999999999999.0;

#[repr(C)]
pub struct list_node {
    next: *mut list_node,
    prev: *mut list_node,
}

#[repr(C)]
pub struct list_head {
    root: list_node,
}

#[repr(C)]
pub struct queue_485_message {
    len: c_int,
    msg: [u8; BUFFER_MAX],
    node: list_node,
}

#[repr(C)]
pub struct pull_message {
    len: c_int,
    msg: [u8; BUFFER_MAX],
}

#[repr(C)]
pub struct pollreactor {
    _opaque: [u8; 0],
}

#[repr(C, align(4))]
pub struct pthread_mutex_t([u8; 24]);

#[repr(C, align(8))]
pub struct pthread_cond_t([u8; 48]);

type pthread_t = c_ulong;

#[repr(C)]
pub struct serial_485_queue {
    pr: *mut pollreactor,
    serial_fd: c_int,
    serial_fd_type: c_int,
    pipe_fds: [c_int; 2],
    input_buf: [u8; 4096],
    need_sync: u8,
    input_pos: c_int,
    tid: pthread_t,
    lock: pthread_mutex_t,
    cond: pthread_cond_t,
    receive_waiting: c_int,
    pending_queues: *mut queue_485_message,
    receive_queue: *mut queue_485_message,
    old_sent: list_head,
    old_receive: list_head,
    bytes_write: u32,
    bytes_read: u32,
    bytes_invalid: u32,
}

// Layouts from the object's DWARF (notes/serial_485_queue.surface.md).
const _: () = {
    assert!(size_of::<list_node>() == 8 && size_of::<list_head>() == 8);
    assert!(size_of::<queue_485_message>() == 524 && offset_of!(queue_485_message, node) == 516);
    assert!(size_of::<pull_message>() == 516 && offset_of!(pull_message, msg) == 4);
    assert!(size_of::<serial_485_queue>() == 4240);
    assert!(offset_of!(serial_485_queue, serial_fd) == 4);
    assert!(offset_of!(serial_485_queue, serial_fd_type) == 8);
    assert!(offset_of!(serial_485_queue, pipe_fds) == 12);
    assert!(offset_of!(serial_485_queue, input_buf) == 20);
    assert!(offset_of!(serial_485_queue, need_sync) == 4116);
    assert!(offset_of!(serial_485_queue, input_pos) == 4120);
    assert!(offset_of!(serial_485_queue, tid) == 4124);
    assert!(offset_of!(serial_485_queue, lock) == 4128);
    assert!(offset_of!(serial_485_queue, cond) == 4152);
    assert!(offset_of!(serial_485_queue, receive_waiting) == 4200);
    assert!(offset_of!(serial_485_queue, pending_queues) == 4204);
    assert!(offset_of!(serial_485_queue, receive_queue) == 4208);
    assert!(offset_of!(serial_485_queue, old_sent) == 4212);
    assert!(offset_of!(serial_485_queue, old_receive) == 4220);
    assert!(offset_of!(serial_485_queue, bytes_write) == 4228);
    assert!(offset_of!(serial_485_queue, bytes_read) == 4232);
    assert!(offset_of!(serial_485_queue, bytes_invalid) == 4236);
};

unsafe extern "C" {
    fn errorf(fmt: *const c_char, ...);
    fn report_errno(r#where: *const c_char, rc: c_int);
    fn pollreactor_alloc(
        num_fds: c_int,
        num_timers: c_int,
        callback_data: *mut c_void,
    ) -> *mut pollreactor;
    fn pollreactor_free(pr: *mut pollreactor);
    fn pollreactor_add_fd(
        pr: *mut pollreactor,
        pos: c_int,
        fd: c_int,
        callback: *const c_void,
        write_only: c_int,
    );
    fn pollreactor_add_timer(pr: *mut pollreactor, pos: c_int, callback: *const c_void);
    fn pollreactor_update_timer(pr: *mut pollreactor, pos: c_int, waketime: f64);
    fn pollreactor_run(pr: *mut pollreactor);
    fn pollreactor_do_exit(pr: *mut pollreactor);
    fn pollreactor_is_exit(pr: *mut pollreactor) -> c_int;
    fn fd_set_non_blocking(fd: c_int) -> c_int;
    fn msgblock_485_crc8(data: *const u8, len: u32) -> u8;
    fn msgblock_485_check(need_sync: *mut u8, buf: *mut u8, buf_len: c_int) -> c_int;
    fn malloc(size: usize) -> *mut c_void;
    fn free(ptr: *mut c_void);
    fn memset(s: *mut c_void, c: c_int, n: usize) -> *mut c_void;
    fn memcpy(dest: *mut c_void, src: *const c_void, n: usize) -> *mut c_void;
    fn memmove(dest: *mut c_void, src: *const c_void, n: usize) -> *mut c_void;
    fn snprintf(s: *mut c_char, n: usize, fmt: *const c_char, ...) -> c_int;
    fn read(fd: c_int, buf: *mut c_void, count: usize) -> isize;
    fn write(fd: c_int, buf: *const c_void, count: usize) -> isize;
    fn pipe(fds: *mut c_int) -> c_int;
    fn nice(inc: c_int) -> c_int;
    fn pthread_mutex_init(mutex: *mut pthread_mutex_t, attr: *const c_void) -> c_int;
    fn pthread_mutex_lock(mutex: *mut pthread_mutex_t) -> c_int;
    fn pthread_mutex_unlock(mutex: *mut pthread_mutex_t) -> c_int;
    fn pthread_cond_init(cond: *mut pthread_cond_t, attr: *const c_void) -> c_int;
    fn pthread_cond_wait(cond: *mut pthread_cond_t, mutex: *mut pthread_mutex_t) -> c_int;
    fn pthread_cond_signal(cond: *mut pthread_cond_t) -> c_int;
    fn pthread_create(
        thread: *mut pthread_t,
        attr: *const c_void,
        start: unsafe extern "C" fn(*mut c_void) -> *mut c_void,
        arg: *mut c_void,
    ) -> c_int;
    fn pthread_join(thread: pthread_t, retval: *mut *mut c_void) -> c_int;
}

unsafe fn list_init(h: *mut list_head) {
    (*h).root.next = addr_of_mut!((*h).root);
    (*h).root.prev = addr_of_mut!((*h).root);
}

unsafe fn list_empty(h: *const list_head) -> bool {
    core::ptr::eq((*h).root.next, &raw const (*h).root)
}

unsafe fn list_del(n: *mut list_node) {
    let prev = (*n).prev;
    let next = (*n).next;
    (*next).prev = prev;
    (*prev).next = next;
}

unsafe fn __list_add(n: *mut list_node, prev: *mut list_node, next: *mut list_node) {
    (*next).prev = n;
    (*n).next = next;
    (*n).prev = prev;
    (*prev).next = n;
}

unsafe fn list_add_after(n: *mut list_node, prev: *mut list_node) {
    __list_add(n, prev, (*prev).next);
}

unsafe fn list_add_head(n: *mut list_node, h: *mut list_head) {
    list_add_after(n, addr_of_mut!((*h).root));
}

unsafe fn list_join_tail(add: *mut list_head, h: *mut list_head) {
    if !list_empty(add) {
        let prev = (*h).root.prev;
        let next = addr_of_mut!((*h).root);
        let first = (*add).root.next;
        let last = (*add).root.prev;
        (*first).prev = prev;
        (*prev).next = first;
        (*last).next = next;
        (*next).prev = last;
    }
}

unsafe fn message_alloc() -> *mut queue_485_message {
    let qm = malloc(size_of::<queue_485_message>()) as *mut queue_485_message;
    memset(qm as *mut c_void, 0, size_of::<queue_485_message>());
    qm
}

unsafe fn message_fill(data: *const u8, len: c_int) -> *mut queue_485_message {
    let qm = message_alloc();
    memcpy(
        (*qm).msg.as_mut_ptr() as *mut c_void,
        data as *const c_void,
        len as usize,
    );
    (*qm).len = len;
    qm
}

unsafe fn message_free(qm: *mut *mut queue_485_message) {
    if !(*qm).is_null() {
        free(*qm as *mut c_void);
        *qm = null_mut();
    }
}

unsafe fn debug_queue_alloc(root: *mut list_head, count: c_int) {
    for _i in 0..count {
        let qm = message_alloc();
        list_add_head(addr_of_mut!((*qm).node), root);
    }
}

unsafe fn check_wake_receive(sq: *mut serial_485_queue) {
    if (*sq).receive_waiting != 0 {
        (*sq).receive_waiting = 0;
        pthread_cond_signal(addr_of_mut!((*sq).cond));
    }
}

unsafe fn kick_bg_thread(sq: *mut serial_485_queue) {
    let ret = write((*sq).pipe_fds[1], c".".as_ptr() as *const c_void, 1) as c_int;
    if ret < 0 {
        report_errno(c"pipe write".as_ptr(), ret);
    }
}

unsafe fn handle_message(sq: *mut serial_485_queue, _eventtime: f64, len: c_int) {
    pthread_mutex_lock(addr_of_mut!((*sq).lock));
    (*sq).bytes_read = (*sq).bytes_read.wrapping_add(len as u32);
    (*sq).receive_queue = message_fill((*sq).input_buf.as_ptr(), len);
    check_wake_receive(sq);
    pthread_mutex_unlock(addr_of_mut!((*sq).lock));
}

// Loops to the check even when no bytes remain, so every read ends with a
// 0-byte check that logs (stock, unlike klipper's while (input_pos)).
unsafe extern "C" fn input_event(sq: *mut serial_485_queue, eventtime: f64) {
    let ret = read(
        (*sq).serial_fd,
        (*sq).input_buf.as_mut_ptr().add((*sq).input_pos as usize) as *mut c_void,
        4096 - (*sq).input_pos as usize,
    ) as c_int;
    if ret <= 0 {
        if ret < 0 {
            report_errno(c"read".as_ptr(), ret);
        } else {
            errorf(c"Got EOF when reading from device".as_ptr());
        }
        pollreactor_do_exit((*sq).pr);
        return;
    }
    (*sq).input_pos += ret;
    loop {
        let mut len = msgblock_485_check(
            addr_of_mut!((*sq).need_sync),
            (*sq).input_buf.as_mut_ptr(),
            (*sq).input_pos,
        );
        if len == 0 {
            return;
        }
        if len > 0 {
            handle_message(sq, eventtime, len);
        } else {
            len = -len;
            pthread_mutex_lock(addr_of_mut!((*sq).lock));
            (*sq).bytes_invalid = (*sq).bytes_invalid.wrapping_add(len as u32);
            pthread_mutex_unlock(addr_of_mut!((*sq).lock));
        }
        (*sq).input_pos -= len;
        if (*sq).input_pos != 0 {
            memmove(
                (*sq).input_buf.as_mut_ptr() as *mut c_void,
                (*sq).input_buf.as_ptr().add(len as usize) as *const c_void,
                (*sq).input_pos as usize,
            );
        }
    }
}

unsafe extern "C" fn kick_event(sq: *mut serial_485_queue, _eventtime: f64) {
    let mut dummy = [0 as c_char; 4096];
    let ret = read((*sq).pipe_fds[0], dummy.as_mut_ptr() as *mut c_void, 4096) as c_int;
    if ret < 0 {
        report_errno(c"pipe read".as_ptr(), ret);
    }
    pollreactor_update_timer((*sq).pr, 0, PR_NOW);
}

unsafe fn do_write(sq: *mut serial_485_queue, buf: *mut c_void, buflen: c_int) {
    let ret = write((*sq).serial_fd, buf, buflen as usize) as c_int;
    if ret < 0 {
        report_errno(c"write".as_ptr(), ret);
    }
}

unsafe fn build_and_send_command(
    sq: *mut serial_485_queue,
    buf: *mut u8,
    _eventtime: f64,
) -> c_int {
    let mut len: c_int;
    if (*sq).pending_queues.is_null() {
        return 0;
    }
    *buf = 0xF7;
    memcpy(
        buf.add(1) as *mut c_void,
        (*(*sq).pending_queues).msg.as_ptr() as *const c_void,
        (*(*sq).pending_queues).len as usize,
    );
    len = (*(*sq).pending_queues).len;
    message_free(addr_of_mut!((*sq).pending_queues));
    len += 2;
    let crc8 = msgblock_485_crc8(buf.add(2), *buf.add(2) as u32);
    *buf.add(len as usize - 1) = crc8;
    len
}

unsafe extern "C" fn command_event(sq: *mut serial_485_queue, eventtime: f64) -> f64 {
    pthread_mutex_lock(addr_of_mut!((*sq).lock));
    let mut buf = [0u8; BUFFER_MAX];
    memset(buf.as_mut_ptr() as *mut c_void, 0, BUFFER_MAX);
    let buflen = build_and_send_command(sq, buf.as_mut_ptr(), eventtime);
    if buflen != 0 {
        do_write(sq, buf.as_mut_ptr() as *mut c_void, buflen);
        (*sq).bytes_write = (*sq).bytes_write.wrapping_add(buflen as u32);
    } else {
        pthread_mutex_unlock(addr_of_mut!((*sq).lock));
        return PR_NEVER;
    }
    pthread_mutex_unlock(addr_of_mut!((*sq).lock));
    PR_NEVER
}

unsafe extern "C" fn background_thread(data: *mut c_void) -> *mut c_void {
    let sq = data as *mut serial_485_queue;
    nice(-20);
    pollreactor_run((*sq).pr);
    pthread_mutex_lock(addr_of_mut!((*sq).lock));
    check_wake_receive(sq);
    pthread_mutex_unlock(addr_of_mut!((*sq).lock));
    null_mut()
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn serial_485_queue_alloc(
    serial_fd: c_int,
    serial_fd_type: c_char,
) -> *mut serial_485_queue {
    let sq = malloc(size_of::<serial_485_queue>()) as *mut serial_485_queue;
    memset(sq as *mut c_void, 0, size_of::<serial_485_queue>());
    (*sq).serial_fd = serial_fd;
    (*sq).serial_fd_type = serial_fd_type as c_int;
    let mut ret;
    'fail: {
        ret = pipe((*sq).pipe_fds.as_mut_ptr());
        if ret != 0 {
            break 'fail;
        }
        (*sq).pr = pollreactor_alloc(2, 1, sq as *mut c_void);
        pollreactor_add_fd(
            (*sq).pr,
            0,
            serial_fd,
            input_event as *const c_void,
            (serial_fd_type == b'f' as c_char) as c_int,
        );
        pollreactor_add_fd(
            (*sq).pr,
            1,
            (*sq).pipe_fds[0],
            kick_event as *const c_void,
            0,
        );
        pollreactor_add_timer((*sq).pr, 0, command_event as *const c_void);
        fd_set_non_blocking(serial_fd);
        fd_set_non_blocking((*sq).pipe_fds[0]);
        fd_set_non_blocking((*sq).pipe_fds[1]);
        ret = pthread_mutex_init(addr_of_mut!((*sq).lock), null());
        if ret != 0 {
            break 'fail;
        }
        ret = pthread_cond_init(addr_of_mut!((*sq).cond), null());
        if ret != 0 {
            break 'fail;
        }
        ret = pthread_create(
            addr_of_mut!((*sq).tid),
            null(),
            background_thread,
            sq as *mut c_void,
        );
        if ret != 0 {
            break 'fail;
        }
        return sq;
    }
    report_errno(c"init".as_ptr(), ret);
    null_mut()
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn serial_485_queue_exit(sq: *mut serial_485_queue) {
    pollreactor_do_exit((*sq).pr);
    kick_bg_thread(sq);
    let ret = pthread_join((*sq).tid, null_mut());
    if ret != 0 {
        report_errno(c"pthread_join".as_ptr(), ret);
    }
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn serial_485_queue_free(sq: *mut serial_485_queue) {
    if sq.is_null() {
        return;
    }
    if pollreactor_is_exit((*sq).pr) == 0 {
        serial_485_queue_exit(sq);
    }
    pthread_mutex_lock(addr_of_mut!((*sq).lock));
    message_free(addr_of_mut!((*sq).pending_queues));
    pthread_mutex_unlock(addr_of_mut!((*sq).lock));
    pollreactor_free((*sq).pr);
    free(sq as *mut c_void);
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn serial_485_queue_send(
    sq: *mut serial_485_queue,
    msg: *mut u8,
    len: c_int,
) {
    pthread_mutex_lock(addr_of_mut!((*sq).lock));
    (*sq).pending_queues = message_fill(msg, len);
    pthread_mutex_unlock(addr_of_mut!((*sq).lock));
    kick_bg_thread(sq);
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn serial_485_queue_pull(sq: *mut serial_485_queue, pqm: *mut pull_message) {
    pthread_mutex_lock(addr_of_mut!((*sq).lock));
    'exit: {
        while (*sq).receive_queue.is_null() {
            if pollreactor_is_exit((*sq).pr) != 0 {
                break 'exit;
            }
            (*sq).receive_waiting = 1;
            let ret = pthread_cond_wait(addr_of_mut!((*sq).cond), addr_of_mut!((*sq).lock));
            if ret != 0 {
                report_errno(c"pthread_cond_wait".as_ptr(), ret);
            }
        }
        memcpy(
            (*pqm).msg.as_mut_ptr() as *mut c_void,
            (*(*sq).receive_queue).msg.as_ptr() as *const c_void,
            (*(*sq).receive_queue).len as usize,
        );
        (*pqm).len = (*(*sq).receive_queue).len;
        message_free(addr_of_mut!((*sq).receive_queue));
        pthread_mutex_unlock(addr_of_mut!((*sq).lock));
        return;
    }
    (*pqm).len = -1;
    pthread_mutex_unlock(addr_of_mut!((*sq).lock));
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn serial_485_queue_get_stats(
    sq: *mut serial_485_queue,
    buf: *mut c_char,
    len: c_int,
) {
    let mut stats = MaybeUninit::<serial_485_queue>::uninit();
    pthread_mutex_lock(addr_of_mut!((*sq).lock));
    memcpy(
        stats.as_mut_ptr() as *mut c_void,
        sq as *const c_void,
        size_of::<serial_485_queue>(),
    );
    pthread_mutex_unlock(addr_of_mut!((*sq).lock));
    let stats = stats.as_ptr();
    snprintf(
        buf,
        len as usize,
        c"bytes_write=%u bytes_read=%u bytes_invalid=%u".as_ptr(),
        (*stats).bytes_write,
        (*stats).bytes_read,
        (*stats).bytes_invalid,
    );
}

// Stock never initialises old_sent/old_receive, so on a queue from
// serial_485_queue_alloc this writes through null list pointers; mirrored, not
// fixed (notes/issues/serial_485_queue.md). Python cannot reach it.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn serial_485_queue_extract_old(
    sq: *mut serial_485_queue,
    sentq: c_int,
    mut q: *mut pull_message,
    max: c_int,
) -> c_int {
    let count: c_int = 100;
    let rootp = if sentq != 0 {
        addr_of_mut!((*sq).old_sent)
    } else {
        addr_of_mut!((*sq).old_receive)
    };
    let mut replacement = MaybeUninit::<list_head>::uninit();
    let mut current = MaybeUninit::<list_head>::uninit();
    let (replacement, current) = (replacement.as_mut_ptr(), current.as_mut_ptr());
    list_init(replacement);
    debug_queue_alloc(replacement, count);
    list_init(current);
    pthread_mutex_lock(addr_of_mut!((*sq).lock));
    list_join_tail(rootp, current);
    list_init(rootp);
    list_join_tail(replacement, rootp);
    pthread_mutex_unlock(addr_of_mut!((*sq).lock));
    let mut pos = 0;
    while !list_empty(current) {
        let mut qm = ((*current).root.next as *mut u8).sub(offset_of!(queue_485_message, node))
            as *mut queue_485_message;
        if (*qm).len != 0 && pos < max {
            let pqm = q;
            q = q.add(1);
            pos += 1;
            memcpy(
                (*pqm).msg.as_mut_ptr() as *mut c_void,
                (*qm).msg.as_ptr() as *const c_void,
                (*qm).len as usize,
            );
            (*pqm).len = (*qm).len;
        }
        list_del(addr_of_mut!((*qm).node));
        message_free(&mut qm);
    }
    pos
}
