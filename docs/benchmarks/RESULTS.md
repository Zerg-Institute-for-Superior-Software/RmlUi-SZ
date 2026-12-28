# RmlUi-SZ vs. Upstream RmlUi — Benchmark Results

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="rmlui_sz_vs_upstream_dark.svg">
    <source media="(prefers-color-scheme: light)" srcset="rmlui_sz_vs_upstream_light.svg">
    <img alt="RmlUi-SZ vs Upstream RmlUi Performance Benchmarks" src="rmlui_sz_vs_upstream_light.svg" width="100%">
  </picture>
</p>

## Environment & Methodology

- **RmlUi-SZ**: `65d863768b` (2026-12-28)
- **Upstream RmlUi**: `upstream/master` @ `c77e89e5b3` (2026-12-20)
- **Host**: Windows · 13th Gen Intel(R) Core(TM) i7-13700H (20 logical cores)
- **Build**: Identical CMake `Release` static build (`MSVC x64`, `-DRMLUI_FONT_ENGINE=none`), compiling the exact same public-API `Tests/bench/rmlui_sz_bench.cpp` against both trees.
- **Protocol**: 24 ABBA-interleaved rounds (`upstream → rmlui-sz → rmlui-sz → upstream`), pinned to `CPU 3 (High priority, EcoQoS off)`, reporting median of round p50 latencies.

RmlUi-SZ achieved a **1.83× geometric mean speedup** across 28 benchmarks. It ran faster in 23, stayed within 5% of upstream in 2, and ran slower in 3. The largest speedup was **25.4×** on `text_wrap_break_word`.

## Full Results

| Benchmark | Category | Upstream p50 | RmlUi-SZ p50 | Speedup | Allocs/iter (Up / SZ) |
| --- | --- | ---: | ---: | ---: | ---: |
| `rml_get_inner_rml_serialize` | parse | 55.25 µs | 27.95 µs | **1.98×** | 614 / 17 |
| `rml_load_document_medium` | parse | 513.8 µs | 535.8 µs | 0.96× | 1682 / 1682 |
| `rml_set_inner_rml_100` | parse | 551.4 µs | 584.0 µs | 0.94× | 3414 / 3414 |
| `rcss_parse_stylesheet_256` | parse | 3.28 ms | 3.53 ms | 0.93× | 7940 / 7940 |
| `dom_lookup_class_500` | style | 17.30 µs | 9.50 µs | **1.82×** | 278 / 44 |
| `selector_query_all_500` | style | 19.30 µs | 14.50 µs | **1.33×** | 33 / 16 |
| `custom_prop_var_cascade` | style | 301.1 µs | 230.7 µs | **1.30×** | 902 / 302 |
| `selector_pseudo_toggle_500` | style | 420.2 µs | 374.1 µs | **1.12×** | 750 / 300 |
| `selector_attr_token_500` | style | 20.15 µs | 18.75 µs | **1.07×** | 20 / 15 |
| `selector_class_toggle_500` | style | 455.3 µs | 552.0 µs | 0.82× | 900 / 300 |
| `layout_flexbox_nested_deep` | layout | 4.74 ms | 279.5 µs | **17.0×** | 28256 / 306 |
| `layout_flexbox_grid_120` | layout | 626.8 µs | 258.7 µs | **2.42×** | 2754 / 130 |
| `layout_table_64x6` | layout | 586.9 µs | 433.2 µs | **1.35×** | 3944 / 103 |
| `layout_block_inline_doc` | layout | 145.4 µs | 116.0 µs | **1.25×** | 1198 / 225 |
| `layout_partial_dirty_leaf` | layout | 351.6 µs | 287.9 µs | **1.22×** | 2057 / 45 |
| `text_wrap_break_word` | text | 35.28 ms | 1.39 ms | **25.4×** | 7228 / 3497 |
| `text_wrap_break_all` | text | 541.9 µs | 102.5 µs | **5.29×** | 542 / 354 |
| `text_utf8_transform_1k` | text | 67.60 µs | 33.25 µs | **2.03×** | 332 / 96 |
| `databind_list_rebuild_200` | databind | 1.21 ms | 883.9 µs | **1.36×** | 3589 / 1009 |
| `databind_list_update_200` | databind | 735.5 µs | 598.5 µs | **1.23×** | 2931 / 212 |
| `databind_expr_eval_100` | databind | 177.3 µs | 161.2 µs | **1.10×** | 828 / 311 |
| `mesh_rounded_box_100` | render | 122.0 µs | 32.25 µs | **3.78×** | 1000 / 200 |
| `mesh_rounded_append_100` | render | 142.1 µs | 51.65 µs | **2.75×** | 38 / 26 |
| `render_rounded_borders_100` | render | 410.0 µs | 185.7 µs | **2.21×** | 2730 / 926 |
| `render_scroll_viewport_300` | render | 88.55 µs | 47.45 µs | **1.87×** | 0 / 12 |
| `render_steady_frame_500` | render | 101.5 µs | 60.45 µs | **1.68×** | 0 / 0 |
| `core_string_utf8_ops` | anim | 1.00 µs | 700 ns | **1.43×** | 9 / 4 |
| `anim_transform_step_100` | anim | 145.0 µs | 140.4 µs | 1.03× | 600 / 600 |

## Reproducing Locally

```bash
python Tests/bench/compare_upstream.py --update-readme --rounds 24 --pin-cpu 3
```
