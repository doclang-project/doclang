use super::*;

#[derive(Debug)]
pub struct DoclangDocument(pub(crate) Owned<sys::dclg_document>);
impl Clone for DoclangDocument {
    fn clone(&self) -> Self {
        // Retain before constructing an alias. Clone cannot return a refcount overflow.
        unsafe {
            check(sys::dclg_document_retain(self.ptr())).expect("cannot retain document");
            Self(Owned {
                ptr: self.0.ptr,
                release: self.0.release,
            })
        }
    }
}

/// Four raw (x, y) pairs clockwise from the content's upright top left.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Quad(pub [[i64; 2]; 4]);

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct BoundingBox(pub [f32; 4]);
impl From<sys::dclg_box> for BoundingBox {
    fn from(b: sys::dclg_box) -> Self {
        Self([b.x0, b.y0, b.x1, b.y1])
    }
}
#[derive(Debug, PartialEq)]
pub struct Item {
    pub name: String,
    pub xml: String,
    pub text: String,
    pub xpath: Option<String>,
    pub page: Option<i32>,
    pub bbox: Option<[i32; 4]>,
}
#[derive(Debug, PartialEq)]
pub struct NodeRecord {
    pub xpath: String,
    pub parent_xpath: String,
    pub name: String,
    pub text: String,
    pub truncated: bool,
    pub page: i32,
    pub bbox: Option<BoundingBox>,
}

/// Retains its parent. A single stale-cursor error ends the iterator.
#[derive(Debug)]
pub struct Cursor(Owned<sys::dclg_cursor>, bool);
impl Cursor {
    fn advance(&mut self) -> Result<Option<Item>> {
        let p = output!(dclg_cursor_next(self.0.ptr()));
        if p.is_null() {
            return Ok(None);
        }
        // The cursor transfers the item; all its spans are copied before release.
        unsafe {
            let item = Owned::adopt(p, sys::dclg_item_release)?;
            let mut view = std::mem::MaybeUninit::uninit();
            check(sys::dclg_item_get(item.ptr(), view.as_mut_ptr()))?;
            let v = view.assume_init();
            Ok(Some(Item {
                name: text(v.name)?,
                xml: text(v.xml)?,
                text: text(v.text)?,
                xpath: (v.has_xpath != 0).then(|| text(v.xpath)).transpose()?,
                page: (v.has_page != 0).then_some(v.page),
                bbox: (v.has_bbox != 0).then_some(v.bbox),
            }))
        }
    }
}
impl Iterator for Cursor {
    type Item = Result<Item>;
    fn next(&mut self) -> Option<Self::Item> {
        if self.1 {
            return None;
        }
        let value = self.advance();
        self.1 = !matches!(value, Ok(Some(_)));
        value.transpose()
    }
}
impl std::iter::FusedIterator for Cursor {}

impl DoclangDocument {
    pub(crate) fn ptr(&self) -> *mut sys::dclg_document {
        self.0.ptr()
    }
    /// An unloaded document, suitable for loading from a file or string.
    pub fn new() -> Result<Self> {
        Ok(Self(owned!(
            dclg_document_release,
            dclg_document_create(
                sys::DCLG_ABI_VERSION,
                sys::DCLG_VERSION_MAJOR,
                sys::DCLG_VERSION_MINOR
            )
        )))
    }
    /// A loaded document with an empty versioned root.
    pub fn empty() -> Result<Self> {
        Ok(Self(owned!(dclg_document_release, dclg_document_empty())))
    }
    pub fn empty_version(version: Version) -> Result<Self> {
        let v = sys::dclg_version {
            major: version.major,
            minor: version.minor,
        };
        Ok(Self(owned!(
            dclg_document_release,
            dclg_document_empty_version(v)
        )))
    }
    pub fn from_xml(xml: &str) -> Result<Self> {
        let mut doc = Self::new()?;
        doc.read_xml(xml)?;
        Ok(doc)
    }
    /// Replaces the document. On parse failure the unloaded handle retains its diagnostic.
    pub fn read_xml(&mut self, xml: &str) -> Result<()> {
        self.read_xml_bytes(xml.as_bytes())
    }
    /// Parse original XML bytes using their declared encoding and keep them for a clean save.
    pub fn read_xml_bytes(&mut self, xml: &[u8]) -> Result<()> {
        unsafe {
            check(sys::dclg_document_read_xml(
                self.ptr(),
                xml.as_ptr().cast(),
                xml.len(),
            ))
        }
    }
    /// The original bytes for a clean load, or the result of the most recent edit.
    pub fn xml_buffer(&self) -> Result<Buffer> {
        Ok(Buffer(owned!(
            dclg_buffer_release,
            dclg_document_xml(self.ptr())
        )))
    }
    /// Interpret the XML bytes as UTF-8. Use `xml_buffer()` for other encodings.
    pub fn xml(&self) -> Result<String> {
        self.xml_buffer()?.as_str().map(str::to_owned)
    }
    pub fn valid(&self) -> Result<bool> {
        Ok(output!(dclg_document_valid(self.ptr())) != 0)
    }
    pub fn version(&self) -> Result<Option<Version>> {
        let mut present = 0;
        let mut v = sys::dclg_version { major: 0, minor: 0 };
        unsafe { check(sys::dclg_document_version(self.ptr(), &mut v, &mut present))? }
        Ok((present != 0).then(|| v.into()))
    }
    pub fn last_error(&self) -> Result<String> {
        string!(dclg_document_last_error(self.ptr()))
    }
    /// On a missing path the engine returns an empty string and sets last_error().
    pub fn at(&self, xpath: &str, mode: &str) -> Result<String> {
        string!(dclg_document_at(self.ptr(), span(xpath), span(mode)))
    }
    pub fn bounding_box(&self, xpath: &str) -> Result<Option<BoundingBox>> {
        let mut b = sys::dclg_box {
            x0: 0.,
            x1: 0.,
            y0: 0.,
            y1: 0.,
        };
        let present = output!(dclg_document_bounding_box(self.ptr(), span(xpath), &mut b));
        Ok((present != 0).then(|| b.into()))
    }
    /// A box or an element without locations has no quad.
    pub fn quad(&self, xpath: &str) -> Result<Option<Quad>> {
        let mut raw = sys::dclg_quad {
            points: [[0; 2]; 4],
        };
        let present = output!(dclg_document_quad(self.ptr(), span(xpath), &mut raw));
        Ok((present != 0).then_some(Quad(raw.points)))
    }
    /// Set a DocLang 0.12 quad or remove just a quad with `None`.
    /// Omit resolutions to retain the old quad's scales or use document defaults.
    pub fn set_quad(
        &self,
        xpath: &str,
        points: Option<Quad>,
        resolutions: Option<Quad>,
    ) -> Result<()> {
        let raw = points.map(|q| sys::dclg_quad { points: q.0 });
        let scales = resolutions.map(|q| sys::dclg_quad { points: q.0 });
        // SAFETY: both optional inputs are borrowed only through this call.
        unsafe {
            check(sys::dclg_document_set_quad(
                self.ptr(),
                span(xpath),
                optional(&raw),
                optional(&scales),
            ))
        }
    }
    pub fn page_number(&self, xpath: &str) -> Result<Option<usize>> {
        let mut n = 0;
        let present = output!(dclg_document_page_number(self.ptr(), span(xpath), &mut n));
        Ok((present != 0).then_some(n))
    }
    pub fn children(&self) -> Result<Cursor> {
        Ok(Cursor(
            owned!(dclg_cursor_release, dclg_document_children(self.ptr())),
            false,
        ))
    }
    pub fn items(&self, xpath: Option<&str>) -> Result<Cursor> {
        let path = xpath.map(span);
        Ok(Cursor(
            owned!(
                dclg_cursor_release,
                dclg_document_items(self.ptr(), optional(&path))
            ),
            false,
        ))
    }
    pub fn items_on_page(&self, page: i32) -> Result<Cursor> {
        Ok(Cursor(
            owned!(
                dclg_cursor_release,
                dclg_document_items_on_page(self.ptr(), page)
            ),
            false,
        ))
    }
    /// Copies a bounded snapshot. The per-row text limit counts Unicode scalar values.
    pub fn nodes(
        &self,
        xpath: Option<&str>,
        limit: usize,
        max_chars: usize,
    ) -> Result<Vec<NodeRecord>> {
        let path = xpath.map(span);
        let rows = owned!(
            dclg_nodes_release,
            dclg_document_nodes(self.ptr(), optional(&path), limit, max_chars)
        );
        let len = unsafe { sys::dclg_nodes_size(rows.ptr()) };
        (0..len)
            .map(|index| {
                let v = output!(dclg_nodes_get(rows.ptr(), index));
                // All spans belong to the immutable rows snapshot.
                unsafe {
                    Ok(NodeRecord {
                        xpath: text(v.xpath)?,
                        parent_xpath: text(v.parent_xpath)?,
                        name: text(v.name)?,
                        text: text(v.text)?,
                        page: v.page,
                        truncated: v.truncated != 0,
                        bbox: (v.has_bbox != 0).then(|| v.bbox.into()),
                    })
                }
            })
            .collect()
    }
}
