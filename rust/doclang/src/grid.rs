use super::*;

#[derive(Debug, Clone, PartialEq)]
pub struct Cell {
    pub xpath: String,
    pub fragment_xpath: String,
    pub token: String,
    pub header_role: String,
    pub text: String,
    pub anchor_xpath: Option<String>,
    pub anchor_row: Option<usize>,
    pub anchor_column: Option<usize>,
    pub row: usize,
    pub column: usize,
    pub local_row: usize,
    pub local_column: usize,
    pub row_span: usize,
    pub column_span: usize,
    pub page: usize,
    pub covered: bool,
    pub ambiguous: bool,
    /// Direct structured component paths, in source order.
    pub components: Vec<String>,
    /// Original virtual block with its head, text runs and byte range.
    pub element: Element,
}
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct TableInfo {
    pub rows: usize,
    pub columns: usize,
    pub count: usize,
    pub combined: bool,
    pub complete: bool,
}
#[derive(Debug)]
pub struct TableView(Owned<sys::dclg_grid>);

impl DocumentIndex {
    /// Inspect a physical table, index or chart tabular element.
    pub fn table_at(&self, xpath: &str) -> Result<TableView> {
        self.grid(xpath, false)
    }
    /// Combine compatible fragments on successive pages of one explicit thread.
    pub fn combined_table_at(&self, xpath: &str) -> Result<TableView> {
        self.grid(xpath, true)
    }
    fn grid(&self, xpath: &str, combined: bool) -> Result<TableView> {
        Ok(TableView(owned!(
            dclg_grid_release,
            dclg_index_table_at(self.0.ptr(), span(xpath), combined.into())
        )))
    }
}
impl TableView {
    fn summary(&self) -> Result<sys::dclg_grid_summary> {
        Ok(output!(dclg_grid_info(self.0.ptr())))
    }
    pub fn info(&self) -> Result<TableInfo> {
        let v = self.summary()?;
        Ok(TableInfo {
            rows: v.rows,
            columns: v.columns,
            count: v.count,
            combined: v.combined != 0,
            complete: v.complete != 0,
        })
    }
    pub fn diagnostics(&self) -> Result<Vec<String>> {
        let mut result = Vec::new();
        for i in 0..self.summary()?.diagnostic_count {
            let s = output!(dclg_grid_diagnostic(self.0.ptr(), i));
            result.push(unsafe { text(s)? });
        }
        Ok(result)
    }
    pub fn fragments(&self) -> Result<Vec<String>> {
        let mut result = Vec::new();
        for i in 0..self.summary()?.fragment_count {
            let s = output!(dclg_grid_fragment(self.0.ptr(), i));
            result.push(unsafe { text(s)? });
        }
        Ok(result)
    }
    fn cell(&self, i: usize) -> Result<Cell> {
        let v = output!(dclg_grid_cell(self.0.ptr(), i));
        let mut components = Vec::with_capacity(v.component_count);
        for j in 0..v.component_count {
            let s = output!(dclg_grid_component(self.0.ptr(), i, j));
            components.push(unsafe { text(s)? });
        }
        let element = copy_element(owned!(
            dclg_element_release,
            dclg_grid_element(self.0.ptr(), i)
        ))?;
        let anchor = v.has_anchor != 0;
        // SAFETY: self owns the immutable grid backing these borrowed fields.
        unsafe {
            Ok(Cell {
                xpath: text(v.xpath)?,
                fragment_xpath: text(v.fragment_xpath)?,
                token: text(v.token)?,
                header_role: text(v.header_role)?,
                text: text(v.text)?,
                anchor_xpath: anchor.then(|| text(v.anchor_xpath)).transpose()?,
                anchor_row: anchor.then_some(v.anchor_row),
                anchor_column: anchor.then_some(v.anchor_column),
                row: v.row,
                column: v.column,
                local_row: v.local_row,
                local_column: v.local_column,
                row_span: v.row_span,
                column_span: v.column_span,
                page: v.page,
                covered: v.covered != 0,
                ambiguous: v.ambiguous != 0,
                components,
                element,
            })
        }
    }
    /// Every original OTSL cell token, including extension positions.
    pub fn cells(&self) -> Result<Vec<Cell>> {
        (0..self.summary()?.count).map(|i| self.cell(i)).collect()
    }
    /// Return the token at a physical position, even when a merge is ambiguous.
    pub fn position_at(&self, row: usize, column: usize) -> Result<Cell> {
        let i = output!(dclg_grid_find(self.0.ptr(), row, column, 0));
        self.cell(i)
    }
    /// Resolve a covered position to its anchor.
    pub fn cell_at(&self, row: usize, column: usize) -> Result<Cell> {
        let i = output!(dclg_grid_find(self.0.ptr(), row, column, 1));
        self.cell(i)
    }
    /// Header candidates in source order, local to the physical fragment.
    pub fn headers_at(&self, row: usize, column: usize) -> Result<Vec<Cell>> {
        let count = output!(dclg_grid_headers(
            self.0.ptr(),
            row,
            column,
            ptr::null_mut(),
            0
        ));
        if count == 0 {
            return Ok(Vec::new());
        }
        let mut ids = vec![0; count];
        let actual = output!(dclg_grid_headers(
            self.0.ptr(),
            row,
            column,
            ids.as_mut_ptr(),
            ids.len()
        ));
        if actual != count {
            return Err(internal("inconsistent header count"));
        }
        ids.into_iter().map(|i| self.cell(i)).collect()
    }
}
