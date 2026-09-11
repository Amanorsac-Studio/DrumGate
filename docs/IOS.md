# iOS build

Drum Gate builds for iOS as an **AUv3 audio effect** plus the container app that carries it. Load it in any AUv3 host: AUM, Cubasis, GarageBand, Loopy Pro, Logic Pro for iPad.

The same `Source/` tree builds every platform. Nothing in the DSP is Windows-specific, and the one piece of platform code, the desktop standalone window, is excluded from the iOS target in `CMakeLists.txt`.

## What changes on iOS

| Area | Desktop | iOS |
|---|---|---|
| Formats | VST3, standalone | AUv3 extension, container app |
| Standalone window | Custom host window in `Source/Standalone.cpp` | JUCE's wrapper, which owns the audio session |
| Editor sizing | Resizable, corner grip, 944 to 1770 px wide | Host owns the size, no grip, 640 to 1770 px wide |
| Audio button | Opens the device chooser | Hidden; the host handles routing |
| Orientation | n/a | Landscape only, full screen |

The interface is 1180 by 770 at native scale and it scales as one piece, so it is laid out for iPad. It runs on iPhone in landscape at the 640 px floor, where the smallest labels get tight.

## Building it

This cannot be built on Windows. It needs macOS with Xcode.

```bash
git clone --depth 1 --branch 9.0.0 https://github.com/juce-framework/JUCE.git JUCE
cmake -S . -B build-ios -G Xcode -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_ARCHITECTURES=arm64 -DJUCE_PATH=JUCE
cmake --build build-ios --config Release
```

For the simulator, add `-DCMAKE_OSX_SYSROOT=iphonesimulator` and build with `CODE_SIGNING_ALLOWED=NO`.

## Continuous integration

`.github/workflows/ios.yml` has two jobs.

**Simulator** runs on every push and pull request. It needs no secrets, builds unsigned for the simulator, and runs the DSP test suite on the runner. This is the job that tells you whether the iOS build is broken.

**Signed device build** produces an `.ipa`. It checks for signing secrets first and skips itself with a notice when they are absent, so the workflow stays green on a fork or before the secrets are wired.

### Required secrets

These are the company-wide names from `05_AMANORSAC_MACOS_SIGNING_STANDARD` §3. Organisation visibility must be **All repositories**: "Private repositories" hides them from a public repo, where they resolve to empty strings and signing skips silently.

| Secret | Contents |
|---|---|
| `MAC_CERT_P12` | Base64 of the Developer ID Application `.p12` |
| `MAC_CERT_PASSWORD` | Password for that `.p12` |
| `APPLE_TEAM_ID` | `SGQVTNFK4Q` |
| `ASC_KEY_P8` | The App Store Connect `AuthKey_XXXXXXXX.p8`, raw text or base64 |
| `ASC_KEY_ID` | The `XXXXXXXX` from that filename |
| `ASC_ISSUER_ID` | UUID from App Store Connect, Users and Access, Integrations |

There are no iOS provisioning profiles in the company certificate store, so the device job does not import one. It signs with automatic provisioning and lets Xcode create the profiles through the App Store Connect key, which requires the App IDs to be creatable under the team.

An optional repository variable `IOS_EXPORT_METHOD` selects the export type. It defaults to `development`; use `app-store` for TestFlight or `ad-hoc` for direct distribution.

A caveat worth stating: the certificate inventory in standard 05 is a macOS set. `developerID_application` signs Mac software for direct distribution and is not an iOS signing identity. If the device job fails on identity matching, the team needs an Apple Development or Apple Distribution certificate for iOS, and `MAC_CERT_P12` should be replaced with that in this workflow only.

### Bundle identifiers

The container app is `studio.amanorsac.drumgate`. JUCE derives the extension identifier from it, so the App IDs you register must cover both the app and its `.AUv3AppExtension` child. A wildcard App ID of `studio.amanorsac.*` covers both.

## What is verified

The simulator job passed on a macOS 15 runner. The iOS target configures, compiles for the simulator on arm64, and produces both the container app and the AUv3 extension. The job fails if either bundle is missing, so the green check means they exist. The DSP suite also compiles and passes with clang on macOS.

## What is not

No device build exists. The signing secrets are not visible to this repository under the names above, so the device job skips itself and no `.ipa` has ever been produced.

Nothing has been launched. The app has not run on a device or in the simulator, the AUv3 has not been loaded by a host, and the iOS editor sizing path has never been seen on screen. It compiles; that is all that is known. Nothing has been checked against the App Store review guidelines.
