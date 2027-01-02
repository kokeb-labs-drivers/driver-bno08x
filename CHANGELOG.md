# Changelog

All notable changes to this repository are listed here. Versions follow [Semantic Versioning](https://semver.org/).
Entries under **Breaking** need source changes in code that used the affected API; any of them calls for a major
version bump (a minor bump before 1.0).

## [Unreleased]

### Breaking

- A `SetReset()`, `SetBootn()`, `TakeIntTimestamp()`, `IntAsserted()`, `Log()`, `UartWriteByte()` or `UartWrite()`
  hook with the wrong parameters is a compile error. It was taken for a missing hook and never called. A port with
  such a member under a hook's name must correct its signature or rename it.

### Added

- Tests of the report and sensor tables, of the request and reply bytes, limits and edges. Mutation testing is now a
  check of the CI gate at the standard level (80 % kill rate); mutants that cannot change behaviour are listed with
  their reason in `_config/mutation-equivalents.yml`.
- BNO08x driver, first version: the BNO080, BNO085 and BNO086 smart sensor hubs through one `Bno08x<Port, Limits>`
  class over I2C, SPI, UART with SHTP framing and the stand-alone UART-RVC mode; non-blocking `Begin()` and
  `Poll()`; every sensor report the CEVA documents define as a typed event; calibration, tare, reorientation and
  flash records; a table of ambiguities with a switch for each; host examples for every transport and an ESP-IDF
  example. Not verified on hardware.
- Declares its hardware level in `driver.yml` (`hardware.level: H0`, host model only) and in the README badge; nothing
  in this driver is verified on a chip.

### Changed

- The ESP32 examples build with espidf-tools v1.1.0, which takes ESP-IDF v5.5.7 (Mbed TLS 3.6.8 security fixes) instead
  of the moving `release/v5.5`; the CI container has the same commit.
- **plan-driver skill: the driver stands on its own.** The plan no longer surveys kb-core or proposes
  concepts to it; section 5 lists what the driver asks of its own port and board instead.
- Takes driver-template #45: `tools/preflight.sh --container` also runs the ESP32 example builds and the MISRA scan, and
  the host tests accept the GCC 10 floor.
- Builds and passes its tests with the declared compiler floor, GCC 10 and Clang 13 (`language.compilers`), as the
  weekly floor job checks.
- Byte and character conversions use `detail::BitCast`, which is `std::bit_cast` where the standard library has it and
  the same-size integer conversion on GCC 10 and Clang 13.
