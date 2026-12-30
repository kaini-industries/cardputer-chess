# Release Checklist

Use this checklist for every Cardputer Advance release. A release is approved
only when all evidence refers to the same immutable source commit and the exact
artifacts proposed for publication.

## 1. Prepare the Release Candidate

- [ ] Start from an up-to-date, clean `main` branch and record the candidate
      commit SHA.
- [ ] Choose `X.Y.Z` and confirm exact agreement between the intended `vX.Y.Z`
      tag, `custom_firmware_version` in `platformio.ini`, the embedded firmware
      version, README release status, staged directory, artifact filenames, and
      `release-manifest.json`.
- [ ] Confirm the intended ESP-NOW protocol version in code, the manifest, and
      release notes. Current source uses protocol v7.
- [ ] Use the successful **Build and Release Firmware** push run for this
      commit on `main` as the RC. It runs the offline release tests, native
      and host ASan/UBSan suites, and a clean `cardputer-adv` production build.
      Save the run URL, run ID, complete logs and the SHA-256 of `SHA256SUMS`
      shown in the run summary.
- [ ] Download the `cardputer-chess-X.Y.Z-cardputer-advance` artifact from
      that run. Check `shasum -a 256 SHA256SUMS` against the recorded digest
      and run `shasum -a 256 -c SHA256SUMS` in the extracted directory.
- [ ] Confirm the app fits the `0x300000` app partition and every merged segment
      remains within the 8 MB flash layout.
- [ ] Validate the complete image contains the expected ESP32-S3 segments at
      `0x0000`, `0x8000`, `0xE000`, and `0x10000`.
- [ ] Confirm both `firmware.bin` and `cardputer-chess-X.Y.Z-m5launcher.bin`
      match `cardputer-chess-X.Y.Z-app.bin` byte for byte. Verify their sizes
      and hashes in the release manifest and check every entry in `SHA256SUMS`.

The run ID, commit and checksum digest identify the RC. Keep the final
`X.Y.Z` version embedded throughout testing. No separate RC tag is needed.
Keep the GitHub Actions artifact available through promotion (30 days by
default). If it expires, select a new build and repeat hardware approval.

## 2. Hardware Release Gates

Test on at least two physical M5Stack Cardputer Advance units. Record the
device revisions, installation path, candidate commit, artifact hashes, tester,
date, and pass/fail evidence.

- [ ] On standalone device A, erase flash and install the complete image at
      `0x0000`. Verify cold boot, display, keyboard, side buttons, sound and
      persistence after a power cycle.
- [ ] On standalone device B, install the app-only image at `0x10000` over the
      previous stable release. Confirm compatible profiles, results, saved
      games, puzzle progress and settings survive.
- [ ] Run the [M5Launcher save and resume test](M5LAUNCHER_HARDWARE_TEST.md)
      on a device with Launcher installed. Use the candidate's
      `-m5launcher.bin` through the SD menu. Record the other app, Launcher
      version and both resume results. Direct writes to `0x10000` overwrite
      Launcher.
- [ ] For M5Burner testing, use the candidate factory image and verify its
      hash. Check the public catalog separately after it has been updated.
- [ ] Smoke-test Local, AI, puzzle, timed, save/resume, review, and game-over
      flows, including conventional first-move clock behavior.
- [ ] With both devices on protocol v7, verify host discovery, displayed opponent
      name/MAC suffix, timed and untimed pairing, move acknowledgements, clock
      synchronization, draw offer/response, time gift, terminal result, and
      disconnect/reconnect behavior.
- [ ] Attempt a multiplayer connection to the previous incompatible protocol
      and confirm it is rejected clearly rather than starting a divergent game.

Any firmware change after these tests invalidates the hardware approval and
requires a new RC and a fresh pass of the affected gates.

## 3. Draft and Publish

- [ ] After hardware approval, create the final `vX.Y.Z` tag at the approved
      commit. Leave the tag and build artifacts unchanged.
- [ ] On `main`, dispatch **Build and Release Firmware** with
      `release_tag=vX.Y.Z`, `release_channel=draft`, `candidate_run_id` set to
      the approved push run ID and `candidate_sha256` set to the recorded
      64-character SHA-256 of `SHA256SUMS`. The `prerelease` channel is also
      available if a public preview is intended. The `ci-only` channel does
      a fresh test build of a tag and cannot promote it.
- [ ] Confirm the promotion job verified the original run, tag commit,
      manifest, checksum digest and complete asset set. It attaches the exact
      eight approved files without rebuilding. Repeating the same dispatch
      can finish a partial upload when existing assets match.
- [ ] Download every draft asset, rerun checksum and image-layout validation,
      and compare the results with the RC evidence.
- [ ] Add release notes covering notable changes, compatibility and protocol
      requirements, installation offsets, data-retention warnings, known issues,
      deferred work, test results, and the approved commit SHA.
- [ ] Have a second person review the draft, evidence, filenames, version, and
      install instructions. Then publish without replacing any asset.
- [ ] Update the M5Burner catalog with the same approved factory-image hash and
      metadata. Perform a fresh catalog installation before announcing it.

## 4. Post-release and Rollback

- [ ] Verify the public downloads, checksums, release page, and M5Burner entry.
- [ ] Preserve the previous stable release and its assets. Multiplayer peers
      must upgrade or roll back together when protocol versions differ.
- [ ] Never move a published tag or silently replace an asset. If a serious
      defect appears, add a prominent release warning, withdraw the affected
      M5Burner entry, and publish a new patch release from a reviewed commit.

The release record should retain the tag and commit, CI run, tool versions,
manifest, checksums, hardware matrix, tester approvals, release URL, M5Burner
catalog version, and any accepted exceptions.
