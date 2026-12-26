# RmlUi-SZ vs. Upstream RmlUi — Benchmark Results

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="rmlui_sz_vs_upstream_dark.svg">
    <source media="(prefers-color-scheme: light)" srcset="rmlui_sz_vs_upstream_light.svg">
    <img alt="RmlUi-SZ vs Upstream RmlUi Performance Benchmarks" src="rmlui_sz_vs_upstream_light.svg" width="100%">
  </picture>
</p>

## Environment & Methodology

- **RmlUi-SZ**: `f5c446ea45` (2026-12-26)
- **Upstream RmlUi**: `upstream/master` @ `c77e89e5b3` (2026-12-20)
- **Host**: Windows · 13th Gen Intel(R) Core(TM) i7-13700H (20 logical cores)
- **Build**: Identical CMake `Release` static build (`MSVC x64`, `-DRMLUI_FONT_ENGINE=none`), compiling the exact same public-API `Tests/bench/rmlui_sz_bench.cpp` against both trees.
- **Protocol**: 5 ABBA-interleaved rounds (`upstream → rmlui-sz → rmlui-sz → upstream`), pinned to `CPU 0 (High priority, EcoQoS off)`, reporting median of round p50 latencies.
- **Summary**: **1.01×** geometric mean speedup across 24 benchmarks (**1.06×** peak on `text_utf8_transform_1k`; 1 faster, 23 parity within ±5%, 0 slower; 2/24 zero steady-state allocations).

## Full Results

| Benchmark | Category | Upstream p50 | RmlUi-SZ p50 | Speedup | Allocs/iter (Up / SZ) |
| --- | --- | ---: | ---: | ---: | ---: |
| `rml_load_document_medium` | parse | 400.7 µs | 392.1 µs | 1.02× | 1682 / 1682 |
| `rml_get_inner_rml_serialize` | parse | 60.80 µs | 60.50 µs | 1.00× | 614 / 614 |
| `rml_set_inner_rml_100` | parse | 547.3 µs | 547.8 µs | 1.00× | 3414 / 3414 |
| `rcss_parse_stylesheet_256` | parse | 2.72 ms | 2.80 ms | 0.97× | 7940 / 7940 |
| `selector_class_toggle_500` | style | 472.8 µs | 467.8 µs | 1.01× | 900 / 900 |
| `selector_pseudo_toggle_500` | style | 443.5 µs | 440.5 µs | 1.01× | 750 / 750 |
| `selector_query_all_500` | style | 17.70 µs | 17.60 µs | 1.01× | 33 / 33 |
| `custom_prop_var_cascade` | style | 328.0 µs | 328.5 µs | 1.00× | 902 / 902 |
| `layout_block_inline_doc` | layout | 143.2 µs | 137.5 µs | 1.04× | 1198 / 1198 |
| `layout_partial_dirty_leaf` | layout | 346.2 µs | 340.0 µs | 1.02× | 2057 / 2057 |
| `layout_table_64x6` | layout | 574.2 µs | 567.4 µs | 1.01× | 3944 / 3944 |
| `layout_flexbox_grid_120` | layout | 554.8 µs | 560.9 µs | 0.99× | 2754 / 2754 |
| `layout_flexbox_nested_deep` | layout | 4.40 ms | 4.45 ms | 0.99× | 28256 / 28256 |
| `text_utf8_transform_1k` | text | 52.20 µs | 49.40 µs | **1.06×** | 332 / 332 |
| `text_wrap_break_all` | text | 375.8 µs | 371.3 µs | 1.01× | 542 / 542 |
| `text_wrap_break_word` | text | 30.44 ms | 30.19 ms | 1.01× | 7228 / 7228 |
| `databind_list_update_200` | databind | 719.8 µs | 690.3 µs | 1.04× | 2931 / 2931 |
| `databind_list_rebuild_200` | databind | 1.00 ms | 964.1 µs | 1.04× | 3589 / 3589 |
| `databind_expr_eval_100` | databind | 178.2 µs | 176.2 µs | 1.01× | 828 / 828 |
| `render_steady_frame_500` | render | 106.1 µs | 105.5 µs | 1.01× | 0 / 0 |
| `render_rounded_borders_100` | render | 301.2 µs | 300.1 µs | 1.00× | 2730 / 2730 |
| `render_scroll_viewport_300` | render | 94.40 µs | 94.30 µs | 1.00× | 0 / 0 |
| `anim_transform_step_100` | anim | 146.2 µs | 145.2 µs | 1.01× | 600 / 600 |
| `core_string_utf8_ops` | anim | 900 ns | 900 ns | 1.00× | 9 / 9 |

## Reproducing Locally

```bash
python Tests/bench/compare_upstream.py --update-readme
```
