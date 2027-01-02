use super::*;
use std::borrow::Cow;

/// Convert a Docling path or check a canonical absolute DocLang path.
pub fn canonical_path(xpath: &str) -> Result<String> {
    string!(dclg_canonical_path(span(xpath)))
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct ElementHead {
    pub heading_level: Option<usize>,
    pub has_level: bool,
    pub label: String,
    pub has_label: bool,
    pub description: Option<String>,
    pub thread_id: Option<usize>,
    pub source_uri: Option<String>,
    pub content_layer: String,
    pub has_layer: bool,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Edit<'a> {
    HeadingLevel(&'a str, usize),
    Description(&'a str, Option<&'a str>),
    Label(&'a str, Option<&'a str>),
}
#[derive(Debug, Clone, Copy, Default)]
pub struct EditOptions {
    pub expected_revision: Option<usize>,
    pub keep_inverse: bool,
    /// Opt into normalization. The default requires exact UTF-8 byte edits.
    pub reserialize: bool,
}
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum EditProperty {
    HeadingLevel,
    Description,
    Label,
}
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct Change {
    pub xpath: String,
    pub property: EditProperty,
    /// Missing values use None. Heading levels are positive decimal strings.
    pub before: Option<String>,
    pub after: Option<String>,
}
#[derive(Debug)]
pub struct EditReport {
    pub revision_before: usize,
    pub revision_after: usize,
    pub annotations_stale: bool,
    pub sidecars_stale: bool,
    pub has_inverse: bool,
    pub changes: Vec<Change>,
    data: Owned<sys::dclg_changes>,
}
/// SAFETY: all view spans must be valid through this copy.
pub(crate) unsafe fn copy_head(h: sys::dclg_head_view) -> Result<ElementHead> {
    unsafe {
        Ok(ElementHead {
            heading_level: (h.heading_level != 0).then_some(h.heading_level),
            has_level: h.has_level != 0,
            label: text(h.label)?,
            has_label: h.has_label != 0,
            description: (h.has_description != 0)
                .then(|| text(h.description))
                .transpose()?,
            thread_id: (h.thread_id != 0).then_some(h.thread_id),
            source_uri: (h.has_source_uri != 0)
                .then(|| text(h.source_uri))
                .transpose()?,
            content_layer: text(h.content_layer)?,
            has_layer: h.has_layer != 0,
        })
    }
}
impl DoclangDocument {
    pub fn revision(&self) -> Result<usize> {
        Ok(output!(dclg_document_revision(self.ptr())))
    }
    pub fn element_head(&self, xpath: &str) -> Result<ElementHead> {
        let head = owned!(
            dclg_head_release,
            dclg_document_element_head(self.ptr(), span(xpath))
        );
        let h = output!(dclg_head_get(head.ptr()));
        // SAFETY: head owns every span throughout this copy.
        unsafe { copy_head(h) }
    }
    pub fn heading_level(&self, xpath: &str) -> Result<usize> {
        self.element_head(xpath)?
            .heading_level
            .ok_or_else(|| Error {
                status: sys::DCLG_INVALID_ARGUMENT as i32,
                message: "expected a heading or scoped field_heading".into(),
            })
    }
    pub fn label(&self, xpath: &str) -> Result<String> {
        Ok(self.element_head(xpath)?.label)
    }
    pub fn has_label(&self, xpath: &str) -> Result<bool> {
        Ok(self.element_head(xpath)?.has_label)
    }
    pub fn description(&self, xpath: &str) -> Result<Option<String>> {
        Ok(self.element_head(xpath)?.description)
    }
    pub fn content_layer(&self, xpath: &str) -> Result<String> {
        Ok(self.element_head(xpath)?.content_layer)
    }
    pub fn thread_id(&self, xpath: &str) -> Result<Option<usize>> {
        Ok(self.element_head(xpath)?.thread_id)
    }
    pub fn source_uri(&self, xpath: &str) -> Result<Option<String>> {
        Ok(self.element_head(xpath)?.source_uri)
    }
    pub fn set_label(&self, xpath: &str, value: Option<&str>) -> Result<()> {
        let value = value.map(span);
        unsafe {
            check(sys::dclg_document_set_label(
                self.ptr(),
                span(xpath),
                optional(&value),
            ))
        }
    }
    /// Resolve all targets against the same original revision and commit once.
    pub fn apply_edits(&self, edits: &[Edit<'_>], options: EditOptions) -> Result<EditReport> {
        let values: Vec<Option<Cow<'_, str>>> = edits
            .iter()
            .map(|edit| match *edit {
                Edit::HeadingLevel(_, level) => Some(Cow::Owned(level.to_string())),
                Edit::Description(_, value) | Edit::Label(_, value) => value.map(Cow::Borrowed),
            })
            .collect();
        let spans: Vec<_> = values.iter().map(|v| v.as_deref().map(span)).collect();
        let inputs: Vec<_> = edits
            .iter()
            .zip(&spans)
            .map(|(edit, value)| {
                let (path, property) = match *edit {
                    Edit::HeadingLevel(path, _) => (path, sys::DCLG_EDIT_LEVEL),
                    Edit::Description(path, _) => (path, sys::DCLG_EDIT_DESCRIPTION),
                    Edit::Label(path, _) => (path, sys::DCLG_EDIT_LABEL),
                };
                sys::dclg_edit {
                    xpath: span(path),
                    property,
                    value: optional(value),
                }
            })
            .collect();
        let opts = sys::dclg_edit_options {
            struct_size: std::mem::size_of::<sys::dclg_edit_options>(),
            expected_revision: options.expected_revision.unwrap_or_default(),
            check_revision: options.expected_revision.is_some().into(),
            keep_inverse: options.keep_inverse.into(),
            reserialize: options.reserialize.into(),
        };
        // inputs point at stable spans backed by values until the call returns.
        let data = owned!(
            dclg_changes_release,
            dclg_document_apply_edits(self.ptr(), inputs.as_ptr(), inputs.len(), &opts)
        );
        let info = output!(dclg_changes_info(data.ptr()));
        let mut changes = Vec::with_capacity(info.count);
        for i in 0..info.count {
            let v = output!(dclg_changes_get(data.ptr(), i));
            let property = match v.property {
                sys::DCLG_EDIT_LEVEL => EditProperty::HeadingLevel,
                sys::DCLG_EDIT_DESCRIPTION => EditProperty::Description,
                sys::DCLG_EDIT_LABEL => EditProperty::Label,
                _ => return Err(internal("unknown edit property")),
            };
            // SAFETY: data owns the immutable change snapshot.
            unsafe {
                changes.push(Change {
                    xpath: text(v.xpath)?,
                    property,
                    before: (v.had_value != 0).then(|| text(v.before)).transpose()?,
                    after: (v.has_value != 0).then(|| text(v.after)).transpose()?,
                });
            }
        }
        Ok(EditReport {
            revision_before: info.revision_before,
            revision_after: info.revision_after,
            annotations_stale: info.annotations_stale != 0,
            sidecars_stale: info.sidecars_stale != 0,
            has_inverse: info.has_inverse != 0,
            changes,
            data,
        })
    }
    /// Restore exact input only on the original document at the committed revision.
    pub fn undo(&self, report: &EditReport) -> Result<()> {
        unsafe { check(sys::dclg_document_undo(self.ptr(), report.data.ptr())) }
    }
}
