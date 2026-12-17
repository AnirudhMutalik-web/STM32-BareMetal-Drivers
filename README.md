# STM32 Bare-Metal Driver Framework

![CI](https://github.com/AnirudhMutalik-web/STM32-BareMetal-Drivers/actions/workflows/ci.yml/badge.svg)

Register-level peripheral drivers for the **STM32F103** (ARM Cortex-M3, "Blue Pill"), written in C
without HAL or CMSIS. The drivers are unit-tested on a PC against mocked registers, cross-compiled for
Cortex-M3, and statically analysed on every push.

> **Status:** host-tested, CI-verified, and **partly validated on a real Blue Pill**: the on-board
> self-test passes 4/4 checks (ADC, SPI2, USART2, PWM to EXTI). See
> [Hardware validation status](#hardware-validation-status) for exactly what has and has not been confirmed.

## What is in here

| Driver | What it does |
|---|---|
| `gpio` | Pin modes (input, pull-up/down, push-pull, open-drain, alternate function, analog), atomic set/clear via BSRR/BRR |
| `rcc` | 8 MHz crystal to 72 MHz PLL, flash wait states, bus dividers; every wait is bounded |
| `systick` | 1 kHz tick, wrap-safe elapsed-time helper |
| `uart` + `ringbuf` | USART1-3, baud rate from the real bus clock, interrupt-driven RX into a ring buffer, error counters |
| `pwm` | TIM2-4, four channels each, frequency and duty (permille) calculation |
| `exti` | External interrupts with callbacks, pin-to-line routing, shared-vector dispatch |
| `adc` | ADC1 single-channel reads, calibration, sample time, millivolt conversion |
| `spi` | SPI1/2 master, modes 0-3, 8-bit full duplex |
| `i2c` | I2C1/2 master, standard and fast mode, NACK detection, 1/2/N-byte reads following RM0008 |

## Architecture

```mermaid
flowchart TB
    APP["Application code"]
    subgraph DRV["Drivers (src/ + include/)"]
        direction LR
        GPIO[gpio] --- RCC[rcc] --- SYS[systick] --- UART[uart]
        UART --- RB[ringbuf]
        PWM[pwm] --- EXTI[exti] --- ADC[adc] --- SPI[spi] --- I2C[i2c]
    end
    REGS["Register definitions<br/>stm32f103_regs.h, spi_regs.h, i2c_regs.h"]
    HW["Target: real peripheral addresses<br/>(0x4000_0000 ...)"]
    MOCK["Host tests (-DHOST_TEST): the same names point to<br/>plain structs in RAM (tests/mock_regs.c)"]
    APP --> DRV
    DRV --> REGS
    REGS --> HW
    REGS --> MOCK
```

The same driver source compiles for both targets. Only the register header changes what `GPIOA`,
`USART1` and friends point at, so tests exercise the real driver logic and can inspect exactly what
was written to each register.

## Build and test

Requires `gcc`, `make`, and (for the full check) `gcc-arm-none-eabi` and `cppcheck`.

```bash
sudo apt install build-essential gcc-arm-none-eabi cppcheck   # Ubuntu / WSL
make test         # build and run all host unit tests
make arm-check    # cross-compile every driver for Cortex-M3 (-Wall -Wextra -Werror -Wconversion)
make lint         # cppcheck static analysis, fails on any finding
make firmware     # link build/blinky.bin, selftest.bin, button.bin, i2cscan.bin and i2cloop.bin for the board
```

CI (`.github/workflows/ci.yml`) runs `test`, `arm-check`, `lint` and `firmware` on every push.

## Running on the board

The firmware is flashed through the STM32's built-in UART bootloader with a USB-to-serial adapter on
USART1 (PA9/PA10), so no ST-Link is needed.

1. `make firmware`
2. Set BOOT0 = 1, BOOT1 = 0, press reset.
3. In STM32CubeProgrammer: UART, 57600 baud, even parity, Connect. Program `build/selftest.bin` at
   `0x08000000` with verification on, then Disconnect.
4. Set BOOT0 = 0, open a terminal at 115200 8N1 on the same port, press reset.

The self-test needs three jumper wires: **PB15-PB14** (SPI2 MOSI to MISO), **PA2-PA3** (USART2 TX to RX)
and **PA6-PA7** (TIM3 PWM output into an EXTI input). Type `r` in the terminal to run it again.

## Test results

### Host unit tests

All 10 test programs pass: **294 checks, 0 failures**.

| Test program | Checks | Highlights |
|---|---:|---|
| `test_gpio` | 19 | CRL/CRH bit patterns for every mode, neighbouring pins untouched, invalid arguments rejected |
| `test_rcc` | 12 | Flash wait states set before the clock speeds up; never switches to a PLL that has not locked |
| `test_systick` | 10 | Reload value, 24-bit overflow rejected, elapsed time correct across 32-bit wrap |
| `test_ringbuf` | 17 | FIFO order, full/empty, wrap-around, 5000-cycle soak |
| `test_uart` | 40 | Baud rounding, RX error flags counted and bad bytes dropped, overflow counted, TX timeout |
| `test_pwm` | 44 | PSC/ARR for 1 Hz to 20 kHz, channel register layout, frequency-conflict detection |
| `test_exti` | 38 | EXTICR routing, edge selection, one-port-per-line rule, shared-vector dispatch |
| `test_adc` | 39 | Sample-time register boundaries (channels 9/10/17), 12-bit masking, rounding |
| `test_spi` | 23 | All four modes, baud divider bits, timeouts on TXE/RXNE/BSY |
| `test_i2c` | 52 | CCR/TRISE maths, write/NACK/busy, read sequences for 1, 2 and 3+ bytes, STOP on every failure |

### On-board self-test (Blue Pill, December 2026)

```
boot: 72 MHz clock OK
--- self-test start ---
[PASS] ADC - VDDA 3301 mV, chip temperature 27.3 C
[PASS] SPI2 loopback - 8/8 bytes matched
[PASS] USART2 loopback - 8/8 bytes matched, no line errors
[PASS] PWM -> EXTI - counted 1000 rising edges in 1000 ms (expected 1000)
--- result: 4 passed, 0 failed ---
```

### Blinky (Blue Pill, December 2026)

`build/blinky.bin` was flashed first. After reset it printed the 72 MHz boot message over USART1 and then
a running seconds count. The on-board LED on PC13 blinked once per second, and the USB-serial adapter's
TX light flashed in step with each line. Over about 30 seconds the count matched a phone stopwatch,
which agrees with a 1 kHz tick. On its own this does not prove the 72 MHz clock, because the firmware
recomputes SysTick for 8 MHz if the PLL fails. What does: the boot line (the hardware reported the PLL as
the system clock) and clean text at 115200 baud (the baud divider assumes 72 MHz).

### Button test (Blue Pill, December 2026)

`build/button.bin` counts presses on PA0 two ways: polling every 1 ms with a 20 ms debounce, and a both-edge
EXTI interrupt that only timestamps each edge, with the press accepted after 20 ms of quiet. There was no
push button, so a hand-held jumper wire touched GND, which bounces far more than a real button. Three runs of
10 presses each gave polling 10/10 and interrupt 10/10 with 272, 143 and 855 raw edges (a clean button gives
20). An earlier version that restarted its 20 ms window on every edge counted only 5 and 6 of 10 under the
same chatter, which is why the interrupt now timestamps edges and decides after the line goes quiet.

### I2C bus scan (Blue Pill, December 2026)

`build/i2cscan.bin` probes every 7-bit address from 0x08 to 0x77 on I2C1 (PB6 = SCL, PB7 = SDA) at 100 kHz,
with one pull-up resistor from each line to 3.3 V and no device on the bus. Both lines idled high, and all
112 addresses ended in a NACK with 0 timeouts and 0 bus-busy errors. This shows the start condition, address
byte, NACK detection, STOP and the bounded waits work on real hardware. It does not show reading or writing
data, because nothing answered, so the I2C checklist item stays open until a real device is read.

### I2C loopback (Blue Pill, December 2026)

`build/i2cloop.bin` wires PB6 to PB10 (SCL) and PB7 to PB11 (SDA) with the same two pull-ups. I2C1 is the driver
under test as master; I2C2 is a slave at 0x42 serviced from an interrupt handler, which stores written bytes
and returns A0, A1, A2, ... when read. With both peripherals reset before each check, 9 of 9 passed: 3-byte,
1-byte and zero-length writes, reads of 2, 3, 6 and 1 bytes (the 2-byte path uses POS), a NACK from a wrong
address, and a good transfer straight after that NACK.

Known limit of this test: in the first version, which did not reset between checks, a 2-byte read right after a
1-byte read timed out and the bus stayed busy, so later checks failed too. Each check passes when started clean,
which points at leftover state in the test slave after a NACKed read rather than at the driver, but this test
does not prove that. Reading a real device is the check that settles it.

### Hardware finding: internal reference lower than specified

The first run failed the ADC check: it reported VDDA = 3700 mV and a chip temperature of -12.6 °C.
The board's 3.3 V regulator cannot produce 3.7 V, so the supply was not the problem. The ADC setup was
checked and is correct (239.5-cycle sampling on channels 16/17, 12 MHz ADC clock, calibration first,
first reading discarded).

Working back from the raw reading, this chip's internal reference (Vrefint) is about **1.07 V**, below
ST's specified 1.16 to 1.24 V. The chip is marked STM32F103C8T6, but a reference outside ST's range
suggests a compatible (non-ST) part, which is common on Blue Pill boards. The temperature sensor was not
at fault: recomputing the same raw reading with VDDA = 3.3 V gives about 27 °C.

Fix: `examples/selftest/main.c` now uses a per-board constant, `VREFINT_MV` (1070 for this board,
1200 for a genuine ST part), instead of a hard-coded 1.20 V. With it the check passes and the
temperature reads a plausible 27.3 °C. Note that VDDA of about 3300 mV is true by construction, because `VREFINT_MV` was chosen to make it so, and the
temperature reuses that same VDDA, so it is not an independent confirmation either. Two explanations fit the
readings equally: a part with a low internal reference, or a real supply that is not 3.3 V. Measuring the
3V3 pin with a multimeter will tell them apart and is still to do.

## Design decisions

- **No HAL, no CMSIS.** Every register access is visible in the source, which is the point of the project.
- **Host-testable by construction.** Register access goes through one header. With `-DHOST_TEST` the
  peripherals become structs in RAM, so tests run in milliseconds on a laptop and in CI.
- **Pure maths is separated and exposed** (`pwm_calc_period`, `i2c_calc_timing`) so timing formulas are
  tested against independently computed values.
- **Every wait is bounded.** A missing crystal, stuck bus or dead peripheral returns an error code instead
  of freezing the firmware.
- **Errors are values, not silence.** Invalid arguments, timeouts, overflow and hardware error flags are
  returned or counted. Nothing is dropped without a trace.
- **Strict compilation.** `-Wall -Wextra -Werror -Wconversion` plus cppcheck. This caught real issues,
  for example an implicit narrowing in `gpio_toggle`.
- **Register definitions per peripheral where drivers grow.** SPI and I2C live in their own headers so
  one driver's changes cannot overwrite another's.

## Blue Pill pin reference

Pins are set up by the caller with the GPIO driver (alternate-function push-pull for outputs, floating
input for RX/MISO, alternate-function open-drain with external pull-ups for I2C). Taken from the
STM32F103C8 datasheet; **verify against your board.**

| Peripheral | Pins |
|---|---|
| USART1 | PA9 (TX), PA10 (RX) |
| USART2 | PA2 (TX), PA3 (RX) |
| USART3 | PB10 (TX), PB11 (RX) |
| SPI1 | PA5 (SCK), PA6 (MISO), PA7 (MOSI) |
| SPI2 | PB13 (SCK), PB14 (MISO), PB15 (MOSI) |
| I2C1 | PB6 (SCL), PB7 (SDA) |
| I2C2 | PB10 (SCL), PB11 (SDA) |
| TIM2 CH1-4 | PA0, PA1, PA2, PA3 |
| TIM3 CH1-4 | PA6, PA7, PB0, PB1 |
| TIM4 CH1-4 | PB6, PB7, PB8, PB9 |
| ADC1 | PA0-PA7 = channels 0-7, PB0/PB1 = channels 8/9, 16 = temperature sensor, 17 = Vrefint |

Pin sharing to watch for: USART3 and I2C2 share PB10/PB11; SPI1 and TIM3 share PA6/PA7; USART2 and
TIM2 share PA2/PA3.

## Limitations

Honest list of what this project does **not** do:

- **Hardware validation is partial.** ADC, SPI2, USART1/2, TIM3 PWM and EXTI are confirmed on one board;
  I2C and several checklist items below are not yet. Other register values come from the reference
  manual (RM0008) and are checked only with mocks.
- **Mocks are plain memory.** They do not emulate write-1-to-clear flags, separate TX/RX data registers,
  or hardware-cleared bits, so some paths (ADC calibration success, I2C timing races) can only be proven on a board.
- **Fixed clock assumption.** Drivers expect the 72 MHz configuration set by `rcc_init_72mhz()`; bus clocks
  are passed in by the caller where it matters (UART, I2C, PWM).
- **UART:** polled TX, 8N1 only, no hardware flow control. **PWM:** TIM2-4 only (TIM1 needs extra output-enable
  setup). **ADC:** ADC1, software-triggered single reads, no scan mode or DMA. **SPI:** master only, 8-bit,
  chip select is the caller's job. **I2C:** master only, 7-bit addresses, no repeated start, bus errors and
  arbitration loss not handled. **EXTI:** the driver does no debouncing (the button example debounces in application code); callbacks run in interrupt context.
- **No DMA, no low-power modes.**
- **Vrefint varies between boards.** VDDA measurement relies on a per-board `VREFINT_MV` value;
  boards with compatible (non-ST) chips may need their own (see the hardware finding above).
- Not production-certified. This is a documented, tested learning and portfolio project.

## Hardware validation status

Confirmed on a Blue Pill with the blinky and self-test firmware (December 2026):

- [x] RCC: PLL locks and the system switches to 72 MHz at boot
- [x] RCC + SysTick: blinky's seconds count matched a phone stopwatch over about 30 s (rough
  independent check of the 72 MHz clock)
- [x] GPIO: PC13 LED blinks once per second (blinky)
- [x] SysTick + PWM: 1000 PWM edges counted in 1000 ms of SysTick time (the two agree; both come from
  the same clock, so this is not an independent frequency measurement)
- [x] UART: USART1 console at 115200 (TX and RX), USART2 loopback 8/8 bytes with no line errors
- [x] PWM to EXTI: TIM3 output on PA6 counted by a rising-edge interrupt on PA7
- [x] ADC: calibration runs and the internal channels convert and repeat (absolute accuracy not yet verified, see the hardware finding above)
- [x] SPI: SPI2 loopback, 8/8 bytes
- [x] GPIO: alternate-function and input modes used by all of the above
- [x] GPIO: read a button (button test: PA0 to GND with the internal pull-up, 20 ms polling debounce, 10/10 presses in three runs)
- [x] EXTI: button interrupt with debounce (both-edge interrupt on PA0, press accepted after 20 ms of quiet, 10/10 presses in three runs)
- [x] I2C: loopback on one board (I2C1 master driver against an I2C2 slave on the same wires: writes, 1/2/3/6-byte reads, NACK on a wrong address, 9/9 checks)

Still to do:

- [ ] RCC: measure 72 MHz precisely on MCO or a PWM output (the stopwatch check is only accurate to about 1 %)
- [ ] PWM: LED brightness and oscilloscope frequency check
- [ ] ADC: potentiometer on an external channel; measure the 3.3 V pin with a multimeter
- [ ] SPI: talk to a real device
- [ ] I2C: talk to a real device (the loopback slave is this repository's own code, so reading a real sensor register is still needed)

## Roadmap

1. Done: startup code, linker script and an example firmware image (`make firmware`) so the drivers run on the board.
2. Hardware validation pass (checklist above, in progress), updating tests where the real chip disagrees with the mocks.
3. I2C repeated start and bus-error recovery; interrupt-driven UART TX.

## Related projects

This framework is the foundation for two follow-ups: an STM32 FreeRTOS fault-tolerant telemetry system
and a UART bootloader with CRC32 and interrupted-update recovery.

## License

MIT, see [LICENSE](LICENSE).
