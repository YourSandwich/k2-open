// Flush volume between two filament colours
// Follows Bambu Studio by Bambu Lab, based on PrusaSlicer by Prusa Research: FlushVolCalc.cpp and RGB2HSV in ColorSpaceConvert.cpp
// Mirrors the closed filament_change.o of K2 Plus stock firmware 1.1.8.0 (1.1.7.0 and 1.1.8.2 have the same c_helper.so).
//
// This file may be distributed under the terms of the GNU AGPLv3 license, as they are (klipper/chelper/LICENSE.AGPL-3.0).

// Stock's own names, mirrored 1:1.
#![allow(non_upper_case_globals, non_camel_case_types, non_snake_case)]

use core::ffi::{c_char, c_int};

#[repr(C)]
#[derive(Clone, Copy)]
pub struct rgb_t {
    pub r: u8,
    pub g: u8,
    pub b: u8,
}

const _: () = assert!(size_of::<rgb_t>() == 3 && align_of::<rgb_t>() == 1);

// Declared by stock and used nowhere (notes/issues/filament_change.md).
#[allow(dead_code)]
const g_min_flush_volume_from_support: c_int = 420;
const g_flush_volume_to_support: c_int = 230;
#[allow(dead_code)]
const g_min_flush_multiplier: f32 = 0.0;
#[allow(dead_code)]
const g_max_flush_multiplier: f32 = 3.0;

#[unsafe(no_mangle)]
pub static m_max_flush_volume: f32 = 800.0;

unsafe extern "C" {
    fn fmax(x: f64, y: f64) -> f64;
    fn fmin(x: f64, y: f64) -> f64;
    fn fmod(x: f64, y: f64) -> f64;
    fn pow(x: f64, y: f64) -> f64;
    fn sin(x: f64) -> f64;
    fn cos(x: f64) -> f64;
    fn sqrt(x: f64) -> f64;
    fn sqrtf(x: f32) -> f32;
    fn printf(fmt: *const c_char, ...) -> c_int;
}

fn to_radians(degree: f32) -> f32 {
    ((degree / 180.0) as f64 * core::f64::consts::PI) as f32
}

fn DeltaHS_BBS(h1: f32, s1: f32, v1: f32, h2: f32, s2: f32, v2: f32) -> f32 {
    let h1_rad = to_radians(h1);
    let h2_rad = to_radians(h2);
    unsafe {
        let dx = (cos(h1_rad as f64) * s1 as f64 * v1 as f64
            - cos(h2_rad as f64) * s2 as f64 * v2 as f64) as f32;
        let dy = (sin(h1_rad as f64) * s1 as f64 * v1 as f64
            - sin(h2_rad as f64) * s2 as f64 * v2 as f64) as f32;
        let dxy = sqrtf(dx * dx + dy * dy);
        fmin(1.2f32 as f64, dxy as f64) as f32
    }
}

fn RGB2HSV(r: f32, g: f32, b: f32, h: &mut f32, s: &mut f32, v: &mut f32) {
    let Cmax = unsafe { fmax(fmax(r as f64, g as f64), b as f64) } as f32;
    let Cmin = unsafe { fmin(fmin(r as f64, g as f64), b as f64) } as f32;
    let delta = Cmax - Cmin;
    if (delta.abs() as f64) < 0.001 {
        *h = 0.0;
    } else if r == Cmax {
        *h = (60.0 * unsafe { fmod(((g - b) / delta) as f64, 6.0) }) as f32;
    } else if g == Cmax {
        *h = 60.0 * ((b - r) / delta + 2.0);
    } else {
        *h = 60.0 * ((r - g) / delta + 4.0);
    }
    if (Cmax.abs() as f64) < 0.001 {
        *s = 0.0;
    } else {
        *s = delta / Cmax;
    }
    *v = Cmax;
}

fn get_luminance(r: f32, g: f32, b: f32) -> f32 {
    (r as f64 * 0.3 + g as f64 * 0.59 + b as f64 * 0.11) as f32
}

fn calc_triangle_3rd_edge(edge_a: f32, edge_b: f32, degree_ab: f32) -> f32 {
    unsafe {
        sqrt(
            (edge_a * edge_a + edge_b * edge_b) as f64
                - (2.0 * edge_a * edge_b) as f64 * cos(to_radians(degree_ab) as f64),
        ) as f32
    }
}

fn calc_flushing_volume(from: rgb_t, to: rgb_t, extra_flush_volume: f32) -> c_int {
    let (mut from_hsv_h, mut from_hsv_s, mut from_hsv_v) = (0.0, 0.0, 0.0);
    let (mut to_hsv_h, mut to_hsv_s, mut to_hsv_v) = (0.0, 0.0, 0.0);
    RGB2HSV(
        from.r as f32 / 255.0,
        from.g as f32 / 255.0,
        from.b as f32 / 255.0,
        &mut from_hsv_h,
        &mut from_hsv_s,
        &mut from_hsv_v,
    );
    RGB2HSV(
        to.r as f32 / 255.0,
        to.g as f32 / 255.0,
        to.b as f32 / 255.0,
        &mut to_hsv_h,
        &mut to_hsv_s,
        &mut to_hsv_v,
    );
    let mut hs_dist = DeltaHS_BBS(
        from_hsv_h, from_hsv_s, from_hsv_v, to_hsv_h, to_hsv_s, to_hsv_v,
    );
    let from_lumi = get_luminance(
        from.r as f32 / 255.0,
        from.g as f32 / 255.0,
        from.b as f32 / 255.0,
    );
    let to_lumi = get_luminance(
        to.r as f32 / 255.0,
        to.g as f32 / 255.0,
        to.b as f32 / 255.0,
    );
    let lumi_flush;
    if from_lumi <= to_lumi {
        lumi_flush = (560.0 * unsafe { pow((to_lumi - from_lumi) as f64, 0.7f32 as f64) }) as f32;
    } else {
        lumi_flush = 80.0 * (from_lumi - to_lumi);
        let inter_hsv_v = (0.67 * to_hsv_v as f64 + 0.33 * from_hsv_v as f64) as f32;
        hs_dist = unsafe { fmin(inter_hsv_v as f64, hs_dist as f64) } as f32;
    }
    let hs_flush = g_flush_volume_to_support as f32 * hs_dist;
    let mut flush_volume = calc_triangle_3rd_edge(hs_flush, lumi_flush, 120.0);
    flush_volume = unsafe { fmax(flush_volume as f64, 60.0) } as f32;
    flush_volume += extra_flush_volume;
    unsafe { fmin((flush_volume as c_int) as f64, m_max_flush_volume as f64) as c_int }
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn get_flushing_volume(source: rgb_t, target: rgb_t) -> c_int {
    calc_flushing_volume(source, target, 0.0)
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn main() -> c_int {
    let from = rgb_t { r: 0, g: 0, b: 0 };
    let to = rgb_t {
        r: 225,
        g: 55,
        b: 180,
    };
    let volume = unsafe { get_flushing_volume(from, to) };
    unsafe { printf(c"volume = %d\n".as_ptr(), volume) };
    0
}
