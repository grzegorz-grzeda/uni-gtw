# Glossary

## Radio and protocol

**COSMO**: Mobilus' 868 MHz radio protocol for blinds and gates, one-way, used by devices made before 2017-06.
**COSMO 2WAY**: The bidirectional COSMO variant: motors answer commands and report position and errors. Devices from 2017-06 onwards.
**KeeLoq**: The block cipher COSMO uses to encrypt each packet, with one fixed key for all devices.
**Rolling counter**: A 16-bit counter inside each encrypted packet that must increase with every command; the motor rejects stale values.
**Serial**: The identity of a transmitter (remote or channel) inside a COSMO packet. 21 bits, the low 5 not transmitted.
**CC1101**: Texas Instruments sub-GHz transceiver used as the radio, attached over SPI. _Avoid_: "CC", "the module".
**GDO0**: The CC1101 pin that signals sync received / packet end; the port waits on its edges.

## Blinds

**Channel**: A virtual remote in the gateway, paired with one or more motors; it has a name, protocol, serial and rolling counter. _Avoid_: "device" for this.
**MASTER remote**: The first remote paired with a motor; it is needed to pair further remotes (hold STOP+UP for 5 s).
**Pairing**: Teaching a motor to accept a Channel, either via the MASTER remote or after a motor factory reset.
**Position feedback**: The state a COSMO 2WAY motor reports back (open, closed, position, obstacle).

## Weather station

**Sensor ID**: The identity a Bresser sensor sends (16-bit in the 7-in-1 protocol, 32-bit in the 6-in-1 protocol); may change after a battery swap.

**Bresser 7-in-1**: Bresser outdoor sensor and radio protocol (temperature, humidity, wind, rain, light, UV) on ~868.3 MHz; supported, not the owner's.

**Bresser 6-in-1 protocol**: The radio protocol of the owner's outdoor sensor (sold as a 5-in-1: temperature, humidity, rain, wind): 18-byte messages, 32-bit Sensor ID, alternating temperature/humidity and rain messages every 12 s.

## Deployment

**Gateway service**: The Linux port's process on rpi-04 that drives both radios and bridges to MQTT. _Avoid_: "GTW" (that is Mobilus' own hub, the Cosmo GTW).
**Upstream**: alufers/uni-gtw, the ESP32 firmware this repo forks.
**Config file**: The owner-written TOML file describing radios, channels, sensor IDs and MQTT settings; the service only reads it.
**State file**: The service-written JSON file with rolling counters and last known channel state.
**Counter jump**: Advancing every rolling counter by a fixed amount after restoring state from a backup, to skip values possibly used since.
**Sniff mode**: Running the gateway to print every received packet, to learn remote serials and sensor IDs.
**Discovery**: Home Assistant MQTT discovery messages that create entities automatically.
