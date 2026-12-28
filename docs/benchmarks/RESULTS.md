# RmlUi-SZ vs. Upstream RmlUi — Benchmark Results

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="rmlui_sz_vs_upstream_dark.svg">
    <source media="(prefers-color-scheme: light)" srcset="rmlui_sz_vs_upstream_light.svg">
    <img alt="RmlUi-SZ vs Upstream RmlUi Performance Benchmarks" src="rmlui_sz_vs_upstream_light.svg" width="100%">
  </picture>
</p>

## Environment & Methodology

- **RmlUi-SZ**: `f0cef98ec5` (2026-12-28)
- **Upstream RmlUi**: `upstream/master` @ `c77e89e5b3` (2026-12-20)
- **Host**: Windows · 13th Gen Intel(R) Core(TM) i7-13700H (20 logical cores)
- **Build**: Identical CMake `Release` static build (`MSVC x64`, `-DRMLUI_FONT_ENGINE=none`), compiling the exact same public-API `Tests/bench/rmlui_sz_bench.cpp` against both trees.
- **Protocol**: 24 ABBA-interleaved rounds (`upstream → rmlui-sz → rmlui-sz → upstream`), pinned to `CPU 3 (High priority, EcoQoS off)`, reporting median of round p50 latencies.

RmlUi-SZ achieved a **1.83× geometric mean speedup** across 28 benchmarks. It ran faster in 26, stayed within 5% of upstream in 2, and ran slower in 0. The largest speedup was **22.4×** on `text_wrap_break_word`.

## Full Results

| Benchmark | Category | Upstream p50 | RmlUi-SZ p50 | Speedup | Allocs/iter (Up / SZ) |
| --- | --- | ---: | ---: | ---: | ---: |
| `rml_get_inner_rml_serialize` | parse | 55.25 µs | 28.10 µs | **1.97×** | 614 / 17 |
| `rcss_parse_stylesheet_256` | parse | 2.85 ms | 2.14 ms | **1.33×** | 7940 / 4083 |
| `rml_set_inner_rml_100` | parse | 531.5 µs | 461.6 µs | **1.15×** | 3414 / 2915 |
| `rml_load_document_medium` | parse | 382.9 µs | 380.7 µs | 1.01× | 1682 / 1426 |
| `dom_lookup_class_500` | style | 17.20 µs | 9.35 µs | **1.84×** | 278 / 44 |
| `selector_pseudo_toggle_500` | style | 424.9 µs | 265.9 µs | **1.60×** | 750 / 0 |
| `selector_class_toggle_500` | style | 449.6 µs | 286.1 µs | **1.57×** | 900 / 0 |
| `selector_query_all_500` | style | 19.40 µs | 13.80 µs | **1.41×** | 33 / 16 |
| `custom_prop_var_cascade` | style | 302.5 µs | 226.6 µs | **1.34×** | 902 / 302 |
| `selector_attr_token_500` | style | 20.10 µs | 18.85 µs | **1.07×** | 20 / 15 |
| `layout_flexbox_nested_deep` | layout | 4.31 ms | 216.4 µs | **19.9×** | 28256 / 306 |
| `layout_flexbox_grid_120` | layout | 554.1 µs | 254.1 µs | **2.18×** | 2754 / 130 |
| `layout_block_inline_doc` | layout | 141.9 µs | 107.2 µs | **1.32×** | 1198 / 225 |
| `layout_table_64x6` | layout | 564.3 µs | 428.3 µs | **1.32×** | 3944 / 103 |
| `layout_partial_dirty_leaf` | layout | 348.3 µs | 267.4 µs | **1.30×** | 2057 / 45 |
| `text_wrap_break_word` | text | 27.22 ms | 1.21 ms | **22.4×** | 7228 / 3493 |
| `text_wrap_break_all` | text | 320.6 µs | 95.70 µs | **3.35×** | 542 / 351 |
| `text_utf8_transform_1k` | text | 50.80 µs | 30.95 µs | **1.64×** | 332 / 96 |
| `databind_list_update_200` | databind | 709.1 µs | 568.4 µs | **1.25×** | 2931 / 212 |
| `databind_list_rebuild_200` | databind | 991.5 µs | 876.2 µs | **1.13×** | 3589 / 989 |
| `databind_expr_eval_100` | databind | 174.9 µs | 160.4 µs | **1.09×** | 828 / 311 |
| `mesh_rounded_box_100` | render | 106.0 µs | 31.55 µs | **3.36×** | 1000 / 200 |
| `render_scroll_viewport_300` | render | 88.10 µs | 46.00 µs | **1.92×** | 0 / 12 |
| `mesh_rounded_append_100` | render | 84.45 µs | 45.25 µs | **1.87×** | 38 / 26 |
| `render_steady_frame_500` | render | 99.70 µs | 61.45 µs | **1.62×** | 0 / 0 |
| `render_rounded_borders_100` | render | 295.2 µs | 185.2 µs | **1.59×** | 2730 / 926 |
| `core_string_utf8_ops` | anim | 800 ns | 600 ns | **1.33×** | 9 / 4 |
| `anim_transform_step_100` | anim | 140.8 µs | 139.3 µs | 1.01× | 600 / 600 |

## Reproducing Locally

```bash
python Tests/bench/compare_upstream.py --update-readme --rounds 24 --pin-cpu 3
```
