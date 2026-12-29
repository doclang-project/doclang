use doclang::*;

const ROOT: &str = "/doclang[1]";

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
fn records_survive_failed_filters_and_package_edits() -> Result<()> {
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
    let mut package = DoclangXDocument::new()?;
    package.read_bytes(
        include_bytes!("../../../tests/conformance/annotations.dclx"),
        None,
    )?;
    let mut hits = package.instances()?;
    package.set_instances(&hits)?;
    hits[0].original = "Fe,Se".into();
    package.update_instance(0, &hits[0])?;
    let mut links = package.relations()?;
    package.append_relation(&links[0])?;
    links[0].hash_j = u64::MAX - 1;
    package.update_relation(1, &links[0])?;
    package.delete_relation(0)?;
    assert_eq!(
        package.delete_relation(1).unwrap_err().kind(),
        ErrorKind::OutOfRange
    );
    package.set_properties(&[])?;
    package.delete_entity(0)?;
    let bytes = package.write_bytes(WriteOptions::default())?;
    let mut copy = DoclangXDocument::new()?;
    copy.read_bytes(bytes.as_bytes(), None)?;
    assert_eq!(copy.instances()?, hits);
    assert_eq!(copy.relations()?, links);
    assert!(copy.entities()?.is_empty());
    assert!(copy.properties()?.is_empty());
    Ok(())
}
