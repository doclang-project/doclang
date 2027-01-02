//! Each row drives a fresh public-API operation. Unknown cases fail the run.
use doclang::*;
use serde_json::{json, Value};
use std::path::Path;

#[test]
fn encoded_xml() -> Result<()> {
    let bytes = include_bytes!("../../../tests/conformance/utf16.dclg");
    let mut doc = DoclangDocument::new()?;
    doc.read_xml_bytes(bytes)?;
    assert!(doc.xml().is_err());
    let mut archive = DoclangXDocument::from_document(&doc)?;
    let output = archive.write_bytes(WriteOptions::default())?;
    archive.read_bytes(output.as_bytes(), None)?;
    assert_eq!(archive.document().xml_buffer()?.as_bytes(), bytes);
    assert_eq!(
        archive.document().at("/doclang[1]/heading[1]", "text")?,
        "Café\r"
    );
    Ok(())
}

#[test]
fn shared_tables() -> Result<()> {
    let mut doc = DoclangXDocument::new()?;
    doc.read_xml(include_str!("../../../tests/conformance/tables.dclg"))?;
    let index = doc.document().document_index()?;
    let grid = index.combined_table_at("/doclang[1]/table[1]")?;
    let info = grid.info()?;
    assert_eq!((info.rows, info.columns, info.count), (6, 3, 18));
    assert!(info.complete && info.combined && grid.diagnostics()?.is_empty());
    assert_eq!(grid.fragments()?.len(), 2);
    assert_eq!(grid.position_at(2, 2)?.token, "xcel");
    assert_eq!(grid.cell_at(2, 2)?, grid.cell_at(1, 1)?);
    assert_eq!(
        grid.cell_at(2, 2)?.element.head.description.as_deref(),
        Some("Both quarters")
    );
    let candidates = grid.headers_at(2, 2)?;
    assert_eq!(candidates.len(), 5);
    assert_eq!(candidates[4].text, "West");
    for cell in grid.cells()? {
        assert_eq!(
            doc.table_coordinates(&cell.xpath)?,
            Some((cell.local_row, cell.local_column))
        );
    }
    let nested = grid.cell_at(5, 2)?;
    assert_eq!(
        index.table_at(&nested.components[0])?.cell_at(0, 0)?.text,
        "inner"
    );
    assert_eq!(
        index.table_at("/doclang[1]/index[1]")?.cell_at(0, 0)?.text,
        "A"
    );
    assert_eq!(
        index
            .table_at("/doclang[1]/picture[1]/tabular[1]")?
            .cell_at(0, 0)?
            .text,
        "A"
    );
    drop(index);
    drop(doc);
    assert_eq!(grid.cell_at(1, 2)?.text, "12");
    Ok(())
}

#[test]
fn shared_index() -> Result<()> {
    let index = DoclangDocument::from_xml(include_str!("../../../tests/conformance/index.dclg"))?
        .document_index()?;
    let t = index.thread_at("text", 8)?;
    assert_eq!(t.text, "alpha\nbeta");
    assert_eq!(t.fragments[1].page, 2);
    assert_eq!(
        index.headings(HeadingOptions {
            with_tables: true,
            ..Default::default()
        })?[1]
            .label,
        "Results"
    );
    let cell = index.virtual_at("/doclang[1]/surface[1]/table[1]/fcel[1]")?;
    assert_eq!(cell.text, "42");
    assert_eq!(cell.head.description.as_deref(), Some("Sample"));
    assert_eq!(cell.locations[0], -2.0);
    assert_eq!(cell.resolutions[0], 512.0);
    let mut turns = index.iter_elements(ElementFilter {
        kind: "turn",
        page: Some(2),
        ..Default::default()
    })?;
    let turn = turns.next().unwrap()?;
    assert_eq!(turn.text, "Hello");
    assert_eq!(turn.marker, "Narrator");
    assert!(turns.next().is_none());
    Ok(())
}

const ROOT: &str = "/doclang[1]";
const BODY: &str = "<doclang><text>A</text></doclang>";

fn fixture(path: &str) -> Vec<u8> {
    std::fs::read(
        Path::new(env!("CARGO_MANIFEST_DIR"))
            .join("../..")
            .join(path),
    )
    .unwrap()
}
fn number(v: &Value, key: &str) -> usize {
    v[key].as_u64().unwrap().try_into().unwrap()
}
fn string<'a>(v: &'a Value, key: &str) -> &'a str {
    v[key].as_str().unwrap()
}
fn summary(value: &str) -> Result<DoclangDocument> {
    let doc = DoclangDocument::empty()?;
    doc.append_child(ROOT, &Node::text(value)?)?;
    Ok(doc)
}

fn run(fixture_name: &str, op: &str, args: &Value, expected: &Value) -> Result<Value> {
    let mut doc = if fixture_name == "text" {
        DoclangDocument::from_xml(BODY)?
    } else {
        DoclangDocument::empty()?
    };
    let mut dclx = DoclangXDocument::new()?;
    if fixture_name.ends_with(".dclx") {
        let mut limits = ArchiveLimits::native_defaults()?;
        if args.get("max_compression_ratio").is_some() {
            limits.max_compression_ratio = number(args, "max_compression_ratio");
        }
        dclx.read_bytes(&fixture(fixture_name), Some(&limits))?;
    }
    let path = || string(args, "xpath");
    let value = match op {
        "version" => json!(doc.version()?.unwrap().format()?),
        "at" => {
            let result = doc.at(path(), "auto")?;
            if result.is_empty() {
                let error = doc.last_error()?;
                assert!(error.contains(expected.as_str().unwrap()));
                return Ok(expected.clone());
            }
            json!(result)
        }
        "read_xml" => {
            let e = doc.read_xml(string(args, "xml")).unwrap_err();
            assert_eq!(e.kind(), ErrorKind::InvalidXml);
            assert!(doc
                .last_error()?
                .starts_with(string(expected, "diagnostic")));
            json!({"valid":doc.valid()?,"xml":doc.xml()?,"diagnostic":expected["diagnostic"]})
        }
        "iter_nodes" => {
            if let Some(xml) = args["xml"].as_str() {
                doc.read_xml(xml)?
            }
            let nodes = doc.nodes(
                args["xpath"].as_str(),
                args["limit"].as_u64().unwrap_or(1000) as usize,
                args["max_text_chars"].as_u64().unwrap_or(65536) as usize,
            )?;
            json!({"text":nodes[0].text,"truncated":nodes[0].truncated})
        }
        "append_then_modify_input" => {
            let node = Node::text(string(args, "text"))?;
            let dst = doc.append_child(ROOT, &node)?;
            node.append_text(string(args, "suffix"))?;
            json!({"path":dst,"text":doc.at(&dst,"text")?})
        }
        "drop_parent_then_next" => {
            let mut cursor = doc.children()?;
            drop(doc);
            json!(cursor.next().unwrap()?.text)
        }
        "append_then_next" => {
            let mut cursor = doc.children()?;
            doc.append_child(ROOT, &Node::text(string(args, "text"))?)?;
            cursor.next().unwrap()?;
            panic!("expected stale cursor")
        }
        "advance_after_exhaustion" => {
            let mut cursor = doc.children()?;
            assert_eq!(cursor.next().unwrap()?.text, "A");
            assert!(cursor.next().is_none());
            assert!(cursor.next().is_none());
            Value::Null
        }
        "erase_root_then_next" => {
            let before = doc.xml()?;
            let mut cursor = doc.children()?;
            let err = doc.erase(path()).unwrap_err();
            assert_eq!(err.kind(), ErrorKind::InvalidArgument);
            json!({"unchanged":doc.xml()?==before,"next":cursor.next().unwrap()?.text})
        }
        "delete_item" => {
            let list = Node::list("unordered")?;
            for item in args["items"].as_array().unwrap() {
                list.list_append_item_text(item.as_str().unwrap())?
            }
            let before = list.to_xml()?;
            let err = list.list_delete_item(number(args, "index")).unwrap_err();
            assert_eq!(err.kind(), ErrorKind::OutOfRange);
            json!({"unchanged":before==list.to_xml()?})
        }
        "insert_then_delete_row_and_column" => {
            let t = Node::table(number(args, "rows"), number(args, "columns"))?;
            let i = number(args, "index");
            t.table_insert_row(i)?;
            t.table_insert_column(i)?;
            t.table_delete_row(i)?;
            t.table_delete_column(i)?;
            json!({"rows":t.table_row_count()?,"columns":t.table_column_count()?})
        }
        "from_xml" => json!(Node::from_xml(string(args, "fragment"))?.to_xml()?),
        "validate" => {
            let opts = ValidationOptions {
                xsd_only: args["xsd_only"] == true,
                schematron_only: args["schematron_only"] == true,
                ..Default::default()
            };
            if fixture_name.starts_with("tests/") {
                doc.read_xml(std::str::from_utf8(&fixture(fixture_name)).unwrap())?
            }
            let report = doc.validate(opts)?;
            if report.ok {
                json!({"scope":report.scope,"ok":true,"first_error":report.first_error})
            } else {
                json!({"scope":report.scope,"ok":false,"first_xsd_line":report.xsd_errors[0].line})
            }
        }
        "validate_xml" => {
            let r = validate_xml(
                string(args, "xml").as_bytes(),
                ValidationOptions {
                    schematron_only: args["schematron_only"] == true,
                    ..Default::default()
                },
            )?;
            json!({"ok":r.ok,"xsd_count":r.xsd_errors.len()})
        }
        "validate_local" => {
            let r = Node::field_item()?.validate_local()?;
            json!({"scope":r.scope,"ok":r.ok})
        }
        "validate_in" => {
            let before = doc.xml()?;
            let r = Node::field_item()?.validate_in(&doc, Insertion::AppendChild, path())?;
            json!({"scope":r.scope,"ok":r.ok,"unchanged":doc.xml()?==before})
        }
        "version_compare" => {
            let a = string(args, "left").parse::<Version>()?;
            let b = string(args, "right").parse::<Version>()?;
            json!(a.cmp(&b) as i8)
        }
        "version_parse" => json!(string(args, "text").parse::<Version>()?.format()?),
        "xml_name" => {
            let name = string(args, "attribute").trim_end_matches('_');
            let id = Vocabulary::Attribute.lookup(name)?.unwrap();
            json!(Vocabulary::Attribute.name(id)?)
        }
        "source_roundtrip" => {
            let mut original = DoclangXDocument::from_document(&doc)?;
            let data = string(args, "hex")
                .as_bytes()
                .chunks_exact(2)
                .map(|v| u8::from_str_radix(std::str::from_utf8(v).unwrap(), 16).unwrap())
                .collect::<Vec<_>>();
            original.set_source(&data, string(args, "mime"))?;
            dclx.read_bytes(
                original.write_bytes(WriteOptions::default())?.as_bytes(),
                None,
            )?;
            let source = dclx.source()?.unwrap();
            let encoded = source
                .data
                .as_bytes()
                .iter()
                .map(|v| format!("{v:02x}"))
                .collect::<Vec<_>>()
                .join("");
            json!({"hex":encoded,"mime":source.mimetype})
        }
        "hash" => json!(DoclangXDocument::hash(string(args, "text"))?),
        "wrap_then_edit_original" => {
            let copy = DoclangXDocument::from_document(&doc)?;
            doc.append_child(ROOT, &Node::text(string(args, "text"))?)?;
            json!(copy.document().children()?.count())
        }
        "read_bytes" => {
            let data = dclx.part(string(expected, "part"))?.unwrap();
            json!({"part":expected["part"],"size":data.as_bytes().len()})
        }
        "validate_dclx" => {
            let errors = dclx.validate_dclx()?;
            let issue = errors
                .iter()
                .find(|e| e.code == expected["issue"])
                .unwrap_or_else(|| panic!("missing required issue: {errors:?}"));
            json!({"ok": errors.is_empty(), "issue": issue.code})
        }
        "replace_copy" => {
            let mut original = summary(string(args, "text"))?;
            dclx.set_role(Role::Summary, &original)?;
            original.read_xml(&summary(string(args, "replacement"))?.xml()?)?;
            let copy = dclx.get_role(Role::Summary)?.unwrap();
            dclx.clear_role(Role::Summary)?;
            json!(copy.at("/doclang[1]/text[1]", "text")?)
        }
        "edit_then_write" => {
            let mut p = DoclangXDocument::from_xml(BODY)?;
            p.set_role(Role::Summary, &summary("Summary")?)?;
            p.document().append_child(ROOT, &Node::text("edit")?)?;
            p.write_bytes(WriteOptions {
                allow_stale_annotations: args["allow_stale_annotations"] == true,
                ..Default::default()
            })?;
            panic!("expected stale sidecar")
        }
        "table_coordinates" => json!(dclx.table_coordinates(path())?),
        "query_properties" => {
            let records = dclx.query_properties(&PropertyFilter {
                type_: args["type"].as_str().unwrap_or_default(),
                label: args["label"].as_str().unwrap_or_default(),
                xpath: args["xpath"].as_str().unwrap_or_default(),
                min_conf: args["min_conf"].as_f64().unwrap_or_default() as f32,
            })?;
            Value::Array(
                records
                    .into_iter()
                    .map(|r| {
                        json!({
                        "type":r.type_,
                        "xpath":r.xpath,
                        "label":r.label,
                        "confidence":f64::from(r.confidence),
                        })
                    })
                    .collect(),
            )
        }
        "query_instances" => {
            let records = dclx.query_instances(&InstanceFilter {
                type_: args["type"].as_str().unwrap_or_default(),
                subtype: args["subtype"].as_str().unwrap_or_default(),
                name: args["name"].as_str().unwrap_or_default(),
                name_contains: args["name_contains"].as_str().unwrap_or_default(),
                xpath: args["xpath"].as_str().unwrap_or_default(),
                min_conf: args["min_conf"].as_f64().unwrap_or_default() as f32,
                entity_hash: args["entity_hash"].as_u64().unwrap_or_default(),
            })?;
            Value::Array(
                records
                    .into_iter()
                    .map(|r| {
                        json!({
                        "type":r.type_,
                        "subtype":r.subtype,
                        "xpath":r.xpath,
                        "conf":f64::from(r.conf),
                        "ehash":r.ehash,
                        "ihash":r.ihash,
                        "char_i":r.char_i,
                        "char_j":r.char_j,
                        "name":r.name,
                        "original":r.original,
                        })
                    })
                    .collect(),
            )
        }
        "query_entities" => {
            let records = dclx.query_entities(&EntityFilter {
                type_: args["type"].as_str().unwrap_or_default(),
                subtype: args["subtype"].as_str().unwrap_or_default(),
                name: args["name"].as_str().unwrap_or_default(),
                name_contains: args["name_contains"].as_str().unwrap_or_default(),
                min_count: args["min_count"].as_u64().unwrap_or_default() as usize,
            })?;
            Value::Array(
                records
                    .into_iter()
                    .map(|r| {
                        json!({
                        "type":r.type_,
                        "subtype":r.subtype,
                        "name":r.name,
                        "ehash":r.ehash,
                        "count":r.count,
                        })
                    })
                    .collect(),
            )
        }
        "query_relations" => {
            let records = dclx.query_relations(&RelationFilter {
                name: args["name"].as_str().unwrap_or_default(),
                name_contains: args["name_contains"].as_str().unwrap_or_default(),
                min_conf: args["min_conf"].as_f64().unwrap_or_default() as f32,
                hash_i: args["hash_i"].as_u64().unwrap_or_default(),
                hash_j: args["hash_j"].as_u64().unwrap_or_default(),
            })?;
            Value::Array(
                records
                    .into_iter()
                    .map(|r| {
                        json!({
                        "name":r.name,
                        "conf":f64::from(r.conf),
                        "hash_i":r.hash_i,
                        "hash_j":r.hash_j,
                        })
                    })
                    .collect(),
            )
        }

        _ => panic!("unsupported operation {op}"),
    };
    Ok(value)
}

fn diagnostic(error: &Error, expected: &Value) {
    let needle = expected.as_str().unwrap();
    assert!(
        error
            .message
            .to_lowercase()
            .contains(&needle.to_lowercase()),
        "{error:?} missing {needle}"
    );
}

#[test]
fn shared_cases() {
    let mut ids = std::collections::BTreeSet::new();
    for row in include_str!("../../../tests/conformance/cases.tsv")
        .lines()
        .skip(1)
    {
        let [id, fixture, op, args, status, expected] =
            row.split('\t').collect::<Vec<_>>().try_into().unwrap();
        assert!(ids.insert(id), "duplicate fixture ID: {id}");
        let args: Value = serde_json::from_str(args).unwrap();
        let expected: Value = serde_json::from_str(expected).unwrap();
        let actual = run(fixture, op, &args, &expected);
        match status {
            "ok" | "diagnostic" | "rejected" => assert_eq!(
                actual.unwrap_or_else(|e| panic!("{id}: {e:?}")),
                expected,
                "{id}"
            ),
            "invalid_argument" | "out_of_range" if expected.is_object() => {
                assert_eq!(actual.unwrap(), expected, "{id}")
            }
            _ => {
                let expected_status = match status {
                    "invalid_argument" => ErrorKind::InvalidArgument,
                    "invalid_dclx_document" => ErrorKind::InvalidDclxDocument,
                    "stale" => ErrorKind::StaleCursor,
                    "stale_dclx_document" => ErrorKind::StaleDclxDocument,
                    _ => panic!("unhandled outcome {status} in {id}"),
                };
                let err = actual.expect_err(id);
                assert_eq!(err.kind(), expected_status, "{id}: {err}");
                diagnostic(&err, &expected);
            }
        }
    }
    assert_eq!(ids.len(), 43);
}

#[test]
fn schema_element_codes_are_append_only() -> Result<()> {
    for (name, id) in [("xref", 68), ("redaction", 69), ("surface", 70)] {
        assert_eq!(Vocabulary::Element.lookup(name)?, Some(id));
        assert_eq!(Vocabulary::Element.name(id)?, name);
    }
    Ok(())
}

#[test]
fn shared_rules() -> Result<()> {
    let mut n = 0;
    for row in include_str!("../../../tests/conformance/validation.tsv")
        .lines()
        .skip(1)
    {
        let [assertion, valid, invalid] = row.split('\t').collect::<Vec<_>>().try_into().unwrap();
        for (body, expected) in [(valid, false), (invalid, true)] {
            let xml = format!(r#"<doclang xmlns="https://www.doclang.ai/ns/v0">{body}</doclang>"#);
            let report = validate_xml(
                xml.as_bytes(),
                ValidationOptions {
                    schematron_only: true,
                    ..Default::default()
                },
            )?;
            assert_eq!(
                report
                    .schematron_errors
                    .iter()
                    .any(|i| i.assertion == assertion),
                expected,
                "{assertion}"
            );
        }
        n += 1;
    }
    assert_eq!(n, 30);
    Ok(())
}

#[test]
fn quad_geometry() -> Result<()> {
    let archive = DoclangXDocument::from_xml(include_str!("../../../tests/conformance/quad.dclg"))?;
    let doc = archive.document();
    let text = "/doclang[1]/text[1]";
    let path = "/doclang[1]/text[2]";
    let rotated = Quad([[42, 10], [50, 18], [32, 36], [24, 28]]);
    assert_eq!(doc.quad(text)?, Some(rotated));
    assert_eq!(doc.quad(path)?, None);
    let rev = doc.revision()?;
    doc.set_quad(path, None, None)?;
    doc.set_quad(text, Some(rotated), None)?;
    let mixed = Quad([[100, 10], [80, 10], [80, 80], [10, 80]]);
    let scales = Quad([[1000, 100], [100, 100], [100, 100], [100, 100]]);
    assert_eq!(
        doc.set_quad(path, Some(mixed), None).unwrap_err().kind(),
        ErrorKind::InvalidArgument
    );
    assert_eq!(doc.revision()?, rev);
    doc.set_quad(path, Some(mixed), Some(scales))?;
    assert_eq!(doc.quad(path)?, Some(mixed));
    assert_eq!(
        doc.bounding_box(path)?,
        Some(BoundingBox([10., 10., 80., 80.]))
    );
    let copy = DoclangDocument::from_xml(&doc.xml()?)?;
    copy.set_quad(path, Some(mixed), None)?;
    assert_eq!(copy.quad(path)?, Some(mixed));
    copy.set_quad(path, None, None)?;
    assert_eq!(copy.quad(path)?, None);
    assert_eq!(copy.bounding_box(path)?, None);
    assert_eq!(copy.at(path, "text")?, "Box");
    Ok(())
}

#[test]
fn nested_headings() -> Result<()> {
    let mut doc =
        DoclangXDocument::from_xml(include_str!("../../../tests/conformance/outline.dclg"))?;
    let index = doc.document().document_index()?;
    let body = doc.document().headings(Default::default())?;
    assert_eq!(body, index.headings(Default::default())?);
    assert_eq!(body.len(), 4);
    assert_eq!(body[1].label, "B");
    assert_eq!(body[1].parent_xpath, body[0].xpath);
    let options = HeadingOptions {
        with_nested: true,
        ..Default::default()
    };
    let all = index.headings(options)?;
    assert_eq!(all, doc.document().headings(options)?);
    assert_eq!(all.len(), 8);
    assert_eq!((all[1].level, all[1].depth), (1, 2));
    assert_eq!(all[5], body[1]);
    assert!(doc.create_toc(TocOptions {
        with_nested: true,
        ..Default::default()
    })?);
    let toc = doc
        .get_role(Role::TableOfContents)?
        .unwrap()
        .headings(Default::default())?;
    assert_eq!(toc.len(), 8);
    assert_eq!(toc[5].parent_xpath, toc[0].xpath);
    Ok(())
}

#[test]
fn structured_item_readings() -> Result<()> {
    let index =
        DoclangDocument::from_xml(include_str!("../../../tests/conformance/structured.dclg"))?
            .document_index()?;
    assert_eq!(index.item_text("/doclang[1]/table[1]/fcel[1]")?, "[Map]");
    assert_eq!(index.item_text("/doclang[1]/table[1]/fcel[2]")?, "[Map]");
    assert_eq!(index.virtual_at("/doclang[1]/table[1]/fcel[2]")?.text, "");
    assert_eq!(index.at("/doclang[1]/table[1]/text[5]")?.text, "Map");
    assert_eq!(index.item_text("/doclang[1]/table[1]/fcel[4]")?, "A B");
    assert_eq!(
        index.item_text("/doclang[1]/list[1]/ldiv[1]")?,
        "FirstSecond"
    );
    assert_eq!(index.item_text("/doclang[1]/track[1]/bdiv[1]")?, "OneTwo");
    assert_eq!(
        index.item_text("/doclang[1]/track[1]/voice[1]")?,
        "ThreeFour"
    );
    Ok(())
}

#[test]
fn complete_item_readings() -> Result<()> {
    let index = DoclangDocument::from_xml(include_str!("../../../tests/conformance/items.dclg"))?
        .document_index()?;
    let item = "/doclang[1]/list[1]/ldiv[1]";
    assert_eq!(index.item_text(item)?, "See x2 now");
    assert_eq!(index.virtual_at(item)?.text, "See now");
    assert_eq!(index.at("/doclang[1]/list[1]/formula[1]")?.text, "x2");
    assert_eq!(index.item_text("/doclang[1]/list[1]/ldiv[2]")?, "A+B");
    assert_eq!(index.item_text("/doclang[1]/table[1]/fcel[1]")?, "ABC");
    assert_eq!(
        index.item_text("/doclang[1]/track[1]/voice[1]")?,
        "Try y next"
    );
    assert_eq!(
        index.item_text("/doclang[1]/list[1]").unwrap_err().kind(),
        ErrorKind::OutOfRange
    );
    Ok(())
}

#[test]
fn virtual_readings() -> Result<()> {
    let mut count = 0;
    for row in include_str!("../../../tests/conformance/virtual.tsv")
        .lines()
        .skip(1)
    {
        let [host, body, first, second] = row.split('\t').collect::<Vec<_>>().try_into().unwrap();
        let mut value = format!("<{host}>{body}</{host}>");
        let mut parent = "/doclang[1]";
        if host == "tabular" {
            value = format!(r#"<picture class="chart">{value}</picture>"#);
            parent = "/doclang[1]/picture[1]";
        }
        let doc = DoclangDocument::from_xml(&format!("<doclang>{value}</doclang>"))?;
        assert_eq!(
            doc.at(&format!("{parent}/{host}[1]"), "text")?,
            format!("{first}\n{second}")
        );
        count += 1;
    }
    assert_eq!(count, 5);
    Ok(())
}

#[test]
fn annex_and_readings() -> Result<()> {
    for row in [
        include_str!("../../../tests/conformance/language.tsv"),
        include_str!("../../../tests/conformance/contexts.tsv"),
    ]
    .into_iter()
    .flat_map(|table| table.lines().skip(1))
    {
        let fields: Vec<_> = row.split('\t').collect();
        for (i, body) in fields[1..].iter().enumerate() {
            let xml = format!("<doclang version='0.12'>{body}</doclang>");
            let report = validate_xml(xml.as_bytes(), ValidationOptions::default())?;
            assert!(report.loaded && report.complete);
            assert_eq!(report.ok, i == 0, "{row}");
        }
    }
    let decode = |s: &str| {
        s.replace("\\n", "\n")
            .replace("\\r", "\r")
            .replace("\\t", "\t")
    };
    let path = "/doclang[1]/heading[1]";
    for row in include_str!("../../../tests/conformance/readings.tsv")
        .lines()
        .skip(1)
    {
        let fields: Vec<_> = row.split('\t').map(decode).collect();
        let mut archive = DoclangXDocument::new()?;
        archive.read_xml(&format!(
            "<doclang><heading>{}</heading></doclang>",
            fields[1]
        ))?;
        assert_eq!(archive.document().at(path, "text")?, fields[2]);
        let doc = archive.document();
        let verify = |doc: &DoclangDocument| -> Result<()> {
            let index = doc.document_index()?;
            let current = index.at(path)?;
            assert!(index.info()?.complete && index.diagnostics()?.is_empty());
            assert_eq!(current.text, fields[2]);
            assert!(index.span_matches(path, 0..current.length, &fields[2], false)?);
            assert_eq!(
                doc.headings(HeadingOptions::default())?,
                index.headings(HeadingOptions::default())?
            );
            let mut runs = Vec::new();
            for r in current.runs {
                let tag = if r.xpath == path {
                    "self".to_owned()
                } else {
                    index.at(&r.xpath)?.tag
                };
                runs.push(format!("{tag}:{}-{}", r.start, r.end));
            }
            assert_eq!(runs.join(","), fields[3]);
            Ok(())
        };
        verify(doc)?;
        let old = doc.document_index()?;
        let mut live = doc.iter_elements(ElementFilter::default())?;
        let original = doc.xml()?;
        let revision = doc.revision()?;
        assert_eq!(canonical_path("/d:doclang/d:heading[1]")?, path);
        assert_eq!(doc.heading_level(path)?, 1);
        assert!(!doc.element_head(path)?.has_level);
        let edits = [
            Edit::HeadingLevel(path, 3),
            Edit::Label(path, Some("custom")),
        ];
        let report = doc.apply_edits(
            &edits,
            EditOptions {
                expected_revision: Some(revision),
                keep_inverse: true,
                ..Default::default()
            },
        )?;
        assert!(report.has_inverse);
        verify(doc)?;
        assert_eq!(
            live.next().unwrap().unwrap_err().kind(),
            ErrorKind::StaleCursor
        );
        let mut cursor = old.iter_elements(ElementFilter {
            limit: Some(1),
            ..Default::default()
        })?;
        drop(old);
        assert_eq!(cursor.next().unwrap()?.tag, "doclang");
        assert!(cursor.next().is_none() && cursor.status()?.traversal_truncated);
        cursor.resume(1)?;
        assert_eq!(cursor.next().unwrap()?.text, fields[2]);
        assert_eq!(report.changes.len(), 2);
        assert_eq!(report.changes[0].property, EditProperty::HeadingLevel);
        assert_eq!(report.changes[0].before, None);
        assert_eq!(doc.label(path)?, "custom");
        assert!(doc.has_label(path)?);
        assert_eq!(doc.at(path, "text")?, fields[2]);
        assert!(doc
            .apply_edits(&edits, EditOptions::default())?
            .changes
            .is_empty());
        doc.undo(&report)?;
        verify(doc)?;
        assert!(doc.undo(&report).is_err());
        assert!(doc
            .apply_edits(&[edits[1], edits[1]], EditOptions::default())
            .is_err());
        assert_eq!(doc.xml()?, original);
        assert_eq!(doc.revision()?, revision + 2);
        doc.set_label(path, Some(""))?;
        verify(doc)?;
        assert_eq!(doc.at(path, "text")?, fields[2]);
        doc.set_label(path, None)?;
        verify(doc)?;
        assert_eq!(doc.at(path, "text")?, fields[2]);
        archive.document().set_heading_level(path, 3)?;
        assert!(archive.create_toc(TocOptions::default())?);
        for _ in 0..2 {
            let buf = archive.write_bytes(WriteOptions::default())?;
            archive.read_bytes(buf.as_bytes(), None)?;
            verify(archive.document())?;
            assert_eq!(archive.document().at(path, "text")?, fields[2]);
            assert_eq!(
                archive
                    .get_role(Role::TableOfContents)?
                    .unwrap()
                    .at(path, "text")?,
                fields[2]
            );
        }
    }
    let doc = DoclangDocument::empty_version("0.8".parse()?)?;
    let report = doc.validate(ValidationOptions {
        spec_version: Some("0.12".parse()?),
        ..Default::default()
    })?;
    assert_eq!(report.declared_version.as_deref(), Some("0.8"));
    assert_eq!(report.issues[0].code, "version.override");
    Ok(())
}
