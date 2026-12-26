## Summary
<!--- Provide a concise technical summary of the change and root cause / motivation. -->

## Pillar Alignment
- [ ] Efficiency (performance / latency / allocations / batching / SIMD)
- [ ] Robustness (bug fix / crash / leak / diagnostics / conformance / backend edge case)
- [ ] Security (memory safety / untrusted RML-RCSS-asset input / overflow / UB)
- [ ] Feature / CSS / Backend capability

## Verification
- [ ] Built cleanly with `-DBUILD_TESTING=ON -DRMLUI_WARNINGS_AS_ERRORS=ON`
- [ ] Added or updated regression test(s) under `Tests/Source/UnitTests/`
- [ ] Ran `rmlui_unit_tests` / `ctest` (and ASan/UBSan where applicable)
- [ ] Included upstream A/B benchmark data (for performance changes)

## Linked Issue(s)
<!--- Link related RmlUi-SZ issues (e.g., Fixes #123). -->

## License
- [ ] I confirm this contribution is submitted under the **MIT license** (`LICENSE.txt`).
