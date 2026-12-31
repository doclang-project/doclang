//! A separate process keeps libxml2 cold until the readers meet at the barrier.
use doclang::DoclangDocument;
use std::sync::Barrier;
use std::thread;

#[test]
fn concurrent_first_reads_of_independent_documents() {
    let utf16 = include_bytes!("../../../tests/conformance/utf16.dclg");
    let start = Barrier::new(8);
    thread::scope(|scope| {
        for i in 0..8 {
            let start = &start;
            scope.spawn(move || {
                start.wait();
                let mut doc = DoclangDocument::new().unwrap();
                if i % 2 == 0 {
                    doc.read_xml_bytes(utf16).unwrap();
                    assert_eq!(doc.at("/doclang[1]/heading[1]", "text").unwrap(), "Café\r");
                } else {
                    doc.read_xml("<doclang><text>A</text></doclang>").unwrap();
                    assert_eq!(doc.at("/doclang[1]/text[1]", "text").unwrap(), "A");
                }
            });
        }
    });
}
