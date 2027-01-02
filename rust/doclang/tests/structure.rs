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
