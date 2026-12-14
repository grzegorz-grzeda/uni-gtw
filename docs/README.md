<!-- Project docs index (DOCS-FORMAT). Regenerate when docs change. -->
# Docs index

Project documentation for the Linux port fork. The Docusaurus site for upstream's ESP32 firmware lives in this same folder (content in `docs/docs/`); see the section at the end.

## Topics

| id | title | status |
|---|---|---|
| [topic/history](topics/history.md) | Project history | ready |
| [topic/product](topics/product.md) | Product | ready |

## Agent guides

| id | title | status |
|---|---|---|
| [agent/development](agents/development.md) | Development guide | ready |

## Specs

| id | title | status |
|---|---|---|
| [SPEC-0001](specs/0001-production-readiness-baseline.md) | Production readiness baseline | ready |
| &nbsp;&nbsp;↳ [ISSUE-0001](issues/0001-sbom-and-dependency-audit.md) | Dependency audit and SBOM for the port and its image | ready |
| &nbsp;&nbsp;↳ [ISSUE-0002](issues/0002-config-and-secrets-outside-repo.md) | MQTT credentials and config outside the repo and image | ready |
| &nbsp;&nbsp;↳ [ISSUE-0003](issues/0003-deploy-to-rpi-04-with-rollback.md) | Deploy to rpi-04 with rollback | ready |
| &nbsp;&nbsp;↳ [ISSUE-0004](issues/0004-least-privilege-container.md) | Least-privilege container | ready |
| &nbsp;&nbsp;↳ [ISSUE-0005](issues/0005-signed-release-image-and-artifacts.md) | Signed release image and artifacts | ready |
| &nbsp;&nbsp;↳ [ISSUE-0006](issues/0006-durable-state-channels-and-rolling-counters.md) | Durable state: channels and rolling counters | ready |
| &nbsp;&nbsp;↳ [ISSUE-0007](issues/0007-github-fork-and-repository-settings.md) | GitHub fork and repository settings | ready |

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
