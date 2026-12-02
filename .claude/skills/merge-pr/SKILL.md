---
name: merge-pr
description: Merge a reviewed GitHub pull request of this project and clean up after it - merge commit into main, switch to master and pull, delete the feature branch locally and on GitHub. Use only when the user asks to merge ("merge it", "merge the PR", "make the merge"); never on your own initiative.
---

# Merge a pull request

Replaces "merge it → switch to master and pull → delete the branch" with one turn. Only run it when the user asked to merge: merging publishes the work to `main`, and the user decides when.

## 1. Find the PR and check it (one step)

The PR is the one the user named, else the current branch's. Together:

- `gh pr view <n> --json number,title,state,mergeable,headRefName,statusCheckRollup`
- `git status --short` and `git log @{u}..HEAD --oneline` (unpushed commits)

Stop and report, without merging, when:
- the PR isn't open, or GitHub reports it not mergeable (conflicts);
- a CI check failed (the repo has none today; if checks appear, they must pass);
- the working tree has uncommitted changes, or the branch has commits that aren't pushed. Those would be left out of the merge; ask whether to commit and push them first.

## 2. Merge

`gh pr merge <n> --merge` (a merge commit, like every earlier PR here). Don't use `--delete-branch`: it switches to a local `main`, which doesn't exist here (the local branch is `master`).

## 3. Clean up (one step)

```
git switch master && git pull --ff-only
git branch -d <headRefName>
git push origin --delete <headRefName>
```

`git branch -d` refuses a branch that isn't merged: if it does, stop and report rather than forcing it with `-D`. A remote branch that is already gone isn't an error.

## 4. Report

Two lines at most: the merge commit on `main` and that you're on an up-to-date `master` with the branch deleted.
