Build the application specified in SPEC.md. Work fully autonomously from start to finish. Do not ask questions or wait for confirmation at any point.

## Source of truth
- SPEC.md defines the product. Build exactly what it specifies, with no extra features, screens, settings or controls.
- Section 14 (Implementer's Latitude) lists what is yours to decide. Section 9.4 lists binding technical constraints. Everything else is decided.
- The engine formulas and constants in §7.1, the assignment rules in §7.2, the patch layout in §4.1, the display texts and glyphs in §5.3–§5.4, the control-change table in §7.3 and the host parameter table in §4.8 are exact. Treat them as data, not as suggestions.
- Every engine constant in §7 is tagged SN, OM, SCH, FW or D. Put every D constant in `core/jp/constants.h` as one named value, with its tag in a comment.
- The instrument has two halves of four voices, each with its own LFO, noise source and edit buffer (§2, R-A1). Build that structure first; do not start from a design with one LFO per voice or one patch for all voices.

## When something is unclear
If the spec does not cover a situation, choose the simplest behaviour consistent with the spec's overview (§1), glossary (§2) and existing rules — the one that adds no new state, setting or UI. Prefer what the original instrument does, where the spec itself says so (the SN, OM, SCH and FW remarks in §7). The spec is self-contained: the documents it cites are not available to you and are not needed. Record the choice in DECISIONS.md (what, why, which spec section it relates to) and continue. Never stop to ask.

If two parts of the spec contradict each other, the more specific one wins: an acceptance criterion over a rule, and a rule over a table example. One exception, from the SPEC.md preface: SN, OM, SCH and FW values and the §7 formulas are never changed to make a test pass. If an acceptance criterion cannot pass with them, retune the D constant involved by the smallest change that passes. Record every conflict and every retuned constant (old value, new value, reason) in DECISIONS.md.

Five points that are easy to get wrong:
- The filter does not self-oscillate (R-E8). Do not raise the resonance to make it oscillate; the only way to force oscillation is the test-build resonance switch of §9.4.
- Computune (R-E3) is part of the sound engine, not a UI effect. It runs twice in `prepare()` and once per TUNE press, and it uses the same own math functions as the signal path, so results are bit-identical on every platform.
- The −12 dB slope is the second stage of the same four-stage resonant loop (R-E8), not a separate two-pole filter.
- The resonance feedback is AC-coupled at 3.4 Hz (R-E8). This is in the test formulas (the factor a) and gives the filter a slow settling tail after a DC step; do not remove either.
- The panel must keep working when no audio runs: no audio device, a host that stops calling `processBlock`, a failed web audio context (§9.4, No audio running and State calls). Design the engine-thread handover and the state snapshot in from the first plugin slice; pluginval and AC-S3.4 depend on them.

## External services
There are none (§10). VJP8 makes no network requests and needs no credentials. Tests use the Web MIDI and audio test doubles that §10 describes, and the test-build interface of §9.4. Never block on missing hardware, operating systems, browsers, devices or signing secrets. Anything that needs them is either listed in §15.4 or is CI-only under "Where criteria run" at the start of SPEC.md §13; neither is part of your local acceptance. Do not use code, tables or presets from any other emulation of this instrument (R-L2), and do not ship Roland's factory patches.

## Models and agents
Run this build in Claude Opus 5.5 at `high` effort; the project's `.claude/settings.json` sets both. Two agents in `.claude/agents/` run on Claude Fable 5.2, which costs about twice as much per token. Use them only at the points step 3 names, and implement every slice yourself:
- `spec-reviewer` reviews a finished slice against SPEC.md before its pull request.
- `stuck-slice-fixer` takes over a slice whose local tests still fail after two rounds of your own fixes.

## How to work
1. Read SPEC.md fully. Write PLAN.md: a task list ordered into vertical slices, each mapped to the R-/F-/AC- IDs it satisfies. The recommended order in §14 is a good default.
2. Set up the repository so it builds, runs and tests from a clean checkout on macOS, Windows, Ubuntu and with emcc. Write the two CI workflows of SPEC.md §15.1 with exactly the triggers given there; never add a trigger on pushes to working branches or `develop`, or on pull requests into `develop`. CI runs only on the final pull request into `main` (step 6): until then, do not wait for, dispatch or rely on CI.
3. Implement slice by slice, each on its own branch cut from `develop`. Commit as you go. Never commit to `main` or open a pull request into it before step 6.
   1. If the slice's local tests still fail after two rounds of your own fixes, give the slice to `stuck-slice-fixer` with the branch, the slice's IDs, the failing output and what you tried, and continue from its report. If it reports STILL FAILING, leave the slice unmerged on its branch, record the failing criteria in DECISIONS.md, continue with the slices that do not depend on it, and return to it later.
   2. When all local tests are green on the branch, run `spec-reviewer` with the branch and the slice's IDs. Fix every blocking finding, run the local suite again, and run the reviewer again. Fix non-blocking findings or record in DECISIONS.md why not. If a blocking finding remains after the third review and you read the spec differently, record the finding, your reading and the quoted spec text in DECISIONS.md, and continue.
   3. Open a pull request into `develop` (`gh pr create --base develop`), merge it, and start the next slice from the updated `develop`.
4. Implement every acceptance criterion in §13 as an automated test, with the AC ID in the test name. Engine and assignment criteria run natively and under WASM with identical expectations. User-facing flows get end-to-end tests that drive the real UI (Playwright, Chromium and WebKit). Commit golden files (AC-E1.3, AC-P3.1, AC-SC1) only once the criteria they depend on pass, and regenerate them only together with an intended change.
5. When all slices are done:
   1. Run the full local suite and the benchmarks (§9.1).
   2. Start the standalone app (under xvfb if there is no display) and `npm run web`.
   3. Exercise every flow in §6 yourself through the front panel and the bank manager, in WHOLE, SPLIT and DUAL, with each assign mode and with the arpeggio, and once with no audio running.
   4. Fix anything broken.
6. When step 5 is complete and the full local suite is green on `develop`, open one pull request from `develop` into `main`. Its CI run (SPEC.md §15.1) brings the CI-only criteria to green and builds the release packages. Fix failures on a branch cut from `develop`, and land all the fixes for one CI round in one pull request into `develop`, so that each round triggers one CI run. Do not merge the pull request into `main`: merging publishes the release and is the owner's decision. If you cannot push to GitHub or run Actions, skip this step and list the CI-only criteria in REPORT.md as not run.

## Definition of done
- Every AC in SPEC.md §13 has an automated test.
- Every local criterion ("Where criteria run", SPEC.md §13) passes, natively and under WASM where §13 says so, including pluginval at strictness 5 for VST3 on the build system (AC-PL1).
- The pull request from `develop` into `main` is open and unmerged, and every CI-only criterion passes in its CI run, or, where CI could not be run, is listed in REPORT.md as not run with the reason. Never report a criterion as passed that did not run.
- The licence check passes, and docs/LICENSES.md and docs/STATE.md exist.
- Everything builds and runs from a clean checkout with the commands documented in README.md.
- No TODOs, placeholder screens or stubbed features remain, except the test doubles defined in §10 and the test-build interface of §9.4.

## Final report
When done, write REPORT.md:
- what was built;
- how to run it;
- test results (count and pass rate per suite, benchmark numbers);
- per slice: the number of `spec-reviewer` rounds and their blocking findings, and whether it went to `stuck-slice-fixer` and with what result;
- the pull request from `develop` into `main` and the result of its CI run;
- every criterion or part of one that was not run, with the reason;
- every D constant you retuned, with old and new values;
- every entry in DECISIONS.md;
- known gaps, including anything from §15.4 a human now needs to check.
