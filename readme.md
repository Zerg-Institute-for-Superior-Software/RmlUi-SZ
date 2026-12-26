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
> Baseline benchmark results pending initial run of `python Tests/bench/compare_upstream.py --update-readme`.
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
ctest --test-dir Build --output-on-failure -j 8
```

### Linux / macOS (GCC or Clang + Ninja)

```bash
cmake -S . -B Build -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo \
  -DBUILD_SHARED_LIBS=OFF -DBUILD_TESTING=ON -DRMLUI_BACKEND=GLFW_GL3 \
  -DRMLUI_WARNINGS_AS_ERRORS=ON
cmake --build Build --target rmlui_unit_tests --parallel
ctest --test-dir Build --output-on-failure -j 8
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
