# iOS build

AFD Gate builds for iOS as an **AUv3 audio effect** plus the container app that carries it. Load it in any AUv3 host: AUM, Cubasis, GarageBand, Loopy Pro, Logic Pro for iPad.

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
| `APPLE_DISTRIBUTION_P12` | Base64 of the **Apple Distribution** `.p12`, see below |
| `APPLE_DISTRIBUTION_PASSWORD` | Password for that `.p12` |
| `APPLE_TEAM_ID` | `SGQVTNFK4Q` |
| `ASC_KEY_P8` | The App Store Connect `AuthKey_XXXXXXXX.p8`, raw text or base64 |
| `ASC_KEY_ID` | The `XXXXXXXX` from that filename |
| `ASC_ISSUER_ID` | UUID from App Store Connect, Users and Access, Integrations |

The last four already exist at organisation level. Only the first two are new.

## The one thing still blocking a device build

A signed run failed twice and the annotations named both causes exactly.

**`MAC_CERT_P12` cannot sign an iOS archive.** It holds the Developer ID Application certificate, which signs Mac software for direct distribution. Xcode will not use it for iOS.

**The team has no registered devices**, so Xcode cannot generate a development provisioning profile at all:

> Communication with Apple failed: Your team has no devices from which to generate a provisioning profile.

Both point at the same answer. Archive and export **App Store style**, which needs no device UDIDs, using the **Apple Distribution** certificate. That certificate already exists as `distribution-cert.pem` in the company security folder; it is simply not in a GitHub secret yet.

Build it into a `.p12` with the exact command from `05_AMANORSAC_MACOS_SIGNING_STANDARD` §2, keeping every flag, because macOS rejects OpenSSL 3's default MAC:

```bash
openssl pkcs12 -export -legacy \
  -macalg sha1 -keypbe PBE-SHA1-3DES -certpbe PBE-SHA1-3DES \
  -inkey key.pem \
  -in distribution-cert.pem \
  -certfile intermediate.pem \
  -name "Apple Distribution: Stephen Amanor Sackey (SGQVTNFK4Q)" \
  -out appleDistribution.p12 \
  -passout "pass:THEPASSWORD"

openssl pkcs12 -legacy -in appleDistribution.p12 -passin "pass:THEPASSWORD" -info -nokeys 2>&1 >/dev/null | grep MAC
# must print: MAC: sha1, Iteration 2048

base64 -w0 appleDistribution.p12 > appleDistribution.b64
```

Paste the **contents** of the `.b64` file into `APPLE_DISTRIBUTION_P12`, never the filename, and the password into `APPLE_DISTRIBUTION_PASSWORD`. Set organisation visibility to **All repositories**; "Private repositories" hides secrets from a public repo, where they resolve to empty strings and signing skips silently.

Until that secret exists the device job skips itself with a notice and costs nothing.

An optional repository variable `IOS_EXPORT_METHOD` overrides the export type. It defaults to `app-store`; use `ad-hoc` or `development` only once devices are registered.

## Bundle identifiers

Automatic provisioning must be able to create two App IDs under the team:

| Target | Identifier |
|---|---|
| Container app | `studio.amanorsac.afdgate` |
| AUv3 extension | `studio.amanorsac.afdgate.afdgateAUv3` |

If automatic creation is restricted for the team, register them by hand first, or register a wildcard `studio.amanorsac.*`. These follow the bundle id in CMakeLists; an earlier build log confirmed the shape of the extension identifier under the previous name.

## What is verified

The simulator job passed on a macOS 15 runner. The iOS target configures, compiles for the simulator on arm64, and produces both the container app and the AUv3 extension. The job fails if either bundle is missing, so the green check means they exist. The DSP suite also compiles and passes with clang on macOS.

## What is not

No device build exists. Signing needs an Apple Distribution certificate, which is not yet a GitHub secret, and the team has no registered devices, so the device job skips itself and no `.ipa` has ever been produced.

Nothing has been launched. The app has not run on a device or in the simulator, the AUv3 has not been loaded by a host, and the iOS editor sizing path has never been seen on screen. It compiles; that is all that is known. Nothing has been checked against the App Store review guidelines.
