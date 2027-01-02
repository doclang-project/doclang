use super::*;
/// A detached node. Cloning shares the handle. Insertion copies its contents.
#[derive(Debug)]
pub struct Node(Owned<sys::dclg_node>);
impl Clone for Node {
    fn clone(&self) -> Self {
        unsafe {
            check(sys::dclg_node_retain(self.ptr())).expect("cannot retain node");
            Self(Owned {
                ptr: self.0.ptr,
                release: self.0.release,
            })
        }
    }
}
impl Node {
    pub(crate) fn ptr(&self) -> *mut sys::dclg_node {
        self.0.ptr()
    }
    /// Creates an untyped node. List, picture and table methods require their typed constructors.
    pub fn element(name: &str) -> Result<Self> {
        Ok(Self(owned!(
            dclg_node_release,
            dclg_node_element(span(name))
        )))
    }
    pub fn from_xml(fragment: &str) -> Result<Self> {
        Ok(Self(owned!(
            dclg_node_release,
            dclg_node_from_xml(span(fragment))
        )))
    }
    pub fn text(text: &str) -> Result<Self> {
        Ok(Self(owned!(
            dclg_node_release,
            dclg_text_create(span(text))
        )))
    }
    pub fn formula(text: &str) -> Result<Self> {
        Ok(Self(owned!(
            dclg_node_release,
            dclg_formula_create(span(text))
        )))
    }
    pub fn heading(text: &str, level: usize) -> Result<Self> {
        Ok(Self(owned!(
            dclg_node_release,
            dclg_heading_create(span(text), level)
        )))
    }
    pub fn footnote(text: &str) -> Result<Self> {
        Ok(Self(owned!(
            dclg_node_release,
            dclg_footnote_create(span(text))
        )))
    }
    pub fn field_region() -> Result<Self> {
        Ok(Self(owned!(dclg_node_release, dclg_field_region_create())))
    }
    pub fn field_item() -> Result<Self> {
        Ok(Self(owned!(dclg_node_release, dclg_field_item_create())))
    }
    pub fn picture(src: &str) -> Result<Self> {
        Ok(Self(owned!(
            dclg_node_release,
            dclg_picture_create(span(src))
        )))
    }
    pub fn list(kind: &str) -> Result<Self> {
        Ok(Self(owned!(
            dclg_node_release,
            dclg_list_create(span(kind))
        )))
    }
    pub fn table(rows: usize, columns: usize) -> Result<Self> {
        Ok(Self(owned!(
            dclg_node_release,
            dclg_table_create(rows, columns)
        )))
    }
    pub fn name(&self) -> Result<String> {
        string!(dclg_node_name(self.ptr()))
    }
    pub fn to_xml(&self) -> Result<String> {
        string!(dclg_node_to_xml(self.ptr()))
    }
    pub fn set_attribute(&self, name: &str, value: &str) -> Result<()> {
        unsafe {
            check(sys::dclg_node_set_attribute(
                self.ptr(),
                span(name),
                span(value),
            ))
        }
    }
    pub fn remove_attribute(&self, name: &str) -> Result<()> {
        unsafe { check(sys::dclg_node_remove_attribute(self.ptr(), span(name))) }
    }
    /// Replace text, CDATA and literal content. Keep the head and reject styled or structural children.
    pub fn set_text(&self, text_value: &str) -> Result<()> {
        unsafe { check(sys::dclg_node_set_text(self.ptr(), span(text_value))) }
    }
    pub fn append_text(&self, text_value: &str) -> Result<()> {
        unsafe { check(sys::dclg_node_append_text(self.ptr(), span(text_value))) }
    }
    pub fn append_child(&self, content: &Node) -> Result<()> {
        unsafe { check(sys::dclg_node_append_child(self.ptr(), content.ptr())) }
    }
    pub fn prepend_child(&self, content: &Node) -> Result<()> {
        unsafe { check(sys::dclg_node_prepend_child(self.ptr(), content.ptr())) }
    }
    pub fn insert_before(&self, xpath: &str, content: &Node) -> Result<()> {
        unsafe {
            check(sys::dclg_node_insert_before(
                self.ptr(),
                span(xpath),
                content.ptr(),
            ))
        }
    }
    pub fn insert_after(&self, xpath: &str, content: &Node) -> Result<()> {
        unsafe {
            check(sys::dclg_node_insert_after(
                self.ptr(),
                span(xpath),
                content.ptr(),
            ))
        }
    }
    pub fn picture_set_src(&self, value: &str) -> Result<()> {
        unsafe { check(sys::dclg_picture_set_src(self.ptr(), span(value))) }
    }
    pub fn picture_set_caption(&self, value: &str) -> Result<()> {
        unsafe { check(sys::dclg_picture_set_caption(self.ptr(), span(value))) }
    }
    pub fn picture_set_tabular(&self, table: &Node) -> Result<()> {
        unsafe { check(sys::dclg_picture_set_tabular(self.ptr(), table.ptr())) }
    }
    pub fn list_item_count(&self) -> Result<usize> {
        Ok(output!(dclg_list_item_count(self.ptr())))
    }
    pub fn list_append_item(&self, content: &Node) -> Result<()> {
        unsafe { check(sys::dclg_list_append_item(self.ptr(), content.ptr())) }
    }
    pub fn list_insert_item(&self, index: usize, content: &Node) -> Result<()> {
        unsafe { check(sys::dclg_list_insert_item(self.ptr(), index, content.ptr())) }
    }
    pub fn list_append_item_text(&self, value: &str) -> Result<()> {
        unsafe { check(sys::dclg_list_append_item_text(self.ptr(), span(value))) }
    }
    pub fn list_insert_item_text(&self, index: usize, value: &str) -> Result<()> {
        unsafe {
            check(sys::dclg_list_insert_item_text(
                self.ptr(),
                index,
                span(value),
            ))
        }
    }
    pub fn list_append_to_item(&self, index: usize, content: &Node) -> Result<()> {
        unsafe {
            check(sys::dclg_list_append_to_item(
                self.ptr(),
                index,
                content.ptr(),
            ))
        }
    }
    pub fn list_delete_item(&self, index: usize) -> Result<()> {
        unsafe { check(sys::dclg_list_delete_item(self.ptr(), index)) }
    }
    pub fn table_set_caption(&self, value: &str) -> Result<()> {
        unsafe { check(sys::dclg_table_set_caption(self.ptr(), span(value))) }
    }
    pub fn table_row_count(&self) -> Result<usize> {
        Ok(output!(dclg_table_row_count(self.ptr())))
    }
    pub fn table_insert_row(&self, index: usize) -> Result<()> {
        unsafe { check(sys::dclg_table_insert_row(self.ptr(), index)) }
    }
    pub fn table_delete_row(&self, index: usize) -> Result<()> {
        unsafe { check(sys::dclg_table_delete_row(self.ptr(), index)) }
    }
    pub fn table_column_count(&self) -> Result<usize> {
        Ok(output!(dclg_table_column_count(self.ptr())))
    }
    pub fn table_insert_column(&self, index: usize) -> Result<()> {
        unsafe { check(sys::dclg_table_insert_column(self.ptr(), index)) }
    }
    pub fn table_delete_column(&self, index: usize) -> Result<()> {
        unsafe { check(sys::dclg_table_delete_column(self.ptr(), index)) }
    }
    pub fn table_append_to_cell(&self, row: usize, column: usize, content: &Node) -> Result<()> {
        unsafe {
            check(sys::dclg_table_append_to_cell(
                self.ptr(),
                row,
                column,
                content.ptr(),
            ))
        }
    }
    pub fn table_clear_cell(&self, row: usize, column: usize) -> Result<()> {
        unsafe { check(sys::dclg_table_clear_cell(self.ptr(), row, column)) }
    }
    pub fn table_set_cell(&self, row: usize, column: usize, content: &Node) -> Result<()> {
        unsafe {
            check(sys::dclg_table_set_cell(
                self.ptr(),
                row,
                column,
                content.ptr(),
            ))
        }
    }
}
impl DoclangDocument {
    pub fn append_child(&self, xpath: &str, content: &Node) -> Result<String> {
        string!(dclg_document_append_child(
            self.ptr(),
            span(xpath),
            content.ptr()
        ))
    }
    pub fn prepend_child(&self, xpath: &str, content: &Node) -> Result<String> {
        string!(dclg_document_prepend_child(
            self.ptr(),
            span(xpath),
            content.ptr()
        ))
    }
    pub fn insert_before(&self, xpath: &str, content: &Node) -> Result<String> {
        string!(dclg_document_insert_before(
            self.ptr(),
            span(xpath),
            content.ptr()
        ))
    }
    pub fn insert_after(&self, xpath: &str, content: &Node) -> Result<String> {
        string!(dclg_document_insert_after(
            self.ptr(),
            span(xpath),
            content.ptr()
        ))
    }
    /// Return an independent copy of a non-root element for editing.
    pub fn node_at(&self, xpath: &str) -> Result<Node> {
        Ok(Node(owned!(
            dclg_node_release,
            dclg_document_node_at(self.ptr(), span(xpath))
        )))
    }
    /// Replace a non-root element with a copy of the node and return its new XPath.
    /// Existing cursors are invalidated and populated DCLX annotations and sidecars need review.
    pub fn replace(&self, xpath: &str, content: &Node) -> Result<String> {
        string!(dclg_document_replace(
            self.ptr(),
            span(xpath),
            content.ptr()
        ))
    }
    /// Set a positive heading level without changing its text or markup.
    pub fn set_heading_level(&self, xpath: &str, level: usize) -> Result<()> {
        unsafe {
            check(sys::dclg_document_set_heading_level(
                self.ptr(),
                span(xpath),
                level,
            ))
        }
    }
    /// Set the element's description, or remove it with `None`.
    pub fn set_description(&self, xpath: &str, text: Option<&str>) -> Result<()> {
        let value = text.map(span);
        unsafe {
            check(sys::dclg_document_set_description(
                self.ptr(),
                span(xpath),
                optional(&value),
            ))
        }
    }
    /// Copy a table body into a chart picture. `None` removes just the tabular data.
    pub fn set_picture_tabular(&self, xpath: &str, table: Option<&Node>) -> Result<()> {
        unsafe {
            check(sys::dclg_document_set_picture_tabular(
                self.ptr(),
                span(xpath),
                table.map_or(ptr::null(), |node| node.ptr().cast_const()),
            ))
        }
    }
    /// Set `chart` or `undefined`. Keep the label with `None` or remove it with `Some("")`.
    pub fn set_picture_classification(
        &self,
        xpath: &str,
        picture_class: &str,
        label: Option<&str>,
    ) -> Result<()> {
        let value = label.map(span);
        unsafe {
            check(sys::dclg_document_set_picture_classification(
                self.ptr(),
                span(xpath),
                span(picture_class),
                optional(&value),
            ))
        }
    }
    pub fn erase(&self, xpath: &str) -> Result<()> {
        unsafe { check(sys::dclg_document_erase(self.ptr(), span(xpath))) }
    }
}
