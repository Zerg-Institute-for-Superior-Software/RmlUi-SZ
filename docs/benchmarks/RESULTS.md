# RmlUi-SZ vs. Upstream RmlUi — Benchmark Results

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="rmlui_sz_vs_upstream_dark.svg">
    <source media="(prefers-color-scheme: light)" srcset="rmlui_sz_vs_upstream_light.svg">
    <img alt="RmlUi-SZ vs Upstream RmlUi Performance Benchmarks" src="rmlui_sz_vs_upstream_light.svg" width="100%">
  </picture>
</p>

## Environment & Methodology

- **RmlUi-SZ**: `6abbac9b09` (2026-12-28)
- **Upstream RmlUi**: `upstream/master` @ `c77e89e5b3` (2026-12-20)
- **Host**: Windows · 13th Gen Intel(R) Core(TM) i7-13700H (20 logical cores)
- **Build**: Identical CMake `Release` static build (`MSVC x64`, `-DRMLUI_FONT_ENGINE=none`), compiling the exact same public-API `Tests/bench/rmlui_sz_bench.cpp` against both trees.
- **Protocol**: 11 ABBA-interleaved rounds (`upstream → rmlui-sz → rmlui-sz → upstream`), pinned to `CPU 3 (High priority, EcoQoS off)`, reporting median of round p50 latencies.

RmlUi-SZ achieved a **1.56× geometric mean speedup** across 28 benchmarks. It ran faster in 16, stayed within 5% of upstream in 7, and ran slower in 5. The largest speedup was **15.2×** on `text_wrap_break_word`.

## Full Results

| Benchmark | Category | Upstream p50 | RmlUi-SZ p50 | Speedup | Allocs/iter (Up / SZ) |
| --- | --- | ---: | ---: | ---: | ---: |
| `rml_get_inner_rml_serialize` | parse | 92.20 µs | 36.80 µs | **2.51×** | 614 / 17 |
| `rml_set_inner_rml_100` | parse | 857.3 µs | 822.1 µs | 1.04× | 3414 / 3414 |
| `rcss_parse_stylesheet_256` | parse | 3.91 ms | 3.91 ms | 1.00× | 7940 / 7940 |
| `rml_load_document_medium` | parse | 627.2 µs | 656.6 µs | 0.96× | 1682 / 1682 |
| `dom_lookup_class_500` | style | 28.80 µs | 9.20 µs | **3.13×** | 278 / 44 |
| `selector_query_all_500` | style | 19.90 µs | 15.00 µs | **1.33×** | 33 / 16 |
| `selector_pseudo_toggle_500` | style | 575.6 µs | 579.2 µs | 0.99× | 750 / 750 |
| `selector_class_toggle_500` | style | 735.8 µs | 745.4 µs | 0.99× | 900 / 900 |
| `selector_attr_token_500` | style | 20.20 µs | 21.90 µs | 0.92× | 20 / 15 |
| `custom_prop_var_cascade` | style | 385.3 µs | 515.4 µs | 0.75× | 902 / 902 |
| `layout_flexbox_nested_deep` | layout | 5.77 ms | 436.3 µs | **13.2×** | 28256 / 1386 |
| `layout_flexbox_grid_120` | layout | 851.3 µs | 515.0 µs | **1.65×** | 2754 / 1331 |
| `layout_table_64x6` | layout | 919.0 µs | 829.5 µs | **1.11×** | 3944 / 3944 |
| `layout_block_inline_doc` | layout | 202.4 µs | 221.6 µs | 0.91× | 1198 / 874 |
| `layout_partial_dirty_leaf` | layout | 445.9 µs | 593.3 µs | 0.75× | 2057 / 2057 |
| `text_wrap_break_word` | text | 33.60 ms | 2.21 ms | **15.2×** | 7228 / 6838 |
| `text_wrap_break_all` | text | 421.8 µs | 177.8 µs | **2.37×** | 542 / 506 |
| `text_utf8_transform_1k` | text | 84.50 µs | 55.80 µs | **1.51×** | 332 / 119 |
| `databind_list_rebuild_200` | databind | 1.48 ms | 1.24 ms | **1.19×** | 3589 / 3387 |
| `databind_list_update_200` | databind | 1.20 ms | 1.13 ms | **1.06×** | 2931 / 2715 |
| `databind_expr_eval_100` | databind | 225.4 µs | 222.8 µs | 1.01× | 828 / 814 |
| `mesh_rounded_box_100` | render | 127.4 µs | 41.10 µs | **3.10×** | 1000 / 200 |
| `mesh_rounded_append_100` | render | 132.5 µs | 64.00 µs | **2.07×** | 38 / 26 |
| `render_steady_frame_500` | render | 164.4 µs | 79.60 µs | **2.07×** | 0 / 0 |
| `render_scroll_viewport_300` | render | 95.00 µs | 57.80 µs | **1.64×** | 0 / 12 |
| `render_rounded_borders_100` | render | 500.8 µs | 336.8 µs | **1.49×** | 2730 / 1430 |
| `anim_transform_step_100` | anim | 240.0 µs | 234.7 µs | 1.02× | 600 / 600 |
| `core_string_utf8_ops` | anim | 1.40 µs | 1.50 µs | 0.93× | 9 / 6 |

## Reproducing Locally

```bash
python Tests/bench/compare_upstream.py --update-readme --rounds 11 --pin-cpu 3
```
