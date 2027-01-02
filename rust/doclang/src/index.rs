use super::*;
use std::mem::size_of;

#[derive(Debug, Clone, Copy, Default)]
pub struct IndexLimits {
    pub max_elements: Option<usize>,
    pub max_bytes: Option<usize>,
}
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct IndexSummary {
    pub document_id: u64,
    pub revision: usize,
    pub count: usize,
    pub bytes: usize,
    pub thread_count: usize,
    pub complete: bool,
}
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct TextRun {
    pub xpath: String,
    pub start: usize,
    pub end: usize,
}
#[derive(Debug, Clone, PartialEq)]
pub struct Element {
    pub xpath: String,
    pub parent_xpath: String,
    pub container_xpath: String,
    pub surface_xpath: String,
    pub tag: String,
    pub kind: String,
    pub text: String,
    pub marker: String,
    pub diagnostic: String,
    pub head: ElementHead,
    pub order: usize,
    pub page: usize,
    pub last_page: usize,
    pub ordinal: usize,
    pub length: usize,
    pub is_virtual: bool,
    pub container_virtual: bool,
    pub truncated: bool,
    pub furniture: bool,
    pub byte_range: Option<std::ops::Range<usize>>,
    pub locations: Vec<f64>,
    pub resolutions: Vec<f64>,
    pub bbox: Option<BoundingBox>,
    pub runs: Vec<TextRun>,
    pub captions: Vec<String>,
}
#[derive(Debug, Clone, Copy, Default)]
pub struct ElementFilter<'a> {
    pub within: &'a str,
    pub container: &'a str,
    pub tag: &'a str,
    pub kind: &'a str,
    pub page: Option<usize>,
    pub start: usize,
    pub limit: Option<usize>,
    pub max_text_chars: Option<usize>,
}
impl ElementFilter<'_> {
    fn raw(&self) -> Result<sys::dclg_element_filter> {
        if self.page == Some(0) {
            return Err(Error {
                status: sys::DCLG_INVALID_ARGUMENT as i32,
                message: "page numbers start at one".into(),
            });
        }
        Ok(sys::dclg_element_filter {
            struct_size: size_of::<sys::dclg_element_filter>(),
            within: span(self.within),
            container: span(self.container),
            tag: span(self.tag),
            kind: span(self.kind),
            start: self.start,
            page: self.page.unwrap_or_default(),
            limit: self.limit.unwrap_or_default(),
            max_text_chars: self.max_text_chars.unwrap_or_default(),
            has_limit: self.limit.is_some().into(),
            has_max_text_chars: self.max_text_chars.is_some().into(),
        })
    }
}
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct ElementStatus {
    pub document_id: u64,
    pub revision: usize,
    pub emitted: usize,
    pub next_start: usize,
    pub complete: bool,
    pub traversal_truncated: bool,
    pub text_truncated: bool,
    pub diagnostic: String,
}
#[derive(Debug, Clone, Copy, Default)]
pub struct HeadingOptions {
    pub with_fields: bool,
    pub with_furniture: bool,
    pub with_tables: bool,
    pub with_pictures: bool,
    /// Include headings inside semantic blocks as leaves of the body outline.
    pub with_nested: bool,
}
impl From<HeadingOptions> for sys::dclg_heading_options_v2 {
    fn from(options: HeadingOptions) -> Self {
        Self {
            base: sys::dclg_heading_options {
                struct_size: size_of::<Self>(),
                with_fields: options.with_fields.into(),
                with_furniture: options.with_furniture.into(),
                with_tables: options.with_tables.into(),
                with_pictures: options.with_pictures.into(),
            },
            with_nested: options.with_nested.into(),
        }
    }
}
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct HeadingEntry {
    pub xpath: String,
    pub parent_xpath: String,
    pub label: String,
    pub target: String,
    pub tag: String,
    pub level: usize,
    pub depth: usize,
    pub page: usize,
    pub has_level: bool,
}
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct Fragment {
    pub xpath: String,
    pub order: usize,
    pub page: usize,
    pub is_virtual: bool,
}
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct LogicalThread {
    pub host: String,
    pub text: String,
    pub thread_id: usize,
    pub first_page: usize,
    pub last_page: usize,
    pub consistent: bool,
    pub fragments: Vec<Fragment>,
}
#[derive(Debug)]
pub struct DocumentIndex(pub(crate) Owned<sys::dclg_index>);

#[derive(Debug)]
pub struct ElementCursor(Owned<sys::dclg_elements>, bool);

pub(crate) fn copy_element(owner: Owned<sys::dclg_element>) -> Result<Element> {
    let v = output!(dclg_element_get(owner.ptr()));
    let mut runs = Vec::with_capacity(v.run_count);
    for i in 0..v.run_count {
        let run = output!(dclg_element_run(owner.ptr(), i));
        runs.push(TextRun {
            xpath: unsafe { text(run.xpath)? },
            start: run.start,
            end: run.end,
        });
    }
    let mut captions = Vec::with_capacity(v.caption_count);
    for i in 0..v.caption_count {
        let caption = output!(dclg_element_caption(owner.ptr(), i));
        captions.push(unsafe { text(caption)? });
    }
    let n = v.location_count;
    if n > v.locations.len() {
        return Err(internal("too many location values"));
    }
    // SAFETY: owner retains the immutable element through all field copies.
    unsafe {
        Ok(Element {
            xpath: text(v.xpath)?,
            parent_xpath: text(v.parent_xpath)?,
            container_xpath: text(v.container_xpath)?,
            surface_xpath: text(v.surface_xpath)?,
            tag: text(v.tag)?,
            kind: text(v.kind)?,
            text: text(v.text)?,
            marker: text(v.marker)?,
            diagnostic: text(v.diagnostic)?,
            head: copy_head(v.head)?,
            order: v.order,
            page: v.page,
            last_page: v.last_page,
            ordinal: v.ordinal,
            length: v.length,
            is_virtual: v.is_virtual != 0,
            container_virtual: v.container_virtual != 0,
            truncated: v.truncated != 0,
            furniture: v.furniture != 0,
            byte_range: (v.has_bytes != 0).then_some(v.byte_start..v.byte_end),
            locations: v.locations[..n].to_vec(),
            resolutions: v.resolutions[..n].to_vec(),
            bbox: (n != 0).then_some(BoundingBox(v.bbox)),
            runs,
            captions,
        })
    }
}

fn read_headings(owner: Owned<sys::dclg_headings>) -> Result<Vec<HeadingEntry>> {
    let count = output!(dclg_headings_count(owner.ptr()));
    let mut entries = Vec::with_capacity(count);
    for i in 0..count {
        let v = output!(dclg_headings_get(owner.ptr(), i));
        // SAFETY: the headings owner retains the view.
        unsafe {
            entries.push(HeadingEntry {
                xpath: text(v.xpath)?,
                parent_xpath: text(v.parent_xpath)?,
                label: text(v.label)?,
                target: text(v.target)?,
                tag: text(v.tag)?,
                level: v.level,
                depth: v.depth,
                page: v.page,
                has_level: v.has_level != 0,
            });
        }
    }
    Ok(entries)
}

impl ElementCursor {
    fn advance(&self) -> Result<Option<Element>> {
        let raw = output!(dclg_elements_next(self.0.ptr()));
        if raw.is_null() {
            return Ok(None);
        }
        let owner = unsafe { Owned::adopt(raw, sys::dclg_element_release)? };
        copy_element(owner).map(Some)
    }
    pub fn status(&self) -> Result<ElementStatus> {
        let s = output!(dclg_elements_info(self.0.ptr()));
        Ok(ElementStatus {
            document_id: s.document_id,
            revision: s.revision,
            emitted: s.emitted,
            next_start: s.next_start,
            complete: s.complete != 0,
            traversal_truncated: s.traversal_truncated != 0,
            text_truncated: s.text_truncated != 0,
            diagnostic: unsafe { text(s.diagnostic)? },
        })
    }
    /// Continue a bounded traversal from the first unconsumed record.
    pub fn resume(&mut self, limit: usize) -> Result<()> {
        unsafe {
            check(sys::dclg_elements_resume(self.0.ptr(), limit))?;
        }
        self.1 = false;
        Ok(())
    }
}
impl Iterator for ElementCursor {
    type Item = Result<Element>;
    fn next(&mut self) -> Option<Self::Item> {
        if self.1 {
            return None;
        }
        let value = self.advance();
        self.1 = !matches!(value, Ok(Some(_)));
        value.transpose()
    }
}
impl DoclangDocument {
    pub fn document_index(&self) -> Result<DocumentIndex> {
        self.document_index_with(IndexLimits::default())
    }
    pub fn document_index_with(&self, limits: IndexLimits) -> Result<DocumentIndex> {
        let mut opts = output!(dclg_index_limits_init(size_of::<sys::dclg_index_limits>()));
        if let Some(count) = limits.max_elements {
            opts.max_elements = count;
        }
        if let Some(bytes) = limits.max_bytes {
            opts.max_bytes = bytes;
        }
        Ok(DocumentIndex(owned!(
            dclg_index_release,
            dclg_document_index(self.ptr(), &opts)
        )))
    }
    pub fn iter_elements(&self, filter: ElementFilter<'_>) -> Result<ElementCursor> {
        let opts = filter.raw()?;
        Ok(ElementCursor(
            owned!(
                dclg_elements_release,
                dclg_document_elements(self.ptr(), &opts)
            ),
            false,
        ))
    }
    pub fn headings(&self, options: HeadingOptions) -> Result<Vec<HeadingEntry>> {
        let options = sys::dclg_heading_options_v2::from(options);
        read_headings(owned!(
            dclg_headings_release,
            dclg_document_headings(self.ptr(), &options.base)
        ))
    }
}

impl DocumentIndex {
    pub fn info(&self) -> Result<IndexSummary> {
        let v = output!(dclg_index_info(self.0.ptr()));
        Ok(IndexSummary {
            document_id: v.document_id,
            revision: v.revision,
            count: v.count,
            bytes: v.bytes,
            thread_count: v.thread_count,
            complete: v.complete != 0,
        })
    }
    pub fn diagnostics(&self) -> Result<Vec<String>> {
        let v = output!(dclg_index_info(self.0.ptr()));
        let mut result = Vec::with_capacity(v.diagnostic_count);
        for i in 0..v.diagnostic_count {
            let s = output!(dclg_index_diagnostic(self.0.ptr(), i));
            result.push(unsafe { text(s)? });
        }
        Ok(result)
    }
    /// Complete reading of a list item, cell or turn at its delimiter path.
    /// Includes inline formulas. The marker and element head are separate.
    pub fn item_text(&self, xpath: &str) -> Result<String> {
        let value = output!(dclg_index_item_text(self.0.ptr(), span(xpath)));
        // The snapshot owns this span for the duration of the copy.
        unsafe { text(value) }
    }
    /// Look up a physical XML element.
    pub fn at(&self, xpath: &str) -> Result<Element> {
        copy_element(owned!(
            dclg_element_release,
            dclg_index_at(self.0.ptr(), span(xpath), 0)
        ))
    }
    /// Look up an implied body by the real XML delimiter's path.
    pub fn virtual_at(&self, xpath: &str) -> Result<Element> {
        copy_element(owned!(
            dclg_element_release,
            dclg_index_at(self.0.ptr(), span(xpath), 1)
        ))
    }
    pub fn span_matches(
        &self,
        xpath: &str,
        range: std::ops::Range<usize>,
        value: &str,
        is_virtual: bool,
    ) -> Result<bool> {
        Ok(output!(dclg_index_span_matches(
            self.0.ptr(),
            span(xpath),
            is_virtual.into(),
            range.start,
            range.end,
            span(value)
        )) != 0)
    }
    pub fn iter_elements(&self, filter: ElementFilter<'_>) -> Result<ElementCursor> {
        let opts = filter.raw()?;
        Ok(ElementCursor(
            owned!(
                dclg_elements_release,
                dclg_index_elements(self.0.ptr(), &opts)
            ),
            false,
        ))
    }
    pub fn headings(&self, options: HeadingOptions) -> Result<Vec<HeadingEntry>> {
        let options = sys::dclg_heading_options_v2::from(options);
        read_headings(owned!(
            dclg_headings_release,
            dclg_index_headings(self.0.ptr(), &options.base)
        ))
    }
    fn thread(&self, i: usize) -> Result<LogicalThread> {
        let t = output!(dclg_index_thread(self.0.ptr(), i));
        let mut fragments = Vec::with_capacity(t.count);
        for j in 0..t.count {
            let f = output!(dclg_index_fragment(self.0.ptr(), i, j));
            fragments.push(Fragment {
                xpath: unsafe { text(f.xpath)? },
                order: f.order,
                page: f.page,
                is_virtual: f.is_virtual != 0,
            });
        }
        Ok(LogicalThread {
            host: unsafe { text(t.host)? },
            text: unsafe { text(t.text)? },
            thread_id: t.thread_id,
            first_page: t.first_page,
            last_page: t.last_page,
            consistent: t.consistent != 0,
            fragments,
        })
    }
    pub fn thread_at(&self, host: &str, id: usize) -> Result<LogicalThread> {
        let i = output!(dclg_index_thread_at(self.0.ptr(), span(host), id));
        self.thread(i)
    }
    pub fn threads(&self) -> Result<Vec<LogicalThread>> {
        (0..self.info()?.thread_count)
            .map(|i| self.thread(i))
            .collect()
    }
}
