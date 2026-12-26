# RmlUi-SZ Engineering & Contribution Guidelines

Welcome to **RmlUi-SZ (Super Zerged Edition)** — an independent, performance-obsessed, hardened fork of RmlUi.

We judge every contribution strictly by its engineering merit: **correctness, performance, security, maintainability, and test verification**. We do not restrict the engineering tools you use to audit, benchmark, test, or write code; we care that every change is rigorously verified and leaves RmlUi-SZ **more efficient, more robust, and more secure**.

## Core Engineering Pillars

1. **Efficiency**:
   - Eliminate unnecessary allocations, copies, redundant style/layout passes, and draw calls across hot paths (RCSS selector matching, property cascade, flexbox/table/inline layout, text wrapping & shaping, data-binding dirty propagation, and geometry/shader compilation).
   - Prefer cache-friendly data layouts, memoization/incremental dirty tracking, and SIMD paths (SSE/AVX/AVX2/AVX-512/NEON) with clean scalar fallbacks where warranted.
   - Back performance claims with reproducible head-to-head benchmarks or profiling data.

2. **Robustness**:
   - Every bug fix should include a targeted regression test under `Tests/Source/UnitTests/`.
   - Handle malformed RML/RCSS/XML, extreme/zero/NaN layout dimensions, re-entrant DOM/event-callback mutations (including closing documents inside callbacks), font/texture reload lifecycles, and clean subsystem teardown.
   - Keep builds warning-free under `-DRMLUI_WARNINGS_AS_ERRORS=ON` and adopt strict diagnostics (`[[nodiscard]]`, static analysis, ASan/UBSan/LSan coverage).

3. **Security**:
   - Treat all external, mod, or networked UI inputs as untrusted: RML/XML documents, RCSS stylesheets, inline SVG/Lottie payloads, TGA/image assets, font files, Lua scripts, clipboard/IME data, and URLs.
   - Guard all size/stride/atlas/layout/recursion-depth arithmetic against integer overflow, stack exhaustion, use-after-free, double-free, out-of-bounds reads/writes, and undefined behavior.

## Build & Verification

### Windows (MSVC x64 + Ninja + vcpkg)

```bash
cmake -S . -B Build -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo \
  -DBUILD_SHARED_LIBS=OFF -DBUILD_TESTING=ON -DRMLUI_BACKEND=native \
  -DRMLUI_WARNINGS_AS_ERRORS=ON \
  -DCMAKE_TOOLCHAIN_FILE="<path-to-vcpkg>/scripts/buildsystems/vcpkg.cmake"
cmake --build Build --target rmlui_unit_tests --parallel
ctest --test-dir Build -E 'rmlui_benchmarks' --output-on-failure -j 8
```

### Linux / macOS (GCC or Clang + Ninja)

```bash
cmake -S . -B Build -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo \
  -DBUILD_SHARED_LIBS=OFF -DBUILD_TESTING=ON -DRMLUI_BACKEND=GLFW_GL3 \
  -DRMLUI_WARNINGS_AS_ERRORS=ON
cmake --build Build --target rmlui_unit_tests --parallel
ctest --test-dir Build -E 'rmlui_benchmarks' --output-on-failure -j 8
```

### Sanitizers (Clang ASan + UBSan + LSan)

```bash
CC=clang CXX=clang++ cmake -S . -B Build-san -G Ninja -DCMAKE_BUILD_TYPE=Debug \
  -DBUILD_SHARED_LIBS=OFF -DBUILD_TESTING=ON -DRMLUI_BACKEND=SDL_GL2 \
  -DRMLUI_WARNINGS_AS_ERRORS=ON \
  -DCMAKE_C_FLAGS="-fsanitize=address,undefined" \
  -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined" \
  -DCMAKE_EXE_LINKER_FLAGS="-fsanitize=address,undefined"
cmake --build Build-san --target rmlui_unit_tests --parallel
ASAN_OPTIONS=detect_leaks=1:abort_on_error=1 \
UBSAN_OPTIONS=print_stacktrace=1:halt_on_error=1 \
LSAN_OPTIONS=suppressions=$PWD/Utilities/lsan.supp:print_suppressions=1 \
  ./Build-san/rmlui_unit_tests
```

## Upstream Benchmarking & README Graph Policy

Tracking verifiable, apples-to-apples performance against upstream `mikke89/RmlUi` (`upstream/master`) is a **standing engineering responsibility for all agents** working on RmlUi-SZ:

1. **When to Run Upstream Comparisons**:
   - Whenever you ship performance optimizations, layout/style caching, allocator reductions, SIMD kernels, or substantial multi-subsystem rounds, run the head-to-head A/B benchmark runner:
     ```bash
     python Tests/bench/compare_upstream.py --update-readme
     ```
   - Use `--fetch` when refreshing against the latest `upstream/master` commit, or `--rounds N` (default `5` ABBA-interleaved rounds) for extra statistical precision.
2. **Keep `Tests/bench/rmlui_sz_bench.cpp` 100% Upstream-Compatible**:
   - Only call standard public `<RmlUi/Core.h>` APIs inside [Tests/bench/rmlui_sz_bench.cpp](Tests/bench/rmlui_sz_bench.cpp) so the exact same harness compiles and links cleanly against both RmlUi-SZ `main` and `upstream/master` with identical `Release` flags and zero external dependencies (`-DRMLUI_FONT_ENGINE=none`).
   - When optimizing a hot path not yet covered by `rmlui_sz_bench.cpp`, add a deterministic, leak-free, public-API benchmark case before measuring.
3. **Refresh the Embedded GitHub README Graph Honestly**:
   - `compare_upstream.py --update-readme` writes dual-theme GitHub-native SVGs ([docs/benchmarks/rmlui_sz_vs_upstream_dark.svg](docs/benchmarks/rmlui_sz_vs_upstream_dark.svg) and [docs/benchmarks/rmlui_sz_vs_upstream_light.svg](docs/benchmarks/rmlui_sz_vs_upstream_light.svg)), the full table ([docs/benchmarks/RESULTS.md](docs/benchmarks/RESULTS.md)), the JSON receipt ([docs/benchmarks/latest.json](docs/benchmarks/latest.json)), and updates the `<!-- BENCHMARKS:START --> ... <!-- BENCHMARKS:END -->` block in [readme.md](readme.md).
   - Report honest numbers — never hide regressions or cherry-pick benchmarks. If a change regresses a hot path, investigate and fix it before shipping.
   - Keep temporary upstream worktrees and scratch builds strictly inside `.agents/temp/` (gitignored).

## Code Style, CMake & Licensing

- Follow the repository `.clang-format`, `.editorconfig`, and modern CMake guidelines in [contributing.md](contributing.md).
- All contributions are licensed under the **MIT license** ([LICENSE.txt](LICENSE.txt)).
- Keep commits atomic, well-scoped, and descriptive, with clear root-cause explanations for fixes.
