---
name: check-pr
description: Verify a pull request by number in the current repository. Reproduce the reported problem, check whether the PR fixes it, investigate regressions, and assess whether to use the proposed approach. Accept optional review notes for the specific PR.
---

# Check a pull request

Use `$check-pr <PR number>` or add free-form review notes after the number. For example, `$check-pr 1234 Pay particular attention to cancellation and retries.` The number is required. Treat the extra notes as priorities or constraints for that review.

## Establish the comparison

- Resolve the pull request in the current repository. Read its description, linked issue or other report, diff, and available checks. Identify the exact PR head and the corresponding pre-change revision. If the branch is behind and integration could affect the result, check the intended merge with the current target branch separately.
- Locate the affected entry points, shared callers, existing tests, and relevant repository instructions. Keep the active checkout intact. Use isolated checkouts or temporary copies when needed, with disposable data and settings for runtime checks.

## Test the claims independently

1. **Does the reported problem exist?** Try the reported steps against the pre-change code. Use the same entry point, relevant configuration, and inputs. Identify the cause from the observed behavior and code. Explain any difference between the environment available to you and the one in the report.
2. **Does the PR fix it?** Repeat the same check against the PR head. Where practical, run the PR's regression test against both revisions to confirm it detects the original failure. If it already passes on the pre-change code, investigate whether the fixture exercises the relevant condition.
3. **Does it introduce regressions?** Use the diff and its callers to choose adjacent behaviors worth comparing on both revisions. Include the user's review notes. Consider existing data, options, or saved state when the affected code handles them. Distinguish newly introduced failures from existing behavior and intentional changes.
4. **Would you fix it the same way?** Give a recommendation grounded in the results. Compare the PR with a focused correction or a broader approach when that trade-off matters. Explain what each option would preserve or change. Validate a promising refinement in isolation when practical.

## Report the result

Answer the four questions separately in the user's language. For actionable findings, give the triggering conditions, impact, and code location. Include the revisions, environments, and checks actually run when they matter. Distinguish reproduced results, conclusions from reading the code, and checks you could not run. Keep review feedback in the conversation unless the user asks you to publish it. Treat implementation, merging, and pushing as separate requests.
