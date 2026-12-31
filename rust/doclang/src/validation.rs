use super::*;

#[derive(Debug, Clone, Copy, Default)]
pub struct ValidationOptions {
    pub allow_empty_namespace: bool,
    pub xsd_only: bool,
    pub schematron_only: bool,
    pub spec_version: Option<Version>,
    pub tolerant: bool,
}
impl ValidationOptions {
    fn native(self, version: &str) -> sys::dclg_validation_options {
        sys::dclg_validation_options {
            struct_size: std::mem::size_of::<sys::dclg_validation_options>(),
            flags: self.flags(),
            spec_version: span(version),
            tolerant: u8::from(self.tolerant),
        }
    }
    fn flags(self) -> u32 {
        (u32::from(self.allow_empty_namespace) * sys::DCLG_ALLOW_EMPTY_NAMESPACE)
            | (u32::from(self.xsd_only) * sys::DCLG_XSD_ONLY)
            | (u32::from(self.schematron_only) * sys::DCLG_SCHEMATRON_ONLY)
    }
}
#[derive(Debug, PartialEq, Eq)]
pub struct XsdIssue {
    pub line: i32,
    pub message: String,
}
#[derive(Debug, PartialEq, Eq)]
pub struct SchematronIssue {
    pub assertion: String,
    pub location: String,
    pub message: String,
}
#[derive(Debug, PartialEq, Eq)]
pub struct Issue {
    pub code: String,
    pub severity: String,
    pub phase: String,
    pub spec_version: String,
    pub part: String,
    pub xpath: String,
    pub message: String,
    pub line: Option<i32>,
    pub column: Option<i32>,
}
#[derive(Debug, PartialEq, Eq)]
pub struct ValidationReport {
    pub scope: String,
    pub first_error: String,
    pub ok: bool,
    pub xsd_errors: Vec<XsdIssue>,
    pub schematron_errors: Vec<SchematronIssue>,
    pub issues: Vec<Issue>,
    pub declared_version: Option<String>,
    pub requested_version: Option<String>,
    pub effective_version: Option<String>,
    pub loaded: bool,
    pub complete: bool,
    pub xsd_checked: bool,
    pub rules_checked: bool,
}
#[repr(u32)]
#[derive(Debug, Clone, Copy)]
pub enum Insertion {
    AppendChild = sys::DCLG_APPEND_CHILD,
    PrependChild = sys::DCLG_PREPEND_CHILD,
    Before = sys::DCLG_BEFORE,
    After = sys::DCLG_AFTER,
    Replace = sys::DCLG_REPLACE,
}
fn report(owner: Owned<sys::dclg_report>) -> Result<ValidationReport> {
    let raw = owner.ptr();
    let info = output!(dclg_report_get(raw));
    let mut xsd_errors = Vec::with_capacity(info.xsd_count);
    let mut schematron_errors = Vec::with_capacity(info.schematron_count);
    for i in 0..info.xsd_count {
        let issue = output!(dclg_report_xsd(raw, i));
        xsd_errors.push(XsdIssue {
            line: issue.line,
            message: unsafe { text(issue.message)? },
        });
    }
    for i in 0..info.schematron_count {
        let issue = output!(dclg_report_schematron(raw, i));
        unsafe {
            schematron_errors.push(SchematronIssue {
                assertion: text(issue.assertion)?,
                location: text(issue.location)?,
                message: text(issue.message)?,
            })
        }
    }
    let context = output!(dclg_report_info(raw));
    let mut issues = Vec::with_capacity(context.issue_count);
    for i in 0..context.issue_count {
        let v = output!(dclg_report_issue(raw, i));
        unsafe {
            issues.push(Issue {
                code: text(v.code)?,
                severity: text(v.severity)?,
                phase: text(v.phase)?,
                spec_version: text(v.spec_version)?,
                part: text(v.part)?,
                xpath: text(v.xpath)?,
                message: text(v.message)?,
                line: (v.line > 0).then_some(v.line),
                column: (v.column > 0).then_some(v.column),
            });
        }
    }
    // All diagnostics have been copied while the report is still alive.
    unsafe {
        Ok(ValidationReport {
            scope: text(info.scope)?,
            first_error: text(info.first_error)?,
            ok: info.ok != 0,
            xsd_errors,
            schematron_errors,
            issues,
            declared_version: (context.has_declaration != 0)
                .then_some(text(context.declared_version)?),
            requested_version: (context.requested_version.size != 0)
                .then_some(text(context.requested_version)?),
            effective_version: (context.effective_version.size != 0)
                .then_some(text(context.effective_version)?),
            loaded: context.loaded != 0,
            complete: context.complete != 0,
            xsd_checked: context.xsd_checked != 0,
            rules_checked: context.rules_checked != 0,
        })
    }
}
/// Returns a report even when the input is malformed. Invalid options return an error.
pub fn validate_xml(xml: &[u8], options: ValidationOptions) -> Result<ValidationReport> {
    let version = options
        .spec_version
        .map(Version::format)
        .transpose()?
        .unwrap_or_default();
    let native = options.native(&version);
    report(owned!(
        dclg_report_release,
        dclg_validate_xml_with(binary(xml), &native)
    ))
}
impl DoclangDocument {
    pub fn validate(&self, options: ValidationOptions) -> Result<ValidationReport> {
        let version = options
            .spec_version
            .map(Version::format)
            .transpose()?
            .unwrap_or_default();
        let native = options.native(&version);
        report(owned!(
            dclg_report_release,
            dclg_document_validate_with(self.ptr(), &native)
        ))
    }
}
impl DoclangXDocument {
    /// Checks the main instance, derived documents and archive parts. A requested
    /// version applies to the main instance only. Both XML phases are required.
    pub fn validate_archive(&self, options: ValidationOptions) -> Result<ValidationReport> {
        let version = options
            .spec_version
            .map(Version::format)
            .transpose()?
            .unwrap_or_default();
        let native = options.native(&version);
        report(owned!(
            dclg_report_release,
            dclx_document_validate_with(self.ptr(), &native)
        ))
    }
}
impl Node {
    pub fn validate_local(&self) -> Result<ValidationReport> {
        report(owned!(
            dclg_report_release,
            dclg_node_validate_local(self.ptr())
        ))
    }
    pub fn validate_in(
        &self,
        doc: &DoclangDocument,
        site: Insertion,
        xpath: &str,
    ) -> Result<ValidationReport> {
        report(owned!(
            dclg_report_release,
            dclg_node_validate_in(self.ptr(), doc.ptr(), site as u32, span(xpath))
        ))
    }
}
