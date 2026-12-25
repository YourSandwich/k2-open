// The closed chelper objects of K2 Plus stock firmware 1.1.8.0, one module per object, exporting the
// identical C ABI for linking into c_helper.so (the same file in 1.1.7.0 and 1.1.8.2).
//
// This file may be distributed under the terms of the GNU GPLv3 license.

#![no_std]
// The safety contract of every export is the stock C API (notes/protocol/).
#![allow(clippy::missing_safety_doc)]

#[cfg(feature = "filament_change")]
pub mod filament_change;
#[cfg(feature = "msgblock_485")]
pub mod msgblock_485;
#[cfg(feature = "serial_485_queue")]
pub mod serial_485_queue;

unsafe extern "C" {
    fn abort() -> !;
}

#[panic_handler]
fn panic(_: &core::panic::PanicInfo) -> ! {
    unsafe { abort() }
}
