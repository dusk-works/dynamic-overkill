//! Modified by dusk-works, 2026-12-30: Dynamic Overkill v1.0.0 (GPL-3.0-only).
//! Previously modified by gw1337x, 2026-12-21: Brutal Overkill fork of WinterMeat's Overkill VI.
//!
//! Dynamic Overkill for PengVIn. All mod logic lives in port/.

use std::ffi::c_void;

unsafe extern "C" {
    fn overkill_mod_entry(host: *const c_void, callbacks: *mut c_void) -> bool;
}

/// # Safety
/// Called by PengVIn, with the host and callback tables of its mod ABI.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn pengvin_mod_entry(host: *const c_void, callbacks: *mut c_void) -> bool {
    // SAFETY: both tables are passed on as they came; the C++ side checks their version and sizes.
    unsafe { overkill_mod_entry(host, callbacks) }
}
