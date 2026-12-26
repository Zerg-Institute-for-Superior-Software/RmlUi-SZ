# RmlUi-SZ Fuzzing Suite (`Tests/Fuzz/`)

Coverage-guided libFuzzer harnesses and standalone deterministic corpus smoke tests covering RmlUi's untrusted input surfaces:

| Target | Entry Surface |
| --- | --- |
| `fuzz_rml_xml` | `Context::LoadDocumentFromMemory`, `XMLParser`, `Element::SetInnerRML`, layout & render |
| `fuzz_rcss_stylesheet` | `Factory::InstanceStyleSheetString`, `StyleSheetParser`, `QuerySelectorAll`, `SetProperty` |
| `fuzz_data_expression` | `DataExpression` compiler/evaluator, `data-if`/`data-class-*`/`data-attr-*`/`data-event-*`/`{{...}}` |
| `fuzz_url_utf8` | `URL`, `StringUtilities::DecodeRml`/`EncodeRml`, `StringIteratorU8`, UTF-8 seek & offset conversion |
| `fuzz_tga_loader` | `Rml::Backend::DecodeTGA` uncompressed 24/32-bit TGA image decoder |

## Standalone Corpus + Mutation Smoke Mode (MSVC / GCC / Clang)

```bash
cmake -S . -B build-fuzz-smoke -G Ninja \
  -DCMAKE_BUILD_TYPE=RelWithDebInfo \
  -DBUILD_SHARED_LIBS=OFF \
  -DBUILD_TESTING=ON \
  -DRMLUI_FONT_ENGINE=none \
  -DRMLUI_FUZZERS=ON
cmake --build build-fuzz-smoke --target rmlui-fuzzers --parallel
ctest --test-dir build-fuzz-smoke -R '^fuzz/' --output-on-failure
```

## Coverage-Guided libFuzzer Mode (Linux Clang + ASan + UBSan)

```bash
CC=clang CXX=clang++ cmake -S . -B build-libfuzzer -G Ninja \
  -DCMAKE_BUILD_TYPE=RelWithDebInfo \
  -DBUILD_SHARED_LIBS=OFF \
  -DRMLUI_FONT_ENGINE=none \
  -DRMLUI_FUZZERS=ON \
  -DRMLUI_FUZZERS_LIBFUZZER=ON \
  -DRMLUI_WARNINGS_AS_ERRORS=ON \
  -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer" \
  -DCMAKE_EXE_LINKER_FLAGS="-fsanitize=address,undefined"
cmake --build build-libfuzzer --target rmlui-fuzzers --parallel
./build-libfuzzer/fuzz_rml_xml -max_total_time=60 -rss_limit_mb=2048 Tests/Fuzz/corpus/rml_xml
```
