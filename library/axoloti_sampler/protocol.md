# Protocol: Axoloti Core + Ksoloti + Akai MPK mini

Findings, measurements and verified facts from building the MPK sampler. Everything here was either
**measured on the hardware**, **read from source code/schematics**, or is explicitly marked as
**unverified**.

| Marker | Meaning |
|---|---|
| ✅ **confirmed** | Tested on the real hardware |
| 📄 **from source** | Read from the schematic, the firmware source, the object library or the Linux driver; not separately measured |
| ⏳ **pending** | Built, hardware test outstanding |
| ❓ **unverified** | Assumption / still open |

Sources:
- Schematic: [Axoloti Core schematic v1.2](https://ksoloti.github.io/docs/axoloti/axoloti-core-sch-v12.pdf) (9 pages; page numbers below refer to this PDF)
- Firmware: `~/.local/opt/ksoloti/current/firmware/` (Ksoloti 1.1.0), mainly `codec_ADAU1961_SAI.c`, `codec_ADAU1961.h`, `midi.h`, `pconnection.c`, `patch.c`
- Object library: `~/ksoloti/1.1.0/` (`axoloti-factory`, `axoloti-contrib`, `ksoloti-objects`, `ksoloti-contrib`)
- Linux kernel: `sound/soc/codecs/adau1761.c` (same playback mixer section as the ADAU1961, used to verify register bits)

---

## 1. Test environment

| Item | Value | Status |
|---|---|---|
| Board | Axoloti Core (original), USB ID `16c0:0442` "Axoloti Core", bcdDevice 2.00 | ✅ |
| Patcher | Ksoloti 1.1.0 (`~/.local/opt/ksoloti/current`, installed with `setup-ksoloti.sh`) | ✅ |
| Firmware | **1.1.0.0** (Ksoloti firmware in "Axoloti Core" mode, shown by the Ksoloti GUI) | ✅ |
| Controller | Akai MPK mini, **first generation** (no joystick, no display), on the Axoloti **USB host** port | ✅ |
| Controller USB ID | **VID 09E8, PID 007C**, "AKAI PROFESSIONAL,LP" / "MPK mini", USB MIDI class (Ksoloti log: `MID class started`) | ✅ |
| SD card | FAT32, ~200 MB free (reported by `smp/sd check`) | ✅ |
| Startup patch (flash) | **`15_sampler`** (since 2026-11-06; before: `10_oled_stack_test`, `02_oled_test`) | ✅ |
| Display | GM009605 v4.3, 0.96″ 128×64 I2C OLED on PB8/PB9, VDD | ✅ |
| MIDI target | Waldorf Blofeld (desktop) on DIN MIDI Out, needs `smp/din opendrain` (§2.4a) | ✅ |
| Monitoring | Yamaha S90 ES A/D INPUT ← Axoloti Line Out. On the S90 ES: rear GAIN knob up, UTILITY → F2 I/O → SF1 INPUT = **line**, A/D part volume in the Performance (Common → Audio In → Mixing → A/D In Volume), part not muted | ✅ |

**Reading the firmware version** without the GUI: `axoprobe.py` sends `AxoV` to the vendor bulk endpoint
(OUT `0x02`) and parses the answer from IN `0x82`: 4 bytes version, 4 bytes CRC, 4 bytes entry address.
The device must not be open in Ksoloti or any other program, otherwise `Resource busy` (errno 16).
`lsof /dev/bus/usb/<bus>/<dev>` shows which process is holding it. Needs `pyusb`.

---

## 2. Axoloti Core: board overview 📄

### 2.1 Main components

| Ref | Part | Function | Schematic page |
|---|---|---|---|
| IC2 | STM32F42x/43x, UFBGA176 | Processor (Cortex-M4F, 168 MHz) | 3 |
| U2 | Samsung K4S51153PF | SDRAM (sample tables, `alloc … sdram` objects) | 3 |
| U3 | **Analog Devices ADAU1961** | Audio codec (ADC/DAC, mixers, headphone driver) | 4 |
| IC4 | TI TPA6132A2 | Driver for **Line Out** (fed from the codec's LOUT/ROUT) | 4 |
| OK1 | 6N137 | Optocoupler MIDI In | 7 |
| IC1 | LD1117 3.3 V | **VDD** (digital 3.3 V) | 2 |
| IC3 | 2985-3V3 | **VDDC**, separate 3.3 V for the codec | 4 |
| U1 | AOZ1280 | Buck converter, generates **+5V** from the power input | 2 |
| S1 / S2 | Buttons | S1 on BOOT0, S2 on PA10 (`gpio/in/button1/2`) | 3 |
| D5 / D6 | LEDs red / green | `gpio/out/led1/led2` | 3 |

Audio clocking: the codec is the I2S master (`R15_SERP0 = 0x01`), 48 kHz, 32-bit slots
(`R16_SERP1 = 0x00`), MCLK from PA8/MCO1. In the patch, k-rate is 3 kHz (`BUFSIZE` = 16 samples).

### 2.1a Connector edge (physical order) ✅

As seen on the board, from left to right (reported by the user):

```
[Line In] [Line Out] [Headphones] [USB] [SD] [USB Host] [LEDs] [S2] [S1] [MIDI In] [MIDI Out]
 stereo    stereo     3.5 mm      PC    card  MPK mini
```

| Connector | Use in the sampler |
|---|---|
| Line In | Recording source |
| Line Out | Mixer/amp: sampler signal (no click with `cue split`) |
| Headphones | Monitoring, metronome on the left ear (`cue split`) |
| USB | Computer / Ksoloti |
| SD | Patches, samples (`/SAMPLER/…`) |
| USB Host | Akai MPK mini |
| LEDs | Status (red/green, `gpio/out/led1/2`) |
| S2 | Free button (PA10) for the sampler |
| S1 | On **BOOT0** (firmware flashing), so do not use it as a sampler button if possible |
| MIDI In / MIDI Out | MIDI Out → synth (`key thru`) |

### 2.2 GPIO header (page 6)

Labels on the board: `VDD, PB6, PB7, PB8 …, GND, VDDA, PA0, PA1 …`.

| Pin | ADC | DAC | SPI | I2C | UART |
|---|---|---|---|---|---|
| PA0 | ADC1_IN0 | | | | |
| PA1 | ADC1_IN1 | | | | |
| PA2 | ADC1_IN2 | | | | TX |
| PA3 | ADC1_IN3 | | | | RX |
| PA4 | ADC1_IN4 | **DAC_OUT1** | NSS | | |
| PA5 | ADC1_IN5 | **DAC_OUT2** | SCK | | |
| PA6 | ADC1_IN6 | | MISO | | |
| PA7 | ADC1_IN7 | | MOSI | | |
| PB0 | ADC1_IN8 | | | | |
| PB1 | ADC1_IN9 | | | | |
| PB6 | | | | | |
| PB7 | | | | | |
| **PB8** | | | | **I2C1_SCL** | |
| **PB9** | | | | **I2C1_SDA** | |
| PC0–PC5 | ADC1_IN10–IN15 | | | | |

Power pins on the header:

| Label | Meaning |
|---|---|
| **VDD** (2×) | 3.3 V digital from IC1. Supply for the OLED, buttons, LEDs. |
| **VDDA** (2×) | VDD through ferrite R1, a filtered 3.3 V. Use as the reference/supply for **pots on the ADC inputs**. |
| **+5V** (4×) | 5 V from U1 |
| **GND** / **G** | **Both ground**: `G` (TP59, TP63, TP67) is on the GND net |

**VDD vs. VDDA vs. VDDC** (pages 2 and 4): all three are **3.3 V**, but from different sources and for
different purposes:

| Rail | Source | Feeds | On the header? | Use for |
|---|---|---|---|---|
| **VDD** | Regulator IC1 (LD1117) from +5V | Processor, SDRAM, digital logic | ✅ yes | **Digital parts:** OLED, buttons, LEDs, encoders |
| **VDDA** | VDD through ferrite R1 + capacitors (C9/C10), net `VDDA1` | Processor analog section (ADC/DAC) | ✅ yes | **Analog parts:** pots/faders on the ADC inputs (less digital noise → steadier readings) |
| **VDDC** | Own regulator IC3 (2985-3V3) from +5V | Audio section (codec side); exact pin assignment not fully readable in the schematic ❓ | ❌ test points only (TP1/66/77) | **Nothing.** Do not draw power from it; noise there ends up in the audio. |

⚠️ **All GPIOs are 3.3 V.** No 5 V and no Eurorack levels (±5/±10 V) on the ADC inputs; use a voltage
divider/protection circuit for CV.

PB8/PB9 = I2C1 is confirmed by three sources: the header table (page 6), the init code of
`gpio/i2c/config` (`palSetPadMode(GPIOB, 8/9, PAL_MODE_ALTERNATE(4) …)` + `I2CD1`), and the object
descriptions ("PB8=SCL PB9=SDA").

### 2.3 Audio connections (page 4)

| Connection | Part | Notes |
|---|---|---|
| **Line In** (stereo jack) | | T/R → 1 kΩ + 10 µF → **LIN− / RIN−**; sleeve → 20 Ω + 10 µF → **LIN+ (= RIN+)**. So the input runs **pseudo-differentially** into the codec PGA. |
| **Line Out** (stereo jack) | via TPA6132A2 (IC4) | Codec LOUTP/N, ROUTP/N → IC4 → jack |
| **Headphones** (small 3.5 mm jack, X9, 35RASMT4) | directly from the codec, **capless** | Tip = **LHP**, ring = **RHP**, sleeve = **MONOOUT** (not GND!) |
| X5 | NC (35RASMT4) | Unpopulated 3.5 mm footprint for Line In |
| X8 | NC (35RASMT4) | Unpopulated 3.5 mm footprint for Line Out |

**Solder pads with audio labels:**

| Label | Meaning |
|---|---|
| **LIN+ / LIN− / RIN+ / RIN−** (TP75, 78, 79, 80) | The **Line In signals after the input jack and coupling capacitors**, for wiring a different input jack (e.g. in a case front panel). Leads directly to the codec, no protection. |
| **CM** (TP4) | Codec common-mode reference (~1.5 V, pin CM). **Not a supply output.** |
| **G** (TP7) | Analog ground |
| **VDDC** (TP77, TP66, TP1) | 3.3 V codec supply (IC3) |

> **Correction to an earlier statement:** I first said the firmware "mutes" LIN+/LIN−. That is wrong. The
> normal Line In runs through exactly these pins. `R4/R6 = 0x01` only mutes the single-ended mixer
> inputs; the PGA path (`R5/R7 = 0x08` "unmute PGA", `R8/R9 = 0x43`) is active. Only the **mic bias**
> (`R10_MICBIAS = 0x00`) is off, and `R17/R18` (mic bias to the jack) are unpopulated.

**Details from page 4 at 300 dpi** (2026-11-03):
- **The headphone jack is "capless":** its sleeve is not on GND but on the codec pin **MONOOUT**. The
  firmware runs that pin as a virtual ground at AVDD/2 ≈ 1.65 V (`R33 PMONO = 0x03` MONOM+MOMODE,
  `R28 PLRMM = 0x01` "common mode out"). The datasheet: *"MONOOUT – Mono Output or Virtual Ground for
  Capless Headphone"*.
  ➜ **MONOOUT is therefore not available as a third output.**
  ➜ ⚠️ The headphone jack is only meant for **headphones**. If you use it as a second line out into a
  device whose ground is also connected to Line Out/USB, the virtual ground (1.65 V) gets shorted to GND.
- **LAUX (pin 6) and RAUX (pin 14) are tied to CM**, so the aux inputs are unused. There is no extra
  analog input.
- **LINP and RINP (pins 10/12) are both on LIN+** (the jack sleeve); LINN/RINN carry the left/right signal.
- **Line Out:** codec LOUTP/N, ROUTP/N (differential) → 10k → **TPA6132A2** (ground-referenced driver with a
  charge pump, really a headphone amp chip) → 20 Ω (R43/R44) → jack. Sleeve = GND. Protection diodes D8/D9.

### 2.4 MIDI (page 7)

| Connection | Signal |
|---|---|
| X12 MIDI In (DIN) | → 220 Ω → 6N137 (OK1) → **PG9 = USART6_RX** |
| X13 MIDI Out (DIN) | **PG14 = USART6_TX** → 220 Ω → pin 5, pin 4 via 220 Ω to +5V |
| Pads **MI1–MI5, MIG** (TP2, 3, 5, 6, 8, 9) | MIDI In jack pins brought out (alternative connector, e.g. TRS MIDI) |
| Pads **MO1–MO5** (TP10, 11, 12, 73, 74) | MIDI Out jack pins brought out |
| **JP2/JP3** (NC) | Unpopulated header: +5V, VBUSEND, PG9 (RX), PG14 (TX), GND: the MIDI UART before the jacks |

### 2.4a MIDI Out: push-pull vs. open drain ✅ (confirmed 2026-11-06)

**Symptom** (2026-11-06): DIN MIDI Out of the Axoloti Core reaches a **Waldorf Blofeld** (its MIDI activity
blinks with every note), but the Blofeld plays **nothing**. The same Blofeld plays from a Yamaha keyboard's
MIDI Out, so channel/omni/sound are fine. (An earlier, faulty MIDI cable was ruled out by swapping it.)

**Finding** (firmware comparison):
| Firmware | `serial_midi.c`, PG14 (USART6 TX) |
|---|---|
| Original Axoloti 1.0.12 | `PAL_MODE_ALTERNATE(8) \| PAL_STM32_OTYPE_OPENDRAIN` |
| Ksoloti 1.1.0 (this board) | `PAL_MODE_ALTERNATE(8) \| PAL_STM32_PUDR_PULLUP \| PAL_STM32_OTYPE_PUSHPULL` |

**Explanation:** on the Axoloti Core the MIDI Out jack has pin 4 → 220 Ω → **+5 V** and pin 5 → 220 Ω →
PG14 (schematic page 7). Open drain: idle = pin off → no current through the receiver's opto. Push-pull:
idle = **3.3 V** → ~1.7 V remain across the loop → a small **idle current (~0.3–0.8 mA)** through the
receiver's opto LED, against ~5 mA for a "0" bit. Sensitive receivers may not separate the levels cleanly
(activity visible, bytes garbled). The Ksoloti Core presumably has a MIDI out circuit designed for 3.3 V
push-pull; on an original Axoloti Core it does not fit.

**Confirmed by A/B test:** `13_midi_check` (Ksoloti push-pull) → Blofeld silent; `14_midi_opendrain`
(open drain) → Blofeld **plays** the test notes and the MPK keys. Matches the user's earlier experience:
with the original Axoloti firmware the board worked fine as a USB → DIN MIDI bridge.

**Workaround:** `smp/din opendrain` switches PG14 to open drain in `init` (like Axoloti 1.0.12) and back
in `dispose`. Test patch `patches/14_midi_opendrain.axp`.

### 2.5 Other connectors

| Ref | Page | Content | Use |
|---|---|---|---|
| **JP1 "SWD"** | 3 | VDD, SWCLK (PA14), GND, SWDIO (PA13), RST | Debugging/programming the processor, not needed |
| **X3 "Multiprocessor stream"** | 3 | +5V, PB10 (USART3_TX), SPI3 (PD6 MOSI, PB3 SCK, PA15 NSS, PB4 MISO), GND | Linking several boards |
| **X4 "Multiprocessor sync"** (NC) | 3 | PA8 (MCO1 clock), PE5/PE4 (SAI1 SCK/FS), PB10, GND | Clock sync between several boards |
| **X2** | 2 | PWR, GND (22-23-2031) | Alternative power connector |
| PF10 | 2 | 5 V supervisor via voltage divider 47k/47k on ADC3_IN8 | Internal |

---

## 3. Codec ADAU1961 📄

### 3.0 Datasheet facts

Source: ADAU1961 datasheet Rev. A (short version, 26 pages, without the register map; the analog.com
download failed, a mirror copy was used). Quotes:
- *"24-bit **stereo** audio ADC and DAC"* → **exactly 2 DAC channels.** The block diagram shows 2 DACs → output mixers.
- *"Analog outputs: 2 differential stereo, 2 single-ended stereo, 1 mono headphone output driver"*:
  LOUT/ROUT (differential), LHP/RHP (single-ended), MONOOUT. On the Axoloti: LOUT/ROUT → Line Out,
  LHP/RHP → headphones, MONOOUT → headphone virtual ground.
- *"Digital audio serial data I/O: stereo and time-division multiplexing (TDM) modes"*: TDM only changes
  the slot layout on the bus. There are still only 2 DACs.
- *"The inputs can be mixed and muxed before the ADC, or they can be configured to bypass the ADC"*: an
  **analog bypass** from the input mixers (Line In) directly into the playback mixers 3/4 (`MX3G1/MX3G2`,
  in the kernel driver "Left/Right Bypass Volume", R23/R25). This is the only source besides the DACs.
- CM pin: 1.62–1.67 V (typ. 1.65 V).

**Consequence: two independent stereo mixes (Line Out ≠ headphones) are impossible with this codec.**
The best possible: main mono + cue (§3.5). The analog bypass could additionally put the **unprocessed
Line In with zero latency** onto the headphones (pre-listening while sampling). ❓ not tested.

### 3.1 Connection to the processor

| Function | Pins |
|---|---|
| Control (registers) | **I2C3**: PH7 = SCL, PH8 = SDA (page 4) |
| Audio data | **SAI1**: PE6 = SD_A (DAC data), PE3 = SD_B (ADC data), PE5 = SCK (BCLK), PE4 = FS (LRCLK) |
| MCLK | PA8 / MCO1 (via 47 Ω, R24) |

➜ The codec is on **I2C3**, the header (OLED) on **I2C1**. **Two separate buses**, so the OLED cannot
interfere with codec control.

Register write from a patch: `ADAU1961_WriteRegister(uint16_t addr, uint8_t value)` (declared in
`firmware/axoloti.h`; used by `audio/outconfig` and `audio/inconfig*`).

⚠️ **Behavior of `ADAU1961_WriteRegister`** (`codec_ADAU1961_SAI.c`):
- `chThdSleepMilliseconds(1)` → HAL I2C transmit → `chThdSleepMilliseconds(2)`, so **~3 ms per register**.
- On an I2C error: **`while(1);`**, i.e. the firmware hangs.
- Consequence: only call it in `init`/`dispose` or from **its own thread**, **never in `krate`/`srate`**
  (that would block the audio thread for several ms → dropout). `smp/out` therefore switches through a
  worker thread with a fade out/in.

### 3.2 Signal flow (playback, firmware default)

```
             SAI1 (2 channels)
  Patch ─── audio/out left  ──► DAC L ──┐
       └─── audio/out right ──► DAC R ──┼─┐
                                        │ │
     R22 PMIXL0 = 0x21 (DAC L) ─► [Mixer 3 "Left Playback"]  ──► LHP (headphones L)
     R24 PMIXR0 = 0x41 (DAC R) ─► [Mixer 4 "Right Playback"] ──► RHP (headphones R)
                                        │
     R26 PLRML = 0x05 (Mixer 3, +6 dB) ─► [Mixer 5 "Left LR"]  ──► LOUT ──► TPA6132 ──► Line Out L
     R27 PLRMR = 0x11 (Mixer 4, +6 dB) ─► [Mixer 6 "Right LR"] ──► ROUT ──► TPA6132 ──► Line Out R
```

Recording: Line In → LINN/LINP (differential) → PGA (R8/R9, 0 dB) → Mixer 1/2 (R4–R7) → ADC
(R19 = 0x13).

### 3.3 Firmware initialization (`codec_ADAU1961_SAI.c`)

All registers are first set to 0, then (relevant ones):

| Register | Address | Value | Meaning (firmware comment / analysis) |
|---|---|---|---|
| R0 CLKC | 0x4000 | 0x0F | Core on, PLL as clock source, 1024×fs |
| R2 DMICJ | 0x4002 | 0x20 | JACKDET/MICIN pin = digital mic function |
| R4 RMIXL0 | 0x400A | 0x01 | Mixer 1 on, single-ended inputs muted |
| R5 RMIXL1 | 0x400B | 0x08 | PGA unmuted, aux muted, 0 dB boost |
| R6 RMIXR0 | 0x400C | 0x01 | Mixer 2 on, as R4 |
| R7 RMIXR1 | 0x400D | 0x08 | as R5 |
| R8 LDIVOL | 0x400E | 0x43 | Left PGA 0 dB |
| R9 RDIVOL | 0x400F | 0x43 | Right PGA 0 dB |
| R10 MICBIAS | 0x4010 | 0x00 | Mic bias **off** |
| R15 SERP0 | 0x4015 | 0x01 | Codec is master |
| R16 SERP1 | 0x4016 | 0x00 | 32-bit slots |
| R19 ADCC | 0x4019 | 0x13 | ADC on |
| R22 PMIXL0 | 0x401C | **0x21** | Mixer 3 on + DAC L |
| R24 PMIXR0 | 0x401E | **0x41** | Mixer 4 on + DAC R |
| R26 PLRML | 0x4020 | **0x05** | Mixer 5 on, from Mixer 3 at +6 dB |
| R27 PLRMR | 0x4021 | **0x11** | Mixer 6 on, from Mixer 4 at +6 dB |
| R28 PLRMM | 0x4022 | 0x01 | Mixer 7 (mono) on, common mode out |
| R29 PHPLVOL | 0x4023 | 0xC3 | Headphones L, firmware comment "−12 dB", unmuted, HP mode |
| R30 PHPRVOL | 0x4024 | 0xC3 | Headphones R, as above |
| R31 PLLVOL | 0x4025 | 0xE6 | Line Out L 0 dB, unmuted, line mode |
| R32 PLRVOL | 0x4026 | 0xE6 | Line Out R 0 dB, unmuted, line mode |
| R33 PMONO | 0x4027 | 0x03 | MONOM + MOMODE |
| R34 POPCLICK | 0x4028 | 0x02 | 42 ms slew for volume changes |
| R35 PWRMGMT | 0x4029 | 0x03 | Playback L+R on |
| R36 DACC0 | 0x402A | 0x03 | DAC on |

### 3.4 Bit layout of the playback mixers (verified)

Verified against the Linux driver `adau1761.c` (lines 330–346: kcontrols, 455–474: DAPM routes). The
firmware values (0x21/0x41/0x05/0x11) fit this layout exactly.

**R22 PMIXL0 (0x401C) = Mixer 3 → LHP** and **R24 PMIXR0 (0x401E) = Mixer 4 → RHP**

| Bit | 7 | 6 | 5 | 4–1 | 0 |
|---|---|---|---|---|---|
| Function | – | **right DAC** into the mixer | **left DAC** into the mixer | Aux bypass gain | **mixer enable** |

**R26 PLRML (0x4020) = Mixer 5 → LOUT** and **R27 PLRMR (0x4021) = Mixer 6 → ROUT**

| Bits | 4–3 | 2–1 | 0 |
|---|---|---|---|
| Function | Gain **from Mixer 4** (right playback) | Gain **from Mixer 3** (left playback) | **mixer enable** |
| Values | 00 = mute, 01 = 0 dB, 10 = +6 dB | same | |

**R29/R30 PHPLVOL/PHPRVOL (headphone volume)**: bits 7–2 volume (6 bits), bit 1 unmute, bit 0 headphone
mode. `audio/outconfig` writes `(attr_headphones << 2) + 3` (values 3…63 → −54 dB … +6 dB in 6 dB steps).

Routes (kernel DAPM): `LHP ← Left Playback Mixer`, `RHP ← Right Playback Mixer`,
`LOUT ← Left LR Playback Mixer`, `ROUT ← Right LR Playback Mixer`.

### 3.4a Stereo outputs without cue mode ✅

Test `patches/06_stereo_pingpong.axp` (`smp/pingpong` → `audio/out stereo`), 2026-11-03: the left/right
ping-pong is heard correctly in stereo on **Line Out and headphones**. The firmware default routing
(DAC L → left, DAC R → right on both outputs) is confirmed.

### 3.5 Cue routing: metronome only on the headphones ✅

The processor delivers only **2 channels** to the codec, and headphones and Line Out hang off the same
playback mixers. A third, separate signal is impossible. With a **mono** main signal, though:

```
audio/out LEFT  = main (sampler, mono)
audio/out RIGHT = cue (metronome)

R22 PMIXL0 = 0x61   Mixer 3 = DAC L + DAC R          → headphones L: main + click
R24 PMIXR0 = 0x21   Mixer 4 = DAC L only             → headphones R: main
R26 PLRML  = 0x11   Mixer 5 = from Mixer 4, +6 dB    → Line Out L: main
R27 PLRMR  = 0x11   Mixer 6 = from Mixer 4, +6 dB    → Line Out R: main (= firmware default)
```

| Output | Content |
|---|---|
| Line Out L + R | **main only** (mono), no click |
| Headphones left | main + **click** |
| Headphones right | main |

Implemented in `lib/objects/smp/cue split.axo`: writes in `init`, **restores the firmware values in
`dispose`** (0x21 / 0x41 / 0x05 / 0x11). Without the restore, the routing would persist after the patch
stops, because the firmware does not reinitialize the codec on a patch change.

**Status (2026-11-03, test patch `patches/03_cue_test.axp`):**
- ✅ Headphones: click **only on the left ear**, confirmed.
- ✅ Line Out without the click: confirmed with `08_out_switch` (cue mode ON: Line Out = mono main without the click).

Register bits 📄 verified (§3.4).

**Variant with two objects** (`smp/out main` + `smp/out cue`): instead of `audio/out stereo` + `cue split`.
Both add into the global DAC buffers like every audio output (`AudioOutputLeft/Right[j] += …`, see
`audio/out stereo`): `out main` → left buffer (stereo inputs are folded to mono, (L+R)/2), `out cue` → right
buffer. Each sets the same codec routing in `init` and restores it in `dispose` (writing it twice is
harmless). **Do not combine** with `audio/out stereo` or `cue split`. Test patch `patches/04_main_cue_test.axp` ⏳.

Trade-offs / notes:
- **Mono folding (L+R)/2:** in-phase parts add up normally. A source panned hard to one side ends up
  **6 dB quieter** (ping-pong in cue mode: centered and quieter, ✅ observed). **Phase-inverted** parts
  (L = −R, some stereo widening/reverbs) **cancel out** in mono. Mono samples are not affected.
- Line Out is mono; stereo effects (reverb, panning) are also mono there.
- Click on only one ear. Both ears plus a clean Line Out are **not** possible, because each of the two
  playback mixers feeds both outputs.
- Mixer 3 sums DAC L + DAC R, so headroom drops on the left headphone channel. Keep the click quiet.
- `audio/outconfig` only touches R29/R30 (volume), so it can be combined with `cue split`. Do not use
  other objects that write R22–R27.

### 3.5b Line In through `smp/out` ✅

Test `patches/09_input_check.axp` (2026-11-03): Line In (stereo) + ping-pong through `mix/mix 2` (s-rate,
gain 64 = 1.0) → `smp/out`, click → cue. Stereo input, stereo ping-pong and the headphone-only click
in cue mode **work**. The input path (jack → LINN/LINP → PGA 0 dB → ADC) is confirmed.

### 3.5a Switching live: `smp/out` ✅

Switching stereo ↔ cue mode during playback (`patches/08_out_switch.axp`, 2026-11-03): **no crackle, only a
short dip** in volume, as intended (fade out ~5 ms → worker thread writes R22/R24/R26/R27 → fade in).
The worker-thread approach (§3.1) works.

---

## 4. MIDI in Ksoloti 📄

### 4.1 Devices (`firmware/midi.h`, `midi_device_t`)

| Value | Constant | Meaning |
|---|---|---|
| 0 | `MIDI_DEVICE_OMNI` | Filter: all |
| 1 | `MIDI_DEVICE_DIN` | DIN jacks (USART6) |
| 2 | `MIDI_DEVICE_USB_DEVICE` | Board as a USB MIDI device (to the PC) |
| 3 | `MIDI_DEVICE_USB_HOST` | Devices on the **USB host port** (MPK mini) |
| 4/5 | `MIDI_DEVICE_DIGITAL_X1/X2` | Not implemented |
| 15 | `MIDI_DEVICE_INTERNAL` | Internal (midi/intern objects) |

The MPK mini arrives as **device 3, port 1** ✅.

### 4.2 API in objects

- `code.midihandler`: called per message with `dev, port, status, data1, data2`
  (`patch.c: MidiInMsgHandler` → `fptr_MidiInHandler`, only while the patch is running).
- Sending: `MidiSend1/2/3(midi_device_t dev, uint8_t port, uint8_t b0, …)`, e.g.
  `MidiSend3(MIDI_DEVICE_DIN, 1, 0x90 | ch, note, vel)`.
- Note-off arrives as `0x80` **or** as `0x90` with velocity 0; handle both.

### 4.3 Logging (`LogTextMessage`)

- `pconnection.c`: log buffer **256 bytes**; it is emptied on every GUI poll (Ksoloti `PollInterval` 30 ms).
- If the buffer is full, messages are **silently discarded**. The factory `midi/in/monitor` logs every
  message directly from the MIDI handler and is documented to "occasionally cause disconnects".
- Our `smp/mpk monitor` therefore buffers 64 events and logs at most one line per 32 k-rate cycles
  (~10 ms), reports losses as "N messages dropped", and can squash knob CCs.
- Format: ChibiOS `chvprintf` (`%d`, `%s`, `%02X` work).

---

## 5. Akai MPK mini (1st generation): measured MIDI map ✅

All values measured with `patches/00_mpk_monitor.axp`, factory preset, on the USB host port.

### 5.1 Keys

| Property | Value |
|---|---|
| Channel | **1** |
| Note on | `0x90`, velocity 1–127 (velocity sensitive) |
| Note off | `0x80`, **always velocity 127** |
| Range | 25 keys, default lowest key = **48 (C3)**; Octave −/+ (±4) → reachable **0 … 120** |

Octave −/+ and Arp only change what the keys send (internal to the MPK, no MIDI messages of their own).

### 5.2 Pads: note mode (channel 10)

| Pad | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 |
|---|---|---|---|---|---|---|---|---|
| **Bank A** | 37 | 36 | 42 | 35 | 40 | 38 | 46 | 44 |
| **Bank B** | 47 | 45 | 43 | 41 | 49 | 55 | 51 | 48 |

- Velocity sensitive (hard hits often 127), note-off always v127.
- General MIDI drum notes, not in sequence. **No note appears in both banks.**
- Overlap with the keys by note number (e.g. 36) is harmless, because the channel differs (1 vs 10).

### 5.3 Pads: CC mode (channel 10)

| Pad | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 |
|---|---|---|---|---|---|---|---|---|
| **Bank A** | CC 20 | 21 | 22 | 23 | 24 | 25 | 26 | 27 |
| **Bank B** | CC 28 | 29 | 30 | 31 | **35** | 36 | 37 | 38 |

Momentary: press = CC n with **velocity** as value (1–127), release = CC n value **0**. (Bank B skips 32–34.)

### 5.4 Pads: PROG CHANGE mode (channel 10)

| Pad | 1–8 |
|---|---|
| **Bank A** | Program Change **0–7** |
| **Bank B** | Program Change **8–15** |

Only on press, no release, no velocity.

### 5.5 Knobs (channel 1)

| Knob | K1 | K2 | K3 | K4 | K5 | K6 | K7 | K8 |
|---|---|---|---|---|---|---|---|---|
| CC | 13 | 14 | 15 | 16 | 17 | 18 | 19 | 20 |

Values 0–127, **absolute pots** (with end stops). K8 = CC 20 like CC-mode pad A1, but on channel 1
instead of 10, so there is no collision.

**Pickup / soft takeover** (design rule, implemented in `smp/seq`): because the pots are absolute, a knob
must not apply its position immediately after its job changes. It takes over only when it crosses the current
value (sign change of `knob − target` between two messages) or comes within ±2 of it. Until then the
display shows the direction to turn.

### 5.6 Sustain pedal (channel 1)

`CC 64`, **127 = pressed, 0 = released**. Messages from other controls during the hold arrive cleanly
in between, so it works as SHIFT.

### 5.7 Buttons without MIDI

| Button | Behavior |
|---|---|
| **PROGRAM** | Sends nothing. Probably selects the MPK-internal preset (❓). **Pitfall:** a different preset can change channels/notes, and then the measured map no longer applies. |
| CC / PROG CHANGE / PAD BANK | Send nothing themselves, only change what the pads send (see above) |
| Octave −/+ | Shifts the keys (notes 0–120) |
| **Arp, Tap Tempo** | ❓ not yet measured |

### 5.8 Channel overview

| Channel | Sources |
|---|---|
| **1** | Keys (notes), knobs (CC 13–20), sustain (CC 64) |
| **10** | Pads (notes / CC 20–38 / PC 0–15) |

➜ A plain "thru channel 1" (e.g. `matroe/midi/thru ch`) would also send sustain and knobs to the synth.
`smp/key thru` therefore forwards **only notes** on channel 1.

---

## 6. OLED GM009605 (SSD1306, 128×64, I2C) ✅

### 6.1 Wiring

| OLED | Axoloti header |
|---|---|
| GND | GND (or G) |
| VCC | **VDD (3.3 V)**, *not* VDDA |
| SCL | **PB8** |
| SDA | **PB9** |

Check the pin order printed on the module; it varies between manufacturers. SCL/SDA swapped = dark, but
no damage.

### 6.2 Software

| Part | Details |
|---|---|
| `gpio/i2c/config` (factory) | Must be in the patch **exactly once**. PB8/PB9 alternate function 4, open drain + internal pull-ups, **I2C1 at 400 kHz** (`FAST_DUTY_CYCLE_2`). |
| `tiar/HW/OLED128x64bigNoScope` (contrib) | 8 text lines (`line1…line8`, `charptr32`), `disable` input. Attributes: `type` = **SSD1306** / SH1106 (/SSD1309), `I2CADDR` = **0x3C** / 0x3D. |
| Driver | Own ChibiOS thread, refresh every ~32 ms; 5×8 font (`tiar_font5x8.h`) → ~21 characters per line; I2C transfers with a 30-tick timeout. SH1106 mode uses page addressing (`0xB0 + page`) with a column offset of 2. |
| Address | 0x3C (7-bit). On the module often printed as **0x78** (8-bit notation, the same address). 0x3D ≙ 0x7A. |

**Status: ✅ confirmed (2026-11-03)**: GM009605 v4.3 works with the default settings **SSD1306 / 0x3C**
and wiring GND–GND, VCC–VDD, SCL–PB8, SDA–PB9. Test patch `patches/02_oled_test.axp` shows the title,
the running uptime counter and the last MIDI messages from the MPK as expected.

Troubleshooting:
- Dark → try `I2CADDR` 0x3D, check SCL/SDA, VCC on VDD.
- Shifted image / garbage stripe at the edge → set `type` to **SH1106** (some "0.96″" modules use that controller).

### 6.2a USB disconnect when stopping: thread stack too small ✅ (likely cause)

**Symptom** (2026-11-03): every time a running patch with `tiar/HW/OLED128x64bigNoScope` had to be stopped
(Live off, or loading another patch): `Stop patch command timed out` / `Failed to send stop patch command:
USB write error` / `Disconnected`. The board reconnected by itself.

**Analysis** (generated code `build/…/02_oled_test.axp.cpp`):
- Display thread: `WORKING_AREA(waThreadX, 192)`, so only **192 bytes of stack**. Font rendering
  (`calcTextPage`) and the ChibiOS I2C calls (`i2cAcquireBus`, `i2cMasterTransmitTimeout`) run on it.
- Teardown order is correct: the patch dispose runs in reverse order (`oled` → `demo` → `i2c`), so the
  thread ends (`chThdTerminate` + `chThdWait`) **before** `i2cStop`. That ruled out the first theory.
- I2C transfers have a timeout (30 ticks), so they cannot hang forever.

**Test:** `smp/oled tiar stack512`, a 1:1 copy of the tiar object (LGPL, attribution in the description),
changing **only** `WORKING_AREA(waThreadX, 192)` → `512`. Patch `patches/10_oled_stack_test.axp`.

**Result:** with 512 bytes the board **never disconnected** after several stop/load cycles.
➜ **Stack overflow in the display thread is the most likely cause.** (A direct A/B comparison with the
original under identical conditions has not been done yet.)

**Rule for our own threaded objects:** generous stacks (≥ 512 bytes) for anything that calls ChibiOS
drivers (I2C, SD/FatFs) or renders text. `smp/out` was raised from 256 to **512 bytes** as a precaution (2026-11-03).

### 6.2b Own driver `smp/oled gfx` ✅

Design goal: **as little CPU as possible, no load on the audio thread.**

| Trick | Implementation |
|---|---|
| Drawing outside the audio thread | Screen objects register a draw function (`setDrawer(fn, ctx, fps)`). The display thread (priority `NORMALPRIO-2`, 1 KB stack) calls it. In k-rate only a counter runs. |
| Low frame rate | `fps` per drawer, default **10**. `fps = 0` → only on `requestRedraw()`. |
| Time-based animation | Screens compute positions from elapsed time (k-rate counter / 3 = ms), so the speed does not depend on fps. |
| Diff update ("dirty spans") | After drawing, the frame is compared with what is shown. **Per page only the changed column range** `[a..b]` is sent (set column address + data). Unchanged pages/frames: 0 bytes. |
| DMA | I2C transfers use DMA, the thread sleeps meanwhile. DMA buffer in `.sram2`, because patch objects live in **CCM RAM** (`.bss → CCMSRAM` in `ramlink_axoloti.ld`), which DMA cannot reach. |
| Page addressing for both controllers | SSD1306 and SH1106 both in page mode (`0x20 0x02`), SH1106 with column offset 2. |
| Clean stop | Thread: `chThdShouldTerminate` → display off (`0xAE`) → exit. Dispose: `chThdTerminate` + `chThdWait`. |

Measurements in the driver (displays): `fps`, `bytes` (bytes sent per second), `drawus` (draw time per
frame, resolution 100 µs = 1 tick at 10 kHz), `i2cerr`.

Font: `smp_font5x7.h`, converted from **X11 misc-fixed 5x7 (public domain)** with `tools/make_font.py`
(5 column bytes per character, bit 0 = top row, ASCII 32–126).

System facts found along the way: Ksoloti uses **ChibiOS 3.2.1** (with 2.x compatibility names `Thread`,
`WORKING_AREA`), system tick **10 kHz** (`CH_CFG_ST_FREQUENCY`). The tiar timeout "30" is therefore only 3 ms,
roughly one page at 400 kHz; ours uses 100 ticks = 10 ms. Patch memory: CCM 50 KB, SRAM1 44 KB (code),
SRAM2 8 KB, SRAM3 64 KB, **SDRAM 8 MB**.

**Status ✅ (2026-11-03):** demo runs smoothly on the hardware.
**Measured:** `11_oled_gfx_demo` shows **2 % DSP load** in Ksoloti. Note: the DSP load only measures the
audio/patch thread. The drawing itself runs in the display thread and does not appear there; in the audio
thread only the k-rate counter and screen switching run. So the display costs the audio practically nothing.

**Display variant: two-color module** (user's GM009605): rows **0–15 yellow**, rows **16–63 blue**, with a
small **physical gap** between the zones (looks like an "empty line"; as far as known no pixel row is
missing). Colors are fixed per row, not switchable. **Layout rule:** yellow = status bar
(2 lines of 5x7 text or 1 line `textbig`), blue = content. Nothing important should cross y = 16.
The demo screens use `#define ZONE 16`.

Test patch `patches/11_oled_gfx_demo.axp`: 6 demo screens (title, pong, sequencer, waveform,
recording, browser), 5 s each.

### 6.3 Other display objects in the library

`tiar/HW/OLED128x64` (4 lines + scope, needs a `tiar/disp/scope`), `…lite` (1 line), `…niceWOScope`
(4 lines), `…big` (with scope), `OLED128x32_2lines`, plus `ksoloti/big genes/display`.

---

## 6.5 USB host: computer keyboards (HID) 📄

The firmware registers the **HID class** on the USB host port besides MIDI (`usbh_conf.c: MY_USBH_Init`:
`USBH_VENDOR_CLASS`, `USBH_MIDI_CLASS`, `USBH_HID_CLASS`). `USBH_HID_EventCallback` writes into globals that
are declared in `patch.h` and therefore readable from objects:

| Variable | Content |
|---|---|
| `hid_keys[6]` | Up to 6 pressed keys, **HID usage codes** (not ASCII; e.g. 0x04 = A) |
| `hid_key_modifiers` | Bits: 0 LCtrl, 1 LShift, 2 LAlt, 3 LGUI, 4 RCtrl, 5 RShift, 6 RAlt, 7 RGUI |
| `hid_buttons[3]`, `hid_mouse_x/y` | Mouse (x/y are summed up) |
| `hid_joy_*` | Gamepad axes/buttons |

Factory example: `usb/mouse`. ❓ Keyboard **and** MPK at the same time needs a USB hub; whether the host
stack supports hubs is untested.

## 7. SD card and tables 📄

### 7.0a Mount behavior and buttons 📄

- `sdcard.c`: the firmware mounts with **`f_mount(&SDC_FS, "", 0)`, i.e. lazily**. `fs_ready = TRUE` only
  means "card connected + mount registered"; whether a FAT filesystem exists shows only on the first real
  access (`f_getfree` → `FR_OK` / `FR_NO_FILESYSTEM` …). `smp/sd check` therefore tests with `f_getfree`.
- Re-mount: `sdcard_unmount()` + `sdcard_attemptMountIfUnmounted()` (same as the factory `util/format`).
- Buttons (`axoloti_board.h`): **S1 = PB5, "SW1 is also BOOT0"** (held at power-on → bootloader), **S2 = PA10**,
  pressed = high (`palReadPad`). Patch functions use **S2** only.

### 7.0b Things to watch with FatFs in objects ✅ (applied in `smp/storage`)

- **`_FS_TINY = 1`**: file objects (`FIL`) use the shared sector window in `SDC_FS` (normal SRAM), so a `FIL` in
  CCM is fine. **Own data buffers** passed to `f_read`/`f_write` can still be used for direct multi-sector DMA →
  keep them in **SRAM** (`.sram2`) and **4-byte aligned**, never in CCM (patch `.bss`).
- **`_USE_LFN = 2`**: the long-file-name work buffer lives **on the calling thread's stack** (~512 bytes) →
  threads doing file I/O need ≥ 2–3 KB of stack.
- **`FILINFO.lfname`**: with LFN enabled FatFs writes the long name through this pointer → zero the
  structure (`lfname = NULL`) before `f_stat`/`f_readdir`, or point it to a buffer.
- File access only from a thread (blocks for ms), never in k-rate/s-rate.

### 7.0 Layers: who does what?

```
Patch / our objects      f_open, f_read, f_write, f_mkdir, f_unlink, f_rename …  (we write this)
        │
FatFs R0.10b (ChaN)      filesystem in the firmware: FAT12/16/32, directories, long file names
        │
ChibiOS SDC driver       SDIO, 4-bit mode (firmware/mounter.c, sdcard.c), block read/write
        │
SD card (controller)     wear leveling, bad blocks, flash management, handled internally on the card
```

- The **card** only handles low-level flash management. The **filesystem (FAT)** is software: **FatFs in
  the firmware**, already built in. We use its API in objects, nothing has to be implemented.
- FatFs configuration (`firmware/ffconf.h`):

| Option | Value | Meaning |
|---|---|---|
| `_FS_READONLY` | 0 | Read + write |
| `_FS_MINIMIZE` | 0 | All functions (`f_mkdir`, `f_unlink`, `f_rename`, `f_getfree`, `f_stat` …) |
| `_USE_MKFS` | **1** | **Formatting (`f_mkfs`) is possible**, see factory object `util/format` |
| `_USE_LFN` | 2 | **Long file names** (up to 255 characters), buffer on the stack |
| `_USE_FASTSEEK` | 1 | Fast seeking in large files (useful for WAV streaming) |
| `_FS_REENTRANT` | 1 | Thread-safe (several threads may access files) |
| `_FS_RPATH` | 2 | Relative paths, `f_chdir`/`f_getcwd` |
| `_CODE_PAGE` | 1252 | Western European characters (ä ö ü …) in file names |
| `_MAX_SS` | 512 | Sector size 512 bytes |
| `_VOLUMES` | 1 | One drive |

- ⚠️ **No exFAT**: exFAT only arrived in FatFs R0.12. Cards **> 32 GB (SDXC) ship formatted as exFAT** and
  must be reformatted as **FAT32** (on the PC, or with `util/format`).
- **Formatting on the Axoloti:** factory object `util/format` ("ERASES ALL CONTENTS"; turn on
  `confirm1`, then click `confirm2`; runs in its own thread, busy/succeeded/failed displays).
  Simpler and safer: format FAT32 on the PC.
- Ksoloti itself uses the card: patch backups (`BackupPatchesOnSDEnabled`), startup patch
  (`start.bin`), file manager in the GUI (`f_mkdir`/`f_unlink` in `pconnection.c`).


| Object | Behavior |
|---|---|
| `table/save` (factory) | Writes the **whole** table in one go and calls `codec_clearbuffer()` first, so you get a **dropout/click**. Raw format, no WAV. |
| `ksoloti/table/saveload noclick` | Load/save **without muting the audio**, with a "busy" indicator. Inlets: filename, save, load; attribute: table. |
| `table/alloc 16b sdram (load)` | Table in SDRAM; `sdram_get_free()` reports free SDRAM (useful for slot planning). |
| `wave/play`, `wave/flashplay` … | Factory players (streaming from SD / from memory) |

FatFS functions are available in objects (`f_open`, `f_write`, `f_close`, `report_fatfs_error`). File
names in the plan are kept 8.3-compatible.

---

## 8. Ksoloti patch format (for our generator) 📄

- `.axp` = XML `<patch-1.0 appVersion="1.1.0">`.
- Library object: `<obj type="ctrl/toggle" uuid="…" name="…" x="…" y="…">` (older patches use `sha=` instead of `uuid=`).
- **Embedded object** (works without a library): `<patchobj type="patch/object" uuid="…">` containing
  `<object id="patch/object" uuid="…">` with the full object definition.
- Parameters: `<bool32.tgl name="on" value="1"/>`, `<int32 name="bpm" value="120"/>`, `<frac32.u.map name="volume" value="32.0"/>`.
- **`objref` attributes must be set** (`<objref attributeName="display" obj="oled"/>`). Empty → Ksoloti generates
  `parent->objectinstance__i` and fails with *"has no member named 'objectinstance__i'"* plus the hint
  *"A required reference text field in the patch has been left empty"*. ✅ (happened with `11_oled_gfx_demo`;
  `build_patch.py` now aborts if an objref is missing.)
- Attributes: `<spinner attributeName="x" value="1"/>`, `<combo attributeName="type" selection="SSD1306"/>`, `<table attributeName="str" table="…"/>`, `<objref attributeName="scope" obj="…"/>`.
- Connections: `<nets><net><source obj="a" outlet="o"/><dest obj="b" inlet="i"/></net></nets>`.
- Object code sections: `code.declaration` (class members), `code.init`, `code.dispose`, `code.krate`
  (3 kHz; audio buffers as `outlet_x[0..BUFSIZE-1]`), `code.srate`, `code.midihandler`.
- **C names of params/attributes/inlets/outlets/instances:** Ksoloti escapes them. **`_` becomes `__`**
  (attribute `size_ms` → `attr_size__ms`, instance `keythru_1` → `objectinstance_keythru__1`), and spaces
  become `_space_` (`mix 2` → `mix_space_2`). ✅ Learned from a compile error: `key thru` had attributes
  `in_ch`/`out_ch` and used `attr_in_ch` → *"'attr_in_ch' was not declared"*. **Rule: no `_` and no
  spaces in our names** (now `inch`/`outch`). `tools/build_patch.py --check` applies the same rule.

---

## 9. Status of our objects

| Object | Function | Compiles | Hardware |
|---|---|---|---|
| `smp/mpk monitor` | Buffered MIDI log | ✅ | ✅ (all measurements in §5) |
| `smp/key thru` | Ch 1 notes USB host → DIN, `block` input | ✅ | ✅ Blofeld plays the MPK keys (with `din opendrain`, 2026-11-06) |
| `smp/oled midi demo` | Text + last MIDI messages for the OLED | ✅ | ✅ |
| `smp/metronome` | Click 4/4, BPM, beat pulse | ✅ | ✅ (cue test) |
| `smp/out main` | Main output → Line Out + headphones (mono, stereo inputs folded), sets the routing | ✅ | ⏳ |
| `smp/out cue` | Cue output → headphones left only, sets the routing | ✅ | ⏳ |
| `smp/pingpong` | Stereo test: beep alternating L (low) / R (high) | ✅ | ✅ |
| `smp/out` | Main output with **switchable** cue mode (`cuemode` input), fade + worker thread for the codec write | ✅ | ✅ switching live with no crackle, only a short dip (2026-11-03) |
| `smp/oled tiar stack512` | Copy of the tiar OLED object with a 512 byte stack (stack test) | – (not checked, third-party) | ✅ no disconnect |
| `smp/oled gfx` | Low-CPU OLED graphics driver (draw thread, fps, diff update) | ✅ | ✅ smooth |
| `smp/oled demo screens` | 6 animated demo screens for `oled gfx`, layout for yellow/blue modules | ✅ | ✅ incl. yellow/blue layout |
| `smp/ctrl` | MPK decoding (program × note/CC × bank × pad) → sampler/seq API | ✅ | ⏳ (`15_sampler`) |
| `smp/sampler` | v3: 16 slots, shared 7.5 MB pool in SDRAM (mono/stereo, any length), API only, 48 voices with load guard, cut, pitch | ✅ | ✅ v1 record/play + voice pool; ⏳ v2 |
| `smp/seq` | Tempo + metronome (the step sequencer was replaced by `smp/groove` in v1.0.29) | ✅ | ✅ |
| `smp/groove` | 16 grooves (pad hits, 1–64 bars) in SDRAM, recorder with count-in / quantize / overdub, player with a start point per groove | ✅ | ⏳ engine tested with injected MIDI |
| `smp/sampler screen` | OLED screens for sampler + seq | ✅ | ⏳ |
| `smp/din opendrain` | MIDI TX pin PG14 → open drain (fix for Ksoloti on an Axoloti Core) | ✅ | ✅ fixes DIN MIDI Out to the Blofeld |
| `smp/din test` | Note every second on DIN Out (C3/E3/G3, ch selectable), checks cable/synth without a controller | ✅ | ✅ MIDI In light on the synth blinks |
| `smp/storage` | Sample library with takes (max 5), performances (pads + pattern), autosave, `last.txt`, settings; thread 3 KB stack, I/O buffer 4 KB in SRAM2 (DMA) | ✅ | ⏳ (`15_sampler`) |
| `smp/sd check` | SD check at start, free space, `/SAMPLER`, format offer for unreadable cards (hold S2 3 s) | ✅ | ✅ card detected: FAT32, ~200 MB free (2026-11-06); format path untested |
| `smp/cue split` | Codec routing: click only on headphones L | ✅ | ✅ |

"Compiles" = syntax check of the object code with `arm-none-eabi-g++` from the Ksoloti toolchain
(`tools/build_patch.py --check`). The real compile in Ksoloti happens on "Live".

---

## 10. Open items

- ❓ MPK: do **Arp** and **Tap Tempo** send anything (MIDI clock, CC)?
- ⏳ `smp/key thru` with a real synth on DIN Out.
- Joystick (KY-023 type, 2 pots + button): postponed, no soldering possible right now. Planned wiring: GND, +5V → **VDDA (3.3 V)**, VRx → PA0, VRy → PA1, SW → PB6 (`gpio/in/digital`, pullup, pressed = 0).
- ❓ Usable SDRAM for samples: measure with `sdram_get_free()` (plan assumes ~6 MB ≈ 8 × 8 s mono).
- ❓ SD card read speed (`wave/sdbenchmark`) → how long a patch takes to load.
- ❓ ADAU1961 datasheet: download from analog.com failed (server reset); bits were taken from the Linux
  adau1761 driver instead (§3.4).
