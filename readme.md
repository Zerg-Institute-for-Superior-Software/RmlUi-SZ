# RmlUi-SZ — Super Zerged Edition

[![RmlUi-SZ Gates](https://github.com/Zerg-Institute-for-Superior-Software/RmlUi-SZ/actions/workflows/rmlui-sz-gates.yml/badge.svg)](https://github.com/Zerg-Institute-for-Superior-Software/RmlUi-SZ/actions/workflows/rmlui-sz-gates.yml)
[![Build](https://github.com/Zerg-Institute-for-Superior-Software/RmlUi-SZ/actions/workflows/build.yml/badge.svg)](https://github.com/Zerg-Institute-for-Superior-Software/RmlUi-SZ/actions/workflows/build.yml)

**RmlUi-SZ (Super Zerged Edition)** is an independent, supercharged fork of [RmlUi](https://github.com/mikke89/RmlUi) — the C++ HTML/CSS user interface library for games and real-time applications.

RmlUi-SZ is a standalone project with **no intention of merging back upstream**. We exist to **cook hard** and push RmlUi forward without upstream inertia — delivering an HTML/CSS UI runtime, layout engine, data-binding layer, and GPU backend suite that is:

- **More Efficient** — Relentless optimization of hot paths: incremental/partial layout updates, flexbox & shrink-to-fit measurement memoization, fast RCSS selector matching & property cascades, shelf-packed font atlases, reduced steady-state heap allocations, draw-call batching across GPU backends, and SIMD acceleration where it counts.
- **More Robust** — Proactive full-codebase bug hunting, mandatory `doctest` regression tests, strict warning hygiene (`-DRMLUI_WARNINGS_AS_ERRORS=ON`, `[[nodiscard]]`, ASan/UBSan/LSan CI gates), fixing long-standing layout/animation/Lua/backend edge cases, and reviving high-value improvements stalled or rejected upstream.
- **More Secure** — Defense-in-depth hardening against untrusted or mod-supplied UI content (RML/XML parsers, RCSS/expression parsers, TGA/image loaders, font/atlas allocation math, inline SVG/Lottie assets, Lua binding ownership, and re-entrant DOM/event teardown), eliminating use-after-free, integer overflows, stack exhaustion, out-of-bounds reads/writes, and undefined behavior.

---

## Baseline: Full Upstream History Preserved

RmlUi-SZ forks cleanly from upstream `mikke89/RmlUi` `master` (`c77e89e5b3`, post-6.3 / 6.4-dev) with complete commit history and authorship preserved, paired with:

- A **full audit** of upstream open issues, open PRs, rejected/closed-unmerged PRs (including high-value features closed under upstream policy restrictions), and unmerged upstream experimental branches — tracked in [docs/RMLUI-SZ-ROADMAP.md](docs/RMLUI-SZ-ROADMAP.md) and [GitHub Issues](https://github.com/Zerg-Institute-for-Superior-Software/RmlUi-SZ/issues).
- A **zero-dependency, deterministic upstream A/B benchmark harness** ([Tests/bench/rmlui_sz_bench.cpp](Tests/bench/rmlui_sz_bench.cpp)) and cross-platform sanitizer CI gates ([.github/workflows/rmlui-sz-gates.yml](.github/workflows/rmlui-sz-gates.yml)).

---

## Performance vs. Upstream RmlUi

RmlUi-SZ tracks head-to-head performance against upstream `mikke89/RmlUi` (`upstream/master`) using identical compiler/CMake flags (`Release`, static library, deterministic mock font/render interfaces), the exact same public-API benchmark harness ([Tests/bench/rmlui_sz_bench.cpp](Tests/bench/rmlui_sz_bench.cpp)), and ABBA-interleaved multi-round trials:

<!-- BENCHMARKS:START -->
<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/benchmarks/rmlui_sz_vs_upstream_dark.svg">
    <source media="(prefers-color-scheme: light)" srcset="docs/benchmarks/rmlui_sz_vs_upstream_light.svg">
    <img alt="RmlUi-SZ vs Upstream RmlUi Performance Benchmarks" src="docs/benchmarks/rmlui_sz_vs_upstream_light.svg" width="100%">
  </picture>
</p>

> **Headline (`RmlUi-SZ 3763c5979b` vs `upstream/master c77e89e5b3`):** **1.41×** geometric mean speedup across all 24 benchmarks (peak **20.3×** on `text_wrap_break_word`, 6 faster / 18 parity / 0 slower, 1/24 zero steady-state allocations). Measured on Windows (MSVC x64, `Release`, 5 ABBA-interleaved rounds).

<details>
<summary><strong>View full head-to-head numbers &amp; reproduction command</strong></summary>

| Benchmark | Category | Upstream p50 | RmlUi-SZ p50 | Speedup | Allocs/iter (Up / SZ) |
| --- | --- | ---: | ---: | ---: | ---: |
| `rcss_parse_stylesheet_256` | parse | 2.72 ms | 2.58 ms | **1.05×** | 7940 / 7940 |
| `rml_load_document_medium` | parse | 383.9 µs | 379.1 µs | 1.01× | 1682 / 1682 |
| `rml_get_inner_rml_serialize` | parse | 60.00 µs | 61.50 µs | 0.98× | 614 / 614 |
| `rml_set_inner_rml_100` | parse | 523.5 µs | 543.8 µs | 0.96× | 3414 / 3414 |
| `selector_class_toggle_500` | style | 465.5 µs | 463.2 µs | 1.00× | 900 / 900 |
| `selector_pseudo_toggle_500` | style | 438.3 µs | 439.7 µs | 1.00× | 750 / 750 |
| `custom_prop_var_cascade` | style | 316.8 µs | 319.1 µs | 0.99× | 902 / 902 |
| `selector_query_all_500` | style | 17.50 µs | 18.40 µs | 0.95× | 33 / 33 |
| `layout_flexbox_nested_deep` | layout | 4.43 ms | 269.7 µs | **16.4×** | 28256 / 1586 |
| `layout_table_64x6` | layout | 563.7 µs | 546.2 µs | 1.03× | 3944 / 3944 |
| `layout_flexbox_grid_120` | layout | 561.6 µs | 552.6 µs | 1.02× | 2754 / 2754 |
| `layout_partial_dirty_leaf` | layout | 339.4 µs | 337.0 µs | 1.01× | 2057 / 2057 |
| `layout_block_inline_doc` | layout | 137.0 µs | 137.8 µs | 0.99× | 1198 / 1198 |
| `text_wrap_break_word` | text | 28.89 ms | 1.42 ms | **20.3×** | 7228 / 6840 |
| `text_wrap_break_all` | text | 354.6 µs | 110.9 µs | **3.20×** | 542 / 506 |
| `text_utf8_transform_1k` | text | 46.90 µs | 46.50 µs | 1.01× | 332 / 331 |
| `databind_expr_eval_100` | databind | 173.5 µs | 171.7 µs | 1.01× | 828 / 814 |
| `databind_list_update_200` | databind | 693.3 µs | 690.6 µs | 1.00× | 2931 / 2915 |
| `databind_list_rebuild_200` | databind | 965.6 µs | 971.1 µs | 0.99× | 3589 / 3577 |
| `render_scroll_viewport_300` | render | 92.90 µs | 45.90 µs | **2.02×** | 0 / 14 |
| `render_steady_frame_500` | render | 100.4 µs | 59.40 µs | **1.69×** | 0 / 0 |
| `render_rounded_borders_100` | render | 299.1 µs | 311.3 µs | 0.96× | 2730 / 2510 |
| `anim_transform_step_100` | anim | 141.8 µs | 136.3 µs | 1.04× | 600 / 600 |
| `core_string_utf8_ops` | anim | 900 ns | 900 ns | 1.00× | 9 / 9 |

Full table & JSON receipt: [docs/benchmarks/RESULTS.md](docs/benchmarks/RESULTS.md) · [docs/benchmarks/latest.json](docs/benchmarks/latest.json).

```bash
# Run an apples-to-apples ABBA-interleaved comparison against upstream/master and refresh the charts
python Tests/bench/compare_upstream.py --update-readme
```

</details>
<!-- BENCHMARKS:END -->

---

## Engineering Philosophy

1. **Correctness & Performance First** — Code is judged strictly on verifiable correctness, measurable performance, security properties, and regression test coverage.
2. **Pragmatic Modern Engineering** — We embrace modern C++17/20/23 toolchains, sanitizers (ASan/UBSan/LSan/TSan), fuzzers, static analyzers, and modern tooling whenever they produce demonstrably better C++ code.
3. **Independent Velocity** — We are not constrained by upstream conservatism or gatekeeping. High-value safety, performance, CSS3 (`calc()`/`min()`/`max()`/`clamp()`), and backend improvements (including full `SDL_GPU` clip masks/shaders/filters paired with [SDL-SZ](https://github.com/Zerg-Institute-for-Superior-Software/SDL-SZ), DX12/Vulkan batching, and rejected-but-valuable PRs) are actively tracked, evaluated, and shipped.
4. **Drop-In Pragmatism** — While RmlUi-SZ is independent, we maintain practical RmlUi 6.x CMake (`RmlUi::Core`, `RmlUi::RmlUi`) and C++ API ergonomics unless a deliberate safety, correctness, or performance improvement justifies an intentional extension or tightening.

---

## Roadmap & Upstream Triage

We maintain a comprehensive, actively triaged roadmap of worthwhile upstream PRs, open issues, rejected-but-valuable improvements, experimental branches, and RmlUi-SZ-native optimization/hardening workstreams:

- **[RmlUi-SZ Roadmap & Upstream Triage](docs/RMLUI-SZ-ROADMAP.md)**
- **[GitHub Issues](https://github.com/Zerg-Institute-for-Superior-Software/RmlUi-SZ/issues)**
- **[Security Policy](SECURITY.md)**
- **[Engineering & Contribution Guide](AGENTS.md)**
- **[CMake & Contribution Conventions](contributing.md)**

---

## Building & Testing

RmlUi-SZ requires a C++17 compiler and CMake (3.10+). FreeType is used for the default font engine (optional via `-DRMLUI_FONT_ENGINE=none` if you supply a custom `Rml::FontEngineInterface`).

### Windows (MSVC x64 + Ninja + vcpkg)

```bash
# Install FreeType (plus optional backends/plugins: glfw3 sdl3 sdl3-image lua lunasvg)
vcpkg install freetype[core]:x64-windows

# Configure static library + full unit test suite with warnings-as-errors
cmake -S . -B Build -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo \
  -DBUILD_SHARED_LIBS=OFF -DBUILD_TESTING=ON -DRMLUI_BACKEND=native \
  -DRMLUI_WARNINGS_AS_ERRORS=ON \
  -DCMAKE_TOOLCHAIN_FILE="<path-to-vcpkg>/scripts/buildsystems/vcpkg.cmake"

# Build & run unit tests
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

### Zero-Dependency Core Library Build

```bash
cmake -S . -B Build-core -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DBUILD_SHARED_LIBS=OFF -DRMLUI_FONT_ENGINE=none
cmake --build Build-core --target rmlui_core --parallel
```

---

## Backends & Ecosystem

RmlUi-SZ ships with the full suite of RmlUi renderers (**OpenGL 3**, **OpenGL 2**, **Vulkan**, **DirectX 12**, **DirectX 11**, **SDL GPU**) and platforms (**SDL2/SDL3/SDL-SZ**, **GLFW**, **Win32**, **X11**, **Wayland**, **SFML**), plus optional plugins for **Lua/LuaJIT**, **SVG (LunaSVG)**, **Lottie (rlottie)**, and the runtime **Debugger**.

- Upstream RmlUi documentation remains a great reference for base RML/RCSS concepts: [RmlUiDoc](https://mikke89.github.io/RmlUiDoc/).
- Companion Super Zerged multimedia/GPU runtime: **[SDL-SZ](https://github.com/Zerg-Institute-for-Superior-Software/SDL-SZ)**.

---

## Credits & License

RmlUi-SZ is distributed under the terms of the **MIT license**, available in [LICENSE.txt](LICENSE.txt).

- Built upon [RmlUi](https://github.com/mikke89/RmlUi) by Mikkel Hjortshoej (`mikke89`) and the upstream RmlUi contributors, originally forked from [libRocket](https://github.com/libRocket/libRocket).

### Third-Party Licenses

- **RmlUi Core containers**: [Include/RmlUi/Core/Containers/LICENSE.txt](Include/RmlUi/Core/Containers/LICENSE.txt) (MIT)
- **RmlUi Debugger font assets**: [Source/Debugger/LICENSE.txt](Source/Debugger/LICENSE.txt) (SIL Open Font License)
- **Vulkan backend**: [Backends/RmlUi_Vulkan/LICENSE.txt](Backends/RmlUi_Vulkan/LICENSE.txt) (MIT)
- **DirectX 12 backend**: [Backends/RmlUi_DirectX/LICENSE.txt](Backends/RmlUi_DirectX/LICENSE.txt) (MIT)
- **SDL GPU backend**: [Backends/RmlUi_SDL_GPU/SDL_shadercross/LICENSE.txt](Backends/RmlUi_SDL_GPU/SDL_shadercross/LICENSE.txt) (zlib)
- **Test suite dependencies & visual test assets**: [Tests/Dependencies/LICENSE.txt](Tests/Dependencies/LICENSE.txt), [Tests/Data/VisualTests/LICENSE.txt](Tests/Data/VisualTests/LICENSE.txt)
- **Sample assets**: [Samples/assets/LICENSE.txt](Samples/assets/LICENSE.txt), [Samples/basic/bitmap_font/data/LICENSE.txt](Samples/basic/bitmap_font/data/LICENSE.txt), [Samples/basic/harfbuzz/data/LICENSE.txt](Samples/basic/harfbuzz/data/LICENSE.txt), [Samples/basic/lottie/data/LICENSE.txt](Samples/basic/lottie/data/LICENSE.txt), [Samples/basic/svg/data/LICENSE.txt](Samples/basic/svg/data/LICENSE.txt)
