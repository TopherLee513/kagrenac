# FEATURE BRANCH GATE

All items are initially unchecked. Mark complete only with implementation and verification evidence.

## Before implementation

- [ ] Read AGENTS.md
- [ ] Verify branch and accepted base
- [ ] Record starting commit
- [ ] Preserve user changes
- [ ] Confirm the user's Git approval once for the requested operation set; reuse that authorization without repeat prompts
- [ ] Never merge feature work into `main`
- [ ] Keep child features sequential: branch from the latest accepted milestone tip, verify, merge into the milestone, and push it before starting a conflicting child
- [ ] Promote a complete milestone to `dev` only when requested; tag the agreed version after the promotion
- [ ] Inspect baseline builds and tests

## Before push

- [ ] Implement assigned scope
- [ ] Document public interfaces
- [ ] Add regression tests
- [ ] Run portable and Godot builds
- [ ] Correct regressions
- [ ] Document blockers and unverified features
- [ ] Update milestone and status
- [ ] Review diff
- [ ] Run git diff --check
- [ ] Exclude proprietary assets, credentials and build outputs
- [ ] Create logical commits
- [ ] Push the feature branch and updated milestone only when covered by the user's authorization
- [ ] Record commit hashes and push result
- [ ] Report the branch result; continue to the next isolated child when hands-off work is authorized

## Verification log

| Commit | Build/test evidence | Status or blocker |
|---|---|---|
| | | |
