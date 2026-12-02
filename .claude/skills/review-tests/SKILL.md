---
name: review-tests
description: Audit this game's GoogleTest suite for tests that do not earn their place - tests that only read a constant or a catalog/data table back, copy-paste tests that differ by one enum value, tautologies that compare a value with the constant it was built from, and tests that duplicate a stronger test elsewhere - then remove, merge or convert them without losing coverage, and fix whatever keeps producing them (a skill or doc that asks for them). Use whenever the user asks to review, audit, clean up, prune, slim down or "check the relevance" of tests, asks which tests are useless, trivial or redundant, complains the suite is slow, bloated or full of noise, or asks whether a test file or suite is worth keeping, even if they only name one file.
---

# Reviewing the tests

The suite is there to catch real mistakes in game rules. A test that cannot fail for a real mistake still costs: every balance change has to be made twice, a wrong number passes as long as the test repeats it, and readers wade through noise to find the tests that matter. AGENTS.md already says "only meaningful tests"; this skill is how to find the ones that slipped through and remove them without losing anything.

Read AGENTS.md (Tests) and docs/testing.md first. They define what a meaningful test is here.

## 1. Survey the whole suite cheaply

You cannot read 20k lines of tests one by one, and you should not try. Get the shape first:

- Count tests and lines per file (`find tests -name '*_test.cpp' | xargs wc -l | sort -n`, `grep -c '^TEST'`).
- Dump every `Suite.Case` name into a scratch file. Names here state the behaviour, so suspicious ones stand out: `...Costs300...Takes1200Work...`, `...RoundTripsThroughItsSaveKey` repeated per type, `Has...`, `Defaults...`, `...HasItsOwn...`, `Is...Liquid`.
- List the shortest test bodies (an awk over `^TEST` blocks, sorted by line count). Three to ten line tests are where tautologies and data reads hide. Short is not bad by itself: a short test of a real edge case stays.

Then read the suspicious ones in full, plus the whole file wherever a pattern clusters (one file had ~25 of them).

## 2. What to flag

Judge each test by one question: **what real mistake would make this fail?** If the only answer is "someone changed the number on purpose", it is not a test of behaviour.

- **Data mirrors**: the test reads a value out of a table (construction catalog cost, effort, staffing, power, recipe fields, footprint) and compares it with the same literal. The numbers belong in docs/world-construction.md.
- **Tautologies**: the expected value is the very constant the code used (`EXPECT_EQ(health, BattleTankHealth)` right after `spawn_battle_tank()` copied `BattleTankHealth` in).
- **Per-type copies**: N tests identical but for an enum value (`<Type>RoundTripsThroughItsSaveKey`). Replace them with one loop over every value up to the enum's `Last<Enum>` constant; the loop also covers values that never had a test (it found Headquarters and Mine uncovered).
- **Superseded tests**: a weaker test whose rule is proven by a stronger one. A catalog recipe test is superseded by the system test that runs a staffed building and checks inputs consumed and outputs produced; a "needs 10 workers" read is superseded by "half the workers gives half the rate".
- **Wrappers re-tested**: a type that became an alias or a thin wrapper of another (`using Card = Box;`, a tab bar that is a row of buttons) still carrying tests of the behaviour it now inherits. Keep only what the wrapper adds itself (a default style, a rule of its own) and look for that rule's missing test while you are there. `git log` on the wrapper's header usually shows when it stopped being its own class.
- **One-entry-per-test config checks** (default key bindings): the controls are a real contract, so keep the check, but merge into one table test per context.
- **Duplicated coverage across layers**: a WorldModel test that re-checks a system's edge case. Only flag it when it repeats edge cases; tests that check the wiring (request -> tick -> system) are fine.

Keep, even if they look small:
- Tests that drive real code with input and check the outcome (an inventory layout test that fills slots and checks leftovers proves filtering through the real `add()`).
- Edge cases and guards (`TextEntryDefaultsLeaveLettersAndSpaceFreeForTyping` guards against a real bug).
- Tests whose small body hides a real rule (hit chance clamping, a default facing).

## 3. Before deleting, prove nothing is lost

For every test you plan to remove, name the test that still covers the behaviour (or say there is none, and convert instead of deleting). When a rule is only covered by the doomed test, rewrite it as a behaviour test (a staffed-production test instead of a recipe read) rather than dropping it.

## 4. Look for the cause

Low-value tests usually arrive in batches because something asks for them. Grep `.claude/skills/` and `docs/` for the pattern (test names, "tests that ..." checklists). Here it was the new-building skill requiring a cost test, a recipe test and a save-key test for every building. Fix the source, or the cleanup comes back with the next feature.

## 5. Report, then apply on approval

Deleting tests is a judgment the user should see first. Report, grouped by pattern, most tests saved first:

```
## <pattern> (<n> tests)
<file>: <test names, or "every ...Costs... test">
Why it adds nothing: <one sentence>
Covered instead by: <test(s)>   |   Convert to: <new test>
Recommendation: delete | merge into one loop | convert
```

End with the totals (tests and lines that would go), the root cause if found, and ask whether to apply. When the user asked outright to clean up (not just to review), go straight to applying.

## 6. Applying

- Remove whole `TEST(...) { ... }` blocks. Files here may have CRLF line endings: a regex or sed edit that assumes `\n` silently matches nothing, so edit with the Edit tool or a small Python script that preserves the file's newline style, and check the diff (`git diff --stat`).
- Drop helpers and includes that only the removed tests used.
- Write the replacement tests (loops, conversions) in Given / When / Then like the rest.
- Update the skill or doc that caused the batch, and docs/testing.md if it lists anything you changed.
- Build and run the full suite from the repository root in MSYS2 UCRT64 (the commands in AGENTS.md; in PowerShell put `C:\msys64\ucrt64\bin` first on PATH). Check the new tests actually ran (`--gtest_filter=` on their names) and report the test count before and after.
- Do not commit unless asked.
