#!/usr/bin/env bash
# Posts an individual status update comment on each fixed Bucket C (Wave 1) issue in pawelsalawa/letos.
# Intended to be run by the upstream repository maintainer once the fixes are merged.
# Dry-run by default. Pass --execute to post comments, and optionally --close to also close each issue.
# Usage: ./comment_bucket_c_fixes.sh [--execute] [--close] [--repo owner/repo]
set -euo pipefail

REPO="pawelsalawa/letos"
EXECUTE=0
CLOSE=0
while [[ $# -gt 0 ]]; do
  case "$1" in
    --execute) EXECUTE=1; shift ;;
    --close) CLOSE=1; shift ;;
    --repo) REPO="$2"; shift 2 ;;
    -h|--help) echo "Usage: $0 [--execute] [--close] [--repo owner/repo]"; exit 0 ;;
    *) echo "Unknown argument: $1" >&2; exit 1 ;;
  esac
done

update_issue() {
  local num="$1"
  local comment="$2"
  if [[ "$EXECUTE" -eq 1 ]]; then
    if [[ "$CLOSE" -eq 1 ]]; then
      echo "Commenting and closing #$num..."
      gh issue close "$num" -R "$REPO" --reason "completed" --comment "$comment"
    else
      echo "Commenting on #$num..."
      gh issue comment "$num" -R "$REPO" --body "$comment"
    fi
  else
    if [[ "$CLOSE" -eq 1 ]]; then
      echo "[DRY-RUN] gh issue close $num -R $REPO --reason completed --comment $comment"
    else
      echo "[DRY-RUN] gh issue comment $num -R $REPO --body $comment"
    fi
  fi
}

update_issue 4760 'Fixed in commit `de2d194`: `SqliteSyntaxHighlighter::applyValidObjectFormat()` now merges `Cfg::getSyntaxValidObjectFormat()` instead of hardcoding `standardPalette().link()`, so configured custom color, bold, and italic settings are applied to valid database object names.'
update_issue 4346 'Fixed in commit `6e207f1`: `PopulateWorker::run()` now throttles `finishedStep()` progress emissions using `QElapsedTimer` (every 50 ms plus the final row) so populating large row counts no longer floods the GUI event queue.'
update_issue 2891 'Fixed in commit `624fdeb`: `ViewWindow::tabChanged()` now sets `loadDataAfterNextCommit = true` when clicking "Commit modifications and browse data" (and resets it on commit failure), so committing switches to the Data tab as expected.'
update_issue 3667 'Fixed in commit `b358fd1`: `MainWindow::refreshMdiWindows()` now sorts the Window List menu with `QCollator` in numeric mode so numbered windows (e.g. `SQL Editor 2` before `SQL Editor 10`) appear in natural order.'
update_issue 3872 'Fixed in commit `2f38714`: `TableWindow::addColumn()` now switches to the Structure tab after adding a column so the newly added column and Commit toolbar are immediately visible even when invoked from the Data tab.'
update_issue 3256 'Fixed in commit `a3e718e`: `DbAndroidJsonConnection::executeQuery()` now sets `executionResults.wasError = true` when the Android response contains `error_code`, ensuring SQL errors are properly reported instead of appearing as OK.'
update_issue 4487 'Fixed in commit `ec36059`: `DbAndroidPathDialog::updateValidations()` now tracks `updatingDbList || dbListUpdatePending` instead of `dbListCover->isVisible()` (which stayed true during `WidgetCover` fade-out) and re-runs validation when the async DB list finishes loading.'
update_issue 5791 'Fixed in commit `ec36059`: `DbAndroidPathDialog::updateValidations()` now tracks `updatingDbList || dbListUpdatePending` instead of the animated `dbListCover->isVisible()` state and re-validates when the async DB list finishes loading, so the OK button enables without manually re-selecting the database.'
update_issue 4222 'Fixed in commit `e5170c2`: `TsvSerializer::serialize()` now quotes cells containing `\r` or `\n` (in addition to tabs) and escapes embedded double quotes, with unit test coverage added in `DsvFormatsTest`.'
update_issue 3339 'Fixed in commit `f994b81`: `TsvSerializer` now uses `\n` as `rowSeparator` on macOS as well and normalizes `\r\n` line endings in `deserialize()` so pasting from Excel does not leave stray newline characters in cells, with unit test coverage added in `DsvFormatsTest`.'
update_issue 3669 'Fixed in commit `09f0de7`: `ColumnDialog::updateValidations()` now validates column names on edit and disables OK with an error indicator if a case-insensitive duplicate column name already exists in the table.'
update_issue 5551 'Fixed in commit `8cde1e9`: `TableModifier::handleSelect()` now traverses `WITH` CTE subselects when rewriting table references during table rename, with unit test coverage added in `TableModifierTest::renameTableInCteView()`.'
update_issue 4163 'Fixed in commit `207a3de`: Registered `SqliteReindex` with `FormatReindex` in `SqlEnterpriseFormatter` (guarding optional table names) and updated `SqlFormatterPlugin::format()` not to insert extra blank lines between already newline-terminated queries, with regression test added in `FormatterTest::test4()`.'
update_issue 4285 'Fixed in commit `68df203`: `SqlQueryView::executionEnded()` now adjusts `verticalHeader()` minimum width to fit the widest visible ROWID label in the loaded page so 6+ digit ROWIDs are not clipped.'

echo "Done (14 issues processed; EXECUTE=$EXECUTE, CLOSE=$CLOSE)."
