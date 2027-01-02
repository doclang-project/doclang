# Native editing and archive performance

A batch of 1,000 label changes on 20,000 sibling text elements took **34.05 ms** on the first pass and **33.04 ms** on the second. The resolver visited the same **80,001 XML elements once** for 1, 100 and 1,000 targets. A preserving DCLX save with a 250 MB original took **346.85 ms** on the first pass and used **12.6 MiB** peak resident memory for the whole process. It copied the original compressed bytes without expanding them.

These measurements describe the [native core at e092e70](https://github.com/doclang-project/doclang/commit/e092e70bd90970706576a7b20486559709cbea08) on one Apple M3 Max with 64 GiB of RAM, macOS 26.6.2 arm64, Apple Clang 21.0.0, CMake 4.4.3 Release (`-O3 -DNDEBUG`), libxml2 2.9.13, CPython 3.13.18 and zlib 1.2.12. Results depend on hardware, file system, allocator, codecs and cache state. They provide a reference for this workload.

## Reproduce

From the repository root, build the optional [C++ driver](../../tests/cpp/benchmark.cpp) and run the [standard-library harness](../../tests/cpp/benchmark.py) with Python 3.10 or later. Use the [SDK prerequisites](native.md#c20-sdk).

```sh
cmake -S . -B build/measure -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DDOCLANG_BUILD_PYTHON=OFF -DDOCLANG_BUILD_BENCHMARKS=ON
cmake --build build/measure --target doclang_benchmark
python3 tests/cpp/benchmark.py build/measure/doclang_benchmark > results.json
```

Use the executable in `Release/` for multi-configuration generators. Add `--smoke --samples 1` for the short CI check. The full run uses a temporary directory, up to 250 million bytes of seeded source data and two output archives per process. It prints JSON after checking all results. The fixture generator and independent checks run outside the timed process.

The original 12 cases and the two geometry cases each use three fresh processes. **Cold** means the first read in a fresh process. **Warm** means a second pass on the same input in that process, with a new document, index and destination. The OS file cache was left intact, so cold reads can use cached file pages. Results are medians of three samples per column. Wall times use a monotonic clock in milliseconds. Peak RSS is the process high-water mark in MiB, including fixture paths, the document and the full index. The warm peak includes the first pass. Output sizes are bytes.

## DCLG

**Flat** uses 20,000 sibling text elements. **Table** uses 500 rows of 20 cells with one wrapped text element per cell, or 50,502 XML elements including delimiters. Both use single-quoted labels, CRLF, comments and adjacent bold and italic runs. Targets are evenly spaced and include the final element.

| Shape | Edits | Pass | Parse | Resolve | Edit | Serialize | Batch | Validate | Index | Grid | Lookup | Save | Peak MiB | Bytes |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| flat | 1 | cold | 22.38 | 10.01 | 21.85 | 0.030 | 31.89 | 102.49 | 86.85 | – | 0.064 | 2.94 | 147.0 | 1,728,931 |
| flat | 1 | warm | 21.10 | 9.43 | 21.12 | 0.028 | 30.58 | 94.93 | 82.91 | – | 0.067 | 3.22 | 150.7 | 1,728,931 |
| flat | 100 | cold | 22.32 | 11.44 | 21.58 | 0.17 | 33.01 | 102.15 | 86.30 | – | 0.15 | 2.78 | 147.0 | 1,729,030 |
| flat | 100 | warm | 20.63 | 10.75 | 20.93 | 0.080 | 31.90 | 95.27 | 84.26 | – | 0.13 | 2.85 | 150.7 | 1,729,030 |
| flat | 1,000 | cold | 22.31 | 12.46 | 21.37 | 0.18 | 34.05 | 102.85 | 87.72 | – | 0.26 | 3.27 | 147.6 | 1,729,930 |
| flat | 1,000 | warm | 20.69 | 11.71 | 21.37 | 0.062 | 33.04 | 96.80 | 81.04 | – | 0.25 | 2.78 | 151.2 | 1,729,930 |
| table | 1 | cold | 12.60 | 5.94 | 12.15 | 0.014 | 18.04 | 74.80 | 72.48 | 3.20 | 0.062 | 1.16 | 103.6 | 931,446 |
| table | 1 | warm | 11.94 | 5.56 | 11.52 | 0.013 | 17.11 | 68.54 | 67.86 | 3.17 | 0.059 | 1.06 | 104.4 | 931,446 |
| table | 100 | cold | 12.53 | 6.66 | 12.28 | 0.12 | 19.04 | 73.80 | 68.85 | 3.22 | 0.13 | 2.10 | 103.8 | 931,545 |
| table | 100 | warm | 11.46 | 6.28 | 11.71 | 0.047 | 18.03 | 68.60 | 69.69 | 3.30 | 0.13 | 2.17 | 106.7 | 931,545 |
| table | 1,000 | cold | 12.66 | 7.65 | 12.83 | 0.097 | 20.47 | 75.79 | 76.74 | 3.75 | 0.27 | 2.03 | 106.3 | 932,445 |
| table | 1,000 | warm | 11.96 | 7.39 | 12.52 | 0.051 | 20.01 | 71.53 | 75.17 | 3.74 | 0.28 | 2.12 | 109.6 | 932,445 |

## Located text without a document head

The `located` cases add four locations to each sibling text and omit `<head>`. The [reader](../../src/doclang/traversal.h) resolves each axis once per traversal. An explicit coordinate resolution overrides the document default for that axis. An absent default is 512. The [regression test](../../tests/cpp/test_reading.cpp) counts lookups so the check is independent of CPU speed.

The following measurements use the same machine and Release settings with the [coordinate lookup change](https://github.com/doclang-project/doclang/commit/de8d90f0c3ba61de4ba352dae373e5cd93a25868). Each pass edits 100 labels and checks the bounds and resolutions. Both iterator times include consuming the full cursor. The JSON fields `iter_elements` and `iterate_items` are zero for cases that skip those timings.

| Texts | Pass | Index (ms) | Validate (ms) | `iter_elements` (ms) | `iterate_items` (ms) | Peak MiB |
| --- | --- | --- | --- | --- | --- | --- |
| 5,000 | cold | 41.62 | 55.34 | 30.70 | 5.10 | 71.48 |
| 5,000 | warm | 38.82 | 48.77 | 29.68 | 5.02 | 72.09 |
| 10,000 | cold | 84.50 | 103.33 | 60.47 | 10.34 | 133.66 |
| 10,000 | warm | 85.87 | 96.68 | 61.36 | 10.23 | 137.25 |

## DCLX

Each ZIP contains 1,000 sibling text elements and receives 100 label changes in one walk of 4,001 elements. All five members use DEFLATE. The original has 5,001,530, 50,015,255, or 250,076,260 compressed bytes for the three sizes, respectively. The reader inflates three members on open, namely the document, root relationships and content types. The read column includes the metadata lookup and a selected 256 KiB preview. Only that preview is inflated. Validation and indexing trigger zero additional reads.

| Payload | Pass | Parse | Read | Resolve | Edit | Serialize | Batch | Validate | Index | Lookup | Save | Peak MiB | Bytes |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 5 MB | cold | 2.76 | 1.43 | 0.66 | 1.17 | 0.010 | 1.85 | 11.60 | 4.25 | 0.15 | 7.32 | 12.8 | 5,267,797 |
| 5 MB | warm | 2.30 | 1.43 | 0.67 | 1.18 | 0.004 | 1.85 | 5.63 | 3.83 | 0.14 | 7.53 | 13.5 | 5,267,797 |
| 5 MB + CRC | cold | 2.60 | 1.43 | 0.66 | 1.17 | 0.009 | 1.84 | 11.63 | 4.18 | 0.14 | 33.15 | 12.6 | 5,267,797 |
| 5 MB + CRC | warm | 2.36 | 1.42 | 0.64 | 1.08 | 0.004 | 1.74 | 5.45 | 3.89 | 0.14 | 32.61 | 13.7 | 5,267,797 |
| 50 MB | cold | 2.82 | 1.46 | 0.67 | 1.20 | 0.010 | 1.89 | 11.62 | 4.20 | 0.14 | 71.26 | 12.6 | 50,281,522 |
| 50 MB | warm | 2.43 | 1.43 | 0.64 | 1.09 | 0.004 | 1.74 | 5.36 | 3.91 | 0.14 | 70.38 | 13.4 | 50,281,522 |
| 50 MB + CRC | cold | 2.75 | 1.43 | 0.66 | 1.21 | 0.011 | 1.88 | 11.47 | 4.31 | 0.14 | 314.96 | 12.6 | 50,281,522 |
| 50 MB + CRC | warm | 2.56 | 1.41 | 0.64 | 1.08 | 0.011 | 1.72 | 5.40 | 3.82 | 0.14 | 310.55 | 14.1 | 50,281,522 |
| 250 MB | cold | 2.95 | 1.43 | 0.64 | 1.14 | 0.009 | 1.80 | 11.43 | 4.23 | 0.14 | 346.85 | 12.6 | 250,342,527 |
| 250 MB | warm | 2.51 | 1.39 | 0.63 | 1.06 | 0.006 | 1.70 | 5.39 | 3.76 | 0.14 | 403.74 | 13.9 | 250,342,527 |
| 250 MB + CRC | cold | 2.77 | 1.41 | 0.66 | 1.17 | 0.009 | 1.84 | 11.32 | 4.13 | 0.14 | 1414.70 | 12.6 | 250,342,527 |
| 250 MB + CRC | warm | 2.52 | 1.48 | 0.62 | 1.07 | 0.011 | 1.71 | 5.50 | 3.88 | 0.14 | 1359.96 | 14.2 | 250,342,527 |

| Save policy | Additional members inflated | Members recompressed | Compressed records copied | Copied members CRC-checked, including cache hits |
| --- | --- | --- | --- | --- |
| Default | 0 | 1 | 4 | 0 |
| With CRC verification | 1 | 1 | 4 | 4 |

The default copies the source, preview and both OPC files. Only `document.xml` changes. Verification reads the remaining uncached source and reuses the three previously checked members. It trades time for an integrity check of the copied data. Byte-identical copies can retain a corrupt CRC if verification is disabled.

## Structural editing

The [structural workload](../../tests/cpp/benchmark.cpp) exercises [thread edits](../../src/doclang/structure/threads.h), [page groups](../../src/doclang/structure/groups.h), [section normalization](../../src/doclang/structure/normalize.h) and [archive preservation](../../src/doclang/structure/archive.h). Run the same [harness](../../tests/cpp/benchmark.py) shown above. Filter its JSON for `shape == "structure"`. Each page has two headings at levels 1 and 3 and a paragraph following each. The harness builds the expected nested XML independently and checks the entire output.

These are local medians of three first passes in new processes, in milliseconds. The run used the implementation in [f9debad](https://github.com/doclang-project/doclang/commit/f9debadd9ff8fb7eda31fa1b0fb43bac7163d6f4) with benchmark counters enabled on macOS 26.6.2 arm64, Apple Clang 21.0.0, CMake 4.4.3 Release and LibXml2 2.9.13. The wall times provide context. CI checks work counts and data preservation independently of machine speed.

| Pages | Selected paths | Assign or connect | Repeat | Group and ungroup | Nest | Flatten and undo |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 1,000 | 1 | 15.95 | 1.25 | 24.63 | 11.45 | 12.12 |
| 1,000 | 100 | 16.04 | 1.26 | 24.90 | 12.04 | 12.36 |
| 1,000 | 1,000 | 18.39 | 2.00 | 27.98 | 13.54 | 14.32 |
| 2,000 | 2,000 | 31.36 | 4.05 | 56.07 | 27.18 | 28.85 |
| 4,000 | 4,000 | 57.46 | 9.33 | 113.24 | 57.20 | 59.45 |

Each request supplies its selected paths twice, in descending order. A single target receives a thread ID. Multiple targets are connected in one transaction. Repeating the request leaves the revision unchanged. Grouping wraps each occupied page with one shared ID. The benchmark then removes all fragments, nests the sections, flattens them and restores the nested bytes from the inverse.

| Pages and selected paths | Resolved XPath steps | Section nodes visited | Title bytes read | Exported group path bytes | Candidate XML bytes emitted |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 1,000 | 8,006 | 24,000 | 8,000 | 21,893 | 637,035 |
| 2,000 | 16,006 | 48,000 | 16,000 | 44,893 | 1,285,035 |
| 4,000 | 32,006 | 96,000 | 32,000 | 90,893 | 2,581,035 |

With `n` pages and `k` distinct selected paths the driver checks these bounds.

- It resolves `8k + 6` steps for both selections, two group endpoints and one group to release. The revision inventory stores sibling ordinals and uses ordered lookups. Each selected component and its incoming references are expanded at most once per bulk edit.
- Each setter analyzes the input and the reopened result once. Together they visit `4(5n + k)` nodes, push `8n` headings and read `8n` title bytes. The logical stack survives page breaks. Comparing predicates requires no absolute paths. Exporting all paths from a deep chain naturally costs the number of bytes requested.
- Five changes build five candidates. The repeated selection builds none. The emitted byte count equals five times the final XML size plus the page wrappers in the grouping candidate. The count covers candidate assembly. It excludes parsing, the optional inverse snapshot and the write to disk.
- The [core tests](../../tests/cpp/test_structure.cpp) separately double the page count, nesting depth, number of conflicting threads and number of annotation rows. Repeated references to the same long heading do not reread its title. Candidate assembly sorts nonoverlapping boundary events once. Ordered indexing and sorting allow logarithmic lookup cost per input item. A pass over headings never walks each ancestor chain.
- The DCLX variant uses 1,000 pages, 1,000 paths and a 5 MB original. Both save modes rewrote only `document.xml` and copied four entries. Structural edits expanded neither attachment. CRC verification on save reads both the original and preview. The harness compares each untouched compressed record byte for byte.

## What each timing includes

- **Parse** covers file input, archive opening where applicable, XML decoding and building the editable tree.
- **Resolve** covers request validation, grouping, one [lexical range walk](../../src/doclang/xml_ranges.h) and matching target heads. The [planner](../../src/doclang/properties.h) records visits during the real edit. The [unit test](../../tests/cpp/test_reading.cpp) also checks the walk count for all three batch sizes.
- **Edit** covers change planning, report creation, reparsing the assembled candidate and committing one revision. **Serialize** is exact XML byte assembly. Both are measured within **Batch**, the total [atomic operation](../../src/doclang/dclg_document.h). Independent medians and rounding can affect their sum.
- **Validate** runs the selected XSD and semantic checks, plus archive rules for DCLX. **Index** constructs the entire [semantic snapshot](../../src/doclang/index.h). **Grid** adds a [structured table view](../../src/doclang/index_table.h) where applicable. **Lookup** measures 10,000 canonical path lookups with label checks on that snapshot.
- **Save** measures materializing and writing the result through close. DCLX uses the [preserving writer](../../src/doclang/io/writer.h), including preflight, optional verification and output publication. The driver does not flush OS caches to disk.

The harness independently builds expected XML, compares the entire XML byte sequence, checks all readings and table cells, and checks the number of nodes visited against ElementTree. It checks ZIP order, comments, timestamps, methods, flags, attributes, extra fields, CRCs and sizes of untouched entries, then compares every untouched local header and compressed byte in bounded chunks. All 84 passes of the expanded benchmark met these conditions. CI repeats the correctness checks with smaller files and no timing thresholds.
