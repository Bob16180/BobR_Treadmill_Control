# QZ Treadmill Bridge

This Android build adapts QZ to relay a supported treadmill's telemetry to BLE FTMS clients such as Zwift and MyWhoosh. It preserves the upstream QZ transport and data path and adds a safety-limited control policy.

## Control and safety behavior

- Treadmill speed and belt start remain under physical-console control. FTMS speed, start/resume, and stop/pause requests are rejected as unsupported; no speed range is advertised.
- The virtual FTMS device advertises incline control only. Incline requests are accepted only after the user enables **Supervised incline** and the treadmill reports physical motion at or above 0.5 km/h.
- Incline targets are clamped to the configured limits and advanced by at most 0.5 percentage points no more often than once every five seconds. The device driver also checks its reported hardware limits. A stopped belt, disabled supervision, invalid telemetry, or invalid limits cancels pending incline changes.
- On the FitPro generic path, the control-arm handshake is entered only after a supervised incline request while the physical treadmill is already moving. It does not issue a belt-start or speed command.
- Use the treadmill's physical stop control and safety key. Software cannot replace them. The physical speed/start buttons remain the way to begin and set belt speed.

## Compatibility status

The Android Gradle configuration declares `minSdk 21`, so Android 7.0 / API 24 is above the package minimum. The upstream FitPro workflow builds against a newer SDK; this is not runtime proof for API 24.

The upstream source revision used here has a generic FitPro protocol path but no explicit ProForm City T7 model entry. The user reports that the official QZ FitPro treadmill APK runs on the target console and communicates with it; this fork has not been built, installed, or tested on that hardware. Compatibility with the City T7, Zwift, and MyWhoosh must not be claimed until separately verified. This project must not be installed or run on the user's treadmill as part of this coding task.

## Build

The upstream Android build recipe is the `fitpro-build` job in [`.github/workflows/main.yml`](../.github/workflows/main.yml). This repository's default branch does not yet contain that workflow, so GitHub does not currently offer it for manual dispatch. The separate [Treadmill bridge checks workflow](../.github/workflows/treadmill-bridge-checks.yml) runs focused policy and Android identity checks; it does not build an APK. Do not treat it as Android or treadmill compatibility evidence.

For a local build, use the same toolchain and steps as that workflow:

- Qt 5.15.0 for Android with `qtcharts`, `qtnetworkauth`, and `qtpurchasing`
- Java 17
- Android SDK platform `android-37.0`, build tools `36.0.0`, and NDK `21.4.7075529`
- The QZ submodules and bundled qHttpServer headers used by the workflow

Initialize the source dependencies with `git submodule update --init --recursive`, install the listed toolchain, and follow the `fitpro-build` job's FitPro build and Android packaging steps. The build uses the `QZ_TREADMILL_BRIDGE_SAFE_MODE` definition in `src/qdomyos-zwift.pri`; do not remove it. The generated APK has a separate application ID (`org.bob16180.qztreadmillbridge`) so it does not share Android application data with the upstream QZ package.

## Upstream license

See [`UPSTREAM.md`](../UPSTREAM.md) for the base revision, history and attribution. The original GPL-3.0 license and third-party notices are retained in the source tree.
