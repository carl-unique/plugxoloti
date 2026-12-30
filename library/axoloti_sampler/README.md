# Axoloti MPK Sampler

Turning an **Axoloti Core** (with Ksoloti firmware) and an **Akai MPK mini** into a standalone sampler
with patches on the SD card, a sequencer, a headphone metronome and an OLED display.

| Document | Content |
|---|---|
| **README.md** (this file) | Setup, wiring, files, test patches, how to work with the project |
| [`protocol.md`](protocol.md) | All findings in detail: board, schematic, codec ADAU1961 + registers/mixers, MIDI map of the MPK, OLED, Ksoloti internals, with sources and verification status |
| [`SAMPLER_PLAN.md`](SAMPLER_PLAN.md) | Plan and concept of the sampler (control, SD layout, sequencer, phases) |

---

## Status

| Part | Status |
|---|---|
| Ksoloti 1.1.0 + firmware 1.1.0.0 on the Axoloti Core | ✅ running |
| MPK mini (USB host) fully measured: keys, pads (note/CC/PC), knobs, sustain | ✅ |
| OLED GM009605 (SSD1306, I2C) on PB8/PB9 | ✅ works |
| Stereo outputs (Line Out + headphones) | ✅ |
| Cue mode: metronome only on the headphones, Line Out clean | ✅ in the test patches; **off in sampoloti** (`smp/ctrl` keeps `cuemode` low: metronome on all outputs) |
| Switching stereo ↔ cue mode live (`smp/out`) | ✅ no crackle |
| Line In (stereo) through `smp/out` | ✅ |
| Keys → DIN MIDI Out (`smp/key thru`) | ✅ with `smp/din opendrain` (Ksoloti fix, see below) |
| MPK Arp / Tap Tempo buttons | ❓ not measured |
| Sampler v1 (`12_sampler`): record, play, voice pool, key thru | ✅ |
| Sampler v3 (`15_sampler` = `sampoloti`): programs, 16 slots, grooves (record / edit / play) | ⏳ hardware test pending |
| Groove recorder / editor (pad 6) + groove player (pad 5), `smp/groove`: 16 grooves per groove bank, synced start per groove | ⏳ engine tested with injected MIDI (v1.0.25), screens + playing by hand not checked |
| SD card: save/load, patches, undo (`smp/storage`) | ⏳ built, hardware test pending |
| USB computer keyboard on the host port (HID) | 📋 extra, firmware supports it (`hid_keys[6]`) |

---

## Hardware

### Connector edge of the Axoloti Core (left to right)

```
[Line In] [Line Out] [Headphones] [USB] [SD] [USB Host] [LEDs] [S2] [S1] [MIDI In] [MIDI Out]
 source    mixer/amp  monitoring   PC   card  MPK mini   status  free  boot          synth
```

- **Headphones:** the jack is wired "capless" (sleeve = codec virtual ground at 1.65 V, **not** GND).
  Only plug headphones in; do not use it as a second line out into grounded equipment.
- **S1** sits on BOOT0 (firmware flashing); use **S2** for the sampler.

### OLED (GM009605, 0.96″ 128×64, SSD1306) ✅

| OLED | Axoloti header |
|---|---|
| GND | GND (or G) |
| VCC | **VDD** (3.3 V), not VDDA, not 5V |
| SCL | **PB8** |
| SDA | **PB9** |

In the patch: `gpio/i2c/config` (once) + **`smp/oled gfx`** (own driver) with **SSD1306 / 0x3C**.

The module is **two-color**: rows 0–15 yellow (status bar), rows 16–63 blue (content), with a small gap in between.

### Header supply pins

| Pin | Use for |
|---|---|
| **VDD** (3.3 V) | Digital parts: OLED, buttons, LEDs, encoders |
| **VDDA** (3.3 V, filtered) | Analog parts: pots, joystick, faders on the ADC inputs |
| **+5V** | Do not put this on GPIOs! All GPIOs/ADC inputs are **3.3 V max**. |
| **GND / G** | Ground (both are the same) |

Planned for later (postponed, needs soldering): **joystick** (KY-023): GND, +5V pin → **VDDA**, VRx → PA0,
VRy → PA1, SW → PB6 (`gpio/in/digital`, pullup).

### Akai MPK mini (1st gen), quick reference

| Control | MIDI |
|---|---|
| Keys | ch 1, notes (lowest key 48, Octave ±4 → 0–120), note-off always v127 |
| Pads bank A / B (note mode) | ch 10: A = 37 36 42 35 40 38 46 44, B = 47 45 43 41 49 55 51 48 |
| Pads CC mode | ch 10: A = CC 20–27, B = CC 28–31, 35–38 (press = velocity, release = 0) |
| Pads PROG CHANGE | ch 10: A = PC 0–7, B = PC 8–15 |
| Knobs K1–K8 | ch 1, CC 13–20 (absolute pots) |
| Sustain pedal | ch 1, CC 64 (127 / 0) |

Details and caveats (PROGRAM button = MPK-internal preset!): [`protocol.md` §5](protocol.md).

---

## Software setup

```sh
./setup-ksoloti.sh            # install/update Ksoloti (+ udev rules) → ~/.local/opt/ksoloti
./setup-ksoloti.sh --help     # options (--stable, --tag, --udev-only …)
```

Read the firmware version without the GUI (Ksoloti must be closed, needs `pyusb`):

```sh
python3 axoprobe.py
```

### Live upload and control from the command line (`tools/axo.py`)

Like "Live" in the GUI, but from the shell. **Never touches the internal flash**; with `--sd` it also writes the SD
startup patch (stops the patch first: the firmware stages SD writes in the patch memory, then uploads it again).
Ksoloti must be **fully quit** (it holds the USB device; for `compile` the background instance on
port 55576 must also be gone). Runs through `uv`, which provides `pyusb`.

```sh
tools/axo.py live patches/15_sampler.axp           # compile if .axp is newer than the build, upload, start
tools/axo.py live patches/15_sampler.axp --no-compile
tools/axo.py live patches/sampoloti.axp --sd         # + write it as SD startup patch (/start.bin, /start.bin_sram3)
tools/axo.py compile patches/15_sampler.axp        # Ksoloti -runTest (~20 s, briefly runs the patch, then stops it)
tools/axo.py params patches/15_sampler.axp         # parameter names, types, defaults
tools/axo.py set patches/15_sampler.axp seq_clickvol 48   # frac: UI units (64 = 1.0), bool: 0/1, --raw for int32
tools/axo.py midi 0x90 60 100                       # inject MIDI (arrives as MIDI_DEVICE_INTERNAL, see below)
tools/axo.py status                                 # running? DSP load, overload flag, firmware log
tools/axo.py ls SAMPLER                             # SD card listing (size, date, path)
tools/axo.py log 30                                 # print firmware log messages for 30 s (e.g. after live)
tools/axo.py stop
tools/axo.py version
```

- Parameter names are `<object>_<param>` (from the generated code; only params on the top-level patch).
- Param changes and MIDI have no acknowledgement from the Core: no error ≠ proof it arrived.
- **Injected MIDI reaches `smp/ctrl`** (it accepts `MIDI_DEVICE_USB_HOST` and `MIDI_DEVICE_INTERNAL`), so pads, knobs
  and program changes can be tested from the shell — it acts on the real samples on the SD card, so no record /
  delete / save combos. **`smp/key thru` ignores it** (USB host only): injected keys do not reach DIN MIDI Out.

---

## Files

```
README.md               this file
user.md                 user guide: programs, controls, screens, recipes
protocol.md             findings / reference
SAMPLER_PLAN.md         sampler plan
setup-ksoloti.sh        Ksoloti installer
axoprobe.py             firmware version over USB
tools/axo.py            live upload / stop / set params / inject MIDI over USB (RAM only)
lib/objects/smp/        our own Ksoloti objects (.axo)
patches/                test patches (.axp), generated by tools/build_patch.py; sampoloti.axp = the sampler
tools/build_patch.py    builds the patches, checks the object code
tools/make_font.py      converts the X11 5x7 font into smp_font5x7.h
```

### Objects (`lib/objects/smp/`)

| Object | Function | Hardware |
|---|---|---|
| `mpk monitor` | Logs all incoming MIDI messages to the Ksoloti log (buffered, rate-limited, "squash" for knobs) | ✅ |
| `key thru` | MPK keys (USB host, ch 1, **notes only**) → DIN MIDI Out; `block` input for the sequencer | ⏳ |
| `oled midi demo` | 8 text lines for the OLED: title, uptime, last MIDI messages | ✅ |
| `metronome` | Click 4/4 (beat 1 higher), BPM, pitch, volume, beat pulse | ✅ |
| `pingpong` | Stereo test: beep alternating left (low) / right (high) | ✅ |
| **`out`** | **Main output with switchable cue mode** (`cuemode` input), click-free switching | ✅ |
| `out main` + `out cue` | Fixed cue mode as two objects (main → Line Out + headphones, cue → headphones left) | ✅ (via the same routing) |
| `oled tiar stack512` | Copy of `tiar/HW/OLED128x64bigNoScope` with a 512 byte stack instead of 192 (fixes the disconnect on stop) | ✅ |
| **`oled gfx`** | **Own OLED graphics driver**: drawing in the display thread (not the audio thread), 10 fps, only changed bytes are sent | ✅ |
| `oled demo screens` | 6 animated demo screens (title, pong, sequencer, waveform, recording, browser) | ⏳ |
| **`storage`** | **Sample library + performances**: every recording = a new take (max 5 per sample), pads + pattern saved 3 s after a change, `last.txt`, performance load / save as, older take / bring back; all SD access in a background thread | ⏳ |
| **`sd check`** | SD card check at start (background thread): FAT type + free space, creates `/SAMPLER`; unreadable card → **hold S2 3 s = format** | ✅ (format path untested) |
| **`ctrl`** | **MPK controller logic**, the only object that knows the MPK: programs × note/CC × bank × pads → sampler/seq | ⏳ |
| **`sampler`** | **16 slots, shared 7.5 MB pool (SDRAM), mono/stereo, any length**, 48-voice pool with load guard, record (hold / tap auto trim) / play via API | ✅ v1 tested, ⏳ pool + stereo |
| **`seq`** | **Tempo + metronome** (tap tempo, pickup knob, click generator, sample metronome). The step sequencer that lived here was replaced by `groove` in v1.0.29; the object kept its name | ✅ |
| **`groove`** | **Grooves**: 16 loops of pad hits (2–16 beats of 1/4, 1/8, 1/16; grids 8ths … 32nd triplets; 1–16 bars = 512 steps), 128 kB in SDRAM, clock = 24 ticks per quarter; recorder with count-in, quantize, overdub; step editor with pitch / pan / slice per hit (stored sparsely, 64 kB); player: several grooves on one clock, start point per groove | ⏳ |
| **`sampler screen`** | OLED per program: 16-slot overview, REC level meter, groove editor / recorder / player screens, waveform after recording | ⏳ |
| **`din opendrain`** | **Required for DIN MIDI Out** on an Axoloti Core with Ksoloti (pin → open drain) | ✅ |
| `cue split` | Codec routing only (with `audio/out stereo`: left = main, right = cue) | ✅ |

For new patches use **`smp/out`**. Never combine the output objects with each other or with `audio/out stereo`.

### Test patches (`patches/`)

| Patch | Tests | Expected |
|---|---|---|
| `00_mpk_monitor` | What the MPK sends | Lines like `USBH p1 ch10 NoteOn n 36 v 87` in the log |
| `01_key_thru` | Keys → synth on MIDI Out | Synth plays; knobs/sustain/pads do **not** reach the synth; `block` mutes |
| `02_oled_test` | OLED | Title, running counter, last MIDI messages |
| `03_cue_test` | `cue split` | Line In on Line Out without the click, click on the left headphone ear |
| `04_main_cue_test` | `out main` + `out cue` | as 03 |
| `05_line_out_test` | Cue mode with two metronomes | Line Out: low beep only. Headphones: low + high (left) |
| `06_stereo_pingpong` | Stereo outputs | Low left, high right, on Line Out and headphones |
| `07_pingpong_cue` | Ping-pong in cue mode | Line Out mono beeps, click only on the left headphone ear |
| `08_out_switch` | `smp/out` with a `cuemode` toggle | OFF = stereo, ON = cue mode; switching without crackle |
| `09_input_check` | **Line In** + ping-pong + click through `smp/out` | OFF: input + ping-pong in stereo, no click. ON: everything mono on Line Out, click only on the left headphone ear |
| `10_oled_stack_test` | OLED with a 512 byte stack | Stopping/loading several times without a USB disconnect ✅ |
| `11_oled_gfx_demo` | Own graphics driver + demo screens | Screens change every 5 s, animations run smoothly, audio unaffected |
| `12_sampler` | Sampler **v1** (frozen, old controls: bank A play / bank B record) | – |
| **`15_sampler`** | **Sampler v3**: programs, 16 slots, groovebox, OLED, key thru | see "Controls" below |
| **`sampoloti`** | **the sampler under its own name** (same definition as `15_sampler`, generated by `build_patch.py`) | see "Controls" below |

Open in Ksoloti → **Live**. The objects are **embedded** in the patches, so no library setup is needed.

---

## Controls (sampler v3, `15_sampler`)

**padN-M = PROG CHANGE + pad N, page M**; PROG CHANGE + the same pad again = the next page of that program.
The MPK's own buttons select what a pad does: PROG CHANGE + pad = program (PAD BANK B = programs 9–16),
CC on/off = note or CC pads, sustain = **SHIFT**. **A program change always stops everything that runs** (groove
recorder, editor playback, groove player). **SHIFT + K8 = master volume in every program** (saved).
**S2 on the Axoloti = panic**: stops all transports, cuts every voice, sends all-notes-off to DIN. **Players** change only *live* values (gone after a reload);
**editors** save to the SD card.

| Page | Program | Pads | Knobs | Saved? |
|---|---|---|---|---|
| **pad1-1** | **PLAY** (sample player) | note/CC pads play + mark pads 1–16 · SHIFT + pad = reset that pad | K8 mark · K6 volume · K7 pan · K5 pitch ±12 · K3/K4 cut start/end · K1 sample metronome | **live only** |
| **pad2-1 / pad2-2** | **SAMPLER / ENVELOPE** (record/edit) | note pads play/mark · CC pads **record** (hold = raw, tap = auto trim) · SHIFT + note pad = remove sample from pad · SHIFT + CC pad = older take (empty pad: bring back) · tap sustain = mono/stereo | K8 mark · K6/K7/K5 volume/pan/pitch · K3/K4 cut start/end · SHIFT + K5/K6/K7 = envelope attack/hold/decay · **pad2-2 ENVELOPE** (curve; K5/K6/K7 without SHIFT) · **SHIFT + K2 = browse the library, release SHIFT = assign** · K1 = sample metronome (own tempo, saved with the performance; left = off) | yes |
| **pad3-1** | **SAMPLE BANK** | note pad = load sample bank 1–16 · CC pad = save as | – | – |
| **pad3-2** | **GROOVE BANK** | note pad = load groove bank 1–16 (its 16 grooves; the tempo stays) · CC pad = save as | – | – |
| **pad4-1 / pad4-2** | **PERFORMANCE / SETUP** | note pad = load performance 1–16 (= the sample bank + groove bank it points to) · CC pad = save as (the pointer only) · **pad4-2 SETUP**: note pad = this performance's sample bank, CC pad = its groove bank (loaded + remembered) | K1 on the setup page = the performance's tempo | yes |
| **pad5-1** | **GROOVES** (player) | note/CC pad = groove 1–16 on/off (several at once, one clock; first starts at once, the others at their start point) · SHIFT + pad = stop that groove now | K1 tempo (live) · K8 mark a groove · K5 start of the marked groove: next beat / every 1, 2, 4, 8, 16 bars / one round (default) | on/off + tempo live only; start point saved with the groove |
| **pad6-1** | **GROOVE REC** | CC A: 1 record start/stop (1 bar count-in, metronome on) · 2 listen (play/stop) · 5 clear groove · 8 tap · note pads play + record (quantized to the groove's grid, overdub) · SHIFT held + note pad = play without recording · white key C3–C4 held 3 s = remove that pad's hits (pads 1–8, bank B 9–16) · keys are not sent to the synth | K1 tempo · K2 beats per bar 2–16 · K3 grid · K6 beat unit 1/4, 1/8, 1/16 · K4 length 1–16 bars · K5 groove start · K8 groove 1–16 | yes |
| **pad6-2** | **GROOVE EDIT** | step editor for the same groove, same picture (16 pad rows, dotted beat lines, box = cursor step): note pad = its hit at the cursor on/off · SHIFT + note pad = remove that pad's hits · CC A: 1 listen · 2 metronome · 5 clear pad · 6 copy bar · 8 tap · keys: black = page, white = step, D4/E4/F4 copy bar / clear pad in bar / clear pad | K1 tempo · K2 cursor bar · selected hit: K3/K4 slice start/end, K5 pitch, K6 volume, K7 pan · SHIFT + K4 length · K8 groove | yes |
| **B8** | **SETTINGS** | pad 8/4 = up/down · pad 5/1 = +/− | K8 = value | yes (`/SAMPLER/config.txt`) |

**Players (pad1-1, pad5-1): hold sustain 3 s** (no pad) → bar "resetting performance" → all live values back to the stored
ones (pads and tempo). Releasing earlier cancels.

**GROOVE EDIT keys** (octave on 0): K2 = bar, black keys C#3 … F#4 = page in the bar, white keys C3 … C4 = step in
the page (a page = 2 beats: 8 16ths / 6 triplets). Keys don't go to the synth in GROOVE EDIT.

**SETTINGS:** record threshold (dB, default −42) · Line In monitor level (default 50 %) ·
metronome volume · MIDI thru (keys → Blofeld) on/off · **recording default** mono (default) / stereo (a sustain tap
in SAMPLER still switches it for the session) · **output** stereo (default) / mono · **master volume** (same as SHIFT + K8) · **count-in** before a groove recording: 1 / 2 / 4 bars. The metronome plays on Line Out and
headphones (no cue mode).


**Recording (A2):** CC pad **hold** (≥ 0.25 s) = record Line In from press to release, raw. **Tap** (< 0.25 s) = auto
trim: waits for sound (`TAP n` + "wait"), cuts the silence before it (5 ms pre-roll), stops after 0.5 s of quiet, on
another tap or when memory is full; waiting uses no memory; tail cut 30 ms after the last loud sample (start level =
SETTINGS threshold, end level 16 dB lower). Tap sustain = **mono / stereo** (`REC mono` / `REC stereo`) for this session;
the default comes from SETTINGS. The output stays stereo (unless SETTINGS output = mono). The MPK's CC button sends no MIDI, so the patch knows "record mode" only after a CC pad or
a sustain tap.

**Display (PLAY/SAMPLER):** each pad box shows the length bar (full at ≥ 4 s) and **1 dot = mono, 2 dots = stereo**
(nothing = empty); the marked pad has a double frame. Second line: marked pad's sample (+ take `2/5`) or messages
(`sample1 take 0 (1/2)`); in SAMPLER also a **memory bar** + **seconds left** for the current record mode (`FULL`).
Turning K5/K6/K7 shows an overlay: bar = value, arrow = knob position (`turn up >` until picked up; disappears 2 s
after the last move). Volume: first 80 % of the knob = 0–100 %, last 20 % = boost up to 200 %. Pan: mono = balance,
stereo = the whole image moves. SHIFT + K2 shows the library list (`*` = current).

**Sample library + performances (SD card):**

```
/SAMPLER/SAMPLES/<name>/take_0.wav, take_1.wav, …   takes of one sample (max 5; a new take deletes the oldest)
/SAMPLER/SAMPLES/<name>/take_N.conf                  settings of that take (cut start/end, envelope); every take has its own
/SAMPLER/SAMPLES/<name>/sample.txt                   active take + latest take number
/SAMPLER/BANKS/S01 … S16/pads.txt                    sample bank: pad -> sample name, volume, pan, pitch (cut + envelope live in take_N.conf)
/SAMPLER/GROOVES/G01 … G16/groove01 … 16.txt         groove bank: its grooves, CSV: line 1 = beats,grid,bars,start,unit; then step,pad,velocity[,pitch,pan,slice start,slice end] per hit
/SAMPLER/PERFORMANCES/P01 … P16/perf.txt             performance = pointer: sample bank + groove bank, + the tempo (one tempo per performance, stored only here)
/SAMPLER/config.txt                                  SETTINGS
/SAMPLER/last.txt                                    performance, sample bank, groove bank loaded at power-on
```

- Sample bank, groove bank and performance are three separate things (pad3-1 / pad3-2 / pad4-1); a performance only points to one
  bank of each, nothing is copied.
- Recording on a pad = new take of its sample; on an empty pad a new sample `sampleN` is created.
- Editor changes are saved 3 s after the last change where they belong (pads to the sample bank in use, grooves to
  the groove bank in use, the tempo to the current performance, cut and envelope to the take). "Save as" writes another slot; samples are shared, never copied.
  Sample folders can be renamed on the PC — change the name in the `pads.txt` of the sample banks too.
- WAVs from the PC: mono or stereo, 16 or 24 bit, ideally 48 kHz, any length that fits in memory.

**Loading:** 16-bit WAVs are read straight from the card into the sample pool (no copy); loading a performance keeps
pads whose sample + take are already in memory (only pads.txt / pattern / grooves are read again).

**Memory:** shared pool of 7.5 MB (≈ 82 s mono / 41 s stereo in total, no per-slot limit), all 16-bit PCM
(the compression option was removed: samples should be prepared/trimmed beforehand; K3/K4 cut them non-destructively).

**Polyphony: 48 voices with a load guard.** Measured: 16-bit mono ≈ 0.95 % DSP per voice (48 voices = 58 %),
pitched voices +50 %. Voices share a 65 % budget: a hit that would exceed it (or finds all 48
busy) steals the oldest voice.

**SD card (button S2 on the Axoloti, which is otherwise the panic button):** after the start the display shows the SD status for 3 s. Only if a card
is present but **not readable** (exFAT / unformatted): **hold S2 for 3 s = format** (countdown bar, release =
cancel, **erases everything**), short press = ignore. Readable cards are never offered for formatting.

---

## Working with `tools/build_patch.py`

```sh
python3 tools/build_patch.py            # (re)generate the patches from PATCHES in the script
python3 tools/build_patch.py --check    # + syntax-check the object code with arm-none-eabi-g++ (Ksoloti toolchain)
python3 tools/build_patch.py --force    # overwrite even patches that were changed in Ksoloti
```

- Patches are defined in the `PATCHES` dict in the script; the objects come from `lib/objects/`.
- **Protection:** a patch that was changed/saved in Ksoloti is **not** overwritten (`SKIP …`); hashes live in
  `patches/.generated.json`. Save your own experiments under new names.
- `--check` only checks the C syntax against stubs. The real compile happens in Ksoloti on "Live".

---

**Version (`sampoloti vX.Y.Z` on the start screen):** stored in `VERSION`, compiled into the patch (`@VERSION@` in the
object code is replaced when the patch is generated). The patch number goes up automatically whenever the generated
`sampoloti.axp` changes; bigger features: `python3 tools/build_patch.py --minor` (or `--major`).

**Startup patch on the SD card instead of flash:** at power-on the firmware first loads `/start.bin` (+ `/start.bin_sram3`)
from the SD card; only without it the patch in internal flash. Holding S2 during power-on skips both. Ksoloti writes both
files with its "upload to SD card as start-up" function; to go back to the flash patch delete them on the PC.

## Next feature: external editor (idea, not started, design still open)

Noted 2026-11-15 after a design discussion; nothing of this is built. The device stays a player / groovebox; an
editor in the browser and other MIDI gear talk to it over MIDI. Mappings and extra controls run in the browser,
not on the device.

**Layer 1 - standard MIDI in ("play and control")**, usable by any sequencer, a DAW or the browser's own groovebox.
Today only the MPK on the host port is heard; MIDI from the computer (USB device port) and DIN In is ignored.
- Note on, channel 10, notes 36-51 = pads 1-16 (velocity = volume); other channels = play pad N melodically
  (channel = pad, note = pitch around C3).
- Pitch bend / CC 7 / CC 10 per pad channel = live pitch bend / volume / pan; a few CCs for cut, envelope, master.
  Live values only, nothing is saved.
- MIDI clock + start / stop: the groove player follows an external tempo (device clock = 24 ticks per quarter note = MIDI
  clock).
- Needs: a MIDI input object for USB device + DIN; voices that follow the pad's pitch while they sound, with
  fractions of a semitone (today the pitch is fixed at the start of a voice, whole semitones); smoothing on the
  device. To check: do clock messages reach the patch?

**Layer 2 - SysEx ("edit")**, only for the editor: read / write grooves, pad settings, take settings, banks, sample
names; the device reports changes made on the MPK and the playhead position. The device keeps saving by itself
(3 s after a change); the editor never writes the card.
- Firmware facts (checked): a patch can send SysEx to the USB MIDI port (`MidiSendSysEx`, up to 255 bytes); incoming
  USB MIDI packets, SysEx included, are passed to the patch 3 bytes at a time (`pconnection.c`), so the patch has
  to reassemble them - untested, first step = an echo test. The Ksoloti USB protocol can read memory while a patch
  runs, but a memory write stops the patch, so it is no option for live editing.
- On the device: a separate object that calls the same functions as `smp/ctrl` (estimate 4-6 kB of code).

**Editor (web page, WebMIDI)**: groove editor (whole groove as a grid, live playhead, edits sound on the next
pass), pad mixer (volume / pan / pitch, envelope curve, cut on a waveform overview), banks + library, touch
controls (faders, XY pads) with a Blockly-like mapping (source -> shaping -> target, e.g. XY pad -> pitch bend),
later automation along a groove, and possibly its own groovebox that only sends notes.

Open: plain local web page or installable app; whether the editor should also edit the card's files without the
device; which parameters automation should cover.

---

## Rules learned the hard way

0. **DIN MIDI Out on an Axoloti Core with Ksoloti firmware needs `smp/din opendrain` in the patch.**
   Ksoloti drives the MIDI TX pin push-pull at 3.3 V; the Axoloti Core's MIDI Out has pin 4 on +5 V, so a
   small idle current flows and sensitive synths (Waldorf Blofeld) ignore the data. The original Axoloti
   firmware uses open drain. Details: protocol.md §2.4a.

1. **No `_` and no spaces in param/attribute/inlet names.** Ksoloti turns `_` into `__` in the C code
   (`in_ch` → `attr_in__ch`) → *"was not declared in this scope"*.
2. **Never call `ADAU1961_WriteRegister` in `krate`/`srate`**: ~3 ms sleep per register (dropout), and on an
   I2C error it hangs forever. Only in `init`/`dispose` or from a separate thread (see `smp/out`).
3. **Codec routing changes persist after the patch stops** unless `dispose` restores them. All our output
   objects restore the firmware defaults.
4. **The codec has only 2 DAC channels.** Two independent stereo mixes (Line Out ≠ headphones) are
   impossible. Stereo **or** cue mode, switchable with `smp/out`.
5. **`table/save` (factory) causes dropouts** (`codec_clearbuffer`); use `ksoloti/table/saveload noclick` or
   chunked writes instead.
6. **The factory `midi/in/monitor` can cause disconnects** (log buffer only 256 bytes); use `smp/mpk monitor`.
7. **Thread stacks too small → USB disconnect on stop.** The `tiar` OLED object only gives its display
   thread 192 bytes of stack. With 512 bytes (`smp/oled tiar stack512`) the disconnects disappeared.
   Our own threads get ≥ 512 bytes.
8. **Patch code+data in SRAM1 is limited to 44 kB** (`region SRAM1 overflowed`). Thread code (SD worker,
   OLED drawing) goes to SRAM3 (64 kB, uploaded and flashed with the patch) with
   `__attribute__((section(".sram3.text.<fn>"), noinline))`, **one section name per function**, otherwise GCC
   reports "section type conflict". Keep audio-thread code in SRAM1.
9. **Prefix `#define`s in objects** (`REC_TAIL`, not `TAIL`): firmware headers already define short names
   such as `TAIL`.
10. **No initialized non-const static data in objects** (`static const char *names[] = {...}`): it lands in `.data`, which the patch
   linker script marks NOLOAD, so it is never uploaded and reads as garbage. Use `static const char *const names[]`
   (goes to `.rodata`). Check: `.data.*` entries in the `.map` file.
11. **The Ksoloti GUI compiles its own in-memory copy of a patch.** "Live" in the GUI uploads that copy, even if
   `build_patch.py` has rewritten the file since. Close and reopen the patch in the GUI after a rebuild.

12. **Keep drawing helpers and cold code out of line.** With `-O3` a small member function is inlined at every call
   site: `text()` inlined 63 times cost over 20 kB. The `oled gfx` helpers and all screen/storage/controller functions
   are `noinline, noclone` in SRAM3 (`noclone`: a compiler-made clone in the same named section gives "section type
   conflict"). Budget of v1.0.37 (from the `.map`): SRAM1 33.7 of 44 kB, SRAM3 46.6 of 64 kB, CCM 25.9 of 51.2 kB,
   SDRAM 7.69 of 8 MB (7.5 MB sample pool + 128 kB grooves + 64 kB step parameters).
13. **Knob pickup is tracked per physical knob.** `smp/ctrl` keeps the last position of K1–K8 (`kpos[]`) across all
   programs and passes it to every pickup; each knob function has its own pickup, reset on a program change. A knob
   left somewhere by another program or function therefore never changes a value until it is turned through it.

---

## Sources

- [Axoloti Core schematic v1.2](https://ksoloti.github.io/docs/axoloti/axoloti-core-sch-v12.pdf)
- [ADAU1961 datasheet (Rev. A, mirror)](https://datasheet.chipsmall.com/ADAU1961WBCPZ/540571.pdf)
- Linux kernel `sound/soc/codecs/adau1761.c` (mixer register bits)
- Ksoloti 1.1.0 firmware and object library (`~/.local/opt/ksoloti/current`, `~/ksoloti/1.1.0`)
