---
paths:
  - "tests/**"
---

# Writing tests

AGENTS.md sets the frame (Given / When / Then, only meaningful tests, PascalCase names). In practice:

- **Reuse the fakes** in `tests/support/` instead of writing new ones: `FakeCanvas`, `FakeKeyboard`, `FakePointer`, `fake_input.hpp` (world bindings), `FakeDrive` / `add_fake_drive()`, `AlwaysHit`, `TempDir`. docs/testing.md says what each does. A fake two test files need goes there.
- **Test what a thing does, not what a table says.** Do not read a catalog or constant back (cost, effort, staffing, power, recipe fields, a spawned entity's constant health); run the system on the catalog entry and check the outcome instead (a staffed building given its inputs produces its output in one second). The numbers belong in docs/world-construction.md.
- **One loop, not one test per enum value**: check every value up to the enum's `Last<Enum>` constant, so a new value is covered as soon as the constant moves.
- **A wrapper's tests cover only what it adds**: a type that is an alias or thin wrapper of another (`using Card = Box;`) is not re-tested for the behaviour it inherits.
- **Name the test that still covers it** before deleting or merging a test.
- **Test through the public interface** on observable results, so the test survives refactoring; a pure refactor needs no new test, only the suite before and after.
- **Seeds and randomness**: pass a fixed seed, `AlwaysHit` or a fixed clock; never depend on time or the real random source.

The `review-tests` skill audits a whole suite against these points.
