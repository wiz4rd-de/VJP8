# Licences

VSX-8 is a personal project owned by Marco Funk. Its own code is released under the MIT licence (`LICENSE` in the repository and in every release package). This file lists every third-party component (SPEC R-L4); each keeps its own licence, and the MIT licence does not extend to any of them.

## Shipped components

These are compiled into, linked with or bundled in the released app, plugin or web page.

| Component | Licence | How it is used |
| --- | --- | --- |
| JUCE 9.0.6 | JUCE 9 Starter licence (free tier of the JUCE 9 EULA, for revenue or funding up to $20,000 over the previous 12 months; see SPEC R-L1) | Git submodule `third_party/JUCE`, unmodified; plugin, standalone app and `WebBrowserComponent` editor |
| VST3 SDK | MIT | Included through JUCE |
| Svelte 5 | MIT | Compiled into the UI bundle |
| Barlow Condensed | SIL Open Font License 1.1 | Bundled as woff2 in `ui/src/fonts/` |
| Oswald | SIL Open Font License 1.1 | Bundled as woff2 in `ui/src/fonts/` |
| Microsoft Edge WebView2 SDK 1.0.3485.44 (Windows only) | BSD-3-Clause style (Microsoft; text below) | `WebView2LoaderStatic.lib` linked statically into the Windows app and plugin for the `WebBrowserComponent` editor; downloaded from nuget.org by the CMake configure step, never in the repository |
| Unicode Character Database 15.1 (normalisation data) | Unicode License v3 | Tables derived by `tools/gen_nfc_tables.py`, compiled into the core (`core/files/nfc_tables.h`) for NFC name normalisation |

## Build and test tools (not shipped)

| Tool | Licence | Use |
| --- | --- | --- |
| Catch2 v3 | Boost Software License 1.0 | Core and plugin test suites (vendored amalgamated sources in `third_party/catch2/`) |
| Vite | MIT | UI dev server and bundler |
| Vitest | MIT | UI unit tests (keyboard map, display, layout, theme contrast) |
| Playwright | Apache-2.0 | End-to-end UI tests |
| axe-core | MPL-2.0 | Accessibility checks in the end-to-end tests (test only, never bundled) |
| TypeScript | Apache-2.0 | UI language |
| Emscripten | MIT / University of Illinois/NCSA | WASM build of the core |
| CMake, Ninja | BSD-3-Clause / Apache-2.0 | Build |
| Python 3, numpy | PSF / BSD-3-Clause | Build tools (`tools/`); numpy only to regenerate the committed decimator coefficients |
| pluginval | GPL-3 | Downloaded by CI and by the local plugin test script as a separate tool; never in the repository, never linked |

## Not used

- No code, tables or presets from any other emulation of the instrument (SPEC R-L2).
- No factory patch data: VSX-8 ships its own default bank (SPEC §15.3).
- No scans, images or text from the manufacturer's documents; only numbers taken from the service notes and owner's manual (SPEC R-L2).

## Licence texts

### Microsoft Edge WebView2 SDK

The Windows packages contain the WebView2 loader under this licence (`LICENSE.txt` of the Microsoft.Web.WebView2 package):

```
Copyright (C) Microsoft Corporation. All rights reserved.

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions are
met:

   * Redistributions of source code must retain the above copyright
notice, this list of conditions and the following disclaimer.
   * Redistributions in binary form must reproduce the above
copyright notice, this list of conditions and the following disclaimer
in the documentation and/or other materials provided with the
distribution.
   * The name of Microsoft Corporation, or the names of its contributors
may not be used to endorse or promote products derived from this
software without specific prior written permission.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
"AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
(INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
```
