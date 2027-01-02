#![doc = include_str!("../../README.md")]
//! ## Handle rules checked by the compiler
//!
//! Documents and nodes are shared on clone. Serialize access to all aliases.
//! Native handles cannot cross threads.
//! ```compile_fail,E0277
//! let doc = doclang::DoclangDocument::empty().unwrap();
//! std::thread::spawn(move || doc.xml());
//! ```
//! ```compile_fail,E0277
//! fn require_sync<T: Sync>() {}
//! require_sync::<doclang::Node>();
//! ```
//! Binary slices borrow an immutable buffer, independent of its originating document.
//! ```compile_fail,E0716
//! let bytes = doclang::DoclangDocument::empty().unwrap().xml_buffer().unwrap().as_bytes();
//! println!("{bytes:?}");
//! ```

use doclang_sys as sys;
use std::ffi::CStr;
use std::ptr::{self, NonNull};
use std::sync::OnceLock;

/// Status categories mirror the public C ABI. The original code stays available on Error.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
#[non_exhaustive]
pub enum ErrorKind {
    InvalidArgument,
    VersionMismatch,
    InvalidXml,
    OutOfMemory,
    InternalError,
    OutOfRange,
    StaleCursor,
    InvalidDclxDocument,
    IoError,
    StaleDclxDocument,
    Unknown,
}

impl Error {
    pub fn kind(&self) -> ErrorKind {
        match self.status as u32 {
            sys::DCLG_INVALID_ARGUMENT => ErrorKind::InvalidArgument,
            sys::DCLG_VERSION_MISMATCH => ErrorKind::VersionMismatch,
            sys::DCLG_INVALID_XML => ErrorKind::InvalidXml,
            sys::DCLG_OUT_OF_MEMORY => ErrorKind::OutOfMemory,
            sys::DCLG_INTERNAL_ERROR => ErrorKind::InternalError,
            sys::DCLG_OUT_OF_RANGE => ErrorKind::OutOfRange,
            sys::DCLG_STALE_CURSOR => ErrorKind::StaleCursor,
            sys::DCLG_INVALID_DCLX_DOCUMENT => ErrorKind::InvalidDclxDocument,
            sys::DCLG_IO_ERROR => ErrorKind::IoError,
            sys::DCLG_STALE_DCLX_DOCUMENT => ErrorKind::StaleDclxDocument,
            _ => ErrorKind::Unknown,
        }
    }
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Error {
    pub status: i32,
    pub message: String,
}
impl std::fmt::Display for Error {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        f.write_str(&self.message)
    }
}
impl std::error::Error for Error {}
pub type Result<T> = std::result::Result<T, Error>;

fn internal(message: &str) -> Error {
    Error {
        status: sys::DCLG_INTERNAL_ERROR as i32,
        message: message.into(),
    }
}

fn check(status: i32) -> Result<()> {
    if status == 0 {
        return Ok(());
    }
    // The diagnostic is thread-local and may be replaced on the next call.
    let message = unsafe { CStr::from_ptr(sys::dclg_last_error()) }
        .to_string_lossy()
        .into_owned();
    Err(Error { status, message })
}

/// Check ABI and release compatibility before using even unversioned factories.
pub fn initialize() -> Result<()> {
    static INIT: OnceLock<Result<()>> = OnceLock::new();
    INIT.get_or_init(|| unsafe {
        if sys::dclg_abi_version() != sys::DCLG_ABI_VERSION {
            return Err(Error {
                status: sys::DCLG_VERSION_MISMATCH as i32,
                message: "incompatible DocLang ABI".into(),
            });
        }
        // The ABI generation alone does not distinguish experimental minor releases.
        let mut probe = ptr::null_mut();
        check(sys::dclg_document_create(
            sys::DCLG_ABI_VERSION,
            sys::DCLG_VERSION_MAJOR,
            sys::DCLG_VERSION_MINOR,
            &mut probe,
        ))?;
        sys::dclg_document_release(probe);
        Ok(())
    })
    .clone()
}

// Every successful non-null handle output transfers exactly one reference.
// NonNull keeps handles !Send and !Sync, including retained aliases.
#[derive(Debug)]
struct Owned<T> {
    ptr: NonNull<T>,
    release: unsafe extern "C" fn(*mut T),
}
impl<T> Owned<T> {
    unsafe fn adopt(ptr: *mut T, release: unsafe extern "C" fn(*mut T)) -> Result<Self> {
        Ok(Self {
            ptr: NonNull::new(ptr).ok_or_else(|| internal("missing required handle"))?,
            release,
        })
    }
    fn ptr(&self) -> *mut T {
        self.ptr.as_ptr()
    }
}
impl<T> Drop for Owned<T> {
    fn drop(&mut self) {
        // SAFETY: the originating API transfers one reference and supplies its matching release.
        unsafe { (self.release)(self.ptr()) }
    }
}

// Read an initialized output only on success. Each invocation is private to the FFI layer.
macro_rules! output {
    ($function:ident($($arg:expr),* $(,)?)) => {{
        let mut out = std::mem::MaybeUninit::uninit();
        // SAFETY: the operation writes all fields on success. Optional outputs
        // use a null pointer or explicit presence bit, never uninitialized data.
        unsafe {
            check(sys::$function($($arg,)* out.as_mut_ptr()))?;
            out.assume_init()
        }
    }};
}

macro_rules! owned {
    ($release:ident, $function:ident($($arg:expr),* $(,)?)) => {{
        initialize()?;
        let raw = output!($function($($arg),*));
        // SAFETY: each factory supplies its handle's corresponding destructor.
        unsafe { Owned::adopt(raw, sys::$release) }?
    }};
}

macro_rules! string {
    ($function:ident($($arg:expr),* $(,)?)) => {{
        let data = Buffer(owned!(dclg_buffer_release, $function($($arg),*)));
        data.as_str().map(str::to_owned)
    }};
}

fn span(s: &str) -> sys::dclg_span {
    binary(s.as_bytes())
}
fn binary(data: &[u8]) -> sys::dclg_span {
    sys::dclg_span {
        data: data.as_ptr().cast(),
        size: data.len(),
    }
}
fn optional<T>(v: &Option<T>) -> *const T {
    v.as_ref().map_or(ptr::null(), ptr::from_ref)
}

// SAFETY: The caller must keep the view's immutable snapshot alive throughout this copy.
unsafe fn text(s: sys::dclg_span) -> Result<String> {
    if s.size == 0 {
        return Ok(String::new());
    }
    if s.data.is_null() {
        return Err(internal("missing span data"));
    }
    let bytes = unsafe { std::slice::from_raw_parts(s.data.cast(), s.size) };
    utf8(bytes).map(str::to_owned)
}
fn utf8(data: &[u8]) -> Result<&str> {
    std::str::from_utf8(data).map_err(|_| internal("invalid UTF-8 returned by DocLang"))
}

#[derive(Debug)]
pub struct Buffer(Owned<sys::dclg_buffer>);
impl Buffer {
    /// The immutable snapshot may contain embedded zeros and invalid UTF-8.
    pub fn as_bytes(&self) -> &[u8] {
        // SAFETY: this immutable buffer owns the allocation until the end of the borrow.
        unsafe {
            let n = sys::dclg_buffer_size(self.0.ptr());
            if n == 0 {
                return &[];
            }
            let data = sys::dclg_buffer_data(self.0.ptr());
            assert!(!data.is_null());
            std::slice::from_raw_parts(data.cast(), n)
        }
    }
    pub fn as_str(&self) -> Result<&str> {
        utf8(self.as_bytes())
    }
}

#[derive(Debug, Copy, Clone, PartialEq, Eq, PartialOrd, Ord)]
pub struct Version {
    pub major: u32,
    pub minor: u32,
}
impl std::str::FromStr for Version {
    type Err = Error;
    fn from_str(value: &str) -> Result<Self> {
        initialize()?;
        Ok(output!(dclg_version_parse(span(value))).into())
    }
}
impl From<sys::dclg_version> for Version {
    fn from(v: sys::dclg_version) -> Self {
        Self {
            major: v.major,
            minor: v.minor,
        }
    }
}
impl Version {
    /// Ask the installed library to format the version as major.minor.
    pub fn format(self) -> Result<String> {
        string!(dclg_version_format(sys::dclg_version {
            major: self.major,
            minor: self.minor
        }))
    }
}
#[repr(u32)]
#[derive(Clone, Copy, Debug)]
pub enum Vocabulary {
    Element = sys::DCLG_ELEMENT,
    Attribute = sys::DCLG_ATTRIBUTE,
    Otsl = sys::DCLG_OTSL,
}
impl Vocabulary {
    /// The library uses zero for an unknown spelling. The safe API returns None.
    pub fn lookup(self, name: &str) -> Result<Option<u32>> {
        initialize()?;
        let id = output!(dclg_vocabulary_lookup(self as u32, span(name)));
        Ok((id != 0).then_some(id))
    }
    pub fn name(self, id: u32) -> Result<String> {
        initialize()?;
        let p = output!(dclg_vocabulary_name(self as u32, id));
        if p.is_null() {
            return Err(internal("missing vocabulary name"));
        }
        // Static C string owned by the vocabulary.
        Ok(utf8(unsafe { CStr::from_ptr(p) }.to_bytes())?.to_owned())
    }
}

mod dclx_document;
mod document;
mod editing;
mod grid;
mod index;
mod properties;
mod queries;
mod structure;
mod validation;
pub use dclx_document::*;
pub use document::*;
pub use editing::*;
pub use grid::*;
pub use index::*;
pub use properties::*;
pub use queries::*;
pub use structure::*;
pub use validation::*;
