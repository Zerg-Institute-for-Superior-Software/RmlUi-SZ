# Security Policy — RmlUi-SZ

Security is a first-class engineering pillar of **RmlUi-SZ (Super Zerged Edition)**.

## Security Priorities

RmlUi-SZ actively hardens all attack surfaces reachable from untrusted or semi-trusted UI content and assets, including:

- **Document & stylesheet parsers**: RML/XML parsers, template expansion, RCSS stylesheet/selector/property/expression parsers, URL parsing, and recursion/nesting-depth bounds.
- **Asset & media decoders**: Built-in TGA/image loaders, font/FreeType/atlas packing allocations, SVG/Lottie plugin inputs, and spritesheet definitions.
- **Runtime DOM, event & scripting boundaries**: Re-entrant DOM mutation and document teardown during event dispatch, data-binding expressions, Lua binding object lifetime/ownership safety, and clipboard/IME text inputs.
- **Memory & arithmetic safety**: Integer overflow checks in layout, texture atlas, vertex/index buffer, and pixel arithmetic, strict bounds checks, lifetime hardening against use-after-free and double-free, and elimination of undefined behavior.

## Reporting a Vulnerability

Please report suspected security vulnerabilities via GitHub Security Advisories on `Zerg-Institute-for-Superior-Software/RmlUi-SZ` (preferred for sensitive issues) or open an issue tagged `pillar:security` at:

https://github.com/Zerg-Institute-for-Superior-Software/RmlUi-SZ/issues

When reporting, please include:

- A minimal reproducer (RML/RCSS snippet, malformed asset, or fuzzing testcase).
- Affected subsystem, platform, and sanitizer/backtrace output (ASan/UBSan/LSan/TSan) if available.
- Expected vs. actual behavior and potential impact.

Every confirmed security fix in RmlUi-SZ is paired with a regression test.
