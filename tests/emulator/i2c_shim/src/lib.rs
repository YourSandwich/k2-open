//! LD_PRELOAD shim for stock `klipper_mcu`: emulates the i2c-dev node `/dev/i2c-1` holding a
//! BL24C16F EEPROM (eight 256-byte blocks at 0x50-0x57), loaded from the file in `$K2_I2C_EEPROM`.
use std::ffi::CStr;
use std::os::raw::{c_char, c_int, c_ulong, c_void};
use std::sync::{Mutex, OnceLock};

const DEVICE: &[u8] = b"/dev/i2c-1";
const I2C_SLAVE: c_ulong = 0x0703;
const ENXIO: c_int = 6;
const ENOTTY: c_int = 25;
const PAGE: usize = 16;
const SIZE: usize = 2048;

struct State {
    mem: Vec<u8>,
    ptr: usize,
    fds: Vec<(c_int, u8)>,
}

static STATE: Mutex<State> = Mutex::new(State { mem: Vec::new(), ptr: 0, fds: Vec::new() });

extern "C" {
    fn dlsym(handle: *mut c_void, symbol: *const c_char) -> *mut c_void;
    fn __errno_location() -> *mut c_int;
}

unsafe fn next<T: Copy>(cell: &OnceLock<usize>, name: &CStr) -> T {
    let addr = *cell.get_or_init(|| dlsym(-1isize as *mut c_void, name.as_ptr()) as usize);
    std::mem::transmute_copy(&addr)
}

unsafe fn log(msg: String) {
    static REAL: OnceLock<usize> = OnceLock::new();
    let write: unsafe extern "C" fn(c_int, *const c_void, usize) -> isize = next(&REAL, c"write");
    write(2, msg.as_ptr().cast(), msg.len());
}

unsafe fn fail(errno: c_int) -> c_int {
    *__errno_location() = errno;
    -1
}

fn slave(state: &State, fd: c_int) -> Option<u8> {
    state.fds.iter().find(|(f, _)| *f == fd).map(|&(_, addr)| addr)
}

// AAPCS passes the first variadic word in r2, so a fixed third parameter matches open(path, flags, ...). rustc from
// 1.99 on refuses that form (a stable Rust cannot define a variadic one); older ones do not know the lint
#[allow(unknown_lints, invalid_runtime_symbol_definitions)]
#[no_mangle]
pub unsafe extern "C" fn open(path: *const c_char, flags: c_int, mode: c_int) -> c_int {
    static REAL: OnceLock<usize> = OnceLock::new();
    let real: unsafe extern "C" fn(*const c_char, c_int, c_int) -> c_int = next(&REAL, c"open");
    if CStr::from_ptr(path).to_bytes() != DEVICE {
        return real(path, flags, mode);
    }
    let fd = real(c"/dev/null".as_ptr(), flags, mode);
    // loaded without holding STATE: std's file reads go through this shim's read and close
    if STATE.lock().unwrap().mem.is_empty() {
        let file = std::env::var_os("K2_I2C_EEPROM").expect("K2_I2C_EEPROM not set");
        let mem = std::fs::read(file).expect("K2_I2C_EEPROM unreadable");
        assert_eq!(mem.len(), SIZE, "K2_I2C_EEPROM must hold {SIZE} bytes");
        STATE.lock().unwrap().mem = mem;
    }
    STATE.lock().unwrap().fds.push((fd, 0));
    log(format!("i2c-shim: open /dev/i2c-1 -> fd {fd}\n"));
    fd
}

#[no_mangle]
pub unsafe extern "C" fn ioctl(fd: c_int, request: c_ulong, arg: c_ulong) -> c_int {
    static REAL: OnceLock<usize> = OnceLock::new();
    let mut state = STATE.lock().unwrap();
    let Some(dev) = state.fds.iter_mut().find(|(f, _)| *f == fd) else {
        drop(state);
        let real: unsafe extern "C" fn(c_int, c_ulong, c_ulong) -> c_int = next(&REAL, c"ioctl");
        return real(fd, request, arg);
    };
    log(format!("i2c-shim: fd {fd} ioctl {request:#x} {arg:#x}\n"));
    if request != I2C_SLAVE {
        return fail(ENOTTY);
    }
    dev.1 = arg as u8;
    0
}

// A write is the word address within the slave's 256-byte block, then data that rolls over
// inside its 16-byte page, as the BL24C16F datasheet's page write does.
#[no_mangle]
pub unsafe extern "C" fn write(fd: c_int, buf: *const c_void, len: usize) -> isize {
    static REAL: OnceLock<usize> = OnceLock::new();
    let mut state = STATE.lock().unwrap();
    let Some(addr) = slave(&state, fd) else {
        drop(state);
        let real: unsafe extern "C" fn(c_int, *const c_void, usize) -> isize = next(&REAL, c"write");
        return real(fd, buf, len);
    };
    let data = std::slice::from_raw_parts(buf.cast::<u8>(), len);
    log(format!("i2c-shim: {addr:#x} write {data:02x?}\n"));
    if !(0x50..0x58).contains(&addr) {
        return fail(ENXIO) as isize;
    }
    if let Some((&word, bytes)) = data.split_first() {
        state.ptr = usize::from(addr - 0x50) * 256 + usize::from(word);
        for &byte in bytes {
            let ptr = state.ptr;
            state.mem[ptr] = byte;
            state.ptr = ptr & !(PAGE - 1) | (ptr + 1) & (PAGE - 1);
        }
    }
    len as isize
}

// Sequential read from the current address, rolling over the whole 2 KB array.
#[no_mangle]
pub unsafe extern "C" fn read(fd: c_int, buf: *mut c_void, len: usize) -> isize {
    static REAL: OnceLock<usize> = OnceLock::new();
    let mut state = STATE.lock().unwrap();
    let Some(addr) = slave(&state, fd) else {
        drop(state);
        let real: unsafe extern "C" fn(c_int, *mut c_void, usize) -> isize = next(&REAL, c"read");
        return real(fd, buf, len);
    };
    if !(0x50..0x58).contains(&addr) {
        return fail(ENXIO) as isize;
    }
    let out = std::slice::from_raw_parts_mut(buf.cast::<u8>(), len);
    for byte in out.iter_mut() {
        *byte = state.mem[state.ptr];
        state.ptr = (state.ptr + 1) % SIZE;
    }
    log(format!("i2c-shim: {addr:#x} read {out:02x?}\n"));
    len as isize
}

#[no_mangle]
pub unsafe extern "C" fn close(fd: c_int) -> c_int {
    static REAL: OnceLock<usize> = OnceLock::new();
    STATE.lock().unwrap().fds.retain(|(f, _)| *f != fd);
    let real: unsafe extern "C" fn(c_int) -> c_int = next(&REAL, c"close");
    real(fd)
}
