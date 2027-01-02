#include <doclang.hpp>
#include "test_support.h"
using namespace doclang;
namespace
{
  void sections()
  {
    DoclangDocument doc("<doclang><heading>A</heading><heading level='3'>B</heading></doclang>");
    const auto snapshot = doc.structure();
    CHECK(doc.is_flat() && !doc.is_nested());
    CHECK(snapshot.is_flat && !snapshot.is_nested && snapshot.max_depth == 2);
    const auto& child = snapshot.sections.at(1);
    CHECK(child.level == 3 && child.has_level);
    CHECK(child.parent_xpath == snapshot.sections.front().xpath);
    CHECK(child.explicit_parent_xpath.empty() && child.implicit_reason.empty());
    const auto flat = doc.xml();
    auto change = doc.set_nested({ .keep_inverse = true });
    CHECK(change.changed && doc.is_nested() && !doc.set_nested().changed);
    CHECK(change.translate(child.xpath) == snapshot.sections.front().xpath + "/heading[1]");
    doc.undo(change);
    CHECK(doc.xml() == flat);
    doc.set_nested();
    CHECK(doc.set_flat().changed && doc.xml() == flat);
  }
  void thread_inventory()
  {
    DoclangDocument doc("<doclang><text><thread thread_id='8'/>A</text><text><xref "
                        "thread_id='8'/>B</text></doclang>");
    CHECK(doc.thread_ids() == std::vector<std::string>{ "8" });
    auto info = doc.thread_info(8);
    CHECK(info.members.front() == ThreadTarget("/doclang[1]/text[1]"));
    CHECK(info.incoming.front().xpath == "/doclang[1]/text[2]");
    CHECK_THROWS_AS(doc.thread_info("7"), OutOfRange);
  }
  void thread_edits()
  {
    DoclangDocument doc(
        "<doclang version='0.12'><text>A</text><text>B</text><text>C</text></doclang>");
    auto a = "/doclang[1]/text[1]", b = "/doclang[1]/text[2]", c = "/doclang[1]/text[3]";
    auto edit = doc.connect({ a, b }, std::nullopt, { .keep_inverse = true });
    CHECK(edit.changed && edit.has_inverse && edit.thread_id == "1");
    CHECK(edit.inserted_paths().size() == 2 && edit.translate(a) == a);
    doc.undo(edit);
    doc.set_thread_id(a, 8);
    doc.set_thread_id(b, 12);
    auto conflict = doc.connect({ a, b });
    CHECK(!conflict.changed && conflict.members().size() == 2);
    doc.set_xref(c, 12);
    CHECK(doc.connect({ a, b }, 8).changed);
    CHECK(doc.rename_thread(8, 9).changed && doc.thread_info(9).incoming.size() == 1);
    CHECK(!doc.delete_thread(9).conflict.empty());
    doc.clear_xref(c);
    doc.clear_thread(a);
    CHECK(doc.delete_thread(9).removed_paths().size() == 1);
    auto group = doc.group_range(a, b);
    CHECK(group.translate(c) == a);
    CHECK(doc.ungroup(group.group_paths().at(0)).translate(a) == c);
  }
  void generic_nodes()
  {
    auto parent = Node::element(ElementTag::group);
    auto fragment = Node::from_xml("<text>Y</text>");
    parent.set_attribute(AttributeName::class_, "note");
    parent.set_attribute("level", "1");
    parent.remove_attribute("level");
    CHECK(parent.to_xml().find("class=\"note\"") != std::string::npos);
    parent.remove_attribute(AttributeName::class_);
    parent.append_child(fragment);
    parent.prepend_child(Text("B"));
    parent.insert_before("/group[1]/text[1]", Text("A"));
    parent.insert_after("/group[1]/text[2]", Text("C"));
    CHECK(parent.name() == "group");
    CHECK(parent.to_xml().find(">A<") < parent.to_xml().find(">B<"));
    CHECK(parent.to_xml().find(">C<") < parent.to_xml().find(">Y<"));
    CHECK_THROWS_AS(Node::from_xml("<a/><b/>"), InvalidArgument);
    CHECK_THROWS_AS(Node::element("broken name"), InvalidArgument);
    CHECK_THROWS_AS(Node::element("doclang"), InvalidArgument);
    CHECK_THROWS_AS(fragment.append_text(std::string_view("A\0B", 3)), InvalidArgument);
  }
  void paths()
  {
    auto d = DoclangDocument::empty();
    auto parent = "/doclang[1]";
    Text node("A");
    auto a = d.append_child(parent, node);
    CHECK(a == "/doclang[1]/text[1]");
    auto cur = d.children();
    CHECK_THROWS_AS(d.erase("/doclang[1]/text[2]"), OutOfRange);
    CHECK(cur.next()->text == "A");
    CHECK(d.insert_before(a, Text("0")) == a);
    CHECK_THROWS_AS(cur.next(), StaleCursor);
    CHECK(d.insert_after(a, Text("1")) == "/doclang[1]/text[2]");
    CHECK(d.prepend_child(parent, Text("Z")) == a);
    node.append_text("B");
    CHECK(d.at("/doclang[1]/text[4]") == "A");
    d.erase(a);
    CHECK(d.at(a) == "0");
    const auto saved = d.xml();
    CHECK_THROWS_AS(d.insert_after(parent, node), InvalidArgument);
    CHECK(d.xml() == saved);
  }
  void replacement()
  {
    auto doc = DoclangDocument::empty();
    const auto path = doc.append_child("/doclang[1]", Heading("Before", 1));
    auto cursor = doc.children();
    auto heading = doc.node_at(path);
    heading.set_attribute(AttributeName::level, "2");
    heading.set_text("After & more");
    CHECK(heading.validate_in(doc, InsertionSite::replace(path)).ok());
    CHECK_THROWS_AS(doc.replace("/doclang[1]", heading), InvalidArgument);
    CHECK_THROWS_AS(doc.node_at(path + "/text()[1]"), InvalidArgument);
    CHECK(doc.at(path) == "Before");
    CHECK(cursor.next()->text == "Before");
    CHECK(doc.replace(path, heading) == path);
    CHECK_THROWS_AS(cursor.next(), StaleCursor);
    heading.set_text("detached");
    CHECK(doc.at(path) == "After & more");
    CHECK(doc.at(path, "doclang").find("level=\"2\"") != std::string::npos);
    CHECK(doc.replace(path, Text("Body")) == "/doclang[1]/text[1]");
    CHECK_THROWS_AS(doc.node_at(path), OutOfRange);
    auto rich = Node::from_xml("<text>Hello <bold>world</bold></text>");
    const auto before = rich.to_xml();
    CHECK_THROWS_AS(rich.set_text("flatten"), InvalidArgument);
    CHECK(rich.to_xml() == before);
  }
  void document_setters()
  {
    auto doc = DoclangDocument::empty();
    const auto h = doc.append_child("/doclang[1]", Heading("Title", 1));
    const auto pic = doc.append_child("/doclang[1]", Picture("image.png"));
    doc.set_heading_level(h, 2);
    CHECK(doc.at(h, "doclang").find("level=\"2\"") != std::string::npos);
    doc.set_description(pic, "Sales & costs");
    doc.set_picture_classification(pic, "chart", "bar_chart");
    Table table(1, 1);
    table.set_cell(0, 0, Text("42"));
    doc.set_picture_tabular(pic, table);
    table.clear_cell(0, 0);
    CHECK(doc.xml().find("42") != std::string::npos);
    CHECK(doc.validate().ok());
    const auto before = doc.xml();
    auto cursor = doc.children();
    CHECK_THROWS_AS(doc.set_heading_level(h, 0), InvalidArgument);
    CHECK_THROWS_AS(doc.set_description(pic + "/src[1]", "bad"), InvalidArgument);
    CHECK_THROWS_AS(doc.set_picture_tabular(pic, Text()), InvalidArgument);
    CHECK_THROWS_AS(doc.set_picture_classification(pic, "undefined"), InvalidArgument);
    CHECK(doc.xml() == before);
    CHECK(cursor.next()->text == "Title");
    doc.set_picture_tabular(pic, std::nullopt);
    CHECK_THROWS_AS(cursor.next(), StaleCursor);
    doc.set_picture_classification(pic, "undefined", "");
    doc.set_description(pic, std::nullopt);
    CHECK(doc.xml().find("label") == std::string::npos);
    CHECK(doc.xml().find("description") == std::string::npos);
    CHECK(doc.validate().ok());
  }
  void typed()
  {
    CHECK(Text("X").name() == "text");
    CHECK(Heading("Title", 2).name() == "heading");
    CHECK(Formula("x").name() == "formula");
    CHECK(Footnote("note").name() == "footnote");
    CHECK(FieldRegion().name() == "field_region");
    CHECK(FieldItem().name() == "field_item");
    CHECK_THROWS_AS(Heading("", 0), InvalidArgument);
    CHECK_THROWS_AS(List("flat"), InvalidArgument);
    CHECK_THROWS_AS(Table(0, 2), InvalidArgument);
    CHECK_THROWS_AS(Table(SIZE_MAX, SIZE_MAX), InvalidArgument);
    List list;
    list.append_item_text("last");
    list.insert_item(0, Text("first"));
    list.append_to_item(0, Picture("a.png"));
    list.append_item(Text("end"));
    list.insert_item_text(1, "middle");
    CHECK(list.item_count() == 4);
    list.delete_item(0);
    CHECK(list.item_count() == 3 and list.to_xml().find("first") == std::string::npos);
    auto saved = list.to_xml();
    CHECK_THROWS_AS(list.delete_item(10), OutOfRange);
    CHECK(list.to_xml() == saved);
    Table grid(2, 2);
    grid.set_caption("Numbers");
    grid.set_cell(0, 0, Text("value"));
    grid.append_to_cell(0, 0, Text("unit"));
    grid.insert_column(1);
    grid.insert_row(1);
    CHECK(grid.row_count() == 3 and grid.column_count() == 3);
    grid.delete_row(1);
    grid.delete_column(1);
    CHECK(grid.row_count() == 2 and grid.column_count() == 2);
    saved = grid.to_xml();
    CHECK_THROWS_AS(grid.insert_column(3), OutOfRange);
    CHECK(grid.to_xml() == saved);
    Picture pic;
    pic.set_caption("Chart");
    pic.set_src("plot.png");
    pic.set_tabular(grid);
    grid.clear_cell(0, 0);
    CHECK(pic.to_xml().find("unit") != std::string::npos);
    CHECK(grid.to_xml().find("unit") == std::string::npos);
    CHECK_THROWS_AS(pic.set_tabular(Text()), InvalidArgument);
    pic.set_src("assets/my chart%20X.png");
    pic.set_caption(" A  B\r");
    saved = pic.to_xml();
    CHECK(saved.find("assets/my%20chart%20X.png") != std::string::npos);
    CHECK(saved.find("<caption><content> A  B&#13;</content></caption>") != std::string::npos);
    CHECK_THROWS_AS(pic.set_src("https://[broken/path"), InvalidArgument);
    CHECK(pic.to_xml() == saved);
    Text text("\tx\r\n");
    CHECK(text.to_xml() == "<text><content>\tx&#13;\n</content></text>");
    text.set_text("plain");
    CHECK_THROWS_AS(text.set_text("\x01"), InvalidArgument);
    CHECK(text.to_xml() == "<text>plain</text>");
  }
}
int main()
{
  return test_support::run({ { "sections", sections },
                             { "threads", thread_inventory },
                             { "structural edits", thread_edits },
                             { "generic", generic_nodes },
                             { "edits", paths },
                             { "replacement", replacement },
                             { "setters", document_setters },
                             { "typed", typed } });
}
