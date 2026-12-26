# RmlUi-SZ vs. Upstream RmlUi — Benchmark Results

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="rmlui_sz_vs_upstream_dark.svg">
    <source media="(prefers-color-scheme: light)" srcset="rmlui_sz_vs_upstream_light.svg">
    <img alt="RmlUi-SZ vs Upstream RmlUi Performance Benchmarks" src="rmlui_sz_vs_upstream_light.svg" width="100%">
  </picture>
</p>

## Environment & Methodology

- **RmlUi-SZ**: `aa9698c54b` (2026-12-26)
- **Upstream RmlUi**: `upstream/master` @ `c77e89e5b3` (2026-12-20)
- **Host**: Windows · 13th Gen Intel(R) Core(TM) i7-13700H (20 logical cores)
- **Build**: Identical CMake `Release` static build (`MSVC x64`, `-DRMLUI_FONT_ENGINE=none`), compiling the exact same public-API `Tests/bench/rmlui_sz_bench.cpp` against both trees.
- **Protocol**: 5 ABBA-interleaved rounds (`upstream → rmlui-sz → rmlui-sz → upstream`), pinned to `CPU 0 (High priority, EcoQoS off)`, reporting median of round p50 latencies.
- **Summary**: **1.33×** geometric mean speedup across 24 benchmarks (**17.5×** peak on `text_wrap_break_word`; 4 faster, 20 parity within ±5%, 0 slower; 2/24 zero steady-state allocations).

## Full Results

| Benchmark | Category | Upstream p50 | RmlUi-SZ p50 | Speedup | Allocs/iter (Up / SZ) |
| --- | --- | ---: | ---: | ---: | ---: |
| `rcss_parse_stylesheet_256` | parse | 2.56 ms | 2.57 ms | 1.00× | 7940 / 7940 |
| `rml_load_document_medium` | parse | 384.9 µs | 386.8 µs | 1.00× | 1682 / 1682 |
| `rml_set_inner_rml_100` | parse | 532.1 µs | 540.3 µs | 0.98× | 3414 / 3414 |
| `rml_get_inner_rml_serialize` | parse | 59.10 µs | 60.40 µs | 0.98× | 614 / 614 |
| `selector_class_toggle_500` | style | 467.9 µs | 457.8 µs | 1.02× | 900 / 900 |
| `selector_pseudo_toggle_500` | style | 439.8 µs | 434.1 µs | 1.01× | 750 / 750 |
| `custom_prop_var_cascade` | style | 322.2 µs | 321.3 µs | 1.00× | 902 / 902 |
| `selector_query_all_500` | style | 17.20 µs | 17.40 µs | 0.99× | 33 / 33 |
| `layout_flexbox_nested_deep` | layout | 4.47 ms | 276.2 µs | **16.2×** | 28256 / 1586 |
| `layout_partial_dirty_leaf` | layout | 344.2 µs | 340.8 µs | 1.01× | 2057 / 2057 |
| `layout_table_64x6` | layout | 557.8 µs | 557.5 µs | 1.00× | 3944 / 3944 |
| `layout_block_inline_doc` | layout | 138.9 µs | 139.7 µs | 0.99× | 1198 / 1198 |
| `layout_flexbox_grid_120` | layout | 559.3 µs | 567.1 µs | 0.99× | 2754 / 2754 |
| `text_wrap_break_word` | text | 29.13 ms | 1.66 ms | **17.5×** | 7228 / 7192 |
| `text_wrap_break_all` | text | 364.6 µs | 121.2 µs | **3.01×** | 542 / 530 |
| `text_utf8_transform_1k` | text | 47.00 µs | 47.90 µs | 0.98× | 332 / 331 |
| `databind_expr_eval_100` | databind | 174.6 µs | 174.7 µs | 1.00× | 828 / 814 |
| `databind_list_rebuild_200` | databind | 968.0 µs | 973.5 µs | 0.99× | 3589 / 3577 |
| `databind_list_update_200` | databind | 685.6 µs | 694.5 µs | 0.99× | 2931 / 2915 |
| `render_scroll_viewport_300` | render | 93.50 µs | 92.00 µs | 1.02× | 0 / 0 |
| `render_rounded_borders_100` | render | 294.8 µs | 294.4 µs | 1.00× | 2730 / 2730 |
| `render_steady_frame_500` | render | 100.4 µs | 104.8 µs | 0.96× | 0 / 0 |
| `core_string_utf8_ops` | anim | 1.00 µs | 900 ns | **1.11×** | 9 / 9 |
| `anim_transform_step_100` | anim | 145.8 µs | 142.4 µs | 1.02× | 600 / 600 |

## Reproducing Locally

```bash
python Tests/bench/compare_upstream.py --update-readme
```
