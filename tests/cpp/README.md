# Native C and C++ tests

Run these commands at the repository root with CMake 3.21 or later, a C++20 compiler and the LibXml2 development files. The build uses installed pugixml and miniz targets or fetches their sources. Python is disabled.

```sh
cmake -S . -B build/native-tests -DCMAKE_BUILD_TYPE=Release \
  -DDOCLANG_BUILD_PYTHON=OFF -DDOCLANG_BUILD_C_TESTS=ON \
  -DDOCLANG_BUILD_CPP_TESTS=ON -DDOCLANG_BUILD_VALIDATION_TESTS=ON
cmake --build build/native-tests --config Release --parallel
ctest --test-dir build/native-tests -C Release --no-tests=error --output-on-failure
```

For a subset, add `-L core`, `-L sdk`, `-L capi` or `-L validation` to the `ctest` command. Labels overlap. For example, the SDK validation test has both `sdk` and `validation` labels.

| Label | What it exercises |
| --- | --- |
| `core` | [Internal C++ tests](CMakeLists.txt) link the header-only `doclang_native` target. |
| `sdk` | [Public C++20 tests](test_sdk.cpp) use `Doclang::sdk` and the shared C library. |
| `capi` | [C99 programs](../c/CMakeLists.txt) call the exported C ABI. |
| `validation` | [Internal validation](test_validation.cpp) and [SDK validation](test_sdk_validation.cpp) cover schema selection, rules and insertion sites. |

The [shared fixtures](../conformance/) and [conformance register](../../docs/api/native-conformance.md) connect these tests to the specification. To check consumers outside the build tree, run the [SDK relocation test](../../docs/api/native.md#verify-the-installation).
