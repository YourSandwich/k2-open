// RS485 frame CRC and frame check
// Follows Klipper's klippy/chelper/msgblock.c, Copyright (C) 2016-2021  Kevin O'Connor <kevin@koconnor.net>
// Mirrors the closed msgblock_485.o of K2 Plus stock firmware 1.1.8.0 (1.1.7.0 and 1.1.8.2 have the same c_helper.so).
//
// This file may be distributed under the terms of the GNU GPLv3 license.

use core::ffi::{c_char, c_int, c_void};

pub const MESSAGE_BUF_MIN: c_int = 6;
pub const MESSAGE_485_MIN: c_int = 3;
pub const MESSAGE_485_MAX: c_int = 255;
pub const MESSAGE_485_HEAD: c_int = 0xF7;
pub const MESSAGE_485_POS_HEAD: c_int = 0;
pub const MESSAGE_485_POS_LEN: c_int = 2;
pub const MESSAGE_485_HEADER_SIZE: c_int = 1;
pub const MESSAGE_485_TRAILER_CRC: c_int = 1;
pub const MESSAGE_485_TRAILER_SIZE: c_int = 1;
pub const MAX_PENDING_BLOCKS_485: c_int = 1;
pub const MESSAGE_485_SIZE_OUTSIDE_DATA: c_int = 3;

unsafe extern "C" {
    fn errorf(fmt: *const c_char, ...);
    fn memchr(s: *const c_void, c: c_int, n: usize) -> *mut c_void;
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn msgblock_485_crc8(data: *const u8, len: u32) -> u8 {
    let mut crc: u8 = 0;
    for i in 0..len {
        crc ^= unsafe { *data.add(i as usize) };
        for _j in 0..8u32 {
            if crc & 0x80 != 0 {
                crc = (crc << 1) ^ 0x07;
            } else {
                crc <<= 1;
            }
        }
    }
    crc
}

// Return the frame length, 0 to wait for more data, or -n to discard n bytes.
// A bad len or CRC resyncs from the byte after the head; need_sync and a bad
// head resync from buf.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn msgblock_485_check(
    need_sync: *mut u8,
    buf: *mut u8,
    buf_len: c_int,
) -> c_int {
    let mut head = buf;
    let mut check_len = buf_len;
    if buf_len < MESSAGE_BUF_MIN {
        unsafe {
            errorf(c"buf_len = 0x%x".as_ptr(), buf_len);
            for i in 0..buf_len {
                errorf(c"buf[%d] = 0x%x".as_ptr(), i, *buf.add(i as usize) as c_int);
            }
        }
        return 0;
    }
    'error: {
        if unsafe { *need_sync } != 0 {
            break 'error;
        }
        let msghead = unsafe { *buf.add(MESSAGE_485_POS_HEAD as usize) };
        if msghead as c_int != MESSAGE_485_HEAD {
            unsafe {
                errorf(
                    c"msghead = 0x%x, buf_len = 0x%x".as_ptr(),
                    msghead as c_int,
                    buf_len,
                );
                for i in 0..buf_len {
                    errorf(c"buf[%d] = 0x%x".as_ptr(), i, *buf.add(i as usize) as c_int);
                }
            }
            break 'error;
        }
        let msglen = unsafe { *buf.add(MESSAGE_485_POS_LEN as usize) };
        if (msglen as c_int) < MESSAGE_485_MIN {
            head = unsafe { buf.add(1) };
            check_len = buf_len - 1;
            unsafe {
                errorf(
                    c"msglen = 0x%x, buf_len = 0x%x".as_ptr(),
                    msglen as c_int,
                    buf_len,
                );
                for i in 0..buf_len {
                    errorf(c"buf[%d] = 0x%x".as_ptr(), i, *buf.add(i as usize) as c_int);
                }
            }
            break 'error;
        }
        if msglen as c_int + 2 >= buf_len {
            unsafe {
                errorf(
                    c"buf_len = 0x%x, msglen = 0x%x".as_ptr(),
                    buf_len,
                    msglen as c_int,
                );
                for i in 0..buf_len {
                    errorf(c"buf[%d] = 0x%x".as_ptr(), i, *buf.add(i as usize) as c_int);
                }
            }
            return 0;
        }
        let datacrc = unsafe { buf.add(MESSAGE_485_POS_LEN as usize) };
        let crclen = msglen as u32;
        let msgcrc8 = unsafe { *datacrc.add(crclen as usize) };
        let crc = unsafe { msgblock_485_crc8(datacrc, crclen) };
        if crc != msgcrc8 {
            head = unsafe { buf.add(1) };
            check_len = buf_len - 1;
            unsafe {
                errorf(
                    c"crc = 0x%x, msgcrc8 = 0x%x, buf_len = 0x%x".as_ptr(),
                    crc as c_int,
                    msgcrc8 as c_int,
                    buf_len,
                );
            }
            break 'error;
        }
        return msglen as c_int + MESSAGE_485_SIZE_OUTSIDE_DATA;
    }
    let next_head = unsafe { memchr(head as *const c_void, MESSAGE_485_HEAD, check_len as usize) };
    unsafe {
        errorf(c"Discard bytes until next HEAD found".as_ptr());
        for i in 0..buf_len {
            errorf(c"buf[%d] = 0x%x".as_ptr(), i, *buf.add(i as usize) as c_int);
        }
    }
    if !next_head.is_null() {
        unsafe {
            *need_sync = 0;
            errorf(
                c"-(next_head - buf) = %d".as_ptr(),
                -(next_head as *mut u8).offset_from(buf),
            );
            return -(next_head as *mut u8).offset_from(buf) as c_int;
        }
    }
    unsafe {
        errorf(c"-buf_len = %d".as_ptr(), -buf_len);
        *need_sync = 1;
    }
    -buf_len
}
