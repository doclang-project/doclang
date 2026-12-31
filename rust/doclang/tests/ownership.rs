use doclang::*;

const ROOT: &str = "/doclang[1]";

#[test]
fn producer_spellings() -> Result<()> {
    let text = Node::text("\tx\r\n")?;
    assert_eq!(text.to_xml()?, "<text><content>\tx&#13;\n</content></text>");
    text.set_text("plain")?;
    assert!(text.set_text("\x01").is_err());
    assert_eq!(text.to_xml()?, "<text>plain</text>");
    let pic = Node::picture("assets/my chart%20X.png")?;
    pic.picture_set_caption(" A  B\r")?;
    assert!(pic.picture_set_src("https://[broken/path").is_err());
    assert_eq!(
        pic.to_xml()?,
        "<picture><caption><content> A  B&#13;</content></caption><src uri=\"assets/my%20chart%20X.png\"/></picture>"
    );
    Ok(())
}

#[test]
fn create_toc_preserves_existing_entries_until_forced() -> Result<()> {
    let mut doc = DoclangXDocument::from_xml(
        "<doclang><heading>A</heading><table><caption>B</caption><fcel/>1<nl/></table></doclang>",
    )?;
    assert!(doc.create_toc(TocOptions::default())?);
    let toc = doc.get_role(Role::TableOfContents)?.unwrap();
    assert_eq!(toc.at("/doclang[1]/heading[1]", "text")?, "A");
    assert_eq!(toc.children()?.count(), 1);
    let mut options = TocOptions {
        with_tables: true,
        ..Default::default()
    };
    assert!(!doc.create_toc(options)?);
    options.force = true;
    assert!(doc.create_toc(options)?);
    let mut copy = DoclangXDocument::new()?;
    copy.read_bytes(doc.write_bytes(Default::default())?.as_bytes(), None)?;
    let toc = copy.get_role(Role::TableOfContents)?.unwrap();
    assert_eq!(toc.at("/doclang[1]/heading[2]", "text")?, "B");
    Ok(())
}

#[test]
fn replace_uses_detached_nodes_and_invalidates_the_dclx_toc() -> Result<()> {
    let mut doc = DoclangXDocument::from_document(&DoclangDocument::empty()?)?;
    let path = doc
        .document()
        .append_child(ROOT, &Node::heading("Title", 1)?)?;
    doc.create_toc(Default::default())?;
    let heading = doc.document().node_at(&path)?;
    heading.set_attribute("level", "2")?;
    heading.set_text("Overview & details")?;
    assert!(
        heading
            .validate_in(doc.document(), Insertion::Replace, &path)?
            .ok
    );
    assert!(doc.document().replace(ROOT, &heading).is_err());
    assert_eq!(doc.document().at(&path, "text")?, "Title");
    assert!(!doc.sidecars_stale()?);
    assert_eq!(doc.document().replace(&path, &heading)?, path);
    heading.set_text("Detached")?;
    assert_eq!(doc.document().at(&path, "text")?, "Overview & details");
    assert!(doc.sidecars_stale()?);
    assert!(doc.write_bytes(Default::default()).is_err());
    assert!(doc.create_toc(TocOptions {
        force: true,
        ..Default::default()
    })?);
    assert!(!doc.sidecars_stale()?);
    let toc = doc.get_role(Role::TableOfContents)?.unwrap();
    assert_eq!(toc.at(&path, "text")?, "Overview & details");
    assert!(toc.xml()?.contains("level=\"2\""));
    drop(doc);
    assert!(heading.to_xml()?.contains("Detached"));
    Ok(())
}

#[test]
fn document_setters_preserve_content_and_review_state() -> Result<()> {
    let mut archive = DoclangXDocument::from_document(&DoclangDocument::empty()?)?;
    let doc = archive.document().clone();
    let h = doc.append_child(ROOT, &Node::heading("Intro", 1)?)?;
    let p = doc.append_child(ROOT, &Node::picture("sales.svg")?)?;
    archive.create_toc(Default::default())?;
    assert!(doc.set_heading_level(&p, 2).is_err());
    assert!(!archive.sidecars_stale()?);
    doc.set_heading_level(&h, 3)?;
    assert!(archive.sidecars_stale()?);
    doc.set_description(&p, Some("Sales & costs"))?;
    doc.set_picture_classification(&p, "chart", Some("bar_chart"))?;
    let table = Node::table(1, 1)?;
    table.table_set_cell(0, 0, &Node::text("42")?)?;
    doc.set_picture_tabular(&p, Some(&table))?;
    drop(table);
    assert!(doc.xml()?.contains("42"));
    assert!(doc
        .set_picture_classification(&p, "undefined", None)
        .is_err());
    assert!(doc.validate(Default::default())?.ok);
    doc.set_picture_tabular(&p, None)?;
    doc.set_picture_classification(&p, "undefined", Some(""))?;
    doc.set_description(&p, None)?;
    let xml = doc.xml()?;
    assert!(xml.contains("level=\"3\"") && xml.contains("sales.svg"));
    assert!(!xml.contains("<description") && !xml.contains("<tabular") && !xml.contains("<label"));
    Ok(())
}

#[test]
fn aliases_retain_the_engine_and_snapshots_own_their_data() -> Result<()> {
    let doc = DoclangDocument::empty()?;
    let alias = doc.clone();
    let before = doc.xml_buffer()?;
    let original = Node::text("café")?;
    let copy = original.clone();
    drop(original);
    let path = alias.append_child(ROOT, &copy)?;
    let mut items = doc.items(None)?;
    let saved = items.next().unwrap()?;
    drop(doc);
    alias.append_child(ROOT, &Node::text("after")?)?;
    let stale = items.next().unwrap().unwrap_err();
    assert!(items.next().is_none());
    assert_eq!(stale.kind(), ErrorKind::StaleCursor);
    assert_eq!(alias.at(&path, "text")?, "café");
    drop(alias);
    assert_eq!(saved.text, "café");
    assert!(!stale.message.is_empty());
    assert!(!before.as_str()?.contains("café"));
    Ok(())
}

#[test]
fn archive_diagnostics_outlive_document() -> Result<()> {
    let doc =
        DoclangXDocument::from_xml(include_str!("../../../tests/conformance/diagnostics.dclg"))?;
    let report = doc.validate_archive(Default::default())?;
    drop(doc);
    assert!(!report.ok && report.loaded && report.complete);
    assert_eq!(report.scope, "archive");
    assert_eq!(report.xsd_errors.len(), 2);
    assert_eq!(report.issues.len(), 4);
    assert!(report
        .issues
        .iter()
        .all(|i| i.part == "document.xml" && i.spec_version == "0.12" && i.severity == "error"));
    let media: Vec<_> = report
        .issues
        .iter()
        .filter(|i| i.phase == "archive")
        .map(|i| (i.code.as_str(), i.xpath.as_str()))
        .collect();
    assert_eq!(
        media,
        [
            ("missing_source_part", "/doclang[1]/picture[1]/src[1]"),
            ("invalid_source_uri", "/doclang[1]/picture[2]/src[1]")
        ]
    );
    Ok(())
}

#[test]
fn original_part_outlives_archive() -> Result<()> {
    let mut doc = DoclangXDocument::new()?;
    doc.read_bytes(
        include_bytes!("../../../tests/conformance/original.dclx"),
        None,
    )?;
    let saved = doc.write_updated_bytes(doclang::UpdateOptions {
        verify: true,
        ..Default::default()
    })?;
    assert_eq!(
        saved.as_bytes(),
        include_bytes!("../../../tests/conformance/original.dclx")
    );
    doc.read_bytes(saved.as_bytes(), None)?;
    let info = doc.source_info()?.unwrap();
    assert_eq!(
        doc.resolve_src("assets/paper%201.pdf")?.unwrap(),
        info.part_path
    );
    assert_eq!(
        doc.part_info("other.abc")?.unwrap().mimetype,
        "application/vnd.my-extension"
    );
    doc.clear_source()?;
    assert!(doc.source_info()?.is_none());
    assert!(doc.validate_dclx()?.is_empty());
    assert_eq!(doc.dclx_warnings()?.len(), 2);
    doc.bind_source(&info.part_path, None)?;
    assert!(doc.source_info()?.unwrap().name.is_none());
    let bytes = doc.write_bytes(WriteOptions::default())?;
    doc.read_bytes(bytes.as_bytes(), None)?;
    assert_eq!(
        doc.source()?.unwrap().data.as_bytes(),
        b"%PDF-1.7\nA\0\xffB\r\n"
    );
    drop(doc);
    assert_eq!(info.part_path, "assets/paper 1.pdf");
    assert_eq!(info.name.as_deref(), Some("Étude 1.pdf"));
    assert_eq!(info.size, 15);
    assert_eq!(info.compression_method, Some(8));
    Ok(())
}

#[test]
fn absence_binary_and_utf8_are_distinct() -> Result<()> {
    let mut p = DoclangXDocument::from_document(&DoclangDocument::empty()?)?;
    assert!(p.source()?.is_none());
    assert!(p.part("assets/none.bin")?.is_none());
    p.set_source(b"", "application/pdf")?;
    p.set_part("assets/empty.bin", b"", "application/octet-stream")?;
    p.set_part("assets/test.bin", b"A\0\xff", "application/octet-stream")?;
    assert!(p.part_text("assets/test.bin").is_err());
    let binary = p.part("assets/test.bin")?.unwrap();
    assert!(binary.as_str().is_err());
    assert!(p.set_part("assets/a\0b", b"x", "text/plain").is_err());
    let zip = p.write_bytes(WriteOptions::default())?;
    drop(p);
    assert_eq!(binary.as_bytes(), b"A\0\xff");
    let mut loaded = DoclangXDocument::new()?;
    loaded.read_bytes(zip.as_bytes(), None)?;
    assert!(loaded.source()?.unwrap().data.as_bytes().is_empty());
    assert!(loaded
        .part("assets/empty.bin")?
        .unwrap()
        .as_bytes()
        .is_empty());
    assert!(loaded.set_source(b"bad", "invalid").is_err());
    assert!(loaded.source()?.unwrap().data.as_bytes().is_empty());
    loaded.clear_source()?;
    assert!(loaded.source()?.is_none());
    Ok(())
}

#[test]
fn records_survive_failed_filters_and_dclx_edits() -> Result<()> {
    let mut p = DoclangXDocument::new()?;
    let data = include_bytes!("../../../tests/conformance/annotations.dclx");
    p.read_bytes(data, None)?;
    assert!(p.overview()?.has_annotations);
    let entities = p.entities()?;
    assert_eq!(entities.len(), 1);
    let rows = p.instances()?;
    let hash = rows[0].ehash;
    assert_eq!(entities[0].ehash, hash);
    assert_eq!(rows[0].ihash, u64::MAX);
    assert_eq!(
        rows,
        p.query_instances(&InstanceFilter {
            entity_hash: hash,
            ..Default::default()
        })?
    );
    assert!(p
        .query_entities(&EntityFilter {
            name: "a\0b",
            ..Default::default()
        })
        .is_err());
    assert_eq!(p.relations()?.len(), 1);
    assert_eq!(p.properties()?.len(), 2);
    let alias = p.document().clone();
    alias.append_child(ROOT, &Node::text("later")?)?;
    assert!(p.annotations_stale()?);
    assert!(p.write_bytes(WriteOptions::default()).is_err());
    let data = p.write_bytes(WriteOptions {
        allow_stale_annotations: true,
        ..Default::default()
    })?;
    drop(p);
    drop(alias);
    let mut restored = DoclangXDocument::new()?;
    restored.read_bytes(data.as_bytes(), None)?;
    assert_eq!(rows, restored.instances()?);
    Ok(())
}

#[test]
fn reports_and_diagnostics_survive_errors() -> Result<()> {
    let mut doc = DoclangDocument::new()?;
    assert_eq!(doc.version()?, None);
    for _ in 0..12 {
        let error = doc.read_xml("<doclang>").unwrap_err();
        doc.read_xml("<doclang><text>ok</text></doclang>")?;
        assert!(!error.message.is_empty());
        assert!(doc.last_error()?.is_empty());
        let report = doc.validate(ValidationOptions {
            allow_empty_namespace: true,
            ..Default::default()
        })?;
        assert!(report.ok);
        assert_eq!(doc.at("/doclang[1]/text[1]", "text")?, "ok");
    }
    assert!(!validate_xml(b"<doclang>\xff</doclang>", ValidationOptions::default())?.ok);
    Ok(())
}

#[test]
fn annotation_edits_are_owned_and_persisted() -> Result<()> {
    let mut dclx = DoclangXDocument::new()?;
    dclx.read_bytes(
        include_bytes!("../../../tests/conformance/annotations.dclx"),
        None,
    )?;
    let mut hits = dclx.instances()?;
    dclx.set_instances(&hits)?;
    let mut invalid = hits[0].clone();
    invalid.xpath = "text[1]".into();
    assert_eq!(
        dclx.update_instance(0, &invalid).unwrap_err().kind(),
        ErrorKind::InvalidArgument
    );
    assert_eq!(dclx.instances()?, hits);
    hits[0].original = "Fe,Se".into();
    dclx.update_instance(0, &hits[0])?;
    let mut links = dclx.relations()?;
    dclx.append_relation(&links[0])?;
    links[0].hash_j = u64::MAX - 1;
    dclx.update_relation(1, &links[0])?;
    dclx.delete_relation(0)?;
    assert_eq!(
        dclx.delete_relation(1).unwrap_err().kind(),
        ErrorKind::OutOfRange
    );
    dclx.set_properties(&[])?;
    dclx.delete_entity(0)?;
    let bytes = dclx.write_bytes(WriteOptions::default())?;
    let mut copy = DoclangXDocument::new()?;
    copy.read_bytes(bytes.as_bytes(), None)?;
    assert_eq!(copy.instances()?, hits);
    assert_eq!(copy.relations()?, links);
    assert!(copy.entities()?.is_empty());
    assert!(copy.properties()?.is_empty());
    Ok(())
}
