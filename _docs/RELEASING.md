# Debug and Release package flow

This page is the source of truth for promoting a tested candidate and publishing
its binaries. Build commands and platform prerequisites live in [`BUILD.md`](BUILD.md).
Do not promote a beta candidate before the user has built and played it on the
intended platforms.

## Planned promotion sequence

1. **Test the candidate branch.** Build the Linux Godowind export and Android
   APK, run the relevant C++ checks, and verify that the game starts and plays
   acceptably. Keep build, device, and known-limit evidence with the candidate.
   No merge or release is implied by a successful compile alone.
2. **Promote to `dev` after acceptance.** Merge the tested candidate into
   `dev`. The GitHub Actions build workflow produces Debug CLI/library
   artifacts, and the Godowind package workflow produces Debug Linux and
   Android artifacts. GitHub Actions artifacts currently expire after 30 days.
3. **Check the published Debug artifacts.** Download them from the successful
   `dev` workflow run. Verify the Linux archive contains its executable,
   libraries, Godot PCK, and matching extension. Verify and install the APK,
   then launch it on the target Android device. Record the workflow run and
   artifact names.
4. **Promote the accepted `dev` tip to `main`.** Do this after the Debug
   artifacts and runtime checks are accepted. A push to `main` builds Release
   binaries/libraries and Godowind Linux, Android, and Web package artifacts.
5. **Publish a versioned GitHub Release.** Use the agreed version tag only
   after the `main` Release artifacts have been verified. Android Release
   signing requires the repository Actions secrets documented in
   [`BUILD.md`](BUILD.md#signing-an-android-export).

## Current automation boundary

The build and package workflows currently run branch builds for `dev`,
`dev-v0.1.4-beta`, and `main`. The current `dev-v0.1.4-beta3` candidate is not
in those push triggers; test it locally until it is promoted, or update the
workflow triggers as a separate requested change. `dev` and candidate branch
builds use Debug settings; `main` uses Release settings.

Branch builds upload GitHub Actions artifacts; they do not create GitHub
Releases. The package workflow creates a GitHub Release only for a `v*` tag.
Its current tag guard requires the tagged commit to be reachable from `dev`.
Before tagging a merge commit that exists only on `main`, align that guard with
the agreed promotion policy and verify it on a non-release test. Do not push a
version tag while the ancestry rule is unresolved.

## Verification record

Record each promotion in the project changelog or milestone log with:

- source and destination branch names plus commit IDs;
- CMake configure/build and CTest commands, results, and toolchain versions;
- Godot export preset and output artifact paths;
- APK signature and native-library verification results;
- desktop and Android launch/gameplay checks, including device and renderer;
- workflow run URL and uploaded artifact names;
- remaining issues and any checks not performed.

Keep Debug and Release artifacts clearly named. Never replace a failed or
unverified package with a successful-looking release asset.
