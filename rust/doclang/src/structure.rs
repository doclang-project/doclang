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
