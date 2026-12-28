# RmlUi-SZ vs. Upstream RmlUi — Benchmark Results

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="rmlui_sz_vs_upstream_dark.svg">
    <source media="(prefers-color-scheme: light)" srcset="rmlui_sz_vs_upstream_light.svg">
    <img alt="RmlUi-SZ vs Upstream RmlUi Performance Benchmarks" src="rmlui_sz_vs_upstream_light.svg" width="100%">
  </picture>
</p>

## Environment & Methodology

- **RmlUi-SZ**: `f40fa859c8` (2026-12-28)
- **Upstream RmlUi**: `upstream/master` @ `c77e89e5b3` (2026-12-20)
- **Host**: Windows · 13th Gen Intel(R) Core(TM) i7-13700H (20 logical cores)
- **Build**: Identical CMake `Release` static build (`MSVC x64`, `-DRMLUI_FONT_ENGINE=none`), compiling the exact same public-API `Tests/bench/rmlui_sz_bench.cpp` against both trees.
- **Protocol**: 11 ABBA-interleaved rounds (`upstream → rmlui-sz → rmlui-sz → upstream`), pinned to `CPU 3 (High priority, EcoQoS off)`, reporting median of round p50 latencies.

RmlUi-SZ achieved a **1.59× geometric mean speedup** across 28 benchmarks. It ran faster in 14, stayed within 5% of upstream in 12, and ran slower in 2. The largest speedup was **17.8×** on `text_wrap_break_word`.

## Full Results

| Benchmark | Category | Upstream p50 | RmlUi-SZ p50 | Speedup | Allocs/iter (Up / SZ) |
| --- | --- | ---: | ---: | ---: | ---: |
| `rml_get_inner_rml_serialize` | parse | 83.10 µs | 40.20 µs | **2.07×** | 614 / 17 |
| `rml_load_document_medium` | parse | 644.3 µs | 654.3 µs | 0.98× | 1682 / 1682 |
| `rml_set_inner_rml_100` | parse | 898.0 µs | 915.7 µs | 0.98× | 3414 / 3414 |
| `rcss_parse_stylesheet_256` | parse | 4.32 ms | 4.45 ms | 0.97× | 7940 / 7940 |
| `dom_lookup_class_500` | style | 29.80 µs | 15.00 µs | **1.99×** | 278 / 44 |
| `selector_pseudo_toggle_500` | style | 625.4 µs | 614.0 µs | 1.02× | 750 / 750 |
| `selector_attr_token_500` | style | 28.60 µs | 28.10 µs | 1.02× | 20 / 20 |
| `selector_class_toggle_500` | style | 751.4 µs | 763.2 µs | 0.98× | 900 / 900 |
| `custom_prop_var_cascade` | style | 510.4 µs | 523.7 µs | 0.97× | 902 / 902 |
| `selector_query_all_500` | style | 25.10 µs | 27.00 µs | 0.93× | 33 / 33 |
| `layout_flexbox_nested_deep` | layout | 6.36 ms | 425.7 µs | **14.9×** | 28256 / 1554 |
| `layout_block_inline_doc` | layout | 233.0 µs | 193.0 µs | **1.21×** | 1198 / 874 |
| `layout_partial_dirty_leaf` | layout | 577.7 µs | 575.4 µs | 1.00× | 2057 / 2057 |
| `layout_table_64x6` | layout | 918.6 µs | 928.2 µs | 0.99× | 3944 / 3944 |
| `layout_flexbox_grid_120` | layout | 882.6 µs | 968.1 µs | 0.91× | 2754 / 2754 |
| `text_wrap_break_word` | text | 38.95 ms | 2.18 ms | **17.8×** | 7228 / 6840 |
| `text_wrap_break_all` | text | 517.0 µs | 171.4 µs | **3.02×** | 542 / 506 |
| `text_utf8_transform_1k` | text | 80.60 µs | 53.40 µs | **1.51×** | 332 / 119 |
| `databind_list_rebuild_200` | databind | 1.73 ms | 1.38 ms | **1.25×** | 3589 / 3577 |
| `databind_expr_eval_100` | databind | 300.6 µs | 293.7 µs | 1.02× | 828 / 814 |
| `databind_list_update_200` | databind | 1.26 ms | 1.25 ms | 1.01× | 2931 / 2915 |
| `mesh_rounded_box_100` | render | 176.9 µs | 51.20 µs | **3.46×** | 1000 / 200 |
| `mesh_rounded_append_100` | render | 141.9 µs | 55.50 µs | **2.56×** | 38 / 26 |
| `render_scroll_viewport_300` | render | 148.7 µs | 61.10 µs | **2.43×** | 0 / 12 |
| `render_steady_frame_500` | render | 165.1 µs | 87.00 µs | **1.90×** | 0 / 0 |
| `render_rounded_borders_100` | render | 459.1 µs | 324.2 µs | **1.42×** | 2730 / 1430 |
| `core_string_utf8_ops` | anim | 1.40 µs | 1.10 µs | **1.27×** | 9 / 6 |
| `anim_transform_step_100` | anim | 240.9 µs | 231.9 µs | 1.04× | 600 / 600 |

## Reproducing Locally

```bash
python Tests/bench/compare_upstream.py --update-readme --rounds 11 --pin-cpu 3
```
