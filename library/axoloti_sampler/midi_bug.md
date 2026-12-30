# DIN MIDI OUT unreliable on original Axoloti Core: MIDI TX pin (PG14) is push-pull instead of open drain

## Summary

On an **original Axoloti Core** running **Ksoloti firmware 1.1.0** (Axoloti Core mode), DIN MIDI OUT
reaches the receiving device (its MIDI activity indicator blinks) but the device **does not play**.
With the **original Axoloti firmware** the same board/cable/synth combination works.

Cause: Ksoloti configures the MIDI TX pin **PG14 as push-pull (3.3 V)**, while the original Axoloti firmware
configures it as **open drain**. On the Axoloti Core MIDI OUT circuit (pin 4 pulled to **+5 V** through 220 Ω),
a 3.3 V "idle high" still leaves a small current flowing through the receiver's optocoupler, so sensitive
MIDI inputs cannot reliably distinguish idle/1 bits from 0 bits.

Switching PG14 to open drain (as in Axoloti 1.0.12) fixes it.

## Environment

| | |
|---|---|
| Board | Axoloti Core (original hardware), USB ID `16c0:0442`, bcdDevice 2.00 |
| Firmware | Ksoloti 1.1.0 (Axoloti Core mode), reported firmware version 1.1.0.0 |
| Patcher | Ksoloti 1.1.0, Linux |
| Receiver | Waldorf Blofeld (desktop), Single mode, MIDI channel omni |
| Controller | Akai MPK mini (1st gen) on the USB host port (not needed to reproduce) |

## Steps to reproduce

1. Original Axoloti Core with Ksoloti 1.1.0 firmware, DIN MIDI OUT → MIDI IN of a Waldorf Blofeld.
2. Run a patch that sends notes to DIN, e.g. `midi/out/note` (device `din`), or this minimal object in k-rate:

   ```c
   /* every 3000 k-cycles (1 s): note on, 900 k-cycles later note off, channel 1 */
   MidiSend3(MIDI_DEVICE_DIN, 1, MIDI_NOTE_ON, 48, 100);
   ...
   MidiSend3(MIDI_DEVICE_DIN, 1, MIDI_NOTE_OFF, 48, 0);
   ```
3. **Result:** the Blofeld's MIDI activity is visible, but **no notes play**.
4. **Control:** the same Blofeld (same cable, same settings) plays fine from a Yamaha keyboard's MIDI OUT.
   With the original Axoloti firmware, the Axoloti Core also worked as a USB → DIN MIDI bridge for this synth.

## Root cause

### Firmware difference

Ksoloti 1.1.0, `firmware/serial_midi.c`, `serial_midi_init()`, line 176:

```c
palSetPadMode(GPIOG, 14, PAL_MODE_ALTERNATE(8) | PAL_STM32_PUDR_PULLUP | PAL_STM32_OTYPE_PUSHPULL); /* TX */
```

Axoloti 1.0.12, `firmware/serial_midi.c`, line 159:

```c
palSetPadMode(GPIOG, 14, PAL_MODE_ALTERNATE(8) | PAL_STM32_OTYPE_OPENDRAIN);
```

The Ksoloti line is not conditional on the board, so it also applies when building for `BOARD_AXOLOTI_CORE`.

### Hardware (Axoloti Core schematic v1.2, page 7)

MIDI OUT jack X13: pin 4 → R41 220 Ω → **+5 V**, pin 5 → R42 220 Ω → **PG14** (USART6_TX).

- **Open drain (Axoloti firmware):** idle/"1" = pin released → no current through the receiver's opto LED.
  "0" = pin low → ~5 mA. Clean on/off.
- **Push-pull 3.3 V (Ksoloti firmware):** idle/"1" = pin drives 3.3 V → 5 V − 3.3 V = **1.7 V** remain across
  220 Ω + receiver (220 Ω + opto LED, Vf ≈ 1.2–1.5 V) + 220 Ω → roughly **0.3–0.8 mA idle current**.
  "0" = ~5 mA.

Receivers with sensitive optocouplers (6N138-style, high CTR) can partially turn on at that idle current, so
the UART on the receiving side sees corrupted bytes: activity is detected, but messages are not decoded.

(The Ksoloti Core presumably has a MIDI OUT circuit designed for 3.3 V push-pull, where the current setting
is correct. On the original Axoloti Core the 5 V pull-up on pin 4 makes it unsuitable.)

## Verification (A/B test on the same hardware)

| Patch | PG14 mode | Blofeld |
|---|---|---|
| Note generator + key thru | push-pull (Ksoloti default) | MIDI activity visible, **silent** |
| Same + `palSetPadMode(GPIOG, 14, PAL_MODE_ALTERNATE(8) \| PAL_STM32_OTYPE_OPENDRAIN)` in `init` | open drain | **plays** test notes and keyboard notes |

## Workaround (patch level)

An object that switches the pin to open drain at patch start and restores the Ksoloti setting on stop:

```xml
<code.init><![CDATA[
palSetPadMode(GPIOG, 14, PAL_MODE_ALTERNATE(8) | PAL_STM32_OTYPE_OPENDRAIN);
]]></code.init>
<code.dispose><![CDATA[
palSetPadMode(GPIOG, 14, PAL_MODE_ALTERNATE(8) | PAL_STM32_PUDR_PULLUP | PAL_STM32_OTYPE_PUSHPULL);
]]></code.dispose>
```

## Suggested fix (firmware)

Make the TX pin mode board-dependent in `serial_midi_init()`:

```c
#if defined(BOARD_AXOLOTI_CORE)
    /* Axoloti Core: MIDI OUT pin 4 is pulled to +5 V, use open drain (as in Axoloti 1.0.12) */
    palSetPadMode(GPIOG, 14, PAL_MODE_ALTERNATE(8) | PAL_STM32_OTYPE_OPENDRAIN); /* TX */
#else
    palSetPadMode(GPIOG, 14, PAL_MODE_ALTERNATE(8) | PAL_STM32_PUDR_PULLUP | PAL_STM32_OTYPE_PUSHPULL); /* TX */
#endif
```

The original Axoloti firmware used open drain on this pin with the same hardware. (Open drain with the
jack's 5 V pull-up relies on PG14 being 5 V tolerant; I have not checked the STM32F427 datasheet for this pin,
but it is the configuration Axoloti shipped with.)

## References

- Axoloti Core schematic v1.2, page 7 (MIDI): https://ksoloti.github.io/docs/axoloti/axoloti-core-sch-v12.pdf
- Axoloti 1.0.12 `firmware/serial_midi.c`: https://github.com/axoloti/axoloti/blob/1.0.12/firmware/serial_midi.c
- Ksoloti 1.1.0 `firmware/serial_midi.c`, `serial_midi_init()`
