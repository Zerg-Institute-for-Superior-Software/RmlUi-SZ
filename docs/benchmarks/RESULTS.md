# RmlUi-SZ vs. Upstream RmlUi — Benchmark Results

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="rmlui_sz_vs_upstream_dark.svg">
    <source media="(prefers-color-scheme: light)" srcset="rmlui_sz_vs_upstream_light.svg">
    <img alt="RmlUi-SZ vs Upstream RmlUi Performance Benchmarks" src="rmlui_sz_vs_upstream_light.svg" width="100%">
  </picture>
</p>

## Environment & Methodology

- **RmlUi-SZ**: `6395e7e3cd` (2026-12-28)
- **Upstream RmlUi**: `upstream/master` @ `c77e89e5b3` (2026-12-20)
- **Host**: Windows · 13th Gen Intel(R) Core(TM) i7-13700H (20 logical cores)
- **Build**: Identical CMake `Release` static build (`MSVC x64`, `-DRMLUI_FONT_ENGINE=none`), compiling the exact same public-API `Tests/bench/rmlui_sz_bench.cpp` against both trees.
- **Protocol**: 24 ABBA-interleaved rounds (`upstream → rmlui-sz → rmlui-sz → upstream`), pinned to `CPU 3 (High priority, EcoQoS off)`, reporting median of round p50 latencies.

RmlUi-SZ achieved a **1.92× geometric mean speedup** across 28 benchmarks. It ran faster in 28, stayed within 5% of upstream in 0, and ran slower in 0. The largest speedup was **22.3×** on `text_wrap_break_word`.

## Full Results

| Benchmark | Category | Upstream p50 | RmlUi-SZ p50 | Speedup | Allocs/iter (Up / SZ) |
| --- | --- | ---: | ---: | ---: | ---: |
| `rml_get_inner_rml_serialize` | parse | 92.00 µs | 39.90 µs | **2.31×** | 614 / 17 |
| `rcss_parse_stylesheet_256` | parse | 4.14 ms | 3.24 ms | **1.28×** | 7940 / 4080 |
| `rml_set_inner_rml_100` | parse | 907.0 µs | 751.5 µs | **1.21×** | 3414 / 2730 |
| `rml_load_document_medium` | parse | 649.1 µs | 554.5 µs | **1.17×** | 1682 / 1183 |
| `dom_lookup_class_500` | style | 29.35 µs | 16.35 µs | **1.80×** | 278 / 44 |
| `selector_class_toggle_500` | style | 751.5 µs | 474.4 µs | **1.58×** | 900 / 0 |
| `selector_pseudo_toggle_500` | style | 628.5 µs | 437.5 µs | **1.44×** | 750 / 0 |
| `custom_prop_var_cascade` | style | 510.0 µs | 389.2 µs | **1.31×** | 902 / 302 |
| `selector_query_all_500` | style | 28.80 µs | 22.45 µs | **1.28×** | 33 / 16 |
| `selector_attr_token_500` | style | 31.40 µs | 26.95 µs | **1.17×** | 20 / 15 |
| `layout_flexbox_nested_deep` | layout | 7.39 ms | 363.1 µs | **20.4×** | 28256 / 306 |
| `layout_flexbox_grid_120` | layout | 946.2 µs | 429.6 µs | **2.20×** | 2754 / 130 |
| `layout_table_64x6` | layout | 954.2 µs | 711.4 µs | **1.34×** | 3944 / 103 |
| `layout_block_inline_doc` | layout | 243.6 µs | 184.8 µs | **1.32×** | 1198 / 225 |
| `layout_partial_dirty_leaf` | layout | 589.4 µs | 456.9 µs | **1.29×** | 2057 / 45 |
| `text_wrap_break_word` | text | 40.20 ms | 1.80 ms | **22.3×** | 7228 / 3493 |
| `text_wrap_break_all` | text | 544.0 µs | 130.2 µs | **4.18×** | 542 / 351 |
| `text_utf8_transform_1k` | text | 85.40 µs | 50.40 µs | **1.69×** | 332 / 96 |
| `databind_list_update_200` | databind | 1.20 ms | 968.0 µs | **1.24×** | 2931 / 212 |
| `databind_list_rebuild_200` | databind | 1.40 ms | 1.13 ms | **1.24×** | 3589 / 949 |
| `databind_expr_eval_100` | databind | 299.9 µs | 270.2 µs | **1.11×** | 828 / 311 |
| `mesh_rounded_box_100` | render | 182.6 µs | 53.75 µs | **3.40×** | 1000 / 200 |
| `render_scroll_viewport_300` | render | 150.1 µs | 64.60 µs | **2.32×** | 0 / 12 |
| `mesh_rounded_append_100` | render | 143.2 µs | 63.05 µs | **2.27×** | 38 / 26 |
| `render_steady_frame_500` | render | 169.6 µs | 89.80 µs | **1.89×** | 0 / 0 |
| `render_rounded_borders_100` | render | 505.4 µs | 303.9 µs | **1.66×** | 2730 / 926 |
| `anim_transform_step_100` | anim | 240.9 µs | 180.6 µs | **1.33×** | 600 / 500 |
| `core_string_utf8_ops` | anim | 1.40 µs | 1.10 µs | **1.27×** | 9 / 4 |

## Reproducing Locally

```bash
python Tests/bench/compare_upstream.py --update-readme --rounds 24 --pin-cpu 3
```
