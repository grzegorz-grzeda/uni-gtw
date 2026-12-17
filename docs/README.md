<!-- Project docs index (DOCS-FORMAT). Regenerate when docs change. -->
# Docs index

Project documentation for the Linux port fork. The Docusaurus site for upstream's ESP32 firmware lives in this same folder (content in `docs/docs/`); see the section at the end.

## Topics

| id | title | status |
|---|---|---|
| [topic/history](topics/history.md) | Project history | ready |
| [topic/product](topics/product.md) | Product | ready |

## Architecture

| id | title | status |
|---|---|---|
| [arch/linux-port](architecture/linux-port.md) | Linux port architecture | ready |

## ADRs

| id | title | status |
|---|---|---|
| [ADR-0001](architecture/adr/0001-adapt-upstream-logic-not-shim-esp.md) | Adapt upstream channel and MQTT logic instead of emulating ESP-IDF | ready |
| [ADR-0002](architecture/adr/0002-unique-id-from-serial.md) | Home Assistant unique_id derived from the channel serial | ready |
| [ADR-0003](architecture/adr/0003-read-only-config-separate-state.md) | Read-only TOML config, separate JSON state file | ready |

## Domain

| id | title | status |
|---|---|---|
| [domain/bresser-7in1](domain/bresser-7in1.md) | Bresser weather sensor radio (7-in-1 and 6-in-1) | ready |
| [domain/cosmo-radio](domain/cosmo-radio.md) | Mobilus COSMO radio protocol | ready |
| [domain/rpi-spi-gpio](domain/rpi-spi-gpio.md) | Raspberry Pi SPI, GPIO and Debian trixie libraries | ready |

## Agent guides

| id | title | status |
|---|---|---|
| [agent/development](agents/development.md) | Development guide | ready |

## Specs

| id | title | status |
|---|---|---|
| [SPEC-0001](specs/0001-production-readiness-baseline.md) | Production readiness baseline | in-progress |
| &nbsp;&nbsp;↳ [ISSUE-0001](issues/0001-sbom-and-dependency-audit.md) | Dependency audit and SBOM for the port and its image | in-progress |
| &nbsp;&nbsp;↳ [ISSUE-0002](issues/0002-config-and-secrets-outside-repo.md) | MQTT credentials and config outside the repo and image | in-progress |
| &nbsp;&nbsp;↳ [ISSUE-0003](issues/0003-deploy-to-rpi-04-with-rollback.md) | Deploy to rpi-04 with rollback | in-progress |
| &nbsp;&nbsp;↳ [ISSUE-0004](issues/0004-least-privilege-container.md) | Least-privilege container | in-progress |
| &nbsp;&nbsp;↳ [ISSUE-0005](issues/0005-signed-release-image-and-artifacts.md) | Signed release image and artifacts | in-progress |
| &nbsp;&nbsp;↳ [ISSUE-0006](issues/0006-durable-state-channels-and-rolling-counters.md) | Durable state: channels and rolling counters | in-progress |
| &nbsp;&nbsp;↳ [ISSUE-0007](issues/done-0007-github-fork-and-repository-settings.md) | GitHub fork and repository settings | done |
| [SPEC-0002](specs/0002-gateway-core-and-bresser.md) | Gateway service core and Bresser weather station (v0.1.0) | in-progress |
| &nbsp;&nbsp;↳ [ISSUE-0008](issues/done-0008-linux-build-skeleton-with-config-loading.md) | Linux build skeleton with config loading | done |
| &nbsp;&nbsp;↳ [ISSUE-0009](issues/0009-cc1101-driver-over-spidev-and-libgpiod.md) | CC1101 driver over spidev and libgpiod | in-progress |
| &nbsp;&nbsp;↳ [ISSUE-0010](issues/0010-event-loop-and-raw-packet-sniffing.md) | Event loop and raw packet sniffing | in-progress |
| &nbsp;&nbsp;↳ [ISSUE-0011](issues/0011-bresser-7-in-1-decoder-with-id-filter.md) | Bresser 7-in-1 decoder with ID filter | in-progress |
| &nbsp;&nbsp;↳ [ISSUE-0020](issues/done-0020-bresser-6-in-1-decoder.md) | Bresser 6-in-1 decoder and partial-message merge | done |
| &nbsp;&nbsp;↳ [ISSUE-0012](issues/0012-mqtt-bridge-and-weather-discovery.md) | MQTT bridge and Home Assistant discovery for weather | in-progress |
| &nbsp;&nbsp;↳ [ISSUE-0013](issues/0013-field-test-and-release-v0-1-0.md) | v0.1.0 field test on rpi-04 and release | ready |
| [SPEC-0003](specs/0003-cosmo-blinds-control.md) | COSMO roller blinds control (v0.2.0) | in-progress |
| &nbsp;&nbsp;↳ [ISSUE-0014](issues/0014-cosmo-receive-and-sniff.md) | COSMO receive and sniff | in-progress |
| &nbsp;&nbsp;↳ [ISSUE-0015](issues/0015-channel-model-from-config-with-durable-state.md) | Channel model from config with durable state | in-progress |
| &nbsp;&nbsp;↳ [ISSUE-0016](issues/0016-cosmo-transmit-cli-send-and-pairing.md) | COSMO transmit, CLI send and pairing | in-progress |
| &nbsp;&nbsp;↳ [ISSUE-0017](issues/done-0017-feedback-position-polling-and-external-remotes.md) | Feedback, position polling and external remotes | done |
| &nbsp;&nbsp;↳ [ISSUE-0021](issues/0021-frequency-scan-for-freq-offset.md) | Frequency scan to tune freq_offset | in-progress |
| &nbsp;&nbsp;↳ [ISSUE-0018](issues/0018-mqtt-cover-entities-for-blinds.md) | MQTT cover entities for blinds | in-progress |
| &nbsp;&nbsp;↳ [ISSUE-0019](issues/0019-field-test-and-rollout-v0-2-0.md) | v0.2.0 field test and rollout to all blinds | ready |

---

## Docusaurus site (upstream)

This website is built using [Docusaurus](https://docusaurus.io/), a modern static website generator.

## Installation

```bash
yarn
```

## Local Development

```bash
yarn start
```

This command starts a local development server and opens up a browser window. Most changes are reflected live without having to restart the server.

## Build

```bash
yarn build
```

This command generates static content into the `build` directory and can be served using any static contents hosting service.

## Deployment

Using SSH:

```bash
USE_SSH=true yarn deploy
```

Not using SSH:

```bash
GIT_USER=<Your GitHub username> yarn deploy
```

If you are using GitHub pages for hosting, this command is a convenient way to build the website and push to the `gh-pages` branch.
