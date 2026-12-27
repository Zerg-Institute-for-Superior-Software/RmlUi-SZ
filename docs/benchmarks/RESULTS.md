# RmlUi-SZ vs. Upstream RmlUi — Benchmark Results

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="rmlui_sz_vs_upstream_dark.svg">
    <source media="(prefers-color-scheme: light)" srcset="rmlui_sz_vs_upstream_light.svg">
    <img alt="RmlUi-SZ vs Upstream RmlUi Performance Benchmarks" src="rmlui_sz_vs_upstream_light.svg" width="100%">
  </picture>
</p>

## Environment & Methodology

- **RmlUi-SZ**: `5e0fd89e79` (2026-12-27)
- **Upstream RmlUi**: `upstream/master` @ `c77e89e5b3` (2026-12-20)
- **Host**: Windows · 13th Gen Intel(R) Core(TM) i7-13700H (20 logical cores)
- **Build**: Identical CMake `Release` static build (`MSVC x64`, `-DRMLUI_FONT_ENGINE=none`), compiling the exact same public-API `Tests/bench/rmlui_sz_bench.cpp` against both trees.
- **Protocol**: 11 ABBA-interleaved rounds (`upstream → rmlui-sz → rmlui-sz → upstream`), pinned to `CPU 3 (High priority, EcoQoS off)`, reporting median of round p50 latencies.

RmlUi-SZ achieved a **1.51× geometric mean speedup** across 26 benchmarks. It ran faster in 15, stayed within 5% of upstream in 8, and ran slower in 3. The largest speedup was **22.4×** on `text_wrap_break_word`.

## Full Results

| Benchmark | Category | Upstream p50 | RmlUi-SZ p50 | Speedup | Allocs/iter (Up / SZ) |
| --- | --- | ---: | ---: | ---: | ---: |
| `rml_get_inner_rml_serialize` | parse | 55.00 µs | 30.00 µs | **1.83×** | 614 / 17 |
| `rml_set_inner_rml_100` | parse | 750.3 µs | 568.6 µs | **1.32×** | 3414 / 3414 |
| `rcss_parse_stylesheet_256` | parse | 3.55 ms | 3.10 ms | **1.15×** | 7940 / 7940 |
| `rml_load_document_medium` | parse | 458.2 µs | 407.6 µs | **1.12×** | 1682 / 1682 |
| `dom_lookup_class_500` | style | 24.80 µs | 8.90 µs | **2.79×** | 278 / 44 |
| `selector_class_toggle_500` | style | 592.4 µs | 474.4 µs | **1.25×** | 900 / 900 |
| `selector_query_all_500` | style | 19.30 µs | 19.10 µs | 1.01× | 33 / 33 |
| `selector_attr_token_500` | style | 20.20 µs | 20.80 µs | 0.97× | 20 / 20 |
| `selector_pseudo_toggle_500` | style | 431.5 µs | 447.4 µs | 0.96× | 750 / 750 |
| `custom_prop_var_cascade` | style | 312.8 µs | 437.0 µs | 0.72× | 902 / 902 |
| `layout_flexbox_nested_deep` | layout | 5.59 ms | 390.1 µs | **14.3×** | 28256 / 1554 |
| `layout_block_inline_doc` | layout | 230.2 µs | 134.4 µs | **1.71×** | 1198 / 874 |
| `layout_flexbox_grid_120` | layout | 627.6 µs | 581.8 µs | **1.08×** | 2754 / 2754 |
| `layout_partial_dirty_leaf` | layout | 370.9 µs | 357.2 µs | 1.04× | 2057 / 2057 |
| `layout_table_64x6` | layout | 590.2 µs | 732.7 µs | 0.81× | 3944 / 3944 |
| `text_wrap_break_word` | text | 30.95 ms | 1.38 ms | **22.4×** | 7228 / 6840 |
| `text_wrap_break_all` | text | 330.2 µs | 114.9 µs | **2.87×** | 542 / 506 |
| `text_utf8_transform_1k` | text | 51.20 µs | 38.10 µs | **1.34×** | 332 / 119 |
| `databind_list_rebuild_200` | databind | 1.20 ms | 988.4 µs | **1.22×** | 3589 / 3577 |
| `databind_list_update_200` | databind | 790.5 µs | 782.3 µs | 1.01× | 2931 / 2915 |
| `databind_expr_eval_100` | databind | 179.4 µs | 177.7 µs | 1.01× | 828 / 814 |
| `render_scroll_viewport_300` | render | 90.30 µs | 47.10 µs | **1.92×** | 0 / 14 |
| `render_steady_frame_500` | render | 98.40 µs | 61.70 µs | **1.59×** | 0 / 0 |
| `render_rounded_borders_100` | render | 295.1 µs | 319.1 µs | 0.92× | 2730 / 2510 |
| `core_string_utf8_ops` | anim | 900 ns | 900 ns | 1.00× | 9 / 6 |
| `anim_transform_step_100` | anim | 145.3 µs | 148.4 µs | 0.98× | 600 / 600 |

## Reproducing Locally

```bash
python Tests/bench/compare_upstream.py --update-readme --rounds 11 --pin-cpu 3
```
