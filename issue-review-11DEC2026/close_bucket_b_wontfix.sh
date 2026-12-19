#!/usr/bin/env bash
# Labels and closes Bucket B issues in pawelsalawa/letos as "not planned" (wontfix).
# By default covers the 43 B-wontfix issues; pass --include-arch to also close the 60 B-arch issues.
# Dry-run by default. Pass --execute to actually label, comment, and close issues.
# Usage: ./close_bucket_b_wontfix.sh [--execute] [--include-arch] [--label wontfix] [--repo owner/repo]
set -euo pipefail

REPO="pawelsalawa/letos"
LABEL="wontfix"
EXECUTE=0
INCLUDE_ARCH=0
while [[ $# -gt 0 ]]; do
  case "$1" in
    --execute) EXECUTE=1; shift ;;
    --include-arch) INCLUDE_ARCH=1; shift ;;
    --label) LABEL="$2"; shift 2 ;;
    --repo) REPO="$2"; shift 2 ;;
    -h|--help) echo "Usage: $0 [--execute] [--include-arch] [--label wontfix] [--repo owner/repo]"; exit 0 ;;
    *) echo "Unknown argument: $1" >&2; exit 1 ;;
  esac
done

close_wontfix() {
  local num="$1"
  local comment="$2"
  if [[ "$EXECUTE" -eq 1 ]]; then
    echo "Labeling and closing #$num as not planned..."
    gh issue edit "$num" -R "$REPO" --add-label "$LABEL" || true
    gh issue close "$num" -R "$REPO" --reason "not planned" --comment "$comment"
  else
    echo "[DRY-RUN] gh issue edit $num -R $REPO --add-label $LABEL"
    echo "[DRY-RUN] gh issue close $num -R $REPO --reason \"not planned\" --comment $comment"
  fi
}

# === B-wontfix (43 issues) ===
close_wontfix 5839 'Closing as wontfix / not planned: `Letos/CMakeLists.txt` and `Letos/letos/CMakeLists.txt` already provide `-DWITH_UNIX_FAV=ON` for FHS/hicolor icon paths; maintainer noted this option on open PR #5860 as the intended mechanism for packagers.'
close_wontfix 5812 'Closing as wontfix / not planned: Specific to Chinese custom ROMs (Xiaomi HyperOS / OnePlus ColorOS) with no stock Android Studio emulator available for reproduction, while stock Android works normally.'
close_wontfix 5789 'Closing as wontfix / not planned: Packaging/distribution request requiring `libpq` and its transitive native dependencies across platforms, outside core application scope.'
close_wontfix 5787 'Closing as wontfix / not planned: Maintainer verified shortcuts are configured properly and traced the conflict to an upstream Qt macOS shortcut-context bug (workaround: clear "Refresh schema" hotkey).'
close_wontfix 5735 'Closing as wontfix / not planned: External release/distribution channel task requiring App Store sandboxing and release-pipeline changes, not a codebase bug/feature.'
close_wontfix 5734 'Closing as wontfix / not planned: External release/distribution channel task requiring Microsoft Store packaging and publishing workflows, not a codebase bug/feature.'
close_wontfix 5656 'Closing as wontfix / not planned: External package-manager submission/distribution task (depends on #5659), outside application code scope.'
close_wontfix 5645 'Closing as wontfix / not planned: External Linux AppImage catalog submission/distribution task (depends on #5659), outside application code scope.'
close_wontfix 5519 'Closing as wontfix / not planned: Requests bundling third-party SQLean `regexp.so`, whereas Letos already provides built-in Qt-based `REGEXP` and intentionally dropped ICU packaging in 3.4.18 (`ChangeLog.md`) due to cross-platform maintenance cost.'
close_wontfix 5359 'Closing as wontfix / not planned: Code snippets, custom SQL functions, and Execute SQL from File (with dot-commands in 4.0.0 #5290) already cover this; storing custom metadata tables inside user databases is intrusive, and the author noted external scripts suffice.'
close_wontfix 5178 'Closing as wontfix / not planned: Official Debian/Ubuntu repo packaging is handled by distro maintainers (Debian bug #827236), not upstream; outside core repo scope.'
close_wontfix 4912 'Closing as wontfix / not planned: Support question already answered and acknowledged by author: `DATETIME` is not a SQLite 3 storage class/affinity and the column type combobox is editable for arbitrary type names.'
close_wontfix 4904 'Closing as wontfix / not planned: SQLite 3.54.0 (with full JSONB support) is already bundled in Letos 4.0.4+ (`ChangeLog.md`), and `JSONB` is not a SQLite column type/affinity (stored as BLOB; custom type names can already be typed into the editable combobox).'
close_wontfix 4898 'Closing as wontfix / not planned: Subjective terminology preference; existing labels ("Erase table data" in `Letos/gui/dbtree/dbtree.cpp`) are established across 30+ translations and clearer to non-SQL users.'
close_wontfix 4799 'Closing as wontfix / not planned: Documentation/wiki request for the legacy sqlitestudio.pl wiki rather than a codebase defect; also superseded by the Letos rebrand (`letos.org`, #5441).'
close_wontfix 4708 'Closing as wontfix / not planned: Out of scope for a SQLite IDE; SQL identifiers and data routinely contain non-dictionary tokens, and bundling/maintaining multi-language spell-check dictionaries adds heavy complexity for minimal benefit.'
close_wontfix 4695 'Closing as wontfix / not planned: Requesting a complete platform-specific UI rewrite; Letos is a cross-platform Qt 6 MDI application and already updated to Qt 6 + SVG icons + Fusion Light/Dark themes in 4.0.0–4.0.2.'
close_wontfix 4686 'Closing as wontfix / not planned: Out of scope for a local SQLite database manager; file transfer belongs to dedicated FTP/sync tools and carries security/maintenance overhead.'
close_wontfix 4663 'Closing as wontfix / not planned: Known upstream Qt behavior on macOS (`QKeySequenceEdit` in `Letos/gui/dialogs/configdialog.cpp` receives `Qt::KeypadModifier` for arrow keys per Qt docs); cosmetic Qt/macOS quirk unless resolved upstream in Qt 6.'
close_wontfix 4515 'Closing as wontfix / not planned: Out of scope; SQLite is a local file database and building a networked client-server/auth layer for external apps is outside Letos'"'"'s scope.'
close_wontfix 4427 'Closing as wontfix / not planned: Intentional design per maintainer: file dialogs intentionally remember the last-used directory rather than the shortcut'"'"'s startup directory.'
close_wontfix 4353 'Closing as wontfix / not planned: Upstream SQLite / Windows 9P virtual filesystem locking limitation on WSL2 UNC paths, not a Letos bug.'
close_wontfix 4208 'Closing as wontfix / not planned: SQLite stores UTF-8/UTF-16 text natively; adding legacy codepage (GBK) transcoding in the data grid for non-UTF-8 data written by third-party apps is out of scope and risks data corruption.'
close_wontfix 4170 'Closing as wontfix / not planned: Out of scope; PoorSQL is a T-SQL (.NET) formatter incompatible with SQLite SQL and Letos'"'"'s C++/Qt plugin API (Letos already ships `SqlEnterpriseFormatter` and `SqlFormatterSimple`).'
close_wontfix 4155 'Closing as wontfix / not planned: Maintainer noted in Dec 2024 that counting rows across thousands of tables or multi-GB tables triggers full table scans and long read locks; undesirable performance/UX trade-off.'
close_wontfix 4154 'Closing as wontfix / not planned: Confirmed by reporter to also reproduce in official `sqlite3.exe`; upstream SQLite / WAL / filesystem limitation rather than a Letos bug.'
close_wontfix 4099 'Closing as wontfix / not planned: Against SQL/SQLite fundamentals as explained by maintainer; table rows have no intrinsic stored display order, and row drag-and-drop would mislead users.'
close_wontfix 3882 'Closing as wontfix / not planned: `Letos/cmake/letos_sqlite3.cmake` intentionally uses system `find_package(SQLite3)` by default (with `-DCUSTOM_SQLITE3` for official builds); vendoring SQLite conflicts with distro packaging and maintainer stance.'
close_wontfix 3786 'Closing as wontfix / not planned: Open-ended stylistic/refactoring meta-ticket (e.g., variable declarations outside loops) with no user-facing benefit and high churn risk.'
close_wontfix 3772 'Closing as wontfix / not planned: External Linux distribution/store packaging task (Flathub submission/maintenance), outside core application code scope (consistent with #5734, #5735, #5656, #5645).'
close_wontfix 3771 'Closing as wontfix / not planned: External Linux distribution/store packaging task (Snap Store submission/maintenance), outside core application code scope (consistent with #5734, #5735, #5656, #5645).'
close_wontfix 3681 'Closing as wontfix / not planned: Self-marked "RESOLVED" by the author; mixes already-present multi-column sorting with an out-of-scope redesign to replace the table view with a custom query/filter/sort panel.'
close_wontfix 3679 'Closing as wontfix / not planned: General opinion/discussion thread pointing to VS Code for inspiration rather than an actionable bug or feature request.'
close_wontfix 3661 'Closing as wontfix / not planned: Requests a toggleable "Alternative app design" mode and replacing `ColumnDialog` with inline structure editing; out of scope and undesirable UX/maintainability trade-off.'
close_wontfix 3658 'Closing as wontfix / not planned: By design (`DELETE_ROW` is bound to `Qt::Key_Delete` and `ERASE` to `Alt+Backspace` in `Letos/gui/datagrid/sqlqueryview.h:33-37`, both user-configurable in Hotkeys), and uncommitted-row deletion confirmation was added in 3.3.0 (#3639).'
close_wontfix 3654 'Closing as wontfix / not planned: Requests removing the per-window database selector in favor of a query-centric paradigm; contradicts established architecture (3.3.0 #3975 intentionally standardized database dropdowns across Table/View/SQL Editor windows).'
close_wontfix 3646 'Closing as wontfix / not planned: By design: `SqlQueryView::paste()` (`Letos/gui/datagrid/sqlqueryview.cpp:1364`) deserializes external clipboard text as TSV rows/columns for spreadsheet pasting, whereas pasting inside an active inline/Value Editor inserts multi-line text into a single cell.'
close_wontfix 3637 'Closing as wontfix / not planned: `Db::interrupt()` (`Letos/core/db/abstractdb3.h:457`) already invokes `sqlite3_interrupt()`, which is the only safe cancellation mechanism SQLite provides; force-killing arbitrary frozen C/JS/Tcl/Python user functions in-process is unsafe/upstream-limited.'
close_wontfix 3375 'Closing as wontfix / not planned: Outdated MinGW/Breakpad premise and disproportionate cross-platform maintenance, privacy, and server-infrastructure overhead for crash-reporting telemetry in an open-source desktop app.'
close_wontfix 3282 'Closing as wontfix / not planned: Bundling `.ts` sources, live translation submission servers, and dynamic QTranslator overrides is out of scope given Letos'"'"'s Crowdin (`crowdin.yml`) and LLM-assisted translation workflow.'
close_wontfix 3254 'Closing as wontfix / not planned: Storing comma-separated foreign keys in a text field breaks relational normalization and SQLite FK constraints (should use a junction table).'
close_wontfix 2943 'Closing as wontfix / not planned: Upstream Windows/SQLite VFS behavior: an open SQLite connection holds a file handle without `FILE_SHARE_DELETE`, so external apps (e.g. EF Core `EnsureDeleted()`) cannot delete the DB file while connected.'
close_wontfix 2909 'Closing as wontfix / not planned: Auto-reloading open table views on every write is expensive and `sqlite3_update_hook` cannot detect external-process writes; manual refresh remains the intentional trade-off.'

# === B-arch (60 issues — optional via --include-arch) ===
if [[ "$INCLUDE_ARCH" -eq 1 ]]; then
  close_wontfix 5825 'Closing as not planned (requires significant architectural change): Database names act as unique global keys across `DbManager`, `DbAttacher`, implicit `ATTACH` aliases, SQL history, and session storage; allowing duplicates per group requires a pervasive core overhaul.'
  close_wontfix 5765 'Closing as not planned (requires significant architectural change): SQLite natively stores UTF-8/UTF-16 text; transparently transcoding non-UTF8 payloads (e.g., GBK) on read and write across `DbSqlite3`, models, and editors requires deep driver/model plumbing.'
  close_wontfix 5659 'Closing as not planned (requires significant architectural change): Extracting `UpdateManager` out of core into a loadable plugin with CLI/registry disablement touches core initialization, plugin API/loading, and multi-platform packaging.'
  close_wontfix 5604 'Closing as not planned (requires significant architectural change): Requires refactoring all manually constructed widgets, menus, and actions across `Letos/gui` and `Plugins/` to support dynamic `retranslateUi()` on `QEvent::LanguageChange`.'
  close_wontfix 5585 'Closing as not planned (requires significant architectural change): Major net-new subsystem (hidden tracking tables/triggers on target DBs, periodic polling, live 1000-row monitor subtab, paginated history browser) with significant architecture and user-DB safety implications.'
  close_wontfix 5554 'Closing as not planned (requires significant architectural change): Reworking `Plugins/ScriptingTcl` linkage and configuration to dynamically load a user-provided Tcl runtime via stubs (like `ScriptingPython`) requires substantial plugin build and runtime changes.'
  close_wontfix 5553 'Closing as not planned (requires significant architectural change): Redesigning `Plugins/ScriptingTcl` execution contexts from per-call interpreters to a shared fully-initialized interpreter with namespaces (depends on #5554).'
  close_wontfix 5444 'Closing as not planned (requires significant architectural change): Full nested form/sub-form data entry is a major new UI subsystem out of scope for generic grid/form editing; the narrowed follow-up (FK dropdown search + inline creation) overlaps with #4089 and #5601.'
  close_wontfix 5310 'Closing as not planned (requires significant architectural change): Building a visual B-tree/page/header inspector (like sqlite-internal.pages.dev) requires implementing a standalone SQLite file-format parser and dedicated graphical inspector plugin.'
  close_wontfix 5219 'Closing as not planned (requires significant architectural change): Requires a new network-based `Db` driver plugin implementing libSQL'"'"'s HTTP protocol, async/auth handling, and schema/transaction mapping distinct from local SQLite C APIs.'
  close_wontfix 5211 'Closing as not planned (requires significant architectural change): Although plugin-based `CellRenderer` infrastructure was added in 4.0.0 (`ChangeLog.md` #3886, `Plugins/CellRendererImage`), evaluating arbitrary user-defined SQL expressions per column/cell during grid rendering requires new expression-eval, caching, and per-column config architecture.'
  close_wontfix 5159 'Closing as not planned (requires significant architectural change): Implementing a configurable "data-only mode" plugin that selectively disables/hides core menus, toolbars, and Structure/DDL tabs requires new plugin UI-restriction hooks across `MainWindow`, `TableWindow`, and `ViewWindow`.'
  close_wontfix 5052 'Closing as not planned (requires significant architectural change): SEE is proprietary/commercial and requires a new database driver plugin supporting user-supplied SEE-compiled shared libraries, dynamic symbol resolution (`sqlite3_key*`), and SEE-specific cipher/key configuration.'
  close_wontfix 4920 'Closing as not planned (requires significant architectural change): Integrating external LLM APIs (provider config, credential handling, async HTTP streaming, schema context assembly, prompt/UX design) is a major new subsystem.'
  close_wontfix 4672 'Closing as not planned (requires significant architectural change): Building a visual drag-and-drop query builder (table/join canvas, expression editor, bidirectional SQL generation) is a major new subsystem comparable in scale to the ERD editor (overlaps with #3151).'
  close_wontfix 4615 'Closing as not planned (requires significant architectural change): Nested collapsible row grouping / pivot-table display in the data grid requires a major new proxy model and tree-grid rendering subsystem.'
  close_wontfix 4547 'Closing as not planned (requires significant architectural change): Integrating SQLite'"'"'s `sqlite3_recover` API and a guided database-recovery workflow/UI is a large net-new subsystem.'
  close_wontfix 4523 'Closing as not planned (requires significant architectural change): Named multi-workspace/perspective management (saving/restoring arbitrary sets of MDI windows, SQL editors, and UI layout presets) requires a significant session and UI-layout architecture extension (overlaps with #344).'
  close_wontfix 4500 'Closing as not planned (requires significant architectural change): Adding a live-synced foreign-table reference side panel alongside the data grid is a major new UI/data-browsing feature (note: Form View FK preview was added in 4.0.0 #5509, not a grid side panel).'
  close_wontfix 4497 'Closing as not planned (requires significant architectural change): Allowing users to reorder/hide/show toolbar icons requires a new toolbar-customization UI and persistence framework.'
  close_wontfix 4420 'Closing as not planned (requires significant architectural change): Converting RDF/JSON-LD graphs into relational SQLite tables requires a large net-new import plugin and graph-mapping subsystem.'
  close_wontfix 4141 'Closing as not planned (requires significant architectural change): `Plugins/ScriptingTcl/scriptingtcl.cpp` intentionally skips automatic `Tcl_Init()` for per-call performance (exposing manual `tcl_init` at line 695); supporting `init.tcl` seamlessly requires redesigning Tcl interpreter pooling/lifecycle (related to #5553).'
  close_wontfix 4139 'Closing as not planned (requires significant architectural change): Empty template body, though title requests an Excel (`.xlsx`/`.xls`) import plugin, which requires introducing a new spreadsheet-parsing dependency and import plugin (overlaps with #3774).'
  close_wontfix 4086 'Closing as not planned (requires significant architectural change): Loading a script file that exports multiple scalar/aggregate SQL functions with shared state requires a new scripting-extension registration model and plugin API.'
  close_wontfix 4080 'Closing as not planned (requires significant architectural change): Adding a new `ScriptingLua` plugin requires a full scripting plugin implementation, Lua runtime integration, and cross-platform packaging/CI support.'
  close_wontfix 4079 'Closing as not planned (requires significant architectural change): Adding a new `ScriptingPhp` plugin requires embedding/interfacing a PHP runtime, a full scripting plugin implementation, and complex cross-platform packaging.'
  close_wontfix 4068 'Closing as not planned (requires significant architectural change): Cross-editor/schema/data usage search (`Alt+F7`) across SQL editors, views, triggers, indexes, and table data requires a new search/indexing subsystem and results UI.'
  close_wontfix 3851 'Closing as not planned (requires significant architectural change): Building an interactive charting subsystem (chart types, axes, series mapping, rendering) for query results is a major net-new feature/plugin.'
  close_wontfix 3810 'Closing as not planned (requires significant architectural change): Providing storage statistics and charts via SQLite'"'"'s `dbstat` virtual table requires a new UI/visualization subsystem and `SQLITE_ENABLE_DBSTAT_VTAB` support.'
  close_wontfix 3775 'Closing as not planned (requires significant architectural change): Adding a new `XlsxExport` plugin requires integrating a third-party XLSX writer library across all platforms and building a full export plugin.'
  close_wontfix 3774 'Closing as not planned (requires significant architectural change): Adding a new `XlsxImport` plugin requires a third-party XLSX reader library, multi-sheet selection UI, and cross-platform dependency management (overlaps with #4139).'
  close_wontfix 3766 'Closing as not planned (requires significant architectural change): As noted by maintainer, requires extending the `Db` plugin API with encryption targets/conversion methods plus new UI workflows for encrypt/decrypt.'
  close_wontfix 3753 'Closing as not planned (requires significant architectural change): Building a 3rd web-based frontend on top of `coreLetos` is a massive architectural undertaking outside the desktop Qt application scope.'
  close_wontfix 3570 'Closing as not planned (requires significant architectural change): Requests a new persistent metadata storage subsystem (table/column descriptions, custom enum meta-lists, and custom FK dropdown queries) spanning core storage, schema/DB tree, tooltips, and grid delegates.'
  close_wontfix 3557 'Closing as not planned (requires significant architectural change): Replacing paginated `SqlQueryModel` with dynamic/infinite-scroll row loading requires major changes across `QueryExecutor`, row counting, and grid model/view architecture (the page-count bug was split into #3558).'
  close_wontfix 3551 'Closing as not planned (requires significant architectural change): Exposing C++ SQL parser/AST, code assistant, formatter, notification manager, and select resolver across Tcl/Python/QJSEngine scripting plugin boundaries requires a major new scripting/plugin API layer.'
  close_wontfix 3487 'Closing as not planned (requires significant architectural change): Maintainer'"'"'s 2026-05-30 feasibility analysis confirmed displaying and supporting temp tables across `DbTree` and all Letos features requires pervasive, error-prone changes across core and GUI.'
  close_wontfix 3429 'Closing as not planned (requires significant architectural change): Automatic zipped background backups on shutdown, lock/progress handling on restart, disk-space checks, and SQLite Online Backup API integration form a substantial new subsystem.'
  close_wontfix 3379 'Closing as not planned (requires significant architectural change): Implementing an undo/revert/snapshot mechanism to protect against accidental table or data deletion requires a major new subsystem.'
  close_wontfix 3378 'Closing as not planned (requires significant architectural change): Polling external DB changes (e.g., `PRAGMA data_version`), diffing modified tables/rows/cells, and flashing live updates in `DbTree` and `SqlQueryView` is a large new subsystem (scheduled 4.1.0).'
  close_wontfix 3369 'Closing as not planned (requires significant architectural change): Introducing a new plugin type/framework and language-specific plugins to generate entity classes/structs from table schemas is a major net-new plugin-API/subsystem addition.'
  close_wontfix 3368 'Closing as not planned (requires significant architectural change): Building a dedicated load/performance testing plugin that bypasses transparent attaching to benchmark raw query execution is a large net-new subsystem.'
  close_wontfix 3366 'Closing as not planned (requires significant architectural change): Refactoring the core SQL `Completer` into a pluggable service API so plugins can provide completion for other languages is a major core/plugin-API architectural change.'
  close_wontfix 3363 'Closing as not planned (requires significant architectural change): Introducing a new plugin service interface (`PluginType`) and editor integration so plugins can provide syntax checkers for arbitrary languages is a core plugin-API architectural change.'
  close_wontfix 3361 'Closing as not planned (requires significant architectural change): `SqlQueryModel::commit()` (`Letos/gui/datagrid/sqlquerymodel.cpp:423`) runs synchronously on the GUI thread; making commits asynchronous requires substantial threading, UI-locking, and model-state synchronization changes.'
  close_wontfix 3357 'Closing as not planned (requires significant architectural change): Implementing a full schema and data diff/reconciliation plugin with HTML/SQL migration reports is a major net-new subsystem.'
  close_wontfix 3356 'Closing as not planned (requires significant architectural change): Embedding a Perl interpreter (`perlembed`) introduces a heavy cross-platform runtime/build dependency and major new plugin maintenance burden.'
  close_wontfix 3355 'Closing as not planned (requires significant architectural change): Embedding a Ruby interpreter introduces a heavy cross-platform runtime/build dependency and major new plugin maintenance burden.'
  close_wontfix 3335 'Closing as not planned (requires significant architectural change): Adding a dedicated SpatiaLite database plugin (handling spatial metadata, triggers/indexes, and native dependencies) is a major new plugin/subsystem; users can already load `mod_spatialite` via SQLite extensions.'
  close_wontfix 3302 'Closing as not planned (requires significant architectural change): Displaying configurable foreign-table lookup columns inline in the data grid requires per-table metadata persistence, lookup query/cache plumbing, and non-trivial edit-vs-display model changes.'
  close_wontfix 3242 'Closing as not planned (requires significant architectural change): Per-editor transaction isolation requires giving each SQL editor window its own independent DB connection and transaction lifecycle management.'
  close_wontfix 3153 'Closing as not planned (requires significant architectural change): Building a `MultiEditor` PDF viewer plugin requires bundling/maintaining a heavy cross-platform PDF rendering dependency (e.g., Poppler/QtPdf); BLOB load/save was split to #3344 and partially implemented in #4271.'
  close_wontfix 3151 'Closing as not planned (requires significant architectural change): Building a graphical drag-and-drop SQL query builder with bidirectional SQL generation/parsing is a major net-new subsystem (overlaps with #4672).'
  close_wontfix 2916 'Closing as not planned (requires significant architectural change): Running highlighted SQL is already supported (`F5`), while providing detailed human-readable syntax error diagnostics (beyond `ParserError` underlines in `Letos/gui/sqleditor.cpp:1048`) requires a major overhaul of the Lemon-based SQL parser (`sqlite3_parse.y`).'
  close_wontfix 2913 'Closing as not planned (requires significant architectural change): Xcode-style single-tab replacement with explicit pinning would require redesigning the MDI/taskbar window lifecycle (`MdiArea`, `TaskBar`, and `DbTree` open semantics).'
  close_wontfix 2794 'Closing as not planned (requires significant architectural change): Supporting MySQL, PostgreSQL, DB2, Oracle, and Apache Parquet import/export requires heavy external client/format libraries (libpq, OCI, Arrow/Parquet) and major dependency/plugin infrastructure.'
  close_wontfix 2507 'Closing as not planned (requires significant architectural change): Building a visual query/view designer and a full report generator requires massive net-new subsystems well beyond current architecture.'
  close_wontfix 1303 'Closing as not planned (requires significant architectural change): Remote DB editing over encrypted socket/SCP (author'"'"'s 2026 note proposes a 3rd server executable with TLS + auth) requires a major new client-server architecture.'
  close_wontfix 344 'Closing as not planned (requires significant architectural change): Introducing named projects/workspaces that persist and switch independent window/panel layouts across DB open/close requires a new session/workspace architecture (overlaps with #4523).'
  close_wontfix 63 'Closing as not planned (requires significant architectural change): Building a multi-table data-entry form designer and report builder (like Kexi/MS Access) is a massive net-new application subsystem outside current architecture.'
fi

echo "Done (EXECUTE=$EXECUTE, INCLUDE_ARCH=$INCLUDE_ARCH)."
