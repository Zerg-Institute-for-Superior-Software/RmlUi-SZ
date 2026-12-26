# RmlUi-SZ vs. Upstream RmlUi — Benchmark Results

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="rmlui_sz_vs_upstream_dark.svg">
    <source media="(prefers-color-scheme: light)" srcset="rmlui_sz_vs_upstream_light.svg">
    <img alt="RmlUi-SZ vs Upstream RmlUi Performance Benchmarks" src="rmlui_sz_vs_upstream_light.svg" width="100%">
  </picture>
</p>

## Environment & Methodology

- **RmlUi-SZ**: `3763c5979b` (2026-12-26)
- **Upstream RmlUi**: `upstream/master` @ `c77e89e5b3` (2026-12-20)
- **Host**: Windows · 13th Gen Intel(R) Core(TM) i7-13700H (20 logical cores)
- **Build**: Identical CMake `Release` static build (`MSVC x64`, `-DRMLUI_FONT_ENGINE=none`), compiling the exact same public-API `Tests/bench/rmlui_sz_bench.cpp` against both trees.
- **Protocol**: 5 ABBA-interleaved rounds (`upstream → rmlui-sz → rmlui-sz → upstream`), pinned to `CPU 3 (High priority, EcoQoS off)`, reporting median of round p50 latencies.
- **Summary**: **1.41×** geometric mean speedup across 24 benchmarks (**20.3×** peak on `text_wrap_break_word`; 6 faster, 18 parity within ±5%, 0 slower; 1/24 zero steady-state allocations).

## Full Results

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

## Reproducing Locally

```bash
python Tests/bench/compare_upstream.py --update-readme
```
