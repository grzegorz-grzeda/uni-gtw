# Changelog

All notable changes to the Linux port are documented here. Format: [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), versioning: [SemVer 2.0.0](https://semver.org/spec/v2.0.0.html). The port's version is in `linux/VERSION`, tagged `vX.Y.Z`.

Upstream ESP32 firmware releases (bare `X.Y.Z` tags, by alufers) are summarised at the end for reference.

## [Unreleased]

### Added

- Fork bootstrap: project profile, docs index, CI for the protocol core and the port (`linux.yml`), Dependabot for GitHub Actions, security policy.

---

## Upstream ESP32 firmware (alufers/uni-gtw)

### 0.2.1 - 2026-05-21
- Hardware preset read from NVS and applied on boot; COSMO 2WAY is the default protocol; docs TODOs fixed.

### 0.2.0 - 2026-05-14
- Polish UI translation (paraglide); version shown in UI and mDNS name; embedded pairing instructions; internals docs; fixes for first Wi-Fi connection and channel hopping after a protocol edit.

### 0.1.1 - 2026-05-12
- Pin fix for XIAO ESP32S3 + Wio-SX1262; supported boards docs.

### 0.1.0 - 2026-05-08
- Hardware presets; split settings UI; docs homepage and installation guide.

### 0.0.6 - 2026-05-07
- OTA UX, TX/RX counters in Prometheus, TX cancellation on a new command; README and licence in the About tab.

### 0.0.5 - 2026-05-06
- Prometheus metrics for memory and uptime.

### 0.0.4 - 2026-05-06
- SX1262 channel hopping when COSMO and COSMO 2WAY are mixed; external PA pin; web flasher in docs.

### 0.0.3 - 2026-05-05
- OTA updates from GitHub releases.

### 0.0.2 - 2026-05-05
- CI runs the build on every push.

### 0.0.1 - 2026-05-05
- First release: CC1101 and basic SX1261 support, COSMO 1-way and 2WAY, external remotes, MQTT with Home Assistant, periodic position query, web UI with password and language setting, UART console, status LED, Docusaurus docs.
