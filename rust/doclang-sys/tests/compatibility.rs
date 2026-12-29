use doclang_sys::*;
use std::ptr;

#[test]
fn refuses_incompatible_consumers() {
    unsafe {
        assert_eq!(dclg_abi_version(), DCLG_ABI_VERSION);
        for (abi, major, minor) in [
            (DCLG_ABI_VERSION + 1, DCLG_VERSION_MAJOR, DCLG_VERSION_MINOR),
            (DCLG_ABI_VERSION, DCLG_VERSION_MAJOR + 1, DCLG_VERSION_MINOR),
            (DCLG_ABI_VERSION, DCLG_VERSION_MAJOR, DCLG_VERSION_MINOR + 1),
        ] {
            let mut doc = ptr::NonNull::<dclg_document>::dangling().as_ptr();
            let status = dclg_document_create(abi, major, minor, &mut doc);
            assert_eq!(status, DCLG_VERSION_MISMATCH as i32);
            assert!(doc.is_null());
            let mut package = ptr::NonNull::<dclx_document>::dangling().as_ptr();
            let status = dclx_document_create(abi, major, minor, &mut package);
            assert_eq!(status, DCLG_VERSION_MISMATCH as i32);
            assert!(package.is_null());
        }
    }
}

#[test]
fn failing_calls_clear_outputs() {
    unsafe {
        let mut out = ptr::NonNull::<dclg_buffer>::dangling().as_ptr();
        assert_eq!(
            dclg_document_xml(ptr::null(), &mut out),
            DCLG_INVALID_ARGUMENT as i32
        );
        assert!(out.is_null());
        dclg_buffer_release(out);
    }
}
