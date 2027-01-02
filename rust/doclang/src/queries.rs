use super::*;
#[derive(Debug, PartialEq, Eq)]
pub struct Overview {
    pub valid: bool,
    pub has_archive: bool,
    pub has_annotations: bool,
    pub properties: usize,
    pub instances: usize,
    pub entities: usize,
    pub relations: usize,
    pub has_references: bool,
    pub has_summary: bool,
    pub has_toc: bool,
    pub has_concepts: bool,
    pub source_path: String,
}
#[derive(Debug, PartialEq, Eq)]
pub struct DclxIssue {
    pub code: String,
    pub path: String,
    pub message: String,
}
impl DoclangXDocument {
    pub fn overview(&self) -> Result<Overview> {
        let info = output!(dclx_document_overview(self.ptr()));
        let path = Buffer(unsafe { Owned::adopt(info.source_path, sys::dclg_buffer_release)? });
        Ok(Overview {
            source_path: path.as_str()?.to_owned(),
            valid: info.valid != 0,
            has_archive: info.has_archive != 0,
            has_annotations: info.has_annotations != 0,
            properties: info.properties,
            instances: info.instances,
            entities: info.entities,
            relations: info.relations,
            has_references: info.has_references != 0,
            has_summary: info.has_summary != 0,
            has_toc: info.has_toc != 0,
            has_concepts: info.has_concepts != 0,
        })
    }
    /// Returns errors only. An empty list means that the DCLX document passed validation.
    pub fn validate_dclx(&self) -> Result<Vec<DclxIssue>> {
        self.dclx_issues(false)
    }
    /// Non-fatal findings, including extension parts without references.
    pub fn dclx_warnings(&self) -> Result<Vec<DclxIssue>> {
        self.dclx_issues(true)
    }
    fn dclx_issues(&self, warnings: bool) -> Result<Vec<DclxIssue>> {
        let report = owned!(
            dclx_document_report_release,
            dclx_document_validate(self.ptr())
        );
        let n = unsafe {
            if warnings {
                sys::dclx_document_report_warning_count(report.ptr())
            } else {
                sys::dclx_document_report_size(report.ptr())
            }
        };
        (0..n)
            .map(|i| {
                let issue = if warnings {
                    output!(dclx_document_report_warning(report.ptr(), i))
                } else {
                    output!(dclx_document_report_get(report.ptr(), i))
                };
                unsafe {
                    Ok(DclxIssue {
                        code: text(issue.code)?,
                        path: text(issue.path)?,
                        message: text(issue.message)?,
                    })
                }
            })
            .collect()
    }
    pub fn table_coordinates(&self, xpath: &str) -> Result<Option<(usize, usize)>> {
        let pos = output!(dclx_document_table_coordinates(self.ptr(), span(xpath)));
        Ok((pos.present != 0).then_some((pos.row, pos.column)))
    }
    pub fn hash(input: &str) -> Result<u64> {
        initialize()?;
        Ok(output!(dclg_hash(span(input))))
    }
}

#[derive(Debug, Default, Clone)]
pub struct PropertyFilter<'a> {
    pub type_: &'a str,
    pub label: &'a str,
    pub xpath: &'a str,
    pub min_conf: f32,
}
#[derive(Debug, Clone, PartialEq)]
pub struct PropertyRecord {
    pub type_: String,
    pub xpath: String,
    pub label: String,
    pub confidence: f32,
}
impl DoclangXDocument {
    pub fn properties(&self) -> Result<Vec<PropertyRecord>> {
        self.select_properties(None)
    }
    pub fn query_properties(&self, filter: &PropertyFilter) -> Result<Vec<PropertyRecord>> {
        let size = size_of::<sys::dclg_property_filter>();
        let mut input = output!(dclg_property_filter_init(size));
        input.type_ = span(filter.type_);
        input.label = span(filter.label);
        input.xpath = span(filter.xpath);
        input.min_conf = filter.min_conf;
        self.select_properties(Some(input))
    }
    fn select_properties(
        &self,
        filter: Option<sys::dclg_property_filter>,
    ) -> Result<Vec<PropertyRecord>> {
        let snapshot = owned!(
            dclg_properties_release,
            dclx_document_query_properties(self.ptr(), optional(&filter))
        );
        let n = unsafe { sys::dclg_properties_size(snapshot.ptr()) };
        (0..n)
            .map(|i| {
                let row = output!(dclg_properties_get(snapshot.ptr(), i));
                // Copy every field before releasing the query snapshot.
                unsafe {
                    Ok(PropertyRecord {
                        type_: text(row.type_)?,
                        xpath: text(row.xpath)?,
                        label: text(row.label)?,
                        confidence: row.confidence,
                    })
                }
            })
            .collect()
    }
}

#[derive(Debug, Default, Clone)]
pub struct InstanceFilter<'a> {
    pub type_: &'a str,
    pub subtype: &'a str,
    pub name: &'a str,
    pub name_contains: &'a str,
    pub xpath: &'a str,
    pub min_conf: f32,
    pub entity_hash: u64,
}
#[derive(Debug, Clone, PartialEq)]
pub struct InstanceRecord {
    pub type_: String,
    pub subtype: String,
    pub xpath: String,
    pub conf: f32,
    pub ehash: u64,
    pub ihash: u64,
    pub char_i: u64,
    pub char_j: u64,
    pub name: String,
    pub original: String,
}
impl DoclangXDocument {
    pub fn instances(&self) -> Result<Vec<InstanceRecord>> {
        self.select_instances(None)
    }
    pub fn query_instances(&self, filter: &InstanceFilter) -> Result<Vec<InstanceRecord>> {
        let size = size_of::<sys::dclg_instance_filter>();
        let mut input = output!(dclg_instance_filter_init(size));
        input.type_ = span(filter.type_);
        input.subtype = span(filter.subtype);
        input.name = span(filter.name);
        input.name_contains = span(filter.name_contains);
        input.xpath = span(filter.xpath);
        input.min_conf = filter.min_conf;
        input.entity_hash = filter.entity_hash;
        self.select_instances(Some(input))
    }
    fn select_instances(
        &self,
        filter: Option<sys::dclg_instance_filter>,
    ) -> Result<Vec<InstanceRecord>> {
        let snapshot = owned!(
            dclg_instances_release,
            dclx_document_query_instances(self.ptr(), optional(&filter))
        );
        let n = unsafe { sys::dclg_instances_size(snapshot.ptr()) };
        (0..n)
            .map(|i| {
                let row = output!(dclg_instances_get(snapshot.ptr(), i));
                // Copy every field before releasing the query snapshot.
                unsafe {
                    Ok(InstanceRecord {
                        type_: text(row.type_)?,
                        subtype: text(row.subtype)?,
                        xpath: text(row.xpath)?,
                        conf: row.conf,
                        ehash: row.ehash,
                        ihash: row.ihash,
                        char_i: row.char_i,
                        char_j: row.char_j,
                        name: text(row.name)?,
                        original: text(row.original)?,
                    })
                }
            })
            .collect()
    }
}

#[derive(Debug, Default, Clone)]
pub struct EntityFilter<'a> {
    pub type_: &'a str,
    pub subtype: &'a str,
    pub name: &'a str,
    pub name_contains: &'a str,
    pub min_count: usize,
}
#[derive(Debug, Clone, PartialEq)]
pub struct EntityRecord {
    pub type_: String,
    pub subtype: String,
    pub name: String,
    pub ehash: u64,
    pub count: u32,
}
impl DoclangXDocument {
    pub fn entities(&self) -> Result<Vec<EntityRecord>> {
        self.select_entities(None)
    }
    pub fn query_entities(&self, filter: &EntityFilter) -> Result<Vec<EntityRecord>> {
        let size = size_of::<sys::dclg_entity_filter>();
        let mut input = output!(dclg_entity_filter_init(size));
        input.type_ = span(filter.type_);
        input.subtype = span(filter.subtype);
        input.name = span(filter.name);
        input.name_contains = span(filter.name_contains);
        input.min_count = filter.min_count;
        self.select_entities(Some(input))
    }
    fn select_entities(
        &self,
        filter: Option<sys::dclg_entity_filter>,
    ) -> Result<Vec<EntityRecord>> {
        let snapshot = owned!(
            dclg_entities_release,
            dclx_document_query_entities(self.ptr(), optional(&filter))
        );
        let n = unsafe { sys::dclg_entities_size(snapshot.ptr()) };
        (0..n)
            .map(|i| {
                let row = output!(dclg_entities_get(snapshot.ptr(), i));
                // Copy every field before releasing the query snapshot.
                unsafe {
                    Ok(EntityRecord {
                        type_: text(row.type_)?,
                        subtype: text(row.subtype)?,
                        name: text(row.name)?,
                        ehash: row.ehash,
                        count: row.count,
                    })
                }
            })
            .collect()
    }
}

#[derive(Debug, Default, Clone)]
pub struct RelationFilter<'a> {
    pub name: &'a str,
    pub name_contains: &'a str,
    pub min_conf: f32,
    pub hash_i: u64,
    pub hash_j: u64,
}
#[derive(Debug, Clone, PartialEq)]
pub struct RelationRecord {
    pub name: String,
    pub conf: f32,
    pub hash_i: u64,
    pub hash_j: u64,
}
impl DoclangXDocument {
    pub fn relations(&self) -> Result<Vec<RelationRecord>> {
        self.select_relations(None)
    }
    pub fn query_relations(&self, filter: &RelationFilter) -> Result<Vec<RelationRecord>> {
        let size = size_of::<sys::dclg_relation_filter>();
        let mut input = output!(dclg_relation_filter_init(size));
        input.name = span(filter.name);
        input.name_contains = span(filter.name_contains);
        input.min_conf = filter.min_conf;
        input.hash_i = filter.hash_i;
        input.hash_j = filter.hash_j;
        self.select_relations(Some(input))
    }
    fn select_relations(
        &self,
        filter: Option<sys::dclg_relation_filter>,
    ) -> Result<Vec<RelationRecord>> {
        let snapshot = owned!(
            dclg_relations_release,
            dclx_document_query_relations(self.ptr(), optional(&filter))
        );
        let n = unsafe { sys::dclg_relations_size(snapshot.ptr()) };
        (0..n)
            .map(|i| {
                let row = output!(dclg_relations_get(snapshot.ptr(), i));
                // Copy every field before releasing the query snapshot.
                unsafe {
                    Ok(RelationRecord {
                        name: text(row.name)?,
                        conf: row.conf,
                        hash_i: row.hash_i,
                        hash_j: row.hash_j,
                    })
                }
            })
            .collect()
    }
}

impl PropertyRecord {
    fn view(&self) -> sys::dclg_property_view {
        sys::dclg_property_view {
            type_: span(&self.type_),
            xpath: span(&self.xpath),
            label: span(&self.label),
            confidence: self.confidence,
        }
    }
}

impl DoclangXDocument {
    /// Replace the table with a copy of these rows. An empty slice clears it.
    pub fn set_properties(&mut self, rows: &[PropertyRecord]) -> Result<()> {
        let views: Vec<_> = rows.iter().map(PropertyRecord::view).collect();
        // The ABI copies all borrowed strings before returning.
        unsafe {
            check(sys::dclx_document_set_properties(
                self.ptr(),
                views.as_ptr(),
                views.len(),
            ))
        }
    }

    pub fn append_property(&mut self, row: &PropertyRecord) -> Result<()> {
        unsafe { check(sys::dclx_document_append_property(self.ptr(), &row.view())) }
    }

    /// Replace one row by its zero-based index in the full table.
    pub fn update_property(&mut self, index: usize, row: &PropertyRecord) -> Result<()> {
        unsafe {
            check(sys::dclx_document_update_property(
                self.ptr(),
                index,
                &row.view(),
            ))
        }
    }

    pub fn delete_property(&mut self, index: usize) -> Result<()> {
        unsafe { check(sys::dclx_document_delete_property(self.ptr(), index)) }
    }
}

impl InstanceRecord {
    fn view(&self) -> sys::dclg_instance_view {
        sys::dclg_instance_view {
            type_: span(&self.type_),
            subtype: span(&self.subtype),
            xpath: span(&self.xpath),
            conf: self.conf,
            ehash: self.ehash,
            ihash: self.ihash,
            char_i: self.char_i,
            char_j: self.char_j,
            name: span(&self.name),
            original: span(&self.original),
        }
    }
}

impl DoclangXDocument {
    /// Replace the table with a copy of these rows. An empty slice clears it.
    pub fn set_instances(&mut self, rows: &[InstanceRecord]) -> Result<()> {
        let views: Vec<_> = rows.iter().map(InstanceRecord::view).collect();
        // The ABI copies all borrowed strings before returning.
        unsafe {
            check(sys::dclx_document_set_instances(
                self.ptr(),
                views.as_ptr(),
                views.len(),
            ))
        }
    }

    pub fn append_instance(&mut self, row: &InstanceRecord) -> Result<()> {
        unsafe { check(sys::dclx_document_append_instance(self.ptr(), &row.view())) }
    }

    /// Replace one row by its zero-based index in the full table.
    pub fn update_instance(&mut self, index: usize, row: &InstanceRecord) -> Result<()> {
        unsafe {
            check(sys::dclx_document_update_instance(
                self.ptr(),
                index,
                &row.view(),
            ))
        }
    }

    pub fn delete_instance(&mut self, index: usize) -> Result<()> {
        unsafe { check(sys::dclx_document_delete_instance(self.ptr(), index)) }
    }
}

impl EntityRecord {
    fn view(&self) -> sys::dclg_entity_view {
        sys::dclg_entity_view {
            type_: span(&self.type_),
            subtype: span(&self.subtype),
            name: span(&self.name),
            ehash: self.ehash,
            count: self.count,
        }
    }
}

impl DoclangXDocument {
    /// Replace the table with a copy of these rows. An empty slice clears it.
    pub fn set_entities(&mut self, rows: &[EntityRecord]) -> Result<()> {
        let views: Vec<_> = rows.iter().map(EntityRecord::view).collect();
        // The ABI copies all borrowed strings before returning.
        unsafe {
            check(sys::dclx_document_set_entities(
                self.ptr(),
                views.as_ptr(),
                views.len(),
            ))
        }
    }

    pub fn append_entity(&mut self, row: &EntityRecord) -> Result<()> {
        unsafe { check(sys::dclx_document_append_entity(self.ptr(), &row.view())) }
    }

    /// Replace one row by its zero-based index in the full table.
    pub fn update_entity(&mut self, index: usize, row: &EntityRecord) -> Result<()> {
        unsafe {
            check(sys::dclx_document_update_entity(
                self.ptr(),
                index,
                &row.view(),
            ))
        }
    }

    pub fn delete_entity(&mut self, index: usize) -> Result<()> {
        unsafe { check(sys::dclx_document_delete_entity(self.ptr(), index)) }
    }
}

impl RelationRecord {
    fn view(&self) -> sys::dclg_relation_view {
        sys::dclg_relation_view {
            name: span(&self.name),
            conf: self.conf,
            hash_i: self.hash_i,
            hash_j: self.hash_j,
        }
    }
}

impl DoclangXDocument {
    /// Replace the table with a copy of these rows. An empty slice clears it.
    pub fn set_relations(&mut self, rows: &[RelationRecord]) -> Result<()> {
        let views: Vec<_> = rows.iter().map(RelationRecord::view).collect();
        // The ABI copies all borrowed strings before returning.
        unsafe {
            check(sys::dclx_document_set_relations(
                self.ptr(),
                views.as_ptr(),
                views.len(),
            ))
        }
    }

    pub fn append_relation(&mut self, row: &RelationRecord) -> Result<()> {
        unsafe { check(sys::dclx_document_append_relation(self.ptr(), &row.view())) }
    }

    /// Replace one row by its zero-based index in the full table.
    pub fn update_relation(&mut self, index: usize, row: &RelationRecord) -> Result<()> {
        unsafe {
            check(sys::dclx_document_update_relation(
                self.ptr(),
                index,
                &row.view(),
            ))
        }
    }

    pub fn delete_relation(&mut self, index: usize) -> Result<()> {
        unsafe { check(sys::dclx_document_delete_relation(self.ptr(), index)) }
    }
}
