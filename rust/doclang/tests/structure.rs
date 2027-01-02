use doclang::*;

fn fixture(name: &str) -> String {
    let body = include_str!("../../../tests/conformance/structure.tsv")
        .lines()
        .skip(1)
        .find_map(|line| {
            let mut fields = line.split('\t');
            if fields.next() == Some(name) {
                fields.next()
            } else {
                None
            }
        })
        .unwrap();
    format!("<doclang version='0.12'>{body}</doclang>")
}
#[test]
fn inventory() -> Result<()> {
    let doc = DoclangDocument::from_xml(&fixture("threads"))?;
    assert_eq!(doc.thread_ids()?, ["8"]);
    let info = doc.thread_info(8)?;
    assert_eq!(info.members.len(), 2);
    assert_eq!(info.incoming, [ThreadTarget::from("/doclang[1]/text[4]")]);
    assert!(doc.thread_info("0").is_err());
    let doc = DoclangXDocument::from_xml(&fixture("virtual"))?;
    assert_eq!(
        doc.document().thread_info(2)?.members,
        [ThreadTarget::item("/doclang[1]/list[1]/ldiv[1]")]
    );
    Ok(())
}

#[test]
fn component_edits() -> Result<()> {
    let xml = fixture("merge");
    let doc = DoclangDocument::from_xml(&xml)?;
    let (a, c) = ("/doclang[1]/text[1]", "/doclang[1]/text[3]");
    let selection = [a.into(), c.into()];
    let opts = StructureOptions {
        keep_inverse: true,
        ..Default::default()
    };
    let conflict = doc.connect(&selection, None, opts)?;
    assert!(!conflict.changed && !conflict.conflict.is_empty());
    assert_eq!(conflict.members()?.len(), 4);
    assert_eq!(conflict.incoming()?.len(), 1);
    let joined = doc.connect(&selection, Some("8"), opts)?;
    assert_eq!(joined.affected_ids, ["8", "12"]);
    assert_eq!(joined.translate(c)?.as_deref(), Some(c));
    assert_eq!(doc.thread_info(8)?.members.len(), 4);
    doc.undo_structure(&joined)?;
    assert_eq!(doc.xml()?, xml);
    assert!(doc.undo_structure(&joined).is_err());
    doc.clear_thread(a, opts)?;
    let join = doc.set_thread_id(a, 35, opts)?;
    assert_eq!(join.inserted_paths()?.len(), 1);
    doc.set_xref(a, 12, opts)?;
    doc.rename_thread(12, 14, opts)?;
    assert_eq!(doc.thread_info(14)?.incoming.len(), 2);
    doc.clear_xref(a, opts)?;
    assert_eq!(doc.delete_thread(35, opts)?.removed_paths()?.len(), 1);
    Ok(())
}

#[test]
fn archive_alias_keeps_reviewed_paths() -> Result<()> {
    let mut archive = DoclangXDocument::from_xml(&fixture("threads"))?;
    let a = "/doclang[1]/text[1]";
    let c = "/doclang[1]/text[3]";
    let original = PropertyRecord {
        type_: "topic".into(),
        xpath: a.into(),
        label: "one".into(),
        confidence: 0.5,
    };
    archive.append_property(&original)?;
    let alias = archive.document().clone();
    let report = alias.connect(
        &[a.into(), c.into()],
        None,
        StructureOptions {
            keep_inverse: true,
            ..Default::default()
        },
    )?;
    assert!(!archive.annotations_stale()?);
    let bytes = archive.write_bytes(Default::default())?;
    let mut copy = DoclangXDocument::new()?;
    copy.read_bytes(bytes.as_bytes(), None)?;
    assert_eq!(copy.properties()?, std::slice::from_ref(&original));
    archive.update_property(0, &original)?;
    assert!(alias.undo_structure(&report).is_err());
    Ok(())
}

#[test]
fn group_continuation() -> Result<()> {
    let doc = DoclangDocument::from_xml(&fixture("pages"))?;
    let result = doc.group_range(
        "/doclang[1]/text[1]",
        "/doclang[1]/text[2]",
        Default::default(),
    )?;
    assert_eq!(result.group_paths.len(), 2);
    assert_eq!(doc.xml()?, fixture("continued"));
    doc.ungroup(&result.group_paths[0], true, Default::default())?;
    assert_eq!(doc.xml()?, fixture("pages"));
    Ok(())
}

#[test]
fn section_outline() -> Result<()> {
    for name in ["flat", "nested"] {
        let doc = DoclangDocument::from_xml(&fixture(name))?;
        let outline = doc.structure()?;
        assert_eq!(outline.section_count, 3);
        assert_eq!(outline.max_depth, 2);
        assert_eq!(outline.is_flat, doc.is_flat()?);
        assert_eq!(outline.is_nested, doc.is_nested()?);
        assert_eq!(outline.is_nested, name == "nested");
        let child = &outline.sections[1];
        assert_eq!(child.parent_xpath, outline.sections[0].xpath);
        assert_eq!(child.explicit_parent_xpath.is_empty(), name == "flat");
        assert!(child.diagnostic.is_empty() && child.implicit_reason.is_empty());
    }
    let doc = DoclangXDocument::from_xml(&fixture("scopes"))?;
    assert_eq!(
        doc.document().structure()?.sections[1].implicit_reason,
        "page"
    );
    Ok(())
}

#[test]
fn normalize_sections() -> Result<()> {
    let doc = DoclangXDocument::from_xml(&fixture("flat"))?;
    let main = doc.document();
    let change = main.set_nested(StructureOptions {
        keep_inverse: true,
        ..Default::default()
    })?;
    assert!(change.changed && main.is_nested()?);
    assert_eq!(main.xml()?, fixture("nested"));
    assert_eq!(
        change.translate("/doclang[1]/heading[2]")?.as_deref(),
        Some("/doclang[1]/heading[1]/heading[1]")
    );
    assert!(!main.set_nested(Default::default())?.changed);
    main.undo_structure(&change)?;
    assert_eq!(main.xml()?, fixture("flat"));
    main.set_nested(Default::default())?;
    assert!(main.set_flat(Default::default())?.changed);
    assert_eq!(main.xml()?, fixture("flat"));
    Ok(())
}
