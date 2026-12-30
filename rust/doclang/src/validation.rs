use super::*;

#[derive(Debug, Clone, Copy, Default)]
pub struct ValidationOptions {
    pub allow_empty_namespace: bool,
    pub xsd_only: bool,
    pub schematron_only: bool,
}
impl ValidationOptions {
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
pub struct ValidationReport {
    pub scope: String,
    pub first_error: String,
    pub ok: bool,
    pub xsd_errors: Vec<XsdIssue>,
    pub schematron_errors: Vec<SchematronIssue>,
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
    // All diagnostics have been copied while the report is still alive.
    unsafe {
        Ok(ValidationReport {
            scope: text(info.scope)?,
            first_error: text(info.first_error)?,
            ok: info.ok != 0,
            xsd_errors,
            schematron_errors,
        })
    }
}
/// Returns a report even when the input is malformed. Invalid options return an error.
pub fn validate_xml(xml: &[u8], options: ValidationOptions) -> Result<ValidationReport> {
    report(owned!(
        dclg_report_release,
        dclg_validate_xml(binary(xml), options.flags())
    ))
}
impl DoclangDocument {
    pub fn validate(&self, options: ValidationOptions) -> Result<ValidationReport> {
        report(owned!(
            dclg_report_release,
            dclg_document_validate(self.ptr(), options.flags())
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
