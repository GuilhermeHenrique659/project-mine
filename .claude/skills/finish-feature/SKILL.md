---
name: finish-feature
description: Finish a feature, enhancement or bug fix locally in one go - check the build and tests, commit on a local feature branch, review it locally with review-changes, then merge it into master and delete the branch. No pull request, no push. Use when the user says to commit, wrap up, finish, merge, "ship it" or "we're done" with a change, even if they only say "commit this".
---

# Finish a feature locally

The project has a single developer: there are no pull requests. Work is reviewed locally and merged into the local `master`. Do the steps with as few tool calls as possible, running independent checks together.

## 1. Check the state (one step)

Together: `git status --short`, `git branch --show-current`, `git log master..HEAD --oneline`, and the quiet build + full test suite from `CLAUDE.md` ("Keeping output small").

- Build or tests fail: stop. Report the failure, commit nothing.
- Nothing to commit and nothing ahead of `master`: say so and stop.
- Changes outside the feature (scratch files, `zz_*` probe tests, generated files under `build/` or `resource/`): leave them out and name them in the report. Never commit secrets (`.env`, credentials, `.claude/settings.local.json`).

## 2. Branch and commit

- On `master`: create `feature/<kebab-name>` from it, named after what the change does (`feature/dodge-roll`, `fix/belt-overflow`). The uncommitted work comes along.
- Already on a feature branch: stay on it.

Stage the feature's files by name, not `git add -A`. Message: a short imperative subject (as in `git log`), a blank line, then a few lines on what changed and why, ending with the attribution lines the conversation's instructions give for commits. Several unrelated changes: one commit each.

## 3. Review locally

Run the `review-changes` skill on `master...HEAD`. Keep it proportionate: for a small change (a few files, no new module) a quick pass over the rules is enough.

- Findings to fix: fix them, rerun the affected tests and the full suite, commit the fixes on the branch.
- A finding that needs a decision: stop and ask the user; do not merge.

## 4. Merge into master

```
git switch master
git merge --no-ff feature/<name> -m "Merge feature/<name>: <subject>"
git branch -d feature/<name>
```

A conflict: stop and report the files; do not resolve it by guessing. Do not push: pushing to GitHub happens only when the user asks.

## 5. Report

Three lines at most: the commit(s), the review result, the merge. Then suggest `/clear` before the next step.
