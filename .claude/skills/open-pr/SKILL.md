---
name: open-pr
description: Finish a feature in one go - check the build and tests, put the work on a feature branch, commit, push and open the GitHub pull request against main with this project's description. Use when the user says to commit and push, open/create a PR, "ship it" without the /ship command, or wraps up a feature, even if they only say "commit this" while more steps would follow.
---

# Open a pull request

Replaces the chain "commit this → push it → open the PR" with one turn. Do the steps below with as few tool calls as possible: run independent checks together.

The remote default branch is `main`; the local `master` tracks `origin/main`. PRs always target `main`.

## 1. Check the state (one step)

Together: `git status --short`, `git branch --show-current`, `git log origin/main..HEAD --oneline`, and the quiet build + full test suite from `CLAUDE.md` ("Keeping output small").

- Build or tests fail: stop. Report the failure, commit nothing.
- Nothing to commit and nothing ahead of `origin/main`: say so and stop.
- Changes outside the feature (stray scratch files, `zz_*` probe tests, generated files under `build/` or `resource/`): leave them out and name them in the report. Never commit secrets (`.env`, credentials, `.claude/settings.local.json`).

## 2. Branch

- On `master` or `main`: create `feature/<kebab-name>` from it, named after what the change does (`feature/dodge-roll`, `feature/dev-tools`). The uncommitted work comes along.
- Already on a feature branch: stay on it.

## 3. Commit

Stage the feature's files by name, not `git add -A`. Message: a short imperative subject (as in `git log`: "Add F3 developer tools panel"), a blank line, then a few lines on what changed and why. End it with the attribution lines the conversation's instructions give for commits. Several unrelated changes: one commit each.

## 4. Push and open the PR

`git push -u origin <branch>`. Then `gh pr view --json url` to see whether the branch already has a PR:

- It has one: the push updated it. Report the URL.
- It doesn't: `gh pr create --base main --title "<subject>" --body-file <scratchpad file>` with this body:

```
## Summary
<one or two sentences: what the player or developer gets>

## Changes
- <controls, numbers and rules that changed, the main new code>

## Tests
- <new tests in a line or two>; full suite: <N> passed

## Docs
- <docs pages and rules updated>

## Not checked
- [ ] <what was not verified, e.g. play-testing in the game window>
```

End the body with the attribution line the conversation's instructions give for pull requests.

## 5. Report

Three lines at most: the branch, the commit(s), the PR URL. Then suggest the review in one line: `/clear` then `/ship` for a big PR, or the lighter review for a small one. Never merge here: merging is the `merge-pr` skill, on the user's request.
