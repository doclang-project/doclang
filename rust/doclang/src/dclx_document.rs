use super::*;

#[derive(Clone, Copy, Debug)]
#[repr(u32)]
pub enum Role {
    Summary = sys::DCLG_SUMMARY,
    TableOfContents = sys::DCLG_TABLE_OF_CONTENTS,
    Concepts = sys::DCLG_CONCEPTS,
    References = sys::DCLG_REFERENCES,
}
#[derive(Debug, Clone, Copy, Default, PartialEq, Eq)]
pub struct WriteOptions {
    pub allow_stale_annotations: bool,
    pub allow_stale_sidecars: bool,
}
impl WriteOptions {
    fn flags(self) -> u32 {
        (u32::from(self.allow_stale_annotations) * sys::DCLG_ALLOW_STALE_ANNOTATIONS)
            | (u32::from(self.allow_stale_sidecars) * sys::DCLG_ALLOW_STALE_SIDECARS)
    }
}
/// Options for a preserving save. Verification reads and checks every copied member.
#[derive(Debug, Clone, Copy, Default, PartialEq, Eq)]
pub struct UpdateOptions {
    pub verify: bool,
    pub allow_stale_annotations: bool,
    pub allow_stale_sidecars: bool,
}
impl UpdateOptions {
    fn raw(self) -> sys::dclx_update_options {
        sys::dclx_update_options {
            struct_size: std::mem::size_of::<sys::dclx_update_options>(),
            flags: WriteOptions {
                allow_stale_annotations: self.allow_stale_annotations,
                allow_stale_sidecars: self.allow_stale_sidecars,
            }
            .flags(),
            verify: self.verify.into(),
        }
    }
}
/// Select captioned tables or pictures in addition to titles and headings.
/// Set `force` to replace an existing table of contents.
#[derive(Debug, Clone, Copy, Default, PartialEq, Eq)]
pub struct TocOptions {
    pub with_tables: bool,
    pub with_pictures: bool,
    /// Include nested headings and record the resulting outline depths in the TOC.
    pub with_nested: bool,
    pub force: bool,
}
#[derive(Debug, Clone, Copy)]
pub struct ArchiveLimits {
    pub max_archive_bytes: usize,
    pub max_entries: usize,
    pub max_entry_bytes: usize,
    pub max_total_bytes: usize,
    pub max_compression_ratio: usize,
}
impl ArchiveLimits {
    pub fn native_defaults() -> Result<Self> {
        initialize()?;
        let raw = output!(dclg_archive_limits_init(
            size_of::<sys::dclg_archive_limits>()
        ));
        Ok(Self {
            max_archive_bytes: raw.max_archive_bytes,
            max_entries: raw.max_entries,
            max_entry_bytes: raw.max_entry_bytes,
            max_total_bytes: raw.max_total_bytes,
            max_compression_ratio: raw.max_compression_ratio,
        })
    }
    fn raw(&self) -> sys::dclg_archive_limits {
        sys::dclg_archive_limits {
            struct_size: size_of::<sys::dclg_archive_limits>(),
            max_archive_bytes: self.max_archive_bytes,
            max_entries: self.max_entries,
            max_entry_bytes: self.max_entry_bytes,
            max_total_bytes: self.max_total_bytes,
            max_compression_ratio: self.max_compression_ratio,
        }
    }
}
fn paths(strings: Owned<sys::dclg_strings>) -> Result<Vec<String>> {
    let size = unsafe { sys::dclg_strings_size(strings.ptr()) };
    (0..size)
        .map(|i| {
            let value = output!(dclg_strings_get(strings.ptr(), i));
            unsafe { text(value) }
        })
        .collect()
}
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct PartInfo {
    pub part_path: String,
    pub name: Option<String>,
    pub mimetype: String,
    pub metadata_path: Option<String>,
    pub size: usize,
    pub compressed_size: Option<usize>,
    pub compression_method: Option<u16>,
    pub crc32: Option<u32>,
}
fn info(raw: *mut sys::dclx_part_info) -> Result<Option<PartInfo>> {
    if raw.is_null() {
        return Ok(None);
    }
    let owner = unsafe { Owned::adopt(raw, sys::dclx_part_info_release)? };
    let v = output!(dclx_part_info_get(owner.ptr()));
    unsafe {
        Ok(Some(PartInfo {
            part_path: text(v.part_path)?,
            mimetype: text(v.mimetype)?,
            size: v.size,
            name: (v.has_name != 0).then_some(text(v.name)?),
            metadata_path: (v.has_metadata != 0).then_some(text(v.metadata_path)?),
            compressed_size: (v.stored != 0).then_some(v.compressed_size),
            compression_method: (v.stored != 0).then_some(v.compression_method),
            crc32: (v.stored != 0).then_some(v.crc32),
        }))
    }
}

#[derive(Debug)]
pub struct Source {
    pub data: Buffer,
    pub mimetype: String,
}
/// Cloning a `DoclangXDocument` retains the same document. Use a byte round trip for an independent copy.
#[derive(Clone, Debug)]
pub struct DoclangXDocument(DoclangDocument);
impl DoclangXDocument {
    pub(crate) fn ptr(&self) -> *mut sys::dclx_document {
        self.0.ptr()
    }
    pub fn new() -> Result<Self> {
        Ok(Self(DoclangDocument(owned!(
            dclg_document_release,
            dclx_document_create(
                sys::DCLG_ABI_VERSION,
                sys::DCLG_VERSION_MAJOR,
                sys::DCLG_VERSION_MINOR
            )
        ))))
    }
    pub fn from_xml(xml: &str) -> Result<Self> {
        let mut dclx = Self::new()?;
        dclx.0.read_xml(xml)?;
        Ok(dclx)
    }
    /// Copies the current XML. The DCLX document starts without source, roles or parts.
    pub fn from_document(doc: &DoclangDocument) -> Result<Self> {
        let mut dclx = Self::new()?;
        dclx.read_xml_bytes(doc.xml_buffer()?.as_bytes())?;
        Ok(dclx)
    }
    /// An alias for traversal, validation and editing. Edits can make annotations and sidecars stale.
    pub fn document(&self) -> &DoclangDocument {
        &self.0
    }
    pub fn read_xml(&mut self, xml: &str) -> Result<()> {
        self.0.read_xml(xml)
    }
    /// Load an XML byte buffer as the main document of a new archive.
    pub fn read_xml_bytes(&mut self, xml: &[u8]) -> Result<()> {
        self.0.read_xml_bytes(xml)
    }
    pub fn read(&mut self, path: &str, limits: Option<&ArchiveLimits>) -> Result<()> {
        let limits = limits.map(ArchiveLimits::raw);
        unsafe {
            check(sys::dclx_document_read(
                self.ptr(),
                span(path),
                optional(&limits),
            ))
        }
    }
    pub fn read_bytes(&mut self, data: &[u8], limits: Option<&ArchiveLimits>) -> Result<()> {
        let limits = limits.map(ArchiveLimits::raw);
        unsafe {
            check(sys::dclx_document_read_bytes(
                self.ptr(),
                binary(data),
                optional(&limits),
            ))
        }
    }
    pub fn write(&mut self, path: &str, options: WriteOptions) -> Result<()> {
        unsafe {
            check(sys::dclx_document_write(
                self.ptr(),
                span(path),
                options.flags(),
            ))
        }
    }
    /// Successful writes acknowledge edits. Use the default options to reject stale metadata.
    pub fn write_bytes(&mut self, options: WriteOptions) -> Result<Buffer> {
        Ok(Buffer(owned!(
            dclg_buffer_release,
            dclx_document_write_bytes(self.ptr(), options.flags())
        )))
    }
    /// Write to a new file. Existing destinations are never overwritten.
    pub fn write_updated(&mut self, destination: &str, options: UpdateOptions) -> Result<()> {
        unsafe {
            check(sys::dclx_document_write_updated(
                self.ptr(),
                span(destination),
                &options.raw(),
            ))
        }
    }
    pub fn write_updated_bytes(&mut self, options: UpdateOptions) -> Result<Buffer> {
        Ok(Buffer(owned!(
            dclg_buffer_release,
            dclx_document_write_updated_bytes(self.ptr(), &options.raw())
        )))
    }
    pub fn annotations_stale(&self) -> Result<bool> {
        Ok(output!(dclx_document_stale(self.ptr())) & sys::DCLG_ALLOW_STALE_ANNOTATIONS != 0)
    }
    pub fn sidecars_stale(&self) -> Result<bool> {
        Ok(output!(dclx_document_stale(self.ptr())) & sys::DCLG_ALLOW_STALE_SIDECARS != 0)
    }
    pub fn source_path(&self) -> Result<String> {
        string!(dclx_document_source_path(self.ptr()))
    }
    pub fn has_archive(&self) -> Result<bool> {
        Ok(output!(dclx_document_has_archive(self.ptr())) != 0)
    }
    pub fn has_annotations(&self) -> Result<bool> {
        Ok(output!(dclx_document_has_annotations(self.ptr())) != 0)
    }
    pub fn has_source(&self) -> Result<bool> {
        Ok(output!(dclx_document_has_source(self.ptr())) != 0)
    }
    /// Absent source is None. A source containing zero bytes still has a MIME type.
    pub fn source(&self) -> Result<Option<Source>> {
        let mut raw = ptr::null_mut();
        let mime = output!(dclx_document_get_source(self.ptr(), &mut raw));
        if raw.is_null() && mime.is_null() {
            return Ok(None);
        }
        // Adopt both outputs before decoding either. Absence is two null handles.
        unsafe {
            let data = Buffer(Owned::adopt(raw, sys::dclg_buffer_release)?);
            let mimetype = Buffer(Owned::adopt(mime, sys::dclg_buffer_release)?);
            Ok(Some(Source {
                data,
                mimetype: mimetype.as_str()?.to_owned(),
            }))
        }
    }
    pub fn set_source(&mut self, data: &[u8], mime: &str) -> Result<()> {
        unsafe {
            check(sys::dclx_document_set_source(
                self.ptr(),
                binary(data),
                span(mime),
            ))
        }
    }
    pub fn source_info(&self) -> Result<Option<PartInfo>> {
        info(output!(dclx_document_source_info(self.ptr())))
    }
    pub fn part_info(&self, part: &str) -> Result<Option<PartInfo>> {
        info(output!(dclx_document_part_info(self.ptr(), span(part))))
    }
    pub fn set_named_source(&mut self, data: &[u8], mimetype: &str, name: &str) -> Result<()> {
        unsafe {
            check(sys::dclx_document_set_named_source(
                self.ptr(),
                binary(data),
                span(mimetype),
                &span(name),
            ))
        }
    }
    pub fn bind_source(&mut self, part: &str, name: Option<&str>) -> Result<()> {
        let name = name.map(span);
        unsafe {
            check(sys::dclx_document_bind_source(
                self.ptr(),
                span(part),
                optional(&name),
            ))
        }
    }
    pub fn extract_source(&self, destination: &str) -> Result<()> {
        unsafe {
            check(sys::dclx_document_extract_source(
                self.ptr(),
                span(destination),
            ))
        }
    }
    pub fn migrate_legacy_source(&mut self) -> Result<()> {
        unsafe { check(sys::dclx_document_migrate_legacy_source(self.ptr())) }
    }
    pub fn page_images(&self) -> Result<Vec<String>> {
        paths(owned!(
            dclg_strings_release,
            dclx_document_page_images(self.ptr())
        ))
    }
    pub fn resolve_src(&self, uri: &str) -> Result<Option<String>> {
        let raw = output!(dclx_document_resolve_src(self.ptr(), span(uri)));
        if raw.is_null() {
            return Ok(None);
        }
        let data = unsafe { Buffer(Owned::adopt(raw, sys::dclg_buffer_release)?) };
        Ok(Some(data.as_str()?.to_owned()))
    }
    pub fn clear_source(&mut self) -> Result<()> {
        unsafe { check(sys::dclx_document_clear_source(self.ptr())) }
    }
    pub fn part(&self, path: &str) -> Result<Option<Buffer>> {
        let p = output!(dclx_document_part(self.ptr(), span(path)));
        if p.is_null() {
            return Ok(None);
        }
        Ok(Some(Buffer(unsafe {
            Owned::adopt(p, sys::dclg_buffer_release)?
        })))
    }
    pub fn part_text(&self, path: &str) -> Result<Option<String>> {
        let p = output!(dclx_document_part_text(self.ptr(), span(path)));
        if p.is_null() {
            return Ok(None);
        }
        let buf = Buffer(unsafe { Owned::adopt(p, sys::dclg_buffer_release)? });
        Ok(Some(buf.as_str()?.to_owned()))
    }
    pub fn set_part(&mut self, path: &str, data: &[u8], mime: &str) -> Result<()> {
        unsafe {
            check(sys::dclx_document_set_part(
                self.ptr(),
                span(path),
                binary(data),
                span(mime),
            ))
        }
    }
    pub fn remove_part(&mut self, path: &str) -> Result<()> {
        unsafe { check(sys::dclx_document_remove_part(self.ptr(), span(path))) }
    }
    pub fn archive_paths(&self) -> Result<Vec<String>> {
        paths(owned!(
            dclg_strings_release,
            dclx_document_archive_paths(self.ptr())
        ))
    }
    pub fn annotation_paths() -> Result<Vec<String>> {
        paths(owned!(
            dclg_strings_release,
            dclx_document_annotation_paths()
        ))
    }
    /// Returns `false` if an existing TOC was kept.
    pub fn create_toc(&mut self, options: TocOptions) -> Result<bool> {
        let flags = (u32::from(options.with_tables) * sys::DCLG_TOC_WITH_TABLES)
            | (u32::from(options.with_pictures) * sys::DCLG_TOC_WITH_PICTURES)
            | (u32::from(options.with_nested) * sys::DCLG_TOC_WITH_NESTED)
            | (u32::from(options.force) * sys::DCLG_TOC_FORCE);
        Ok(output!(dclx_document_create_toc(self.ptr(), flags)) != 0)
    }
    pub fn set_role(&mut self, role: Role, value: &DoclangDocument) -> Result<()> {
        unsafe {
            check(sys::dclx_document_set_role(
                self.ptr(),
                role as u32,
                value.ptr(),
            ))
        }
    }
    pub fn get_role(&self, role: Role) -> Result<Option<DoclangDocument>> {
        let p = output!(dclx_document_get_role(self.ptr(), role as u32));
        if p.is_null() {
            return Ok(None);
        }
        Ok(Some(DoclangDocument(unsafe {
            Owned::adopt(p, sys::dclg_document_release)?
        })))
    }
    pub fn clear_role(&mut self, role: Role) -> Result<()> {
        unsafe { check(sys::dclx_document_clear_role(self.ptr(), role as u32)) }
    }
}
