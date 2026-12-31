"""A table view preserves physical OTSL positions and resolves valid merges."""

from pathlib import Path

import pytest

from doclang import DoclangDocument, DoclangXDocument

ROOT = "/doclang[1]"
T = ROOT + "/table[1]"
SECOND = ROOT + "/table[2]"
SAMPLE = (Path(__file__).parent / "conformance" / "tables.dclg").read_text(encoding="utf-8")


def test_structured_cells_keep_components():
    xml = (Path(__file__).parent / "conformance" / "structured.dclg").read_text(encoding="utf-8")
    index = DoclangDocument(xml).document_index()
    cells = index.table_at(T).cells()
    assert [index.item_text(c.xpath) for c in cells] == ["[Map]", "[Map]", "NorthSea", "A B"]
    assert [c.text for c in cells] == ["[\nMap\n]", "[\nMap\n]", "North\nSea", "A B"]
    assert [[index.at(p).text for p in c.components] for c in cells] == [
        ["[", "Map", "]"],
        ["[", "Map", "]"],
        ["North", "Sea"],
        [],
    ]


def test_structured_boundaries():
    doc = DoclangDocument(
        '<doclang version="0.12"><table><fcel/><description>About</description><fcel/><fcel/>'
        "<text>A</text> <picture><caption>Figure</caption></picture> <text>B</text><nl/>"
        "<fcel/><table><fcel/>Inside<nl/></table><fcel/>Last<fcel/><nl/></table>"
        "<page_break/><list><ldiv/><text>X</text> <text>Y</text><ldiv/></list></doclang>"
    )
    index = doc.document_index()
    cells = index.table_at(T).cells()
    assert [index.item_text(c.xpath) for c in cells] == ["", "", "AB", "", "Last", ""]
    assert cells[0].element.description == "About" and cells[1].element.description is None
    assert index.at(T + "/picture[1]/caption[1]").text == "Figure"
    assert index.item_text(T + "/table[1]/fcel[1]") == "Inside"
    assert doc.at(xpath=T) == "AB\nLast"
    assert [index.item_text(e.xpath) for e in index.iter_elements(kind="list_item", page=2)] == ["XY", ""]


def test_table_views():
    doc = DoclangXDocument(SAMPLE)
    assert doc.validate().ok()
    index = doc.document_index()
    grid = index.table_at(T)
    assert grid.complete and not grid.diagnostics and not grid.combined
    assert (grid.rows, grid.columns, grid.count) == (5, 3, 15)
    cells = grid.cells()
    assert [(c.row, c.column) for c in cells] == [divmod(i, 3) for i in range(15)]
    assert [c.token for c in cells] == [
        "corn",
        "ched",
        "ched",
        "rhed",
        "fcel",
        "lcel",
        "rhed",
        "ucel",
        "xcel",
        "srow",
        "ecel",
        "ecel",
        "rhed",
        "fcel",
        "fcel",
    ]
    assert [c.header_role for c in cells[:5]] == ["corner", "column", "column", "row", ""]
    anchor = grid.cell_at(1, 1)
    assert (anchor.row_span, anchor.column_span) == (2, 2)
    assert anchor.element.description == "Both quarters" and anchor.element.text == anchor.text == "12"
    assert len(anchor.element.runs) == 2 and anchor.element.runs[-1].xpath == T + "/bold[1]"
    for i in (5, 7, 8):
        c = cells[i]
        assert c.covered and not c.ambiguous
        assert grid.position_at(c.row, c.column) == c
        assert c.anchor_xpath == anchor.xpath and c.anchor_row == c.anchor_column == 1
        assert grid.cell_at(c.row, c.column) == anchor
        assert (c.row_span, c.column_span) == (0, 0)
        assert [x.text for x in grid.headers_at(c.row, c.column)] == ["Region", "Q1", "Q2", "East", "West"]
    assert [x.header_role for x in grid.headers_at(4, 1)] == ["corner", "column", "section", "row"]
    assert not cells[10].covered and cells[10].text == ""
    assert cells[13].text == "12" and cells[13].element.text == "" and cells[13].components == [T + "/text[1]"]
    assert cells[14].components == [T + "/picture[1]"] and cells[14].text == ""
    assert index.at(cells[14].components[0]).captions == [T + "/picture[1]/caption[1]"]
    assert index.table_at(ROOT + "/index[1]").cell_at(0, 0).text == "A"
    assert index.table_at(ROOT + "/picture[1]/tabular[1]").cell_at(0, 0).text == "A"
    for row in (-1, 5):
        with pytest.raises((IndexError, TypeError)):
            grid.cell_at(row, 0)
    with pytest.raises(ValueError):
        index.table_at(ROOT + "/picture[1]")
    with pytest.raises(IndexError):
        index.table_at(ROOT + "/table[4]")
    doc.delete(T)
    del doc, index
    assert grid.cell_at(2, 2) == anchor


def test_combined():
    doc = DoclangXDocument(SAMPLE)
    index = doc.document_index()
    grid = index.table_at(SECOND, combined=True)
    assert grid.combined and grid.fragments == [T, SECOND]
    assert grid.complete and (grid.rows, grid.columns, grid.count) == (6, 3, 18)
    for cell in grid.cells():
        assert doc.table_coordinates(cell.xpath) == (cell.local_row, cell.local_column)
        assert cell.column == cell.local_column
        assert cell.page == (1 if cell.row < 5 else 2)
    repeated = grid.cell_at(5, 1)
    assert repeated.fragment_xpath == SECOND and repeated.text == "12"
    assert repeated.local_row == 0 and repeated.local_column == 1
    assert repeated.text == grid.cell_at(1, 1).text and repeated.xpath != grid.cell_at(1, 1).xpath
    assert [c.text for c in grid.headers_at(5, 1)] == ["Repeated"]
    (inner,) = grid.cell_at(5, 2).components
    assert inner == SECOND + "/table[1]"
    assert index.table_at(inner).cell_at(0, 0).text == "inner"
    assert grid.cells() == index.table_at(T, combined=True).cells()
    assert index.table_at(SECOND).cell_at(0, 1).text == "12"


@pytest.mark.parametrize(
    "body,problem",
    [
        ("<nl/>", "empty row"),
        ("<fcel/>1", "missing final nl"),
        ("<fcel/>1<nl/><fcel/>2<ecel/><nl/>", "inconsistent row width"),
        ("<text>stray</text><fcel/>1<nl/>", "unassigned"),
        ("raw<nl/>", "unassigned"),
        ("<fcel/>1<nl/>loose", "unassigned"),
        ("<ecel/>1<nl/>", "empty cell"),
        ("<ucel/><nl/>", "anchor"),
        ("<lcel/><nl/>", "anchor"),
        ("<xcel/><nl/>", "anchor"),
        ("<fcel/>one<fcel/>two<nl/><fcel/>three<xcel/><nl/>", "anchor"),
        ("<fcel/>one<lcel/>value<nl/>", "payload"),
        ("<fcel/>A<lcel/><nl/><ucel/><fcel/>B<nl/>", "nonrectangular"),
        ("<fcel/>A<lcel/><nl/><ucel/><lcel/><nl/>", "direction"),
    ],
)
def test_grid_diagnostics(body, problem):
    doc = DoclangDocument("<doclang><table>" + body + "</table></doclang>")
    grid = doc.document_index().table_at(T)
    assert not grid.complete and any(problem in x for x in grid.diagnostics)
    for cell in grid.cells():
        assert grid.position_at(cell.row, cell.column) == cell
        if cell.ambiguous:
            assert cell.anchor_xpath is None and cell.anchor_row is None and cell.anchor_column is None
            with pytest.raises(ValueError, match="ambiguous"):
                grid.cell_at(cell.row, cell.column)


def test_chart_and_empty_rows():
    ix = DoclangDocument(
        "<doclang><table/><index><nl/><fcel/>X<nl/></index>"
        "<picture><tabular><label/><fcel/>A<nl/></tabular></picture></doclang>"
    ).document_index()
    empty = ix.table_at(T)
    assert (empty.rows, empty.columns, empty.count) == (0, 0, 0) and empty.complete
    grid = ix.table_at(ROOT + "/index[1]")
    assert grid.rows == 2 and grid.cell_at(1, 0).text == "X" and not grid.complete
    with pytest.raises(IndexError):
        grid.position_at(0, 0)
    chart = ix.table_at(ROOT + "/picture[1]/tabular[1]")
    assert not chart.complete and "chart" in chart.diagnostics[0]
    assert chart.cell_at(0, 0).text == "A"


@pytest.mark.parametrize(
    "xml,reason",
    [
        (SAMPLE.replace("<page_break/>", ""), "same page"),
        (SAMPLE.replace('<thread thread_id="20"/>', ""), "thread"),
        (SAMPLE.replace("<rhed/>Repeated", ""), "row width"),
        (
            SAMPLE.replace("<page_break/>", '<text><thread thread_id="20"/>x</text><page_break/>'),
            "inconsistent table thread",
        ),
        (
            SAMPLE.replace("<fcel/>12", '<fcel/><thread thread_id="5"/>12').replace(
                "<description>", '<thread thread_id="5"/><description>'
            ),
            "split cell",
        ),
    ],
)
def test_ambiguous_join(xml, reason):
    index = DoclangDocument(xml).document_index()
    assert index.table_at(T).rows == 5
    with pytest.raises(ValueError, match=reason):
        index.table_at(T, combined=True)
