---
description: Start here to learn how driver-bno08x works, from the chip to your code, one step at a time.
---

# Learn the BNO08x driver

Start here: what the BNO08x does, how the driver is built, one call followed step by step, and the pages to read next.

## The chip in one paragraph

<!-- generated: chip-summary -->
The **BNO08x** is a 9-axis sensor hub in one package: an accelerometer, a gyroscope and a magnetometer with a Cortex-M0+
that runs the sensor fusion and reports finished orientation, motion and activity results to the host (Title page, [p.
1](https://www.ceva-ip.com/wp-content/uploads/BNO080_085-Datasheet.pdf#page=1)).
<!-- /generated -->

<!-- figure: chip-hero -->
<picture>
  <source media="(prefers-color-scheme: dark)" srcset="diagrams/chip-hero.dark.svg">
  <img src="diagrams/chip-hero.svg"
    alt="Overview of the BNO08x, a 9-axis sensor hub in one package: an accelerometer, a gyroscope and a
    magnetometer with a Cortex-M0+ that runs the sensor fusion and reports finished orientation, motion
    and activity results to the host. A MCU talks to it over I2C, SPI or UART; it drives H_INTN line; it
    reads back Motion and magnetic field. Headline figures: 9 axes accelerometer, gyroscope,
    magnetometer; 1000 Hz gyro rotation vector; 400 Hz rotation vector; 3.7 ms rotation vector latency
    at 200 Hz; 3 MHz SPI; I2C 400 kHz, UART 3 Mbit/s; 2.4 to 3.6 V VDD; VDDIO 1.7 to 3.6 V; 5.2 x 3.8 mm
    LGA-28 body, 1.1 mm high.">
</picture>
<!-- /figure -->

[More about the chip](index.md){ .md-button }

## How the driver is built

The driver is three layers, and only one of them is yours. The driver core knows the BNO08x: its registers, its timing
and its checks. The port contract names the few functions it needs from your board, and your port class supplies them
with your MCU's SDK. The core never calls an SDK itself, so the same code runs on any MCU and on your computer, where
the tests run against a model of the BNO08x.

<!-- figure: driver-layers -->
<picture>
  <source media="(prefers-color-scheme: dark)" srcset="diagrams/driver-layers.dark.svg">
  <img src="diagrams/driver-layers.svg"
    alt="Layer diagram: your application calls the Bno08x core, which sends register reads and writes through
    the I2C, SPI or UART port contract to the port class you write, which drives the chip; the core and
    the contract are the same on every MCU.">
</picture>
<!-- /figure -->

[Read the architecture](architecture.md){ .md-button }

## Follow one call

One sensor sample: your code enables a feature, the core writes it through your port, the hub pulls its interrupt line
low when data is ready, and the next Poll reads, reassembles and decodes the report into an event. Open **Step through
this figure** under the drawing to follow it one message at a time; the participant each step involves lights up.

<!-- figure: one-sample-through-the-layers -->
<picture>
  <source media="(prefers-color-scheme: dark)" srcset="diagrams/one-sample-through-the-layers.dark.svg">
  <img src="diagrams/one-sample-through-the-layers.svg"
    alt="One sensor sample: your code enables a feature, the core writes it through your port, the hub pulls
    its interrupt line low when data is ready, and the next Poll reads, reassembles and decodes the
    report into an event.">
</picture>
<!-- /figure -->

## A reading path

Read these in order the first time; each one builds on the one before.

<div class="kb-steps" markdown>

1. **Run it.** [Quickstart](quickstart.md) builds the host example on your computer and shows what a working start looks
   like, before you wire anything.
2. **Wire the chip.** [Hardware](hardware.md) has the pins, the reference circuit and the parts, each tied to the
   datasheet.
3. **See the bytes.** [On the bus](bus.md) shows the frames the driver sends and the timing the chip needs.
4. **Understand the layers.** [Architecture](architecture.md) maps each layer to its files and explains the design
   choices.
5. **Know your part.** [Contract](contract.md) lists exactly what your port must do, and what the driver promises in
   return.
6. **Write your port.** [Porting](porting.md) walks through a port for your MCU and how to check it.
7. **Use the API.** [API guide](api-guide.md) shows the calls for each task, with code that compiles.
8. **Fix what goes wrong.** [Troubleshooting](troubleshooting.md) goes from symptom to cause, cheapest check first.

</div>

## How far it has been checked

<span class="kb-badge kb-badge--amber">H0</span>

Level H0: tested against a model of the BNO08x written from its datasheet, not yet checked on a real chip. The [hardware
validation levels](https://kokeb-labs.github.io/principles/#hardware-validation-levels) explain what moves a driver to
the next level.

## Words this site uses

Type a word to filter the list. The [Kokeb Labs glossary](https://kokeb-labs.github.io/learn/glossary/) has the rest.

<div class="kb-filter" data-label="Filter the words" data-placeholder="a word, such as port" markdown>

Config
:   The settings the driver applies to the chip when it starts.

Host model
:   Code that behaves like the BNO08x, written from the datasheet, so the tests run on a computer with no hardware.

I2C
:   A two-wire bus shared by several chips, each with its own address. The MCU starts every transfer.

Port
:   Your class that moves bytes for the driver on your MCU. It is the only part of a driver-bno08x build that calls your
    SDK.

Port contract
:   The functions your port must have. The compiler checks them, so a missing or wrong one is a build error, not a fault
    on the bench.

Register
:   A numbered location inside the chip that holds a setting or a result. The driver reads and writes them for you.

Release candidate
:   A version tagged before its release. It becomes the release once it has been checked on real hardware.

Result
:   What every driver call returns: the value, or an error code that says what went wrong. The driver never throws.

SPI
:   A four-wire bus: a clock, a line each way and a chip-select. The MCU drives the clock, so it decides when every bit
    moves.

UART
:   A serial line that sends bytes one after another at an agreed speed, with no shared clock.

</div>

## Where it fits

driver-bno08x is one of the Kokeb Labs chip drivers. [How the system fits
together](https://kokeb-labs.github.io/learn/system/) shows where drivers sit between your firmware, kb-core and the MCU
ports.
