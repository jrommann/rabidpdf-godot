# RabidPDF: project rules

## Commits
- Break work into small, single-purpose commits so history reads as a sequence of steps at a glance
  (one concern each: e.g. build config, one feature, tests, CI, docs).
- Subject line: imperative, <= 60 chars, prefixed with a type (`build:`, `feat:`, `test:`, `ci:`, `docs:`, `chore:`).
- Every commit should leave the project in a buildable state where practical.
- Never mix unrelated changes in one commit; stage files explicitly, not with `git add -A`.
