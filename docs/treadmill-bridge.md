# QZ Treadmill Bridge

This project adapts QZ to relay treadmill telemetry to BLE FTMS clients such as Zwift and MyWhoosh. Its transport and control behavior have not been verified on the target treadmill.

**Safety limitation: do not run this build on a treadmill.** The FitPro treadmill build selects the `nordictrackifitadbtreadmill` UDP transport, not the generic BLE ProForm path described below. Its inherited telemetry does not establish that physical belt speed is fresh. In bridge safe mode, that driver therefore disables software speed, start, stop, pause, and incline commands, and does not advertise target controls. These changes and their integration have not been built or tested end to end; the standalone tests do not test this driver.

The supervised-incline toggle is intended to remain off and disabled, with an unavailable accessibility label for this driver; other enable attempts report it unavailable. Its native Android presentation and interaction have not been visually validated.

## Control and safety behavior

- The FTMS treadmill control-point handler rejects speed, start/resume, and stop/pause requests as unsupported, and the virtual FTMS device does not advertise a speed range. Other device-specific command paths have not been comprehensively verified.
- On other treadmill drivers, the incline code is intended to require **Supervised incline** and a reported speed of at least 0.5 km/h, clamp targets to configured limits, and advance them by at most 0.5 percentage points no more often than once every five seconds. These are not verified safety guarantees.
- The generic BLE ProForm path has a separate incline-control handshake and checks reported hardware limits. It is not the UDP transport selected by the FitPro treadmill build, and neither path has been validated on the target device.
- Use the treadmill's physical stop control and safety key. Software cannot replace them. The physical speed/start buttons remain the way to begin and set belt speed.

## Compatibility status

The Android Gradle configuration declares `minSdk 21`, so Android 7.0 / API 24 is above the package minimum. The upstream FitPro workflow builds against a newer SDK; this is not runtime proof for API 24.

The upstream source revision used here has a generic FitPro protocol path but no explicit ProForm City T7 model entry. The user reports that the official QZ FitPro treadmill APK runs on the target console and communicates with it; this fork has not been built, installed, or tested on that hardware. Compatibility with the City T7, Zwift, and MyWhoosh must not be claimed until separately verified. This project must not be installed or run on the user's treadmill as part of this coding task.

## Build

The [Treadmill bridge checks workflow](../.github/workflows/treadmill-bridge-checks.yml) runs focused policy and Android identity checks. It also attempts a FitPro treadmill debug APK build and a Linux UDP-driver regression test when a push to `bob16180-qz-treadmill-bridge` has `[build-fitpro]` in the head commit message; other pushes skip those jobs. The jobs follow the upstream recipes in [`.github/workflows/main.yml`](../.github/workflows/main.yml). This repository's default branch does not contain those workflows, so they cannot currently be manually dispatched from GitHub.

The APK job is not yet verified. Even a successful build or an uploaded `treadmill-bridge-unverified-debug-apk` artifact would not establish safe operation or compatibility with this treadmill or either training app. Debug APKs use a temporary runner-generated signing key and may not be updatable across builds. Do not install an unverified artifact on the treadmill.

For a local build, use the same toolchain and steps as that workflow:

- Qt 5.15.0 for Android with `qtcharts`, `qtnetworkauth`, and `qtpurchasing`
- Java 17
- Android SDK platform `android-37.0`, build tools `36.0.0`, and NDK `21.4.7075529`
- The QZ submodules and bundled qHttpServer headers used by the workflow

Initialize the source dependencies with `git submodule update --init --recursive`, install the listed toolchain, and follow the `fitpro-build` job's FitPro build and Android packaging steps. The build uses the `QZ_TREADMILL_BRIDGE_SAFE_MODE` definition in `src/qdomyos-zwift.pri`; do not remove it. The generated APK has a separate application ID (`org.bob16180.qztreadmillbridge`) so it does not share Android application data with the upstream QZ package.

## Upstream license

See [`UPSTREAM.md`](../UPSTREAM.md) for the base revision, history and attribution. The original GPL-3.0 license and third-party notices are retained in the source tree.
