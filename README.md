# STM32 Bare-Metal Driver Framework

![CI](https://github.com/AnirudhMutalik-web/STM32-BareMetal-Drivers/actions/workflows/ci.yml/badge.svg)

Register-level peripheral drivers for the **STM32F103** (ARM Cortex-M3, "Blue Pill"), written in C
without HAL or CMSIS. The drivers are unit-tested on a PC against mocked registers, cross-compiled for
Cortex-M3, and statically analysed on every push.

> **Status:** host-tested and CI-verified. **Not yet validated on real hardware**: see
> [Hardware validation status](#hardware-validation-status) for exactly what that means.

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
```

CI (`.github/workflows/ci.yml`) runs these three commands on every push.

## Test results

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

- **Not validated on hardware yet.** Register values come from the reference manual (RM0008) and were
  checked with mocks, which verify driver logic but not real peripheral behaviour.
- **Mocks are plain memory.** They do not emulate write-1-to-clear flags, separate TX/RX data registers,
  or hardware-cleared bits, so some paths (ADC calibration success, I2C timing races) can only be proven on a board.
- **Fixed clock assumption.** Drivers expect the 72 MHz configuration set by `rcc_init_72mhz()`; bus clocks
  are passed in by the caller where it matters (UART, I2C, PWM).
- **UART:** polled TX, 8N1 only, no hardware flow control. **PWM:** TIM2-4 only (TIM1 needs extra output-enable
  setup). **ADC:** ADC1, software-triggered single reads, no scan mode or DMA. **SPI:** master only, 8-bit,
  chip select is the caller's job. **I2C:** master only, 7-bit addresses, no repeated start, bus errors and
  arbitration loss not handled. **EXTI:** no debouncing; callbacks run in interrupt context.
- **No DMA, no low-power modes, no startup code or linker script in this repository yet.** Linking a
  runnable firmware image is planned next (see below).
- Not production-certified. This is a documented, tested learning and portfolio project.

## Hardware validation status

Planned once the Blue Pill is available. Checked boxes will be added as each is confirmed on a board.

- [ ] GPIO: blink PC13, read a button
- [ ] RCC: confirm 72 MHz by measuring a PWM or MCO output
- [ ] UART: loopback and echo at 115200
- [ ] PWM: LED brightness and oscilloscope frequency check
- [ ] EXTI: button interrupt with debounce
- [ ] ADC: potentiometer and internal temperature sensor
- [ ] SPI / I2C: talk to a real device

## Roadmap

1. Startup code, linker script and an example firmware image (`make firmware`) so the drivers run on the board.
2. Hardware validation pass (checklist above), updating tests where the real chip disagrees with the mocks.
3. I2C repeated start and bus-error recovery; interrupt-driven UART TX.

## Related projects

This framework is the foundation for two follow-ups: an STM32 FreeRTOS fault-tolerant telemetry system
and a UART bootloader with CRC32 and interrupted-update recovery.

## License

MIT, see [LICENSE](LICENSE).
