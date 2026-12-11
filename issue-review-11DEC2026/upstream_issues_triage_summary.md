# Upstream Issue Triage — `pawelsalawa/letos` (489 Open Issues)

Reviewed all **489 open issues** (plus 2 open PRs: [#5873](https://github.com/pawelsalawa/letos/pull/5873) and [#5860](https://github.com/pawelsalawa/letos/pull/5860)) against the current synchronized checkout at `08fa09c` (**Letos 4.0.5**, Qt 6, SQLite 3.54.0, CMake).

> [!NOTE]
> The complete line-by-line assessment of **all 489 issues** with clickable GitHub links and codebase/changelog evidence is in [upstream_issues_triage_full.md](./upstream_issues_triage_full.md).

## Breakdown Summary

| Category | Subcategory | Count | Share |
|---|---|---:|---:|
| **A — No longer relevant** | Already fixed/implemented, obsolete (`letoscli`, Qt 5, SQLite 2, `DbSqliteCipher`, CentOS 7), duplicate, invalid, or stale `pending-clarification` | **147** | 30.1% |
| **B — Shouldn't fix / Architectural** | Shouldn't fix / out of scope (`B-wontfix`) | **43** | 8.8% |
| **B — Shouldn't fix / Architectural** | Significant architectural change (`B-arch`) | **60** | 12.3% |
| **C — Can be fixed** | Actionable bugs (`C-bug`: 19 Small, 12 Medium) | **31** | 6.3% |
| **C — Can be fixed** | Actionable enhancements (`C-enh`: 110 Small, 94 Medium, 4 Large) | **208** | 42.5% |
| **Total** | | **489** | **100.0%** |

---

## Category A — No Longer Relevant (147)

Major buckets among the 147 issues that can be closed/ignored:
- **Already fixed or implemented in 3.3–4.0.5** (~70+ issues): e.g., `#5857` (macOS crash fixed by `#5850`), `#5823` (column widths `#5828`), `#5650` & `#5463` & `#3107` (multi-row taskbar in 4.0.5), `#5524` (file drop `#5578`), `#4890` (`GENERATED` column insert `#5076`), `#4440` & `#3477` (View `GENERATE_SELECT`), `#4398` (hex formatting `#4306`), `#4138` (`#` in `invalidIdCharacters`), `#3811` (`columnsForQuery`), `#3778` (field drag-and-drop `#5212`/`#5808`), `#3703` (unname constraint `#5076`), `#3688` (`Ctrl+S` commit), `#3672` & `#2669` (Value Editor `Ctrl+F`), `#3671` & `#3258` & `#2881` (`DialogSizeHandler`), `#3670` (`right-click` typo), `#3634` & `#3329` (SQL Editor filename), `#3514` & `#3419` (Dark theme), `#3497` (ChaCha20 in `DbSQLite3MC`), `#3457` (double-click column resize), `#3433` (export view data), `#3359` (generate query from grid), `#3255` (view alias expansion), `#3206` & `#3202` (`&` in FK column name), `#3155` (FK referenced tables), `#3090` (INSERT column order), `#2984` (Clang variadic warning), `#2938` (`AutoOpenStatusField`), `#2768` (`scheduleSessionSave`), `#2679` (DB list sorting), `#2551` (`AllowMultipleSessions`), `#2537` (`ShowDataViewTooltips`).
- **Removed `letoscli` / `sqlitestudiocli` (removed in 4.0.0 `#5657`)**: `#5180`, `#4282`, `#3754`, `#3491`, `#3233`, `#3221`, `#3160`, `#2968`, `#2823`, `#2811`, `#2674`, `#2557`.
- **Obsolete platforms / stacks (Qt 5 HighDPI/IME, SQLite 2, `DbSqliteCipher`, OpenSSL 1.0, CentOS 7, Rosetta M1, QTIFW)**: `#4617`, `#4469`, `#4211`, `#4200`, `#4143`, `#3923`, `#3921`, `#3843`, `#3737`, `#3678`, `#3538`, `#3516`, `#3502`, `#3493`, `#3382`, `#3270`, `#3197`, `#3174`, `#3069`, `#2626`.
- **Empty templates, invalid, duplicates, or stale `pending-clarification`** (~35 issues): `#5803`, `#5769`, `#5762`, `#5230`, `#5210`, `#5196`, `#5168`, `#4960`, `#4597`, `#4582`, `#4501`, `#4160`, `#4026`, `#3883`, `#3848`, `#3846`, `#3656`, `#3589`, `#3556`, `#3319`, `#3113`, etc.

---

## Category B — Shouldn't Be Fixed or Significant Architectural Change (103)

### B-wontfix — Shouldn't Be Fixed / Out of Scope (43)
- **External store & distro packaging (outside app code)**: `#5735` (Apple Store), `#5734` (Windows Store), `#5656` (winget/chocolatey), `#5645` (AppMan), `#5178` (Ubuntu repos), `#3772` (Flatpak), `#3771` (Snap), `#5839` (`-DWITH_UNIX_FAV=ON` already exists; open PR `#5860`), `#5789` (VirtualPG/`libpq`), `#5519` (bundle SQLean), `#3882` (vendor SQLite by default).
- **Upstream SQLite / Qt / OS limitations**: `#5812` (ColorOS/HyperOS), `#5787` (Qt macOS `Cmd+R`), `#4663` (Qt macOS `NumDown`), `#4353` (WSL2 9P locking), `#4154` (external WAL refresh), `#3637` (killing frozen user functions), `#2943` (Windows SQLite file handle locking).
- **Intentional design / SQLite semantics / out-of-scope**: `#4912` (`DATETIME`), `#4904` (`JSONB` type), `#4898` (terminology rename), `#4708` (spell checker), `#4695` (native macOS rewrite), `#4686` (FTP upload), `#4515` (PHP client-server), `#4427` (shortcut CWD), `#4208` (GBK transcoding), `#4170` (PoorSQL .NET), `#4155` (row counts in DB tree), `#4099` (row reordering), `#3658` (Delete key), `#3646` (TSV paste), `#3254` (multi-FK CSV in one column), `#2909` (auto-refresh on trigger), etc.

### B-arch — Significant Architectural Change (60)
- **Major new UI/database subsystems**: Visual SQL Query Builder (`#4672`, `#3151`), Forms & Reports (`#2507`, `#63`), Database Comparator (`#3357`), Live Data Monitoring (`#5585`, `#3378`), Charting (`#3851`), Database Statistics (`#3810`), Pivot/Row Grouping (`#4615`), Binary SQLite Page Viewer (`#5310`), SQLite Recovery (`#4547`), Automatic Backup/Undo (`#3429`, `#3379`), Workspaces/Perspectives (`#4523`, `#344`), Global "Search Usages" (`#4068`), AI/LLM Code Assistant (`#4920`), Web UI (`#3753`).
- **Core / Driver / Threading / Plugin-API overhauls**: Async grid commits (`#3361`), Per-editor SQL transactions (`#3242`), Dynamic/infinite grid scrolling (`#3557`), Duplicate DB names across groups (`#5825`), Remote DB / libSQL / SEE drivers (`#1303`, `#5219`, `#5052`), SpatiaLite plugin (`#3335`), GUI temp tables (`#3487`), Language change without restart (`#5604`), Move Updater to plugin (`#5659`), Syntax checkers / Code assistant / Artifact generators as plugin services (`#3363`, `#3366`, `#3369`), Expose AST to scripts (`#3551`), Tcl stubs & shared interpreter (`#5554`, `#5553`, `#4141`), New scripting languages (`#4080` Lua, `#4079` PHP, `#3356` Perl, `#3355` Ruby), Native Excel/Parquet/RDBMS import-export (`#3775`, `#3774`, `#4139`, `#4420`, `#2794`), PDF viewer plugin (`#3153`), SQL-expression cell renderers (`#5211`), Lookup columns in grid (`#3302`), Data-only mode plugin (`#5159`), Custom metadata layer (`#3570`).

---

## Category C — Can Be Fixed (239)

### 1. Actionable Bugs (`C-bug` — 31 issues: 19 Small, 12 Medium)

These are the highest-signal candidates to tackle first:

| Issue | Effort | Area | Summary & Verified Location |
|---|---:|---|---|
| [#4760](https://github.com/pawelsalawa/letos/issues/4760) | S | SQL Highlighter | Valid object color hardcoded to `standardPalette().link()` in [sqlitesyntaxhighlighter.cpp](../Letos/gui/sqlitesyntaxhighlighter.cpp#L223) instead of config. |
| [#4346](https://github.com/pawelsalawa/letos/issues/4346) | S | Populate Table | [populateworker.cpp](../Letos/core/populateworker.cpp#L75) emits `finishedStep()` on every single row without throttling, freezing GUI. |
| [#4285](https://github.com/pawelsalawa/letos/issues/4285) | S | Data Grid | Vertical header width clipped for 6+ digit ROWIDs in [sqlqueryview.cpp](../Letos/gui/datagrid/sqlqueryview.cpp#L1286-L1288). |
| [#4222](https://github.com/pawelsalawa/letos/issues/4222) | S | Copy/Paste | `TsvSerializer::serialize()` in [tsvserializer.cpp](../Letos/core/tsvserializer.cpp#L36) misses `\r` and `"` quoting when copying to Excel. |
| [#3339](https://github.com/pawelsalawa/letos/issues/3339) | S | Copy/Paste (macOS) | `rowSeparator` hardcoded to `"\r"` on macOS in [tsvserializer.cpp](../Letos/core/tsvserializer.cpp), leaving `\n` on pasted Excel cells. |
| [#4163](https://github.com/pawelsalawa/letos/issues/4163) | S | SQL Formatter | Repeatedly formatting `REINDEX` statements appends blank lines (`Plugins/SqlEnterpriseFormatter`). |
| [#3872](https://github.com/pawelsalawa/letos/issues/3872) | S | Table Window | `TableWindow::addColumn()` ([tablewindow.cpp](../Letos/gui/windows/tablewindow.cpp#L1000)) appends column without switching from Data tab to Structure tab. |
| [#3669](https://github.com/pawelsalawa/letos/issues/3669) | S | Column Dialog | [columndialog.cpp](../Letos/gui/dialogs/columndialog.cpp) allows duplicate column names without validation before commit. |
| [#3667](https://github.com/pawelsalawa/letos/issues/3667) | S | Window List | [mainwindow.cpp](../Letos/gui/mainwindow.cpp#L925) sorts MDI windows lexicographically (`SQL Editor 10` before `SQL Editor 2`). |
| [#2891](https://github.com/pawelsalawa/letos/issues/2891) | S | View Window | [viewwindow.cpp](../Letos/gui/windows/viewwindow.cpp#L661-L663) doesn't set `loadDataAfterNextCommit = true` on "Commit modifications and browse data". |
| [#3256](https://github.com/pawelsalawa/letos/issues/3256) | S | DbAndroid | [dbandroidjsonconnection.cpp](../Plugins/DbAndroid/dbandroidjsonconnection.cpp#L325-L330) misses `executionResults.wasError = true;` on `error_code`. |
| [#3969](https://github.com/pawelsalawa/letos/issues/3969) | S | DbAndroid | [dbandroidpathdialog.cpp](../Plugins/DbAndroid/dbandroidpathdialog.cpp#L395) lumps unknown app and non-debuggable app into one error message. |
| [#4487](https://github.com/pawelsalawa/letos/issues/4487) | S | DbAndroid | OK button stays disabled on Android DB URL page until combobox changes (overlaps `#5791`). |
| [#3906](https://github.com/pawelsalawa/letos/issues/3906) | S | PdfExport | [uiutils.cpp](../Letos/gui/uiutils.cpp#L34) exposes `QPageSize::Custom` with no custom dimension controls in `pdfexport.ui`. |
| [#3903](https://github.com/pawelsalawa/letos/issues/3903) | S | Data Grid | Committing table data edits on an exclusively locked DB fails without surfacing error. |
| [#3873](https://github.com/pawelsalawa/letos/issues/3873) | S | Data Grid | Going to a specific page fails when Data view is sorted. |
| [#3967](https://github.com/pawelsalawa/letos/issues/3967) | S | DbAndroid | Issues with index dialog in `Plugins/DbAndroid`. |
| [#4457](https://github.com/pawelsalawa/letos/issues/4457) | S | SQL Editor | Pasting string literals containing `\r` from results into `QPlainTextEdit` normalizes `\r` to `\n`. |
| [#3677](https://github.com/pawelsalawa/letos/issues/3677) | S | Form View / Hex | `QHexEdit` ASCII-column misalignment and missing search/cursor-follow in Form View. |
| [#5551](https://github.com/pawelsalawa/letos/issues/5551) | M | TableModifier | `TableModifier::handleSelect()` ([tablemodifier.cpp](../Letos/core/tablemodifier.cpp#L859)) skips `WITH` CTEs when rewriting views on table rename. |
| [#5081](https://github.com/pawelsalawa/letos/issues/5081) | M | Editors | Bracket pair highlighting missing in Functions/Collations/Snippets editors (`QPlainTextEdit`). |
| [#4109](https://github.com/pawelsalawa/letos/issues/4109) | M | QueryExecutor | Reassembles `[GEO LOC XXX]` as `"GEO LOC XXX"` ([utils_sql.cpp](../Letos/core/common/utils_sql.cpp#L171)), treated as string literal under DQS_DML. |
| [#4332](https://github.com/pawelsalawa/letos/issues/4332) | M | QueryExecutor | NUL byte (`x'00'`) in view expression breaks ROWID extraction in `QueryExecutorAddRowIds`. |
| [#3973](https://github.com/pawelsalawa/letos/issues/3973) | M | Parser AST | `SqliteStatement::rebuildTokens()` ([sqlitestatement.cpp](../Letos/core/parser/ast/sqlitestatement.cpp#L575)) clears `tokensMap` without rebuilding it. |
| [#3528](https://github.com/pawelsalawa/letos/issues/3528) | M | QueryExecutor | Double affected-row count on `UPDATE` with subqueries (check interaction with open PR `#5873`). |
| [#3898](https://github.com/pawelsalawa/letos/issues/3898) | M | Data Grid | UI freezes on synchronous `ON DELETE CASCADE` row deletion (related to `#3361`). |
| [#5852](https://github.com/pawelsalawa/letos/issues/5852) | M | ErdEditor | Reported crash dragging table on Windows (needs reproducer first). |
| [#5791](https://github.com/pawelsalawa/letos/issues/5791) | M | DbAndroid | OK button validation bug after Test Connection (overlaps `#4487`). |
| [#5235](https://github.com/pawelsalawa/letos/issues/5235) | M | DbAndroid | Problem with DB path selection on Android. |
| [#5221](https://github.com/pawelsalawa/letos/issues/5221) | M | DbAndroid | Copying table with indexes from local DB to Android reports `index already exists`. |
| [#3461](https://github.com/pawelsalawa/letos/issues/3461) | M | DbAndroid | Cannot fetch data twice without disconnecting in `Plugins/DbAndroid`. |

### 2. Actionable Enhancements (`C-enh` — 208 issues: 110 Small, 94 Medium, 4 Large)

Key clusters (including overlapping issues that can be solved together):
- **Data Grid & Form View UX**: Pin/hide/reorder/sort-persist columns (`#3735`, `#2969`, `#2887`, `#3203`), FK dropdown search/sort/inline-add/composite-fill (`#5820`/`#4089`, `#3569`/`#4845`, `#5601`, `#5384`, `#3228`), Form View word-wrap/search/fonts/local-date/scroll-preserve (`#5763`/`#5767`, `#3312`/`#3997`/`#3081`, `#3094`, `#2670`), quick cell stats (`#5382`), case-insensitive sort (`#5783`), instant filter from cell & filter-to-SQL (`#4414`, `#5588`, `#4076`, `#3241`, `#3425`), duplicate row & fill-down (`#2806`, `#5287`, `#3561`), hide row numbers (`#5061`), hide Form tab (`#5371`), cell padding (`#5743`), side-panel value/form viewer (`#5802`, `#3943`).
- **SQL Editor & Code Assistant**: `sqlite3_error_offset()` error pointing & hover tooltips (`#5643`, `#3756`/`#3371`), expand `*` (`#5577`), `Ctrl+/` `--` comments (`#3632`), disable bind-param prompt (`#5446`), enlarge Active DB dropdown (`#4412`), execute-all/single toolbar toggle & advance cursor (`#4312`/`#2662`, `#3610`/`#3343`), SQL/DDL history search (`#5563`/`#4942`, `#5564`), Tab/single-click completer accept (`#3666`), view columns in completion (`#2735`), auto-trigger completion (`#2703`), symbol occurrence highlighting (`#3367`/`#3331`), timed query refresh (`#5773`).
- **Window Management, TaskBar & DbTree**: Pin tabs (`#5827`/`#3606`), tab close `X` buttons (`#3838`), shrink wide tabs (`#5764`), uncommitted tab indicator & Commit All (`#4383`/`#2791`), collapse/expand DB groups (`#5826`), copy DB path (`#5415`), convert temp DB to permanent (`#4274`/`#4275`), table virtual folders (`#5392`/`#3859`/`#2683`), async erase table data (`#5616`), auto-hide/toast status messages (`#5669`, `#5678`, `#2987`), toggle all sidebars (`#3003`).
- **Database, Schema, Import/Export & CLI**: Read-only DB mode (`#4270`/`#3135`, `#3143`), `dbstat` table/index sizes (`#5478`/`#3070`/`#2818`), PRAGMA/dbconfig panel & DQS toggle (`#5283`, `#4804`, `#5123`, `#3957`, `#2900`), `ALTER TABLE RENAME/DROP COLUMN` (`#4091`), column/table comments (`#5663`/`#3392`), CSV import column mapping/upsert/batch/progress (`#4149`/`#2732`/`#2628`, `#2795`, `#2630`, `#3214`, `#5627`), CSV full-DB export & newline options (`#3001`, `#3533`, `#3849`), SQL data-only export (`#5249`), JSON import (`#5637`), open multiple DBs / specific table from CLI (`#5391`, `#3850`/`#4405`/`#67`), relative DB paths (`#5390`).
- **Plugins & Build**: Tcl 9 support (`#5151`), Tcl `db function` & error line numbers (`#4014`, `#3590`), `db_list` scripting helper (`#5608`), Image Editor fit-to-window & base64 (`#3609`/`#3889`, `#3808`), Print Preview/fit-width/margins (`#3310`, `#5286`, `#3280`), SQL Formatter tabs option (`#5253`), unify `Letos/` & `Plugins/` CMake (`#5676`), unit test coverage (`#3755`).
