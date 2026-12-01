---
name: delete-comment
description: Audit firmware and utility comments, remove redundant or stale prose, file local issues for workarounds, and preserve decisions in ADRs.
---

Scope the pass to the requested hand-written files under firmware. Read the implementation, callers and tests before classifying each comment. Check the working tree again before editing.

- Delete a tautology when the implementation already says the same thing.
- Delete a stale comment after verifying the current behavior.
- For an excuse, record the workaround, its owner and the condition for removal in the repository's issues directory.
- For a decision record, move the choice, reason and consequences into a related record under docs/adr, or create one.
- Preserve license notices, attribution, executable directives and text consumed by tools. Keep legacy contracts that still need a decision or a test in the ratchet until their information has a home.

Run python3 tools/check-comments.py from firmware. After removing grandfathered comments, run it with --prune and review the baseline diff. Verify a new standalone or trailing comment fails. Run tools/check.sh. Report source lines removed separately from ADR and issue lines added.
