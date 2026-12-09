# ARINC 429 Educational Decoder & Encoder

> **Scope notice:** This module implements a documented educational subset of ARINC 429 32-bit word encoding and decoding. It is not certified avionics software.

## Implemented Bit Layout

- **Bits 1–8 (LSB):** 8-bit octal label, bit-reversed on the wire per ARINC 429 convention. Formatted as 3-digit octal strings (e.g. `203`, `206`, `320`).
- **Bits 9–10:** 2-bit Source/Destination Identifier (SDI, `0..3`).
- **Bits 11–29:** 19-bit Data field, with signed two's-complement BNR conversion helpers (`signed_bnr()`, `from_signed_bnr()`).
- **Bits 30–31:** 2-bit Sign/Status Matrix (SSM: `FailureWarning`, `NoComputedData`, `FunctionalTest`, `NormalOperation`).
- **Bit 32 (MSB):** Odd parity bit — computed automatically on `encode()` and enforced on `decode()` (even parity returns `Error::InvalidArgument`).

## Supported Synthetic Labels

| Octal Label | Parameter | Scaling | Units |
| --- | --- | --- | --- |
| `203` | Synthetic Altitude | `1.0 / LSB` | `ft` |
| `206` | Synthetic Airspeed | `0.25 / LSB` | `kt` |
| `320` | Synthetic Magnetic Heading | `0.1 / LSB` | `deg` |

## Out of Scope

- Physical bipolar RZ electrical signaling and 12.5/100 kbps line drivers.
- BCD / ISO #5 character encoding and full ARINC 429 equipment-ID label tables.
