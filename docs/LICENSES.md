# Licences

VJP8 is a personal project owned by Marco Funk. This file lists every third-party component (SPEC R-L4).

## Shipped components

These are compiled into, linked with or bundled in the released app, plugin or web page.

| Component | Licence | How it is used |
| --- | --- | --- |
| JUCE 9.0.6 | JUCE 9 Starter licence (free tier of the JUCE 9 EULA, for revenue or funding up to $20,000 over the previous 12 months; see SPEC R-L1) | Git submodule `third_party/JUCE`, unmodified; plugin, standalone app and `WebBrowserComponent` editor |
| VST3 SDK | MIT | Included through JUCE |
| Svelte 5 | MIT | Compiled into the UI bundle |
| Barlow Condensed | SIL Open Font License 1.1 | Bundled as woff2 in `ui/src/fonts/` |
| Oswald | SIL Open Font License 1.1 | Bundled as woff2 in `ui/src/fonts/` |
| Unicode Character Database 15.1 (normalisation data) | Unicode License v3 | Tables derived by `tools/gen_nfc_tables.py`, compiled into the core (`core/files/nfc_tables.h`) for NFC name normalisation |

## Build and test tools (not shipped)

| Tool | Licence | Use |
| --- | --- | --- |
| Catch2 v3 | Boost Software License 1.0 | Core and plugin test suites (vendored amalgamated sources in `third_party/catch2/`) |
| Vite | MIT | UI dev server and bundler |
| Vitest | MIT | Keyboard-map tests |
| Playwright | Apache-2.0 | End-to-end UI tests |
| axe-core | MPL-2.0 | Accessibility checks in the end-to-end tests (test only, never bundled) |
| TypeScript | Apache-2.0 | UI language |
| Emscripten | MIT / University of Illinois/NCSA | WASM build of the core |
| CMake, Ninja | BSD-3-Clause / Apache-2.0 | Build |
| Python 3, numpy | PSF / BSD-3-Clause | Build tools (`tools/`); numpy only to regenerate the committed decimator coefficients |
| pluginval | GPL-3 | Downloaded by CI and by the local plugin test script as a separate tool; never in the repository, never linked |

## Not used

- No code, tables or presets from any other emulation of the instrument (SPEC R-L2).
- No factory patch data: VJP8 ships its own default bank (SPEC §15.3).
- No scans, images or text from the manufacturer's documents; only numbers taken from the service notes and owner's manual (SPEC R-L2).
