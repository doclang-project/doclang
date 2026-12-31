# Native editing and archive performance

A batch of 1,000 label changes on 20,000 sibling text elements took **34.74 ms** on the first pass and **33.43 ms** on the second. The resolver visited the same **80,001 XML elements once** for 1, 100 and 1,000 targets. A preserving DCLX save with a 250 MB original took **299.71 ms** on the first pass and used **12.5 MiB** peak resident memory for the whole process. It copied the original compressed bytes without expanding them.

These measurements describe the [native core](../../src/doclang/) on one Apple M3 Max with 64 GiB of RAM, macOS 26.6.2 arm64, Apple Clang 21.0.0, CMake 4.4.3 Release (`-O3 -DNDEBUG`), libxml2 2.9.13, CPython 3.13.18 and zlib 1.2.12. Results depend on hardware, file system, allocator, codecs and cache state. They provide a reference for this workload.

## Reproduce

From the repository root, build the optional [C++ driver](../../tests/cpp/benchmark.cpp) and run the [standard-library harness](../../tests/cpp/benchmark.py) with Python 3.10 or later. Use the [SDK prerequisites](native.md#c20-sdk).

```sh
cmake -S . -B build/measure -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DDOCLANG_BUILD_PYTHON=OFF -DDOCLANG_BUILD_BENCHMARKS=ON
cmake --build build/measure --target doclang_benchmark
python3 tests/cpp/benchmark.py build/measure/doclang_benchmark > results.json
```

Use the executable in `Release/` for multi-configuration generators. Add `--smoke --samples 1` for the short CI check. The full run uses a temporary directory, up to 250 million bytes of seeded source data and two output archives per process. It prints JSON after checking all results. The fixture generator and independent checks run outside the timed process.

Each of the 12 cases ran in three fresh processes. **Cold** means the first read in a fresh process. **Warm** means a second pass on the same input in that process, with a new document, index and destination. The OS file cache was left intact, so cold reads can use cached file pages. Results are medians of three samples per column. Wall times use a monotonic clock in milliseconds. Peak RSS is the process high-water mark in MiB, including fixture paths, the document and the full index. The warm peak includes the first pass. Output sizes are bytes.

## DCLG

**Flat** uses 20,000 sibling text elements. **Table** uses 500 rows of 20 cells with one wrapped text element per cell, or 50,502 XML elements including delimiters. Both use single-quoted labels, CRLF, comments and adjacent bold and italic runs. Targets are evenly spaced and include the final element.

| Shape | Edits | Pass | Parse | Resolve | Edit | Serialize | Batch | Validate | Index | Grid | Lookup | Save | Peak MiB | Bytes |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| flat | 1 | cold | 22.47 | 9.63 | 20.76 | 0.026 | 31.23 | 103.70 | 89.16 | – | 0.060 | 2.87 | 145.6 | 1,728,931 |
| flat | 1 | warm | 20.82 | 9.64 | 20.97 | 0.024 | 30.45 | 95.71 | 91.27 | – | 0.063 | 2.95 | 151.3 | 1,728,931 |
| flat | 100 | cold | 21.97 | 11.07 | 21.39 | 0.18 | 32.69 | 101.33 | 85.97 | – | 0.13 | 3.12 | 147.4 | 1,729,030 |
| flat | 100 | warm | 20.52 | 10.59 | 20.82 | 0.071 | 31.72 | 94.18 | 81.33 | – | 0.14 | 3.05 | 150.8 | 1,729,030 |
| flat | 1,000 | cold | 22.29 | 12.43 | 22.05 | 0.19 | 34.74 | 102.86 | 88.65 | – | 0.26 | 2.30 | 147.8 | 1,729,930 |
| flat | 1,000 | warm | 20.77 | 11.83 | 21.53 | 0.068 | 33.43 | 95.96 | 85.17 | – | 0.29 | 2.50 | 152.9 | 1,729,930 |
| table | 1 | cold | 12.97 | 5.88 | 12.59 | 0.013 | 18.49 | 75.01 | 76.51 | 3.43 | 0.063 | 1.67 | 103.8 | 931,446 |
| table | 1 | warm | 12.21 | 5.66 | 11.93 | 0.015 | 17.60 | 70.04 | 67.79 | 3.15 | 0.078 | 2.09 | 104.5 | 931,446 |
| table | 100 | cold | 12.69 | 6.59 | 12.40 | 0.098 | 19.22 | 75.30 | 71.65 | 3.37 | 0.13 | 2.02 | 103.9 | 931,545 |
| table | 100 | warm | 12.19 | 6.54 | 11.77 | 0.047 | 18.28 | 68.28 | 68.85 | 3.30 | 0.14 | 1.26 | 104.5 | 931,545 |
| table | 1,000 | cold | 12.29 | 7.43 | 12.55 | 0.10 | 20.14 | 74.53 | 68.41 | 3.92 | 0.27 | 1.13 | 104.4 | 932,445 |
| table | 1,000 | warm | 12.00 | 7.38 | 12.13 | 0.037 | 19.56 | 69.84 | 69.15 | 3.19 | 0.23 | 1.16 | 105.1 | 932,445 |

## DCLX

Each ZIP contains 1,000 sibling text elements and receives 100 label changes in one walk of 4,001 elements. All five members use DEFLATE. The original has 5,001,530, 50,015,255, or 250,076,260 compressed bytes for the three sizes, respectively. The reader inflates three members on open, namely the document, root relationships and content types. The read column includes the metadata lookup and a selected 256 KiB preview. Only that preview is inflated. Validation and indexing trigger zero additional reads.

| Payload | Pass | Parse | Read | Resolve | Edit | Serialize | Batch | Validate | Index | Lookup | Save | Peak MiB | Bytes |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 5 MB | cold | 2.64 | 1.38 | 0.61 | 1.13 | 0.010 | 1.73 | 10.87 | 4.04 | 0.13 | 7.44 | 12.5 | 5,267,797 |
| 5 MB | warm | 2.25 | 1.39 | 0.63 | 1.02 | 0.004 | 1.65 | 5.15 | 3.89 | 0.14 | 7.33 | 12.9 | 5,267,797 |
| 5 MB + CRC | cold | 2.73 | 1.45 | 0.62 | 1.13 | 0.010 | 1.76 | 10.86 | 4.15 | 0.14 | 31.64 | 12.5 | 5,267,797 |
| 5 MB + CRC | warm | 2.35 | 1.41 | 0.63 | 1.09 | 0.004 | 1.72 | 5.05 | 3.92 | 0.14 | 30.98 | 12.9 | 5,267,797 |
| 50 MB | cold | 2.76 | 1.42 | 0.66 | 1.16 | 0.010 | 1.84 | 11.26 | 4.14 | 0.14 | 69.16 | 12.4 | 50,281,522 |
| 50 MB | warm | 2.51 | 1.42 | 0.63 | 0.99 | 0.008 | 1.63 | 5.15 | 4.11 | 0.14 | 65.54 | 14.0 | 50,281,522 |
| 50 MB + CRC | cold | 2.65 | 1.33 | 0.61 | 1.17 | 0.008 | 1.78 | 10.99 | 4.11 | 0.14 | 300.75 | 12.5 | 50,281,522 |
| 50 MB + CRC | warm | 2.23 | 1.34 | 0.62 | 1.07 | 0.008 | 1.70 | 4.96 | 3.80 | 0.14 | 297.50 | 13.0 | 50,281,522 |
| 250 MB | cold | 2.55 | 1.42 | 0.63 | 1.07 | 0.011 | 1.71 | 10.97 | 4.10 | 0.13 | 299.71 | 12.5 | 250,342,527 |
| 250 MB | warm | 2.38 | 1.35 | 0.60 | 1.03 | 0.004 | 1.62 | 5.20 | 3.79 | 0.14 | 319.50 | 12.9 | 250,342,527 |
| 250 MB + CRC | cold | 2.50 | 1.35 | 0.59 | 1.13 | 0.008 | 1.73 | 11.05 | 4.05 | 0.14 | 1310.36 | 12.4 | 250,342,527 |
| 250 MB + CRC | warm | 2.20 | 1.35 | 0.62 | 1.07 | 0.005 | 1.70 | 5.08 | 3.69 | 0.13 | 1327.46 | 12.9 | 250,342,527 |

| Save policy | Additional members inflated | Members recompressed | Compressed records copied | Copied members CRC-checked, including cache hits |
| --- | --- | --- | --- | --- |
| Default | 0 | 1 | 4 | 0 |
| With CRC verification | 1 | 1 | 4 | 4 |

The default copies the source, preview and both OPC files. Only `document.xml` changes. Verification reads the remaining uncached source and reuses the three previously checked members. It trades time for an integrity check of the copied data. Byte-identical copies can retain a corrupt CRC if verification is disabled.

## What each timing includes

- **Parse** covers file input, archive opening where applicable, XML decoding and building the editable tree.
- **Resolve** covers request validation, grouping, one [lexical range walk](../../src/doclang/xml_ranges.h) and matching target heads. The [planner](../../src/doclang/properties.h) records visits during the real edit. The [unit test](../../tests/cpp/test_reading.cpp) also checks the walk count for all three batch sizes.
- **Edit** covers change planning, report creation, reparsing the assembled candidate and committing one revision. **Serialize** is exact XML byte assembly. Both are measured within **Batch**, the total [atomic operation](../../src/doclang/dclg_document.h). Independent medians and rounding can affect their sum.
- **Validate** runs the selected XSD and semantic checks, plus archive rules for DCLX. **Index** constructs the entire [semantic snapshot](../../src/doclang/index.h). **Grid** adds a [structured table view](../../src/doclang/index_table.h) where applicable. **Lookup** measures 10,000 canonical path lookups with label checks on that snapshot.
- **Save** measures materializing and writing the result through close. DCLX uses the [preserving writer](../../src/doclang/io/writer.h), including preflight, optional verification and output publication. The driver does not flush OS caches to disk.

The harness independently builds expected XML, compares the entire XML byte sequence, checks all readings and table cells, and checks the number of nodes visited against ElementTree. It checks ZIP order, comments, timestamps, methods, flags, attributes, extra fields, CRCs and sizes of untouched entries, then compares every untouched local header and compressed byte in bounded chunks. All 72 measured passes met these conditions. CI repeats the correctness checks with smaller files and no timing thresholds.
