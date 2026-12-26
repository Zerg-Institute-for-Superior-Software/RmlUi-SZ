# RmlUi-SZ Roadmap & Upstream Triage

**RmlUi-SZ (Super Zerged Edition)** is an independent, supercharged fork of RmlUi focused on delivering an HTML/CSS user interface runtime that is **more efficient, more robust, and more secure**.

## Day-One Baseline & Engineering Wave Progress

RmlUi-SZ forks cleanly from upstream `mikke89/RmlUi` `master` (`c77e89e5b3`, post-6.3 / 6.4-dev) with full git history and authorship preserved, paired with:

- **191/191 unit test cases (28,074 assertions)** + **5/5 fuzz smoke targets** verified green under `-DRMLUI_WARNINGS_AS_ERRORS=ON` (MSVC `/W4 /w44062 /permissive- /WX` with Lua 5.5 + FreeType 2.14.3, `Win32_DX12` + `Win32_VK` + `GL3` renderers, Linux Clang 18 ASan+UBSan+LSan + 21.7M-run coverage-guided libFuzzer sweep, and Linux GCC 13 shared builds) covering viewport/clip culling & lazy clip masks, backend draw-call batching, Lua `ScriptPtr` lifetime & event listener hardening, repeated `Initialise()`/`Shutdown()` leak-free cycles, multi-page shelf-packed CJK font atlases, `DataExpression` UAF guards, `URL`/`DecodeRml`/`PropertyParserTransform`/`PropertyParserAnimation`/`Math`/TGA parser hardening, and layout/data-binding regressions
- **SHA-pinned CI, sanitizer & nightly fuzz gates** ([.github/workflows/rmlui-sz-gates.yml](../.github/workflows/rmlui-sz-gates.yml) & [.github/workflows/rmlui-sz-fuzz.yml](../.github/workflows/rmlui-sz-fuzz.yml)) across Linux GCC, Windows MSVC x64, macOS AppleClang, Linux Clang ASan+UBSan+LSan (unit tests + 5 fuzz smoke targets + bench), nightly coverage-guided libFuzzer, and standalone zero-dependency core builds
- **Zero-dependency upstream A/B benchmark harness** ([Tests/bench/rmlui_sz_bench.cpp](../Tests/bench/rmlui_sz_bench.cpp) & [Tests/bench/compare_upstream.py](../Tests/bench/compare_upstream.py)) delivering **1.41× geomean speedup** across 24 workloads (**20.3× peak** on `text_wrap_break_word`, **16.4×** & **-94.4% allocs** on `layout_flexbox_nested_deep`, **3.20×** on `text_wrap_break_all`, **2.02×** on `render_scroll_viewport_300`, **1.69×** on `render_steady_frame_500`, **0 slower**) ([docs/benchmarks/RESULTS.md](benchmarks/RESULTS.md))

## Upstream Audit & Issue Scrutiny Summary

We audited **155 upstream `mikke89/RmlUi` items** (all **48** open issues, all **14** open PRs, all **77** closed-unmerged PRs, and all **16** non-`master` experimental branches) directly against the live `c77e89e5b3` codebase and commit history to filter out already-superseded/merged items and noise.

| Metric | Count |
|---|---:|
| Total upstream items audited (`mikke89/RmlUi` @ `c77e89e5b3`) | 155 |
| — Open upstream PRs triaged (100% covered) | 14 |
| — Open upstream issues triaged | 48 |
| — Closed/unmerged upstream PRs evaluated (incl. policy-closed high-value PRs) | 77 |
| — Non-`master` upstream experimental branches evaluated | 16 |
| Already resolved/superseded in upstream `master` (`c77e89e5b3`) or non-actionable discussions pruned | 59 |
| **Shipped in RmlUi-SZ Engineering Waves** | **20** |
| **Active Standalone GitHub Issues (M1–M5)** | **26** |
| **Active Subsystem Backlog Epics** (aggregating 27 medium/low items) | **3** |
| **Total Open GitHub Issues** | **29** |

### Execution Milestones

| Milestone | Status | Open / Shipped | Focus |
|---|---|---:|---|
| [M1: Security, Safety & Quick-Win Bugfixes](https://github.com/Zerg-Institute-for-Superior-Software/RmlUi-SZ/milestone/1) | **Complete** | **0 / 11** | **100% Complete** — Shipped: `#1, #2, #3, #4, #5, #6, #7, #8, #9, #10, #11`. |
| [M2: Performance, Layout/Render Efficiency & Diagnostics](https://github.com/Zerg-Institute-for-Superior-Software/RmlUi-SZ/milestone/2) | **Complete** | **0 / 9** | **100% Complete** — Shipped: `#12, #13, #14, #15, #16, #17, #18, #19, #20`. |
| [M3: RCSS, Text, Platform & Backend Reliability](https://github.com/Zerg-Institute-for-Superior-Software/RmlUi-SZ/milestone/3) | **Open** | **9 / 0** | Nested clip-mask intersection, animation reversing, `var()` DPI/viewport refresh, `font-effect` `dp` units, outer border-radius scaling, Lua MVC/5.1/`Shutdown()`/`ElementPtr`, form control/data-binding edge cases, table shrink-to-fit, and direct flex text nodes. |
| [M4: Modern CSS3, Features & First-Class Backends](https://github.com/Zerg-Institute-for-Superior-Software/RmlUi-SZ/milestone/4) | **Open** | **10 / 0** | CSS math (`calc()`/`min()`/`max()`/`clamp()`), full `SDL_GPU` clip masks/shaders/filters/MSAA paired with **SDL-SZ**, native WebGPU backend, opt-in rounded edge AA + shader gradients + dithering, `::before`/`::after`, `letter-spacing` & composite fonts, modern UI events, UA stylesheets & media queries, C++20/23 modules (`rmlui.sz`), and advanced data bindings. |
| [M5: RmlUi-SZ Moonshots & Next-Gen Architecture](https://github.com/Zerg-Institute-for-Superior-Software/RmlUi-SZ/milestone/5) | **Open** | **7 / 0** | Incremental partial layout dirty-subtree engine, native CSS Grid (`display: grid`), zero-alloc frame arenas & SIMD kernels, untrusted RML/RCSS/asset security sandboxing & memory budgets, built-in HarfBuzz/BiDi + MSDF/SDF fonts, X-Ray live UI profiler & deterministic replay, and opt-in local UI Automation IPC bridge. |

---

## Shipped in RmlUi-SZ Engineering Waves (20)

### Wave 3 — M2 Completion (100%): Render Culling, Tiled-GPU Layers & Multi-Backend Draw Batching (`fcfeb43c`..`3763c597`)

| RmlUi-SZ Issue | Milestone | Commit | Summary & Verified Impact |
|---|---|---|---|
| [#16](https://github.com/Zerg-Institute-for-Superior-Software/RmlUi-SZ/issues/16) | M2 | `fcfeb43c` | Added border-box-first viewport/clip-region culling across `Element`, `ElementText`, `ElementImage`, `ElementProgress`, and `ElementEffects`, O(1) `ClipAnchorCache` in `RenderManager`/`ElementUtilities`, lazy deferred stencil clip-mask flushes, `RenderFrameStats` telemetry, tight offscreen layer scissor/renderArea/copy bounds, and tiled-GPU `glInvalidateFramebuffer`/`DiscardResource` hints across GL3/DX12/Vulkan — **`render_scroll_viewport_300`: `2.02×` faster (`92.9 µs → 45.9 µs`), `render_steady_frame_500`: `1.69×` faster (`100.4 µs → 59.4 µs`, `0/0` allocs)**. |
| [#15](https://github.com/Zerg-Institute-for-Superior-Software/RmlUi-SZ/issues/15) | M2 | `3763c597` | Implemented shared backend-agnostic `Rml::Backend::DrawBatcher` (`Backends/RmlUi_Renderer_Batcher.h`) with 1×1 opaque white-texture pipeline unification, translation baking, index rebasing, interned transform tables, consecutive-run coalescing preserving strict premultiplied-alpha painter's order, and per-frame streaming GPU upload rings across **OpenGL 3**, **DirectX 12**, and **Vulkan** (verified with `DrawBatcher` unit tests + 0-warning `/WX` & `-Werror` builds across MSVC, Clang 18, and GCC 13). |

### Wave 2 — M1 Completion (100%) & M2 Atlas, Diagnostics, Fuzzing (`f8b16ba1`..`66141a40`)

| RmlUi-SZ Issue | Milestone | Commit | Summary & Verified Impact |
|---|---|---|---|
| [#10](https://github.com/Zerg-Institute-for-Superior-Software/RmlUi-SZ/issues/10) | M1 | `f8b16ba1` | Eliminated Core static container init/destruction order hazards via `ControlledLifetimeResource` (`StyleSheet` decorator scratch, `DecoratorShader` pool, `SystemInterface` clipboard) and `constexpr` lookup tables; added 3-cycle `Initialise()`/`Shutdown()` zero-leak test. |
| [#3](https://github.com/Zerg-Institute-for-Superior-Software/RmlUi-SZ/issues/3) | M1 | `ec3b27b0` | Hardened Lua element ownership & lifetime safety with tagged `ScriptPtr`, weak-value `_RMLUI_UNIQUE_REFS` identity table, safe RTTI metatable fallbacks, `__script_ptr` type validation, `ObserverPtr`-backed proxies, and external `lua_State` shutdown release (verified with Lua 5.5 + unit tests). |
| [#14](https://github.com/Zerg-Institute-for-Superior-Software/RmlUi-SZ/issues/14) | M2 | `6633ad1d` | Implemented incremental multi-page best-fit shelf-packed font texture atlas allocator (`FontAtlasShelfAllocator` + `FontFaceLayer`) with 1px 4-sided gutters, adaptive 256→1024px page growth, 64-bit byte-size overflow guards, span coalescing on `Free()`, frozen full pages, and 2,500-glyph CJK-scale tests. |
| [#19](https://github.com/Zerg-Institute-for-Superior-Software/RmlUi-SZ/issues/19) | M2 | `9903bf4a` | Added `RMLUI_NODISCARD` (`[[nodiscard]]` on C++17+) across factory, ownership-transferring, and fallible public APIs (`Core`, `Context`, `Element`, `ElementDocument`, `Factory`, `RenderInterface`, `RenderManager`, `FileInterface`, `DataModelHandle`, `StyleSheet`, `ScriptPtr`, `ObserverPtr`) and resolved every ignored return across unit tests, visual tests, and all 21 samples under `/WX` & `-Werror`. |
| [#20](https://github.com/Zerg-Institute-for-Superior-Software/RmlUi-SZ/issues/20) | M2 | `66141a40`+ | Added 5-target libFuzzer + standalone smoke suite (`Tests/Fuzz/`), unified bounds-checked TGA decoder (`Backends/RmlUi_Renderer_TGA.h`, fixing heap over-reads across GL2/GL3/DX11/DX12/VK and 24-bit top-down scanline stride corruption in DX11/DX12/VK), fixed **7 real upstream parser/math bugs caught live during fuzzing** (`PropertyParserTransform::Scan` `memcmp` heap-buffer-overflow, `PropertyParserAnimation`/`Math::Round*ToInteger` non-finite float-to-int UB + `PropertyParserNumber` non-finite guard, `URL::SetURL` empty query crash, `UrlEncode` signed-char UB, `UrlDecode` OOB, `ConstructURL` asserts, `StringUtilities::DecodeRml` lookahead OOB), wired PR ASan+UBSan+LSan fuzz smoke gates, and verified nightly `.github/workflows/rmlui-sz-fuzz.yml` across 21.7M+ libFuzzer executions. |

### Wave 1 — M1 Security/Core Fixes & M2 High-Impact Perf (`8189dbaa`..`1cbb6780`)

| RmlUi-SZ Issue | Milestone | Commit | Summary & Verified Impact |
|---|---|---|---|
| [#1](https://github.com/Zerg-Institute-for-Superior-Software/RmlUi-SZ/issues/1) | M1 | `8189dbaa` | Hardened `LuaEventListener` with registry-ref table pinning, invalid-code stack cleanup, negative `narg` normalization, and `lua_State` validation in both `ProcessEvent` and destructor (`LuaEventListener` unit tests verified with Lua 5.5). |
| [#2](https://github.com/Zerg-Institute-for-Superior-Software/RmlUi-SZ/issues/2) | M1 | `8189dbaa` | Eliminated `DataExpression::Run` UAF when `data-event-*` callbacks destroy the element, document, controller, or data model via lazy stack program snapshots + `ObserverPtr` lifetime tracking (verified under Clang 18 ASan+UBSan+LSan). |
| [#4](https://github.com/Zerg-Institute-for-Superior-Software/RmlUi-SZ/issues/4) | M1 | `38bf13a9` | Hardened DX11 init/error/cleanup across Release & Debug, fixed `samples > 1` MSAA view dimensions, added partial render-target cleanup, fixed `DestroyShaders` dangling-pointer bug, and added `RenderInterface_DX11::IsValid()`. |
| [#5](https://github.com/Zerg-Institute-for-Superior-Software/RmlUi-SZ/issues/5) | M1 | `38bf13a9` | Fixed DX12 `Alloc_As_Placed` silent texture drops by falling back from `UINT64_MAX` small-resource alignment to standard alignment and committed resources when placement fails. |
| [#6](https://github.com/Zerg-Institute-for-Superior-Software/RmlUi-SZ/issues/6) | M1 | `8189dbaa` | Replaced previous `style`-attribute properties, custom properties, and var shorthands on attribute update/removal via lazy `ElementMeta` storage while preserving C++ `SetProperty()` overrides. |
| [#7](https://github.com/Zerg-Institute-for-Superior-Software/RmlUi-SZ/issues/7) | M1 | `38bf13a9` | Applied `min-height`/`max-height` and inline-flex bottom-margin baseline rules to flex containers with no in-flow flex items. |
| [#8](https://github.com/Zerg-Institute-for-Superior-Software/RmlUi-SZ/issues/8) | M1 | `38bf13a9` | Unified `Box` ownership onto `ContainerBox` and persisted final accepted boxes in `SubmitBox` so absolutely positioned children of auto-height flex containers size against final height. |
| [#9](https://github.com/Zerg-Institute-for-Superior-Software/RmlUi-SZ/issues/9) | M1 | `38bf13a9` | Resolved `var()`/var-shorthands in `transition` declarations, tracked `@keyframes` custom property dependencies (direct + shorthand), and included element `inline_properties` in `ResolveKeyFrameProperty`. |
| [#11](https://github.com/Zerg-Institute-for-Superior-Software/RmlUi-SZ/issues/11) | M1 | `8189dbaa` | Rounded premultiplied RGBA channels and opacity-scaled alpha to nearest byte in `Colour::ToPremultiplied` while preserving the `rgb <= alpha` premultiplied invariant. |
| [#12](https://github.com/Zerg-Institute-for-Superior-Software/RmlUi-SZ/issues/12) | M2 | `aa9698c5` | Added thread-local `LayoutMeasureCache` with inline small-bucket storage to memoize shrink-to-fit widths, flex max-content sizes, and formatted content heights — **`layout_flexbox_nested_deep`: `4.47 ms → 276.2 µs` (`16.2×` faster, -94.4% allocs)**. |
| [#13](https://github.com/Zerg-Institute-for-Superior-Software/RmlUi-SZ/issues/13) | M2 | `aa9698c5` | Replaced O(N) backward scan in `word-break: break-word`/`break-all` with `int64_t` exponential probing, UTF-8-safe binary search (`SeekBackwardUTF8` fallback), last-probe reuse, and phantom trailing empty line fix — **`text_wrap_break_word`: `29.13 ms → 1.66 ms` (`17.5×` faster); `text_wrap_break_all`: `3.01×` faster**. |
| [#17](https://github.com/Zerg-Institute-for-Superior-Software/RmlUi-SZ/issues/17) | M2 | `aa9698c5` | Eliminated O(N²) `DataViews` removal & cleanup using flat `UnorderedMap` inline-first element buckets + contiguous variable-name view vectors, reverse-order `DataViewFor` child removal, and zero-copy `DataViewText` builds. |
| [#18](https://github.com/Zerg-Institute-for-Superior-Software/RmlUi-SZ/issues/18) | M2 | `aa9698c5` | Added `Property&&` & `String&&` move overloads to `Element::SetProperty`, `ElementStyle::SetProperty`, `PropertyDictionary::SetProperty`, and `ElementText::SetText` and wired them into hot paths (`Factory`, `Element::AdvanceAnimations`, `DataViewText`). |

---

## M1: Security, Safety & Quick-Win Bugfixes (0 Open / 11 Shipped — Complete)

All 11 Milestone M1 issues (`#1`–`#11`) have shipped across Engineering Waves 1 and 2. See the Wave 1 and Wave 2 tables above for commit SHAs and verified test coverage.

---

## M2: Performance, Layout/Render Efficiency & Diagnostics (0 Open / 9 Shipped — Complete)

All 9 Milestone M2 issues (`#12`–`#20`) have shipped across Engineering Waves 1, 2, and 3. See the Wave 1, Wave 2, and Wave 3 tables above for commit SHAs and verified benchmark/test impact.

---

## M3: RCSS, Text, Platform & Backend Reliability (9)

| RmlUi-SZ Issue | Upstream | Priority | Summary |
|---|---|---|---|
| [#21](https://github.com/Zerg-Institute-for-Superior-Software/RmlUi-SZ/issues/21) | [Issue #750](https://github.com/mikke89/RmlUi/issues/750) | `high` | Fix nested clipped elements clipping incorrectly against ancestor clip regions. |
| [#22](https://github.com/Zerg-Institute-for-Superior-Software/RmlUi-SZ/issues/22) | [PR #620](https://github.com/mikke89/RmlUi/pull/620) | `medium` | Fix animation reversing timing calculation. |
| [#23](https://github.com/Zerg-Institute-for-Superior-Software/RmlUi-SZ/issues/23) | [PR #966](https://github.com/mikke89/RmlUi/pull/966) | `high` | Re-resolve `var()` custom properties when `dp-ratio`, `vw`, `vh`, or `rem` units change. |
| [#24](https://github.com/Zerg-Institute-for-Superior-Software/RmlUi-SZ/issues/24) | [Issue #846](https://github.com/mikke89/RmlUi/issues/846) | `medium` | Support `NumericValue` unit types (including `dp`) and `dp-ratio` scaling in `font-effect`. |
| [#25](https://github.com/Zerg-Institute-for-Superior-Software/RmlUi-SZ/issues/25) | [PR #962](https://github.com/mikke89/RmlUi/pull/962) | `medium` | Fix outer `border-radius` scaling for bordered pill/circle boxes without thick-border artifacts. |
| [#26](https://github.com/Zerg-Institute-for-Superior-Software/RmlUi-SZ/issues/26) | [Issues #993](https://github.com/mikke89/RmlUi/issues/993), [#1025](https://github.com/mikke89/RmlUi/issues/1025), [#390](https://github.com/mikke89/RmlUi/issues/390); [PRs #1057](https://github.com/mikke89/RmlUi/pull/1057), [#1047](https://github.com/mikke89/RmlUi/pull/1047) | `high` | Lua reliability overhaul: MVC bugs, Lua 5.1 gaps, `Rml::Lua::Shutdown()`, custom error handler, `ElementPtr` forwarding. |
| [#27](https://github.com/Zerg-Institute-for-Superior-Software/RmlUi-SZ/issues/27) | [Issues #806](https://github.com/mikke89/RmlUi/issues/806), [#511](https://github.com/mikke89/RmlUi/issues/511), [#801](https://github.com/mikke89/RmlUi/issues/801) | `medium` | Fix `<input type="range">` dynamic min/max initial value, `data-for` inside `<select>`, and hiding `<option>` elements. |
| [#28](https://github.com/Zerg-Institute-for-Superior-Software/RmlUi-SZ/issues/28) | [Issues #909](https://github.com/mikke89/RmlUi/issues/909), [#901](https://github.com/mikke89/RmlUi/issues/901) | `medium` | Fix `QuerySelector` visibility inside `<select>` and `Element::SetClass` inner RML sync. |
| [#29](https://github.com/Zerg-Institute-for-Superior-Software/RmlUi-SZ/issues/29) | [PR #673](https://github.com/mikke89/RmlUi/pull/673), [#940](https://github.com/mikke89/RmlUi/pull/940) | `medium` | Compute shrink-to-fit width for tables and fix flex layout for direct text nodes. |

---

## M4: Modern CSS3, Features & First-Class Backends (10)

| RmlUi-SZ Issue | Upstream | Priority | Summary |
|---|---|---|---|
| [#30](https://github.com/Zerg-Institute-for-Superior-Software/RmlUi-SZ/issues/30) | [PR #983](https://github.com/mikke89/RmlUi/pull/983), [#691](https://github.com/mikke89/RmlUi/issues/691) | `high` | Implement CSS math expressions: `calc()`, `min()`, `max()`, and `clamp()`. |
| [#31](https://github.com/Zerg-Institute-for-Superior-Software/RmlUi-SZ/issues/31) | [PR #989](https://github.com/mikke89/RmlUi/pull/989), [#978](https://github.com/mikke89/RmlUi/issues/978), [#1020](https://github.com/mikke89/RmlUi/pull/1020) | `high` | Full `SDL_GPU` renderer parity (clip masks, shaders, filters, MSAA, optional no-`SDL_image`) + **SDL-SZ** integration. |
| [#32](https://github.com/Zerg-Institute-for-Superior-Software/RmlUi-SZ/issues/32) | [Issue #902](https://github.com/mikke89/RmlUi/issues/902) | `high` | Native WebGPU (Dawn/wgpu) renderer and platform backend. |
| [#33](https://github.com/Zerg-Institute-for-Superior-Software/RmlUi-SZ/issues/33) | [PR #1027](https://github.com/mikke89/RmlUi/pull/1027), [#1001](https://github.com/mikke89/RmlUi/pull/1001), [#939](https://github.com/mikke89/RmlUi/pull/939), [#969](https://github.com/mikke89/RmlUi/issues/969) | `high` | Opt-in edge anti-aliasing for rounded backgrounds/borders, gradient shaders, and GL3 Bayer dithering. |
| [#34](https://github.com/Zerg-Institute-for-Superior-Software/RmlUi-SZ/issues/34) | [Issue #742](https://github.com/mikke89/RmlUi/issues/742), [PR #399](https://github.com/mikke89/RmlUi/pull/399) | `high` | CSS pseudo-elements (`::before` / `::after`) and `content` property. |
| [#35](https://github.com/Zerg-Institute-for-Superior-Software/RmlUi-SZ/issues/35) | [PR #427](https://github.com/mikke89/RmlUi/pull/427), [#500](https://github.com/mikke89/RmlUi/issues/500), [#856](https://github.com/mikke89/RmlUi/pull/856), [#775](https://github.com/mikke89/RmlUi/pull/775) | `high` | CSS `letter-spacing`, composite/multi-family font fallback, and `IsFontFamilyLoaded()`. |
| [#36](https://github.com/Zerg-Institute-for-Superior-Software/RmlUi-SZ/issues/36) | [PR #821](https://github.com/mikke89/RmlUi/pull/821), [#619](https://github.com/mikke89/RmlUi/issues/619), [#855](https://github.com/mikke89/RmlUi/issues/855), [#971](https://github.com/mikke89/RmlUi/issues/971) | `medium` | `focusin`/`focusout`, `mouseenter`/`mouseleave`, keyboard `repeat` flag, and desktop inertial drag+wheel scroll. |
| [#37](https://github.com/Zerg-Institute-for-Superior-Software/RmlUi-SZ/issues/37) | [Issues #879](https://github.com/mikke89/RmlUi/issues/879), [#1007](https://github.com/mikke89/RmlUi/issues/1007), [#506](https://github.com/mikke89/RmlUi/issues/506), [#448](https://github.com/mikke89/RmlUi/issues/448) | `medium` | User Agent stylesheet API, full media query grouping, `animation-fill-mode`, and inline property transitions. |
| [#38](https://github.com/Zerg-Institute-for-Superior-Software/RmlUi-SZ/issues/38) | [Issues #1059](https://github.com/mikke89/RmlUi/issues/1059), [#1060](https://github.com/mikke89/RmlUi/issues/1060); [PR #414](https://github.com/mikke89/RmlUi/pull/414) | `medium` | C++20/23 module support (`rmlui.sz`), public `ElementImage.h`, and `Plugin::OnPreShutdown()`. |
| [#39](https://github.com/Zerg-Institute-for-Superior-Software/RmlUi-SZ/issues/39) | [PRs #547](https://github.com/mikke89/RmlUi/pull/547), [#487](https://github.com/mikke89/RmlUi/pull/487), [#451](https://github.com/mikke89/RmlUi/pull/451) | `medium` | Dynamic array indexing in data addresses, `const` bindings, and struct up/down-casting. |

---

## M5: RmlUi-SZ Moonshots & Next-Gen Architecture (7)

| RmlUi-SZ Issue | Origin | Priority | Summary |
|---|---|---|---|
| [#40](https://github.com/Zerg-Institute-for-Superior-Software/RmlUi-SZ/issues/40) | *RmlUi-SZ Native* + `partial_layout_update` | `high` | Incremental partial layout dirty-subtree engine for sub-millisecond HUD/inventory updates. |
| [#41](https://github.com/Zerg-Institute-for-Superior-Software/RmlUi-SZ/issues/41) | *RmlUi-SZ Native* | `high` | Native CSS Grid layout formatting context (`display: grid`, `grid-template-*`, `fr`, `gap`). |
| [#42](https://github.com/Zerg-Institute-for-Superior-Software/RmlUi-SZ/issues/42) | *RmlUi-SZ Native* | `high` | Zero-allocation hot paths, frame arena/bump layout allocators, and SIMD geometry/color/UTF-8 kernels. |
| [#43](https://github.com/Zerg-Institute-for-Superior-Software/RmlUi-SZ/issues/43) | *RmlUi-SZ Native* | `critical` | Untrusted RML/RCSS/XML/TGA/Font defense-in-depth hardening (depth limits, overflow guards, memory budgets). |
| [#44](https://github.com/Zerg-Institute-for-Superior-Software/RmlUi-SZ/issues/44) | *RmlUi-SZ Native* | `high` | Built-in HarfBuzz/BiDi text shaping option and resolution-independent MSDF/SDF glyph rendering. |
| [#45](https://github.com/Zerg-Institute-for-Superior-Software/RmlUi-SZ/issues/45) | *RmlUi-SZ Native* + `debugger-data-model-explorer` | `high` | RmlUi-SZ X-Ray live performance HUD, Chrome/Perfetto trace export, and deterministic UI snapshot/replay. |
| [#46](https://github.com/Zerg-Institute-for-Superior-Software/RmlUi-SZ/issues/46) | *RmlUi-SZ Native* | `high` | Opt-in local-only UI Automation IPC bridge (DOM/layout/style introspection & synthetic input). |

---

## Subsystem Backlog Epics (3)

| Epic | Scope | Tracked Items |
|---|---|---:|
| [#47](https://github.com/Zerg-Institute-for-Superior-Software/RmlUi-SZ/issues/47) | Core, Elements, Forms & Localization Backlog | 15 |
| [#48](https://github.com/Zerg-Institute-for-Superior-Software/RmlUi-SZ/issues/48) | RCSS, Selectors & Decorators Backlog | 5 |
| [#49](https://github.com/Zerg-Institute-for-Superior-Software/RmlUi-SZ/issues/49) | Backends, Build & Packaging Backlog | 7 |

---

## Upstream Items Verified Already Resolved at Fork Point (`c77e89e5b3`)

To prevent duplicate engineering work, the following recent closed/unmerged PRs and branches were verified as already superseded or merged into upstream `master` prior to fork:

- **UTF-8 optimization** (`#1029`) → superseded by `bc6ea0ec` (`#1040`)
- **Skip hidden documents in `Context::Update`** (`#1024`) → superseded by `3f0414b1` & `d7aaea56`
- **Dirty transform state on visibility change** (`#982`) → landed as `6df503cf`
- **Trailing flex overflow scroll area** (`#941`) → landed as `0ae381e0`
- **RCSS variables & custom properties** (`#937`, `rcss-variables` branch) → landed as `d6e56218` (`#947`)
- **Variable font reload UAF** (`font-face-reload-use-after-free` branch) → landed as `821cbd22`
- **DirectX 12 backend** (`backend-dx12` branch) → landed as `704d27f8`
- **macOS 26 GL2 build fix** (`ci-fix-macos-26` branch) → landed as `3acf1001`
- **SDL_renderer removal** (`remove_sdl_renderer` branch) → landed as `9fbee8a9`
