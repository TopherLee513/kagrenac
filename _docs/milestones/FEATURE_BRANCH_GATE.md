# Candidate promotion gate

This checklist governs promotion from a tested candidate branch to the debug
integration branch and then to the release branch. It is not a substitute for
the platform-specific requirements in [`../BUILD.md`](../BUILD.md) or the
promotion details in [`../RELEASING.md`](../RELEASING.md).

## Candidate branch → `dev`

- [ ] Candidate source and base commits are recorded.
- [ ] Full Morrowind world exploration streams from a user-selected local Data Files installation, including exterior/interior transitions and representative terrain/assets; record unverified cases separately.
- [ ] Inspect candidate source, caches, test inputs, packages, and build outputs to confirm no proprietary Bethesda plugins, archives, meshes, textures, audio, video, or other game assets are included. The user supplies their own installation at runtime.
- [ ] Linux Debug binaries/libraries build; required CTest suites pass.
- [ ] Godowind Linux package launches with the matching extension.
- [ ] Android Debug APK exports, passes signature/content checks, installs, and
  launches on a target device.
- [ ] Game-data selection, plugin scanning, world startup, touch controls,
  world-map dismissal, audio, and known failure paths are checked with actual
  game data where available.
- [ ] Issues that could not be checked are listed explicitly.
- [ ] Changelog and relevant component milestones match the implementation and
  evidence.
- [ ] User accepts the candidate for merge to `dev`.
- [ ] Debug workflow artifacts are downloaded, inspected, and tested after the
  merge.

## `dev` → `main`

- [ ] The accepted `dev` commit and Debug artifact run are recorded.
- [ ] Release build, libraries, Godowind Linux package, and Android APK are
  generated from `main`.
- [ ] APK signing identity, signature, packaged native libraries, and upgrade
  behavior are checked.
- [ ] Release runtime checks and remaining limitations are recorded.
- [ ] Repeat the artifact inspection to confirm no proprietary Bethesda game data/assets were introduced by the release build or packaging workflow.
- [ ] Version/tag policy and the release workflow's branch-ancestry check are
  verified before publishing a GitHub Release.

## Promotion record

| Stage | Commit | Workflow/artifacts | Verification and remaining issues |
|---|---|---|---|
| Candidate | | | |
| `dev` Debug | | | |
| `main` Release | | | |
