# Axoloti + MPK mini sampler: plan (draft for discussion)

Hardware: Axoloti Core (Ksoloti firmware 1.1.0.0), Akai MPK mini on the Axoloti **USB host** port,
audio in → line in, MIDI keys → **DIN MIDI OUT**.

Status: **historical planning document.** What was built differs in places (SD layout is now
`/SAMPLER/SAMPLES` + `/SAMPLER/PERFORMANCES`, 16 pads, shared sample pool, 48 voices): the current state is in
`README.md` and `user.md`. Items marked **[?]** were open questions at the time.

---

## 1. What the MPK mini actually sends (answers to your questions)

> These are the factory defaults. Every MPK mini preset can be changed with Akai's editor software,
> so **Phase 0 checks them** with a MIDI monitor instead of trusting this table.
> **Model: first-generation MPK mini (mk1)**: no joystick, no display, 8 absolute knobs, sustain jack.
> On the mk1, NOTE REPEAT / FULL LEVEL may be missing or labeled differently; Phase 0 shows what is there.

| Control | What it sends (default) | Notes |
|---|---|---|
| 25 keys | **measured:** note on/off, **channel 1**, velocity; note-off always v127; Octave −/+ covers notes 0–120 | OCTAVE −/+ and ARP change what the keys send. That happens inside the MPK, so the Axoloti never sees those buttons. |
| 8 pads, bank A | **measured** ch 10, see table below | Velocity sensitive |
| 8 pads, bank B | **measured** ch 10, see table below | PAD BANK button |
| **CC** button | Pads now send **CC messages** instead of notes | Value is sent on press (and on release for momentary pads). |
| **PROG CHANGE** button | Pads now send **Program Change 0–7** (or 8–15 in bank B) | |
| FULL LEVEL | Pads always velocity 127 | Internal only, sends nothing |
| NOTE REPEAT / TAP TEMPO | Re-triggers held pads at the tempo | Internal only. Repeats arrive as normal pad notes. |
| 8 knobs | **measured:** K1–K8 = **CC 13–20**, ch 1, values 0–127 | Absolute pots. K8 = CC 20 like CC-mode pad A1, but different channel (ch 1 vs ch 10) |
| Sustain jack | **measured:** CC64 on **channel 1**, 127 = pressed, 0 = released | Used as SHIFT (§2). Must **not** go to DIN (see §4, MIDI thru) |

### Measured pad mapping (Phase 0, factory preset, channel 10)

| Pad | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 |
|---|---|---|---|---|---|---|---|---|
| Bank A (play) | 37 | 36 | 42 | 35 | 40 | 38 | 46 | 44 |
| Bank B (record) | 47 | 45 | 43 | 41 | 49 | 55 | 51 | 48 |

Note-on with velocity, note-off always v127. No note appears in both banks.

| Pad, **CC mode** | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 |
|---|---|---|---|---|---|---|---|---|
| Bank A | CC 20 | 21 | 22 | 23 | 24 | 25 | 26 | 27 |
| Bank B | CC 28 | 29 | 30 | 31 | 35 | 36 | 37 | 38 |

Momentary: press = CC n with velocity (1–127), release = CC n value 0. Channel 10.

**PROG CHANGE mode:** bank A pads 1–8 = PC 0–7, bank B pads 1–8 = PC 8–15 (channel 10, only on press).

**Do pads share notes with the keys?** The note *numbers* can overlap: with the octave lowered, the keys
can play note 36 too. The *channel* is different though (keys ch 1, pads ch 10), so the Axoloti filters by
channel and the two never get mixed up. The only rule: **keep pads and keys on different channels** in
the MPK preset.

**Can a key switch into record mode?** Yes, but then that key never reaches DIN out. Better choices,
in order of preference:
1. Sustain pedal (CC64) = hold to record.
2. One of the Axoloti's own buttons (**S1/S2**, objects `gpio/in/button1/2`), next to its LEDs.
3. A **bank B pad** used as a function pad (see below).
4. Use a key only as a last resort, e.g. the top C while a "shift" is held.

Buttons like OCTAVE, ARP, TAP, FULL LEVEL and NOTE REPEAT send nothing over MIDI, so they **cannot**
be used as Axoloti buttons. CC, PROG CHANGE and PAD BANK *can*, indirectly: they change what the pads send.

---

## 2. Control concept: PROGRAMS × (note/CC) × (bank A/B) × 8 pads (decided 2026-11-06, v2)

> Replaces the earlier concepts ("bank A = play / bank B = record" in v1, and the "modes" idea). Uses the
> MPK's own buttons and their LEDs as the state display.

**Key idea:** every pad message already contains the MPK state, so the Axoloti needs no hidden mode state:

| MPK state | Pad sends (channel 10) |
|---|---|
| note mode, bank A / B | notes 37 36 42 35 40 38 46 44 / 47 45 43 41 49 55 51 48 |
| **CC** mode, bank A / B | CC 20–27 / CC 28–31, 35–38 (press = velocity, **release = 0**) |
| **PROG CHANGE**, bank A / B | PC 0–7 / 8–15 |

```
PROG CHANGE pad  → PROGRAM (16 possible)
inside a program:          bank A      bank B
            note mode      8 pads      8 pads
            CC mode        8 pads      8 pads      = 32 actions per program
```

| Program | Note mode (A / B) | CC mode (A / B) |
|---|---|---|
| **PC 0 (A1) SAMPLER** | play slots 1–8 / 9–16 | **hold = record** slots 1–8 / 9–16 (release = stop); CC LED = "record" |
| **PC 1 (A2) GROOVEBOX** | play tracks 1–16, select the track, live-record when armed | **A:** 1 play/stop, 2 metronome, 3 rec arm, 4 EDIT (keys = steps), 5 clear track, 6 copy page, 7 cue mode, 8 tap tempo · **B:** mute/unmute tracks 1–8 (SHIFT: 9–16) |
| **PC 2 (A3) PATCH** | load patch 1–16 (SD, phase 4) | save patch 1–16 |
| PC 3 (A4) SETUP / MIDI | later (split, channels, phase 9) | |
| PC 4 (A5) FX | later (phase 5) | effects while held |
| others | free | |

- **Sustain = SHIFT** (hold): SAMPLER: SHIFT + pad = delete slot; GROOVEBOX: SHIFT + pad = clear track,
  SHIFT + CC B pad = mute tracks 9–16. (Later: tap = slot bank 17–32.)
- **Keys** go to DIN MIDI Out, except in GROOVEBOX with EDIT on (then: black = page, white = step,
  D4/E4/F4 = copy page / clear page / clear track).
- **Knobs** in GROOVEBOX: K1 = tempo, K4 = length, with pickup (reset on every program change).
- **OLED yellow zone:** program name + state (play, metronome, rec arm, cue, last bank seen).
- **Only `smp/ctrl` knows the MPK**; `smp/sampler` and `smp/seq` are controlled through their APIs.
- Slots: **16, any length**, from a shared pool of 7.5 MB (≈ 82 s mono / 41 s stereo), mono or stereo per recording.

### Smart recording: detect start and end (planned with 4a)

Energy-based (loudness), not speech recognition; works for voice, drums, instruments:
1. **Envelope follower** on the input (fast attack, slower release) instead of single peaks.
2. **Noise floor tracking:** the background level is measured continuously, also before recording.
   Threshold = noise floor + ~12 dB (automatic; manual override possible).
3. **Start:** envelope crosses the threshold → recording starts **including ~50 ms pre-roll** from a ring
   buffer, so soft onsets are not cut off.
4. **End:** envelope below the threshold for ~0.5 s → stop; then **trailing silence is trimmed** (short tail
   + fade). Leading silence is trimmed the same way.
5. **Two ways in RECORD mode:** **hold** pad = manual start/end (plus trimming); **tap** pad = **auto
   capture** (`ARMED`, starts on sound, stops after silence).
6. OLED: level meter with a **threshold marker** while armed.

Today in v1: only the `thresh` parameter (fixed level, start detection without pre-roll).

### Saving
- **Auto-save (decided):** on pad release in RECORD mode the recording is written to `SampleN.wav`
  right away; the previous version becomes `SampleN.bak` (1× undo via a function pad).

("Patch" here means a *sample set* on the SD card, not an Axoloti `.axp` patch. The Axoloti runs one
sampler program, and that program loads different sample patches.)

### 2b. Sequencer (Phase 6)

Sequencer controls in the mode concept: **LIVE** mode = record pad hits into the running pattern,
**EDIT** mode = step entry; play/stop and metronome are function pads (§2). (In v1 / `12_sampler`:
bank B PC pads 5–8 = edit / metronome / play / rec arm.)

- **Tempo:** K1 = BPM 60–187 (1 BPM per knob step; the metronome makes the change audible), plus tap
  tempo by tapping a pad in edit mode.
- **Length:** K4 = **4 / 8 / 16 / 32 / 64 steps** (16th notes; 64 = 4 bars = maximum reachable on the keys).
- **Live recording (main method):** play, metronome, play the pads → hits are quantized to 16th notes.
  **[?]** Quantize grid selectable (1/8, 1/16, 1/16 triplets)?
- **Step entry (proposal: black keys = page, no octave switching):** select a pad's sound, octave stays on 0.
  ```
  Black keys:   C#  D#      F#  G#  A#     C#  D#      F#  G#  A#
  Page:         1   2       3   4   5      6   7       8   –   –
  White keys:   C  D  E  F  G  A  B  C   | D  E  F  G  A  B  C
  Step:         1  2  3  4  5  6  7  8   | 7 function keys
  ```
  - Page n = steps 8(n−1)+1 … 8n → pages 1–8 = 64 steps; 2 pages = 1 bar of 16ths.
  - White key = switch the step on the current page on/off (for the selected sound).
  - Upper 7 white keys = functions, e.g. copy page → next page, clear page, accent, …
  - Octave ≠ 0 is detected (notes outside the expected range) → LED2 warning.
  - Feedback: LED1 blinks the page number on page change.
  - (Previously considered: octave = bar with 16 chromatic keys / 8 white keys. Rejected, too confusing.)
- **Metronome on the headphones (cue):** `smp/cue split` changes the codec mixers. Sampler (mono) → DAC left,
  metronome → DAC right. Line Out L+R = sampler only, headphones = sampler + click on the **left ear**.
  Register bits checked against the Linux adau1761 driver. Test: `patches/03_cue_test.axp`.
  Consequence: Line Out is mono (stereo FX would also be mono there).
- **MIDI clock out to DIN**, so the external synth runs in sync. Start/stop are sent with it.
- Saved per patch in `pattern.txt`.

### MIDI out: channel, split and layers (later, after sampler + MIDI basics work)

For chained setups (several synths on one DIN chain, each listening on its own channel):
- **Out channel** for the passed-through keys (today: `smp/key thru` attribute `outch`, fixed at compile
  time → becomes a runtime setting).
- **Keyboard split:** a split point (note or octave); keys **below** → channel / zone A, keys **above** →
  channel / zone B. Per zone: channel, transpose (octave), optionally velocity curve.
- **Layer:** both zones on the same keys (one key plays two synths on different channels).
- Settings stored globally in `/SAMPLER/config.txt` and/or per patch in `profile.txt`; editable on the
  OLED (e.g. in a SETUP mode, knobs with pickup).
- Notes on the synth side: a synth in **omni** listens to every channel, so for a split it must be set to
  its own channel. A SysEx **device ID** (e.g. 00h) has nothing to do with note channels.

### Knobs = effects (later)
The knobs are **not** used to edit samples, because they are absolute pots (see §4). They are reserved for
global effects, for example chopper/stutter, filter, bitcrush, delay, reverb. Since they control global
settings and not per-sample values, the jumping problem goes away.

### Start/end trimming
Without knobs, start/end come from `profile.txt`, which you edit on the PC. Possible additions:
**auto-trim** of silence at the start/end of a recording (a threshold), and possibly a "nudge"
function later.

### CC mode = function layer (proposal)
- **CC mode, bank A (CC 20–27) = performance FX while held**, e.g. chopper/stutter, reverse, filter sweep,
  tape stop. The knobs set the FX parameters.
- **CC mode, bank B (CC 28–31, 35–38) = sample tools / fast mode toggles**, e.g. PLAY ↔ RECORD without
  PROG CHANGE, resample the output into a slot.
- **[?]** Final assignment once the FX exist.
---

## 3. Storage

- Memory: the Axoloti has **8 MB SDRAM**. At 48 kHz, 16-bit mono, one second takes ~96 KB.
  → about **8 slots × 8 s** (≈6 MB) fits, with room left for the rest of the patch. **[?]** Slot count
  and length: shorter and more slots, or longer and fewer? Stereo would halve the time.
### Slot count and memory (planned setting)

Today: fixed 8 slots × 8 s (≈ 6.1 MB of the 8 MB SDRAM). Planned, especially for a groovebox setup:

- **Shared sample pool instead of fixed slot sizes:** all samples share one pool (~6 MB ≈ 64 s mono at
  48 kHz). Each sample only occupies its real length; a short hi-hat no longer blocks 8 s. Recording writes
  to the free end of the pool (max length = free memory); deleting/overwriting compacts it. The OLED shows
  the free time ("MEM 41.2s free").
- **Slot count as a setting per patch: 8 / 16 / 32** (stored in `profile.txt`). With the pool the duration
  per slot is no longer fixed; only the total counts. (Simpler fallback: fixed sizes 8 × 8 s, 16 × 4 s,
  32 × 2 s.)
- **Recording with 16+ slots: solved by the modes** (§2): in RECORD mode every pad records into its slot,
  sustain tap switches the slot bank (17–32).
- The sequencer grows with it: tracks = slots (16 tracks → the EDIT page shows 8 tracks at a time, bank
  switch = tracks 9–16).

### SD layout (your design)

```
/SAMPLER/
  last.txt              number of the patch to load on boot, e.g. "3"
  Patch1/
    Sample1.wav         → pad 1
    Sample2.wav         → pad 2
    ...
    Sample8.wav         → pad 8
    pattern.txt         sequencer pattern (Phase 6)
    profile.txt         per-sample settings (start/end/...)
  Patch2/
    ...
```

- **File number = pad number.** A missing `SampleN.wav` means pad N is an empty slot.
- All names fit the old 8.3 limit (≤8 characters + extension), so FatFS has no long-filename problems.
- **Real .wav files** (RIFF, 16-bit PCM, 48 kHz). You can pull the SD card, edit or swap the samples on a
  PC, and build new patches there by dropping WAVs into a folder.
  - When loading: 16-bit mono 48 kHz is read directly. Stereo is mixed down to mono. **[?]** Other sample
    rates either play back at the wrong speed or get converted while loading (phase 5).
  - When saving: always 16-bit mono 48 kHz.

### profile.txt

Plain text so it can be read and edited on a PC. One line per sample. Positions are in **sample frames**
(integers, so no float parsing is needed on the Axoloti):

```
# pad start  end    pitch vol mode
1     0      23410  0     100 oneshot
2     1200   48000  -5    80  gate
3     0      96000  0     100 loop
```

- If a line is missing → defaults (whole sample, pitch 0, vol 100, oneshot).
- If `end` is beyond the file length → clamped. That way a profile still works after a WAV is replaced on the PC.
- More columns (fade-in, fade-out, filter, choke group) can be added later. Older files still load,
  because missing columns fall back to defaults.

### "Live" loading

- One patch is in RAM at a time. Selecting a patch reads all of its WAVs into SDRAM.
- That takes time. A full patch (≈6 MB) needs roughly **several seconds** at SD card speed. **[?]**
  Measure with the factory `wave/sdbenchmark` object.
  → Plan: load **one slot after another**, so each pad becomes playable as soon as its sample is in.
  The current patch goes silent pad by pad as the new one comes in, and LED2 blinks until everything is
  loaded.
- When a recording is saved, only that one WAV + `profile.txt` are rewritten.

### Writing without dropouts

The factory `table/save` clears the audio buffer and writes everything in one go, which causes a
click/dropout. Our objects write **in small chunks per k-rate cycle** (like `ksoloti/table/saveload noclick`
does), so audio keeps running during save/load.

---

## 4. Known pitfalls

- **Knob jumping (absolute pots) → PICKUP (soft takeover), implemented.** A knob only takes over once it is
  turned through the current value (or comes within ±2). It is reset whenever the knob gets a new job
  (e.g. entering EDIT mode, later: FX page change, patch load). The OLED shows the direction to turn
  (`K1^` / `K1v`). Reusable `struct Pickup` in `smp/seq` (`feed(knob, target)`, `reset()`); every future
  knob assignment (FX, per-sample settings) uses it.
- **No display.** Feedback comes from the Axoloti LED1/LED2 (rec = solid, busy saving = blink, selected
  slot = n blinks) and short audio "blips". The mk1 pad LEDs cannot be lit over MIDI.
- **SD writes are slow.** Saving happens in the background with a busy LED. Recording into an empty slot
  stays possible while saving.
- **MIDI thru.** `matroe/midi/thru ch` is **not enough**: it would also pass the sustain pedal (CC64,
  ch 1 = SHIFT) and probably the knobs to the synth. → custom `smp/key thru`: ch 1 **notes only**,
  CCs blocked (optionally a whitelist), notes blocked while the sequencer edit mode is active. **[?]** Should the knobs *also* go to DIN out, or only edit the sampler?
  It's easiest if the knobs control only the sampler, unless you want them to control your synth too.

---

## 5. Build approach

Custom objects, each with one job, so they can also be reused in other Axoloti patches:

| Object | Job |
|---|---|
| `smp/wav save` | Writes a table range (slot) to the SD card as a .wav, in chunks, with no dropout. Inlets: filename, trig. Outlet: busy, error. |
| `smp/wav load` | Reads a .wav into a table range. Parses the header, mixes stereo to mono. Outlets: length in frames, busy, error. |
| `smp/profile` | Reads/writes `profile.txt` and holds start/end/pitch/vol/mode for all 8 slots. Other objects read the values through it. |
| `smp/patch mgr` | Patch N selected → loads Sample1..8 + profile one after another. Save → writes the changed slot + profile. Remembers the last patch in `last.txt`. |
| `smp/voice` | Plays back one slot (start/end/pitch/mode/fades) from the shared table. Polyphonic: one voice per pad, or a few voices with voice stealing. |
| `smp/recorder` | Records line in into a slot and reports the length. |
| `smp/key thru` | USB host ch 1 notes → DIN. Blocks CC64/knobs, and blocks notes when told to (sequencer edit mode). |
| `smp/metronome` | Click (4/4, beat 1 higher), BPM, audio out + beat pulse. |
| `smp/cue split` | Codec routing: DAC R (cue) only on the left headphone channel, Line Out = DAC L only. |
| `smp/mpk ctrl` | Translates MPK MIDI (bank A notes = play, bank B notes = rec gate, PC = patch, knobs = FX) into events. This is the only object that knows the MPK, so swapping the controller later only means replacing this one. |

Plus the patch **`mpk_sampler.axp`**, which wires them up: MIDI thru (keys → DIN), audio in/out,
`table/alloc 16b sdram` (one big table, 8 regions), LEDs, buttons.

Order: `wav save` + `wav load` first (they can be tested on their own), then `voice`/`recorder`, then
`profile`/`patch mgr`, and `mpk ctrl` last.

I write the files here in `~/code/axoloti/`, and you open them in Ksoloti, then compile and upload. Once
stable, "Upload to SD as startup patch" makes the Axoloti start as a sampler with no computer attached.

---

## 6. Phases (status 2026-11-06)

| Phase | Goal | Status |
|---|---|---|
| **0** | MIDI monitor: what the MPK really sends | ✅ done, map in protocol.md §5 |
| **1** | Keys → DIN out, pads blocked (`smp/key thru`) | ⏳ built, **synth test pending** |
| – | Audio basics: stereo/cue mode, headphone metronome, `smp/out` | ✅ done |
| – | OLED: own low-CPU graphics driver, yellow/blue layout | ✅ done |
| **2+3** | 8 slots: bank A = play, hold bank B = record (`smp/sampler`) | ⏳ built (`12_sampler`), **hardware test pending** |
| **6a** | Sequencer core: play/stop, metronome, live rec + quantize, step entry (black = page, white = step), pickup knobs | ⏳ built (`12_sampler`), **hardware test pending** |
| **4** | **SD card**: WAV save/load in a background thread, `/SAMPLER/PatchN/`, pattern.txt, auto-save + `.bak` undo, PATCH program (load/save 1–16), `last.txt` auto-load, patch screen (`smp/storage`) | ⏳ built (`15_sampler`); profile.txt (start/end) comes with trimming |
| **7** | Standalone: sampler as startup patch in flash, boots without a computer | 📋 after phase 4 |
| **5** | FX on the knobs (with pickup): chopper/stutter, filter, bitcrush, delay, reverb; CC-mode pads = FX while held / sample tools | 📋 |
| **6b** | Sequencer extras: MIDI clock out to DIN, swing, per-step velocity edit, pattern chaining | 📋 |
| **4a** | **Control concept v2** (§2): programs (PC) × note/CC × bank A/B × 8 pads, `smp/ctrl`, 16 slots × 4 s, mutes, tap tempo | ⏳ built (`15_sampler`) |
| **4a+** | **Smart recording** (pre-roll, noise floor, auto start/end, tap = auto capture) | 📋 |
| **4b** | Shared sample pool + slot count 8 / 16 / 32 per patch (groovebox) | ⏳ pool + mono/stereo built (`15_sampler`); slot count 8/16/32 open |
| **9** | **MIDI out setup:** out channel at runtime, keyboard split (zone A/B with own channel + transpose), layers, SETUP mode on the OLED | 📋 later, after sampler + MIDI basics |
| **8** | Extras: auto-trim (threshold), loop/reverse/gate per sample, choke groups, chromatic play, resampling, USB computer keyboard (HID, hub test), joystick (soldering) | 📋 pick |

---

## 6b. Ideas from the M-VAVE FM-1 (research 2026-11-06)

The FM-1 (M-VAVE) is a small FM/groovebox synth whose firmware is open: the official **FM1 Open**
(github.com/m-vave/fm1_open, GPLv3 + SDK linking exception; device engine as a binary SDK) and community
firmwares such as **fm1-dock** (GPL-3.0). **License note:** we take *ideas* only. Copying their code would put
our (BSD) objects under GPL.

| Idea (from FM1 Open / fm1-dock) | For us | Phase |
|---|---|---|
| **Per-track loop length** (`lengths[track]`), polymetric patterns | `seq`: length per track instead of one global length | 6b |
| **Swing** 0–50 % on every second 16th | `seq` param + knob | 6b |
| **Metronome modes** off / only while recording / always, **count-in** (1 bar) before recording | `seq` | 6b |
| **Step recording**: stopped + REC, play pads/keys, *releasing all keys advances one step* | fast step entry without page keys | 6b |
| **Parameter locks** (per-step values, Elektron style; FM1: track/step/parameter/value table) | per-step pitch/volume/filter of a sample, set by holding a step + knob | 6b/5 |
| **Track roles** NORMAL / PLAY (live only, not recorded) / OFF, **input MIDI channel per track** | external keyboards play tracks directly | 9 |
| **MIDI tracks**: a track sends notes to MIDI out (LOCAL / BOTH / MIDI, out channel) | the sequencer drives the **Blofeld**: sampler drums + synth lines from one sequencer | 9 |
| **MIDI clock** in/out, Start/Stop/Continue, Song Position; clock loss stops playback | sync with other gear | 6b |
| **Tap tempo** averaging the last 4 intervals, reset after 2.4 s | improve `seq.tap()` (today: 2 taps) | 6b |
| **Chords per step** (chord memory: major, minor, 7th, sus …) | for MIDI tracks | 9 |
| **Shared sample pool** (FM-1: 8 slots share ~19.5 s) | confirms phase 4b | 4b |
| **Compressed samples** (FM-1: "SEA" codec, ~4 bit/sample, LMS predictor, 320-frame chunks) | ~4× more sample time in SDRAM (~4 min); decode ~15–20 cycles/sample/voice (≈ +6–7 % DSP at 16 voices). Quality: IMA ADPCM noticeably noisier, softer attacks; an LMS codec like **QOA** (open, MIT, ~3.2 bit/sample) is much better. Option per patch "HQ (16 bit) / LONG (compressed)". Only if 64 s get tight | ⏳ built (`smp/sampler` compress, QOA-style, after save/load) |
| **Projects without audio, sample bank separate** | we keep WAVs in the patch folder (easier on the PC) | – |
| **Browser workbench**: WASM simulator of the engine, project/sample management, firmware update over USB | later: PC tool for the `/SAMPLER/` folder, preview of patterns | later |
| **Hot-swappable engines/modules** (fm1-dock: hold HOME, pick a synth; modules deploy over USB) | our PROGRAMS are the same idea inside one patch | – |
| fm1-dock per module: MIDI CH, LOCAL, MIDI THRU, knobs → CC, CC 7 = volume, crash log | SETUP program (phase 9) | 9 |
| **Reverb / delay sends per track**, delay synced to tempo | FX phase | 5 |

## 7. Open questions for you

1. ~~MPK model~~ → mk1, on USB host. Still open: **do you have a sustain pedal?**
2. Bank B pads: 8 more sample slots, or function pads?
3. Slot length vs. count (e.g. 8 × 8 s, 16 × 4 s), mono or stereo?
4. Should the knobs also go out to DIN, or only control the sampler?
5. Does the sampler audio go only to the Axoloti's audio out, mixed with line in (monitoring)?
6. ~~"Create patches"~~ → answered: patches = sample sets in `/SAMPLER/PatchN/`, built from custom objects.
7. Should a new recording overwrite `SampleN.wav` right away, or only when you press SAVE? (Suggestion:
   only on SAVE, so a bad take can be discarded by reloading the patch.)
8. More than 8 patches? With PROG CHANGE + bank B there would be 16.
