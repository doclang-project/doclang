use super::*;

/// A marker can select either the physical XML element or its virtual item.
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct ThreadTarget {
    pub xpath: String,
    pub is_virtual: bool,
}
impl From<&str> for ThreadTarget {
    fn from(xpath: &str) -> Self {
        Self {
            xpath: xpath.to_owned(),
            is_virtual: false,
        }
    }
}
impl ThreadTarget {
    pub fn item(xpath: &str) -> Self {
        Self {
            xpath: xpath.to_owned(),
            is_virtual: true,
        }
    }
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct ThreadInfo {
    pub thread_id: String,
    pub host: String,
    pub diagnostic: String,
    pub first_page: usize,
    pub last_page: usize,
    pub members: Vec<ThreadTarget>,
    pub incoming: Vec<ThreadTarget>,
}

impl DoclangDocument {
    /// Decimal IDs in numeric order, including values larger than usize.
    pub fn thread_ids(&self) -> Result<Vec<String>> {
        let data = owned!(
            dclg_thread_ids_release,
            dclg_document_thread_ids(self.ptr())
        );
        // SAFETY: data owns the snapshot and all its spans until the collection is complete.
        let n = unsafe { sys::dclg_thread_ids_size(data.ptr()) };
        (0..n)
            .map(|i| {
                let id = output!(dclg_thread_ids_get(data.ptr(), i));
                unsafe { text(id) }
            })
            .collect()
    }
    pub fn thread_info(&self, id: impl ToString) -> Result<ThreadInfo> {
        let id = id.to_string();
        let info = owned!(
            dclg_thread_info_release,
            dclg_document_thread_info(self.ptr(), span(&id))
        );
        let v = output!(dclg_thread_info_get(info.ptr()));
        let targets = |incoming, n| -> Result<Vec<ThreadTarget>> {
            (0..n)
                .map(|i| {
                    let target = output!(dclg_thread_info_target(info.ptr(), incoming, i));
                    // SAFETY: the owned snapshot keeps the target alive while copying.
                    Ok(ThreadTarget {
                        xpath: unsafe { text(target.xpath) }?,
                        is_virtual: target.is_virtual != 0,
                    })
                })
                .collect()
        };
        let members = targets(0, v.member_count)?;
        let incoming = targets(1, v.incoming_count)?;
        // SAFETY: info retains the backing strings until every field is copied.
        unsafe {
            Ok(ThreadInfo {
                thread_id: text(v.thread_id)?,
                host: text(v.host)?,
                diagnostic: text(v.diagnostic)?,
                first_page: v.first_page,
                last_page: v.last_page,
                members,
                incoming,
            })
        }
    }
}

impl ThreadTarget {
    fn raw(&self) -> sys::dclg_thread_target {
        sys::dclg_thread_target {
            xpath: span(&self.xpath),
            is_virtual: self.is_virtual.into(),
        }
    }
}

impl From<&ThreadTarget> for ThreadTarget {
    fn from(value: &ThreadTarget) -> Self {
        value.clone()
    }
}

/// Exact UTF-8 editing is the default. Opt in to reserialization for other encodings.
#[derive(Debug, Clone, Copy, Default)]
pub struct StructureOptions {
    pub expected_revision: Option<usize>,
    pub keep_inverse: bool,
    pub reserialize: bool,
    pub preview: bool,
    pub strict: bool,
    pub repair: bool,
}
impl StructureOptions {
    fn raw(self) -> sys::dclg_structure_options {
        sys::dclg_structure_options {
            struct_size: std::mem::size_of::<sys::dclg_structure_options>(),
            expected_revision: self.expected_revision.unwrap_or_default(),
            has_expected_revision: self.expected_revision.is_some().into(),
            keep_inverse: self.keep_inverse.into(),
            reserialize: self.reserialize.into(),
            preview: self.preview.into(),
            strict: self.strict.into(),
            repair: self.repair.into(),
        }
    }
}

/// Immutable revision mapping. Paths are materialized only when requested.
#[derive(Debug)]
pub struct StructureEdit {
    data: Owned<sys::dclg_structure_edit>,
    pub revision_before: usize,
    pub revision_after: usize,
    pub changed: bool,
    pub preview: bool,
    pub has_inverse: bool,
    pub thread_id: Option<String>,
    pub conflict: String,
    pub affected_ids: Vec<String>,
    pub group_paths: Vec<String>,
    pub affected_parts: Vec<String>,
    inserted_count: usize,
    removed_count: usize,
    member_count: usize,
    incoming_count: usize,
}
impl StructureEdit {
    fn read(data: Owned<sys::dclg_structure_edit>) -> Result<Self> {
        let info = output!(dclg_structure_edit_get(data.ptr()));
        let entries = |field: u32, n: usize| -> Result<Vec<String>> {
            (0..n)
                .map(|i| {
                    string!(dclg_structure_edit_at(
                        data.ptr(),
                        field,
                        i,
                        ptr::null_mut()
                    ))
                })
                .collect()
        };
        // SAFETY: data owns the returned view and remains alive during copying.
        let (id, conflict) = unsafe { (text(info.thread_id)?, text(info.conflict)?) };
        Ok(Self {
            revision_before: info.revision_before,
            revision_after: info.revision_after,
            changed: info.changed != 0,
            preview: info.preview != 0,
            has_inverse: info.has_inverse != 0,
            thread_id: (!id.is_empty()).then_some(id),
            conflict,
            affected_ids: entries(sys::DCLG_EDIT_THREAD_IDS, info.affected_count)?,
            group_paths: entries(sys::DCLG_EDIT_GROUP_PATHS, info.group_count)?,
            affected_parts: entries(sys::DCLG_EDIT_ARCHIVE_PARTS, info.part_count)?,
            inserted_count: info.inserted_count,
            removed_count: info.removed_count,
            member_count: info.member_count,
            incoming_count: info.incoming_count,
            data,
        })
    }
    fn targets(&self, field: u32, count: usize) -> Result<Vec<ThreadTarget>> {
        (0..count)
            .map(|i| {
                let mut item = 0;
                let xpath = string!(dclg_structure_edit_at(self.data.ptr(), field, i, &mut item))?;
                Ok(ThreadTarget {
                    xpath,
                    is_virtual: item != 0,
                })
            })
            .collect()
    }
    pub fn members(&self) -> Result<Vec<ThreadTarget>> {
        self.targets(sys::DCLG_EDIT_CONFLICT_MEMBERS, self.member_count)
    }
    pub fn incoming(&self) -> Result<Vec<ThreadTarget>> {
        self.targets(sys::DCLG_EDIT_CONFLICT_XREFS, self.incoming_count)
    }
    pub fn inserted_paths(&self) -> Result<Vec<String>> {
        (0..self.inserted_count)
            .map(|i| {
                string!(dclg_structure_edit_at(
                    self.data.ptr(),
                    sys::DCLG_EDIT_INSERTED,
                    i,
                    ptr::null_mut()
                ))
            })
            .collect()
    }
    pub fn removed_paths(&self) -> Result<Vec<String>> {
        (0..self.removed_count)
            .map(|i| {
                string!(dclg_structure_edit_at(
                    self.data.ptr(),
                    sys::DCLG_EDIT_REMOVED,
                    i,
                    ptr::null_mut()
                ))
            })
            .collect()
    }
    pub fn translate(&self, target: impl Into<ThreadTarget>) -> Result<Option<String>> {
        let t = target.into();
        let p = output!(dclg_structure_edit_translate(self.data.ptr(), t.raw()));
        if p.is_null() {
            return Ok(None);
        }
        // SAFETY: a non-null translated path is an owned buffer.
        let buffer = Buffer(unsafe { Owned::adopt(p, sys::dclg_buffer_release) }?);
        buffer.as_str().map(|s| Some(s.to_owned()))
    }
}
impl DoclangDocument {
    pub fn set_thread_id(
        &self,
        xpath: impl Into<ThreadTarget>,
        id: impl ToString,
        options: StructureOptions,
    ) -> Result<StructureEdit> {
        let xpath = xpath.into();
        let id = id.to_string();
        let report = owned!(
            dclg_structure_edit_release,
            dclg_document_set_thread_id(self.ptr(), xpath.raw(), span(&id), &options.raw())
        );
        StructureEdit::read(report)
    }
    pub fn clear_thread(
        &self,
        xpath: impl Into<ThreadTarget>,
        options: StructureOptions,
    ) -> Result<StructureEdit> {
        let xpath = xpath.into();
        let report = owned!(
            dclg_structure_edit_release,
            dclg_document_clear_thread(self.ptr(), xpath.raw(), &options.raw())
        );
        StructureEdit::read(report)
    }
    pub fn set_xref(
        &self,
        xpath: impl Into<ThreadTarget>,
        id: impl ToString,
        options: StructureOptions,
    ) -> Result<StructureEdit> {
        let xpath = xpath.into();
        let id = id.to_string();
        let report = owned!(
            dclg_structure_edit_release,
            dclg_document_set_xref(self.ptr(), xpath.raw(), span(&id), &options.raw())
        );
        StructureEdit::read(report)
    }
    pub fn clear_xref(
        &self,
        xpath: impl Into<ThreadTarget>,
        options: StructureOptions,
    ) -> Result<StructureEdit> {
        let xpath = xpath.into();
        let report = owned!(
            dclg_structure_edit_release,
            dclg_document_clear_xref(self.ptr(), xpath.raw(), &options.raw())
        );
        StructureEdit::read(report)
    }
    pub fn rename_thread(
        &self,
        old_id: impl ToString,
        new_id: impl ToString,
        options: StructureOptions,
    ) -> Result<StructureEdit> {
        let old_id = old_id.to_string();
        let new_id = new_id.to_string();
        let report = owned!(
            dclg_structure_edit_release,
            dclg_document_rename_thread(self.ptr(), span(&old_id), span(&new_id), &options.raw())
        );
        StructureEdit::read(report)
    }
    pub fn delete_thread(
        &self,
        id: impl ToString,
        options: StructureOptions,
    ) -> Result<StructureEdit> {
        let id = id.to_string();
        let report = owned!(
            dclg_structure_edit_release,
            dclg_document_delete_thread(self.ptr(), span(&id), &options.raw())
        );
        StructureEdit::read(report)
    }
    pub fn connect(
        &self,
        xpaths: &[ThreadTarget],
        merge_into: Option<&str>,
        options: StructureOptions,
    ) -> Result<StructureEdit> {
        let targets: Vec<_> = xpaths.iter().map(ThreadTarget::raw).collect();
        let merge_into = merge_into.map(span);
        let report = owned!(
            dclg_structure_edit_release,
            dclg_document_connect(
                self.ptr(),
                targets.as_ptr(),
                targets.len(),
                optional(&merge_into),
                &options.raw()
            )
        );
        StructureEdit::read(report)
    }
    pub fn undo_structure(&self, report: &StructureEdit) -> Result<()> {
        // SAFETY: both handles remain live for this call. The native revision guard checks identity.
        unsafe {
            check(sys::dclg_document_undo_structure(
                self.ptr(),
                report.data.ptr(),
            ))
        }
    }
}

impl DoclangDocument {
    pub fn group_range(
        &self,
        start_xpath: &str,
        end_xpath: &str,
        options: StructureOptions,
    ) -> Result<StructureEdit> {
        let report = owned!(
            dclg_structure_edit_release,
            dclg_document_group_range(
                self.ptr(),
                span(start_xpath),
                span(end_xpath),
                &options.raw()
            )
        );
        StructureEdit::read(report)
    }
    pub fn ungroup(
        &self,
        group_xpath: &str,
        whole_thread: bool,
        options: StructureOptions,
    ) -> Result<StructureEdit> {
        let report = owned!(
            dclg_structure_edit_release,
            dclg_document_ungroup(
                self.ptr(),
                span(group_xpath),
                whole_thread.into(),
                &options.raw()
            )
        );
        StructureEdit::read(report)
    }
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct SectionLink {
    pub xpath: String,
    pub parent_xpath: String,
    pub explicit_parent_xpath: String,
    pub implicit_reason: String,
    pub diagnostic: String,
    pub level: usize,
    pub depth: usize,
    pub page: usize,
    pub has_level: bool,
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct DocumentStructure {
    pub section_count: usize,
    pub max_depth: usize,
    pub is_flat: bool,
    pub is_nested: bool,
    pub sections: Vec<SectionLink>,
}

impl DoclangDocument {
    /// Inspect direct and logical section parents in source order.
    pub fn structure(&self) -> Result<DocumentStructure> {
        let data = owned!(dclg_structure_release, dclg_document_structure(self.ptr()));
        let info = output!(dclg_structure_get(data.ptr()));
        let mut sections = Vec::with_capacity(info.section_count);
        for i in 0..info.section_count {
            let s = output!(dclg_structure_section(data.ptr(), i));
            // SAFETY: the snapshot retains each span until all strings are copied.
            let link = unsafe {
                SectionLink {
                    xpath: text(s.xpath)?,
                    parent_xpath: text(s.parent_xpath)?,
                    explicit_parent_xpath: text(s.explicit_parent_xpath)?,
                    implicit_reason: text(s.implicit_reason)?,
                    diagnostic: text(s.diagnostic)?,
                    level: s.level,
                    depth: s.depth,
                    page: s.page,
                    has_level: s.has_level != 0,
                }
            };
            sections.push(link);
        }
        Ok(DocumentStructure {
            section_count: info.section_count,
            max_depth: info.max_depth,
            is_flat: info.is_flat != 0,
            is_nested: info.is_nested != 0,
            sections,
        })
    }

    pub fn is_flat(&self) -> Result<bool> {
        Ok(output!(dclg_document_is_flat(self.ptr())) != 0)
    }

    pub fn is_nested(&self) -> Result<bool> {
        Ok(output!(dclg_document_is_nested(self.ptr())) != 0)
    }
}

impl DoclangDocument {
    pub fn set_flat(&self, options: StructureOptions) -> Result<StructureEdit> {
        let report = owned!(
            dclg_structure_edit_release,
            dclg_document_set_flat(self.ptr(), &options.raw())
        );
        StructureEdit::read(report)
    }
    pub fn set_nested(&self, options: StructureOptions) -> Result<StructureEdit> {
        let report = owned!(
            dclg_structure_edit_release,
            dclg_document_set_nested(self.ptr(), &options.raw())
        );
        StructureEdit::read(report)
    }
}
