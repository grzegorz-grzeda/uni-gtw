# Security policy

This fork (Linux port of uni-gtw) is a private, internal project. It is not sold or placed on the EU market, so the Cyber Resilience Act reporting duties do not apply. If that changes, this policy must be updated first.

## Supported versions

| Version | Supported |
|---|---|
| Latest `v0.x` release of the Linux port | yes |
| Older releases | no |
| Upstream ESP32 firmware (`X.Y.Z` tags) | report upstream: https://github.com/alufers/uni-gtw |

## Reporting a vulnerability

Use GitHub private vulnerability reporting on this repository (Security → Report a vulnerability). Do not open a public issue.

## Disclosure timeline

- Acknowledgement within 7 days.
- Assessment and fix plan within 30 days.
- Public disclosure after a fix is released, or after 90 days, whichever comes first.

## Known design limitation

The Mobilus COSMO protocol uses KeeLoq with a fixed key shared by all devices (see `components/cosmo/cosmo.c`). Anyone in radio range who captures packets from a remote can forge further commands for that remote (serial and counter are recoverable). This is a property of the vendor protocol, not something this project can fix.
