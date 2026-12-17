# Studio requirement-to-test traceability

| Authorized area | Implementation | Executed evidence / outstanding |
|---|---|---|
| Frozen RC3 baseline | Original archives + `historical/Visual-RC3-clean.zip` | All five RC3 and five Studio RC1 archives verified; prior RC1 evidence retained: 459 historical C++ checks, 166 frozen browser checks, 200 legacy layout assertions (not rerun in this design cycle) |
| C++ analytical foundation and D001–D007 | Unchanged original source/header/test files | Historical RC1 evidence: 419 core checks, 467 Decimal, two overflow references, 73 checkpoint repeats. Byte-identical production C++ and old tests in RC2 |
| New comparison and screening | `consumption_comparison.hpp/.cpp`, `studio.js` | 30 C++ checks, five independent Decimal reference comparisons, eight new direct C++/JS checks; matching duration/quantity/hours, missing/zero/overflow/signed zero |
| Household creation and library | `studio.js`, Studio UI in `app.js` | Real browser add/customize/duplicate/remove/undo/invalid edit/export/reimport; category rename and additional editor fields implemented, not separately exhaustively exercised |
| Browser profiles and interchange | `STUDIO-PROFILE-SCHEMA.md`, `studio_tool.cpp` | JSON round-trip, duplicate rejection, fresh C++ transfer and overwrite rejection; full tariff/history/reading transfer intentionally not supported |
| Savings and advanced tools | Preserved core/legacy functions with Studio navigation; snapshot/preset/undo additions | Current scenario save/preset/undo, actual C++ report activation, selected invalid-input boundaries; full legacy interactions run on frozen RC3 rather than new UI |
| D008–D011 | Original browser core/reports and inherited structural handlers | Frozen 83 corrective/boundary checks, current selected report activation/invalid scenario and slab-limit checks. Comprehensive adversarial replay on new UI remains independent-audit requirement |
| Consumer visual identity | Midnight & Coral tokens, Home hierarchy, editor, health evidence cards, advanced list and eight navigation destinations | 175/175 preserved Studio checks rerun; 180/180 new design assertions including 100 viewport/layout, 48 selected contrast pairs, keyboard/reduced-motion, zero observed network/errors; 100 final viewport captures. Formal accessibility certification pending |
| Maximum workloads | Existing bounded report rendering + Studio pagination and profile validation | Frozen 1000 appliance/10000 history import and processing checks; new max-1000 profile validation. New interactive maximum-profile performance benchmarking pending |
| Offline/local/launcher | Standalone HTML, static distribution, Windows CMD launcher | Exact document offline in-memory Chromium; no observed requests/errors; direct file and native launcher/tool execution pending |
| Academic | Frozen approved academic package + 3-page Studio supplement, demo/viva | DOCX rendered to 3-page PDF and reviewed; original RC3 materials byte-identical inside frozen academic archive |

RC2-specific executed verification is described in STUDIO-VERIFICATION.md and tests/test_studio_design.py. Prior numeric/legacy results above are explicitly historical unless repeated in the new 175-check suite or the 30-check comparison service repeat.


## RC3 extension traceability
| Requirement | Implementation | Executed verification |
|---|---|---|
| Beginner estimate; optional evidence | editor input modes, presets, daily/30-day/annual draft; `WWStudio.estimate` | 63 focused browser assertions (mode, preview, invalid edit, profile snapshot) |
| Generic reference catalogue and variable load | `catalogueAssumptions`, 19 editable entries, effective-hour explanation, catalogue documentation | browser fan and refrigerator defaults; C++ refrigerator equivalent-hours reference |
| Comparable efficiency | `compare_efficiency`, `WWStudio.efficiency`, explicit user service confirmation | strict unit suite, absent/zero/flat/progressive parity, full-household cross-slab math |
| Optional observations; no fabricated readings | existing `assess_appliance`/profile schema; separate Anomaly Screening | existing 30 unit tests, unchanged 175 Studio checks, exact exported profile check |
| Aggregate bill reconciliation | `reconcile_household`, `WWStudio.reconcile`, source and period form | 1–366-day bounds, mandatory fixture, 60-day UI, zero and overflow parity |
| Explainable insights | highest estimated consumer, selected alternative, existing Savings Studio, reconciliation disclosures | existing Studio and new browser suites |
| Preserve approved design | unchanged CSS, exact offline bundling; added controls use existing tokens | 180 design checks and 10 new responsive assertions; 113 screenshots |
| Preserve old engineering contracts | unchanged core models, repository, tariff, forecasting, reports, scenario code and original assertion-bearing tests | consolidated C++ PASS (457 historical + 415 current, six platform-specific skips); 175 existing Studio checks |
