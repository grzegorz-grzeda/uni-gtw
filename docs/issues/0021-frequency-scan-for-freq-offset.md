---
id: ISSUE-0021
type: issue
title: Frequency scan to tune freq_offset
status: in-progress
spec: SPEC-0003
group: radio
labels: [cli, radio]
depends_on: [ISSUE-0009]
release: 0.2.0
created: 2026-12-18
updated: 2026-12-18
source: rpi-04 Bresser field test 2026-12-17
---

# ISSUE-0021: Frequency scan to tune freq_offset

The Bresser field test needed `freq_offset_khz = 100`: at the profile frequency the signal sat on the edge of the RX filter and no packet was received, and finding it took an ad-hoc RSSI script. A COSMO radio also transmits, so a crystal error of that size can stop motors from hearing commands. Add a scan to the CLI so every module can be tuned before use. Part of SPEC-0003 (risk: frequency discrepancy, freq_offset per module).

## Acceptance criteria

- [x] `unigtw scan cosmo|bresser [--span kHz] [--step kHz] [--dwell s]` sweeps ± span around the profile frequency with a 101.6 kHz RX filter and FSCTRL0 = 0, printing max and median RSSI per step, then the strongest signal (power-weighted centre of bins within 3 dB of the maximum) and the suggested `freq_offset_khz`; it refuses to suggest when the peak is < 6 dB above the floor.
- [x] Defaults: span 300 kHz, step 25 kHz, dwell 13 s (one Bresser interval); for `cosmo` it tells the user to keep pressing a remote button.
- [x] Unit tests: FREQ word, profile base frequency, retune registers, peak centre.
- [ ] Field: scan the COSMO module with the wall remote on rpi-04, set `freq_offset_khz`, confirm `sniff cosmo` decodes the remote.

## Test plan

Unity tests in `linux/test/test_cc1101.c`; field check under ISSUE-0014.

## Notes

- The radio must not be in use by the running gateway (like `sniff`).
- The suggested offset is relative to the profile frequency and replaces any configured offset (the scan measures absolute frequency).
- Bresser result for reference: peak near 868.4 MHz, offset +100 kHz, ~9 dB above the floor.
