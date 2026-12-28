# RmlUi-SZ vs. Upstream RmlUi — Benchmark Results

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="rmlui_sz_vs_upstream_dark.svg">
    <source media="(prefers-color-scheme: light)" srcset="rmlui_sz_vs_upstream_light.svg">
    <img alt="RmlUi-SZ vs Upstream RmlUi Performance Benchmarks" src="rmlui_sz_vs_upstream_light.svg" width="100%">
  </picture>
</p>

## Environment & Methodology

- **RmlUi-SZ**: `e669ab3f9b` (2026-12-28)
- **Upstream RmlUi**: `upstream/master` @ `c77e89e5b3` (2026-12-20)
- **Host**: Windows · 13th Gen Intel(R) Core(TM) i7-13700H (20 logical cores)
- **Build**: Identical CMake `Release` static build (`MSVC x64`, `-DRMLUI_FONT_ENGINE=none`), compiling the exact same public-API `Tests/bench/rmlui_sz_bench.cpp` against both trees.
- **Protocol**: 24 ABBA-interleaved rounds (`upstream → rmlui-sz → rmlui-sz → upstream`), pinned to `CPU 3 (High priority, EcoQoS off)`, reporting median of round p50 latencies.

RmlUi-SZ achieved a **1.95× geometric mean speedup** across 28 benchmarks. It ran faster in 28, stayed within 5% of upstream in 0, and ran slower in 0. The largest speedup was **26.1×** on `text_wrap_break_word`.

## Full Results

| Benchmark | Category | Upstream p50 | RmlUi-SZ p50 | Speedup | Allocs/iter (Up / SZ) |
| --- | --- | ---: | ---: | ---: | ---: |
| `rml_get_inner_rml_serialize` | parse | 59.20 µs | 28.05 µs | **2.11×** | 614 / 17 |
| `rcss_parse_stylesheet_256` | parse | 2.80 ms | 2.15 ms | **1.30×** | 7940 / 4080 |
| `rml_set_inner_rml_100` | parse | 552.5 µs | 453.1 µs | **1.22×** | 3414 / 2730 |
| `rml_load_document_medium` | parse | 400.4 µs | 334.4 µs | **1.20×** | 1682 / 1183 |
| `selector_query_all_500` | style | 22.25 µs | 12.55 µs | **1.77×** | 33 / 16 |
| `dom_lookup_class_500` | style | 17.65 µs | 10.25 µs | **1.72×** | 278 / 44 |
| `selector_class_toggle_500` | style | 453.3 µs | 272.9 µs | **1.66×** | 900 / 0 |
| `selector_pseudo_toggle_500` | style | 424.9 µs | 256.9 µs | **1.65×** | 750 / 0 |
| `custom_prop_var_cascade` | style | 305.6 µs | 234.3 µs | **1.30×** | 902 / 302 |
| `selector_attr_token_500` | style | 20.10 µs | 15.90 µs | **1.26×** | 20 / 15 |
| `layout_flexbox_nested_deep` | layout | 4.36 ms | 226.3 µs | **19.3×** | 28256 / 306 |
| `layout_flexbox_grid_120` | layout | 642.0 µs | 270.4 µs | **2.37×** | 2754 / 130 |
| `layout_partial_dirty_leaf` | layout | 423.1 µs | 277.3 µs | **1.53×** | 2057 / 45 |
| `layout_block_inline_doc` | layout | 157.6 µs | 114.8 µs | **1.37×** | 1198 / 225 |
| `layout_table_64x6` | layout | 614.4 µs | 447.6 µs | **1.37×** | 3944 / 103 |
| `text_wrap_break_word` | text | 30.06 ms | 1.15 ms | **26.1×** | 7228 / 3397 |
| `text_wrap_break_all` | text | 331.4 µs | 69.65 µs | **4.76×** | 542 / 315 |
| `text_utf8_transform_1k` | text | 52.70 µs | 32.85 µs | **1.60×** | 332 / 96 |
| `databind_expr_eval_100` | databind | 177.4 µs | 140.4 µs | **1.26×** | 828 / 11 |
| `databind_list_rebuild_200` | databind | 1.05 ms | 839.0 µs | **1.26×** | 3589 / 949 |
| `databind_list_update_200` | databind | 735.1 µs | 614.1 µs | **1.20×** | 2931 / 212 |
| `mesh_rounded_box_100` | render | 109.0 µs | 35.55 µs | **3.06×** | 1000 / 200 |
| `mesh_rounded_append_100` | render | 85.75 µs | 40.10 µs | **2.14×** | 38 / 26 |
| `render_scroll_viewport_300` | render | 89.50 µs | 46.80 µs | **1.91×** | 0 / 12 |
| `render_rounded_borders_100` | render | 296.8 µs | 180.7 µs | **1.64×** | 2730 / 926 |
| `render_steady_frame_500` | render | 101.3 µs | 62.55 µs | **1.62×** | 0 / 0 |
| `anim_transform_step_100` | anim | 140.7 µs | 107.2 µs | **1.31×** | 600 / 500 |
| `core_string_utf8_ops` | anim | 900 ns | 800 ns | **1.12×** | 9 / 4 |

## Reproducing Locally

```bash
python Tests/bench/compare_upstream.py --update-readme --rounds 24 --pin-cpu 3
```
