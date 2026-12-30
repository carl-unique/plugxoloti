# sampoloti — user guide

Sampler and groovebox for the **Axoloti Core**, played with an **Akai MPK mini** (first generation) on the
Axoloti's USB host port. Version: see the start screen (`sampoloti vX.Y.Z`).

---

## 1. Overview

```
  Line In ──► [ Axoloti Core ] ──► Line Out / headphones
                    ▲     │
   MPK mini ── USB host   └──► DIN MIDI Out ──► synth (Blofeld), keys pass through
   SD card: samples, performances, settings, startup patch
   OLED 128×64: top 2 lines yellow (title + info), rest blue (main view)
```

**Two kinds of programs:**

| Kind | Programs | What happens to your changes |
|---|---|---|
| **Players** (live) | pad1-1 PLAY, pad5-1 GROOVES | volume / pan / pitch / tempo / swing / mutes change **only for this session** — gone after a reload or power-off. Ideal for live playing. |
| **Editors** | pad2-1 SAMPLER, pad6-2 GROOVE EDIT, pad6-1 GROOVE REC, B8 SETTINGS | changes are **saved** to the SD card (about 3 s after the last change). |

Everything you **hear** uses the live values. Loading a performance (or power-on) sets the live values back to
the stored ones.

---

## 2. The MPK mini

```
   ┌───────────────────────────────────────────────────────────────────┐
   │  (K1) (K2) (K3) (K4)        ┌────┐┌────┐┌────┐┌────┐                │
   │                             │ 5  ││ 6  ││ 7  ││ 8  │   PAD BANK A/B │
   │  (K5) (K6) (K7) (K8)        ├────┤├────┤├────┤├────┤   CC           │
   │                             │ 1  ││ 2  ││ 3  ││ 4  │   PROG CHANGE  │
   │                             └────┘└────┘└────┘└────┘                │
   │  ▌▐ ▌▐▌▐ ▌▐ ▌▐▌▐ ▌▐ ▌▐▌  keys  (octave buttons: keep on 0)          │
   └───────────────────────────────────────────────────────────────────┘
   sustain pedal jack = SHIFT
```

| MPK control | Meaning in sampoloti |
|---|---|
| **PROG CHANGE** + pad | choose the **program** (A1 … A8; with PAD BANK B: B1 … B8 = programs 9–16) |
| **PAD BANK** A / B | pads 1–8 / 9–16 (in GROOVES: grooves 1–8 / 9–16) |
| **CC** off / on | pads send **notes** ("note pads") or **CC** ("CC pads"); programs use them differently |
| **sustain pedal** | **SHIFT** (hold) — and some programs use a short **tap** or a **3 s hold** |
| knobs **K1 … K8** | depend on the program (see below) |
| keys | go to the synth on DIN MIDI Out (except in GROOVE REC / GROOVE EDIT, where they are controls) |

> The MPK's **PROGRAM** button sends no MIDI: it selects the MPK's internal preset. Keep the MPK on its **factory
> preset** — another preset can change pad/knob channels and notes, and sampoloti no longer recognises them.
>
> The MPK's CC / PROG CHANGE / PAD BANK buttons send no MIDI themselves. The patch only notices the pad mode
> when you hit a pad. In SAMPLER a sustain **tap** also counts as "record mode".

### Master volume: SHIFT + K8, in every program

Hold sustain and turn **K8**: master volume for everything (samples, Line In monitor, metronome), 0–100 %, with
the usual overlay (`MASTER VOLUME`, bar, `turn up >` until the knob has picked up the value). It is saved and
also listed in SETTINGS.

### Panic: button S2 on the Axoloti

Press **S2** on the Axoloti board: everything is silent at once — the groove player, the recorder and the editor
playback stop, every sounding sample is cut, and the synth on MIDI Out gets "all notes off". The display shows
`PANIC (S2) all stopped`. The program and all saved values stay as they are; a sample recording in progress keeps
running.

### Knob pickup (soft takeover)

The knobs are absolute pots. When a knob's job changes (another pad marked, another program …), it does **not**
jump — a knob you turned in one program never changes anything in another program by being left there: it takes over only when you turn it **through the current value**. Until then the overlay shows
`turn up >` or `< turn down`.

### The knob overlay (all programs)

```
 ┌──────────────────────────────┐
 │ live VOLUME 3           85%  │   title left, value right ("live" = player, not saved)
 │ ┌────────────────────┬─────┐ │   bar = current value (| = 100 % mark)
 │ │████████████████    │     │ │
 │ └────────────────────┴─────┘ │
 │               ▲              │   arrow = where your knob is
 │               │  turn up >   │   until the knob has picked up the value
 └──────────────────────────────┘
```

Two bar types: **from the left** (volume, tempo, swing, length) and **from the center** (pan, pitch).
The overlay disappears 2 s after the last turn.

---

## 3. Menu (programs)

| PC pad | Program | Short |
|---|---|---|
| **pad1-1** | **PLAY** | sample player for live use (not saved) |
| **pad2-1** | **SAMPLER** | record, edit and assign samples (saved) |
| **pad2-2** | **ENVELOPE** | attack / hold / decay of the marked pad's sample (saved) |
| **pad3-1** | **SAMPLE BANK** | load / save the 16 pads: which sample where, volume, pan, pitch (16 banks) |
| **pad3-2** | **GROOVE BANK** | load / save the 16 grooves (16 banks) |
| **pad4-1** | **PERFORMANCE** | load / save a sample bank + a groove bank + tempo together (16 slots) |
| **pad4-2** | **PERFORM SETUP** | the current performance's sample bank, groove bank and tempo |
| **pad5-1** | **GROOVES** | groove player: switch grooves on/off in sync (live) |
| **pad6-1** | **GROOVE REC** | record pad hits as loops ("grooves", saved) |
| **pad6-2** | **GROOVE EDIT** | edit that groove step by step (saved) |
| pad 7, pad 8 | – | free (planned: pad7-1 SONG, pad7-2 SONG REC) |
| B1 – B7 | – | free (`PROGRAM n`) |

**padN-M = PROG CHANGE + pad N, page M.** Pressing PROG CHANGE + the **same pad again** goes to the next page of
that program (and after the last page back to the first).
| **B8** | **SETTINGS** | global settings |

After power-on sampoloti starts in **pad1-1 PLAY** with the sample bank and groove bank used last.

**A program change always stops everything that is running**: the groove recorder, the editor's playback and the
groove player. Samples that are sounding ring out.

---

## 4. Start screen

```
 sampoloti vX.Y.Z               ← yellow
 SD OK  FAT32 201 MB
 
     sampoloti                  ← blue, large
     vX.Y.Z
```

Shown for about 3 s. Other messages: `SD: no card` (samples only in RAM, lost at power-off),
`NOT READABLE` (exFAT / unformatted: **hold S2 3 s = format**, erases the card; short press = ignore).

---

## 5. pad1-1 — PLAY (sample player, live)

```
 PLAY S1                  live      ← S1 = the sample bank in use (pad3-1)
 3 sample3
 ┌──────┐┌──────┐┌──────┐┌──────┐
 │1 ▬▬ •││2 ▬▬▬•││3 ▬  •││4  ─  │    box: pad number, length bar, ● mono / ●● stereo
 └──────┘└──────┘└──────┘└──────┘    double frame = marked pad, inverted = playing
 │5 ▬▬ :││6  ─  ││7  ─  ││8 ▬▬▬•│    ─ = empty pad
 ... (pads 9–16 below)
```

| Control | Action |
|---|---|
| note pad **or** CC pad | play the pad (velocity = volume) and **mark** it |
| **K8** | mark a pad 1–16 without playing it |
| **K6** | volume of the marked pad (live) — first 80 % of the knob = 0–100 %, last 20 % = boost to 200 % |
| **K7** | pan (live) — mono: balance left/right; stereo: the whole image moves |
| **K5** | pitch −12 … +12 semitones (live) |
| **K3 / K4** | **cut start / end** of the marked pad (live) — "live cut": the end can even move while the sample plays |
| **K1** | **sample metronome** (live): fully left = off, otherwise 60–187 BPM — its own tempo, not the grooves' |
| **SHIFT + pad** | reset that pad to its stored volume/pan/pitch/cut |
| **hold sustain 3 s** (no pad) | reset the **whole performance** to the stored values (bar "resetting performance"; release earlier = cancel) |

Nothing you do here is saved, and you cannot delete or record anything here — safe for the stage.

---

## 6. pad2-1 — SAMPLER (record + edit, saved)

Same pad grid as PLAY; the title shows the record mode, the second line the marked pad's sample and the memory:

```
 SAMPLER              REC mono
 3 sample3 2/5  [████    ] 61s     ← sample + take 2 of 5 · memory used · seconds left
 (pad grid)
```

### Recording

| Control | Action |
|---|---|
| **CC pad, hold** (≥ 0.25 s) | record Line In into that pad while held (raw, no trimming) |
| **CC pad, tap** (< 0.25 s) | **auto trim**: waits for sound (`TAP n` + "wait"), cuts silence before it, stops after 0.5 s of quiet, on another tap, or when memory is full |
| **sustain tap** (< 1 s, no pad) | switch **mono / stereo** recording for this session (default: SETTINGS) |

While recording:

```
 ■ REC 3            1.4s           ■ blinks · TAP 3 + "wait" for tap recordings
 ───────────────────────────────
 ┌─────────────────────────────┐   input level meter
 │▌▌▌▌▌▌▌▌▌▌▌                  │
 └─────────────────────────────┘
 mem [██████          ]   58s      memory used · seconds left
```

After recording the waveform is shown for 3 s, then the take is saved as a WAV (`SD` blinks in the title).
Every recording is a new **take** of the pad's sample (up to 5 kept, the oldest is deleted). Recording on an
**empty** pad creates a new sample `sampleN`.

### Editing

| Control | Action |
|---|---|
| note pad | play + mark |
| **K8** | mark a pad |
| **K6 / K7 / K5** | volume / pan / pitch of the marked pad — **saved** |
| **K3 / K4** | **cut start / end** (non-destructive: the WAV stays complete) — **saved** |
| **K1** | **sample metronome**: fully left = off, otherwise 60–187 BPM — its own tempo (not the grooves'), saved with the performance; clicks in PLAY and SAMPLER |
| **SHIFT + K5 / K6 / K7** | **envelope** of the pad's sample: attack / hold / decay (see the ENVELOPE page below) — **saved** |
| **SHIFT + K2** | browse the **sample library** for the marked pad; **release SHIFT = assign** (first entry `- empty -` clears the pad) |
| **SHIFT + CC pad** | next older **take** of that pad's sample (wraps around; message `sample3 take 1 (1/2)`) — on an empty pad: bring back the sample removed last |
| **SHIFT + note pad** | **remove** the sample from the pad (it stays in the library) |

Cut overlay (K3 / K4) — waveform of the marked pad, cut-away parts dotted:

```
 ┌──────────────────────────────┐
 │ CUT START 3            0.25s │
 │ : :  │▌▐█▌▐▌▌▐ ▌▐█▌▐  │: : : │   │ = cut lines, solid = what plays
 │ : :  │▌▐█▌▐▌▌▐ ▌▐█▌▐  │: : : │
 │      ▲  turn up >            │   arrow = knob position (pickup)
 └──────────────────────────────┘
```

**Cut and envelope belong to the take**, not to the pad: they are saved next to the recording (`take_2.wav` ↔
`take_2.conf`). Every take keeps its own; when you step back to an older take (SHIFT + CC pad) its settings come
back with it, and a sample has the same cut and envelope in every performance that uses it. A **new** take starts
uncut and takes over the pad's current envelope. Volume, pan and pitch stay with the pad in the performance.

### pad2-2 — ENVELOPE (PROG CHANGE + pad 2 again)

Pressing **PROG CHANGE + pad 2 while already in SAMPLER** switches to the ENVELOPE page, pressing it again goes back.

```
 ENVELOPE                  pad 3    (title inverted while the pad sounds)
 A12ms H0.5s D1.2s                  attack · hold · decay
  A     H            D
   ┌──────────┐                     the curve: fade in, full level, fade out
  /:          :`·.
 / :          :    `· .
 ──────────────────────────────
```

| Control | Action |
|---|---|
| **K5** | **attack**: fade-in time, 0 … 2 s |
| **K6** | **hold**: time at full level before the fade-out starts, 0 … 4 s |
| **K7** | **decay**: fade-out time, 10 ms … 4 s; fully right = **off** (the sample plays to its end, `> end`) |
| note pad / CC pad | play + mark the pad (nothing is recorded on this page) |
| **K8** | mark a pad |

The envelope is a one-shot shape (there is no release: pads and grooves only start sounds). It runs in real time,
so it does not change with the pitch. Typical uses: shorten a cymbal, tighten a kick, soften a hard start, turn
a long sample into a short stab. It applies everywhere the pad sounds: by hand and in every groove.

Library overlay (SHIFT + K2):

```
 ┌──────────────────────────────┐
 │ pad 3: sample                │
 │   - empty -                  │
 │ * sample3                    │   * = assigned now
 │▐  kick                      ▌│   inverted = selection
 │   sample8                    │
 └──────────────────────────────┘
```

---

## 7. pad3 / pad4 — SAMPLE BANK, GROOVE BANK, PERFORMANCE

Three things can be loaded and saved, each with 16 slots:

| | Program | A slot holds | Loading it changes |
|---|---|---|---|
| **pad3-1** | **SAMPLE BANK** | which sample is on each of the 16 pads + volume, pan, pitch | only the samples |
| **pad3-2** | **GROOVE BANK** | the 16 grooves | only the grooves |
| **pad4-1** | **PERFORMANCE** | a pointer: "sample bank S + groove bank G", and the **tempo** | both at once, and the tempo |

```
 PERFORM             P3=S3+G5       performance 3 = sample bank 3 + groove bank 5 (P3* = a bank was changed since)
 pad=load  CC=save as
 ┌──────┐┌──────┐┌──────┐┌──────┐
 │P1   ▪││P2    ││P3    ││P4    │   ▪ = exists on the card, inverted = in use
 ...                                  (SMP BANK shows S1 … S16, GRV BANK G1 … G16)
```

| Control | Action |
|---|---|
| note pad 1–16 | **load** that slot |
| CC pad 1–16 | **save as** that slot |

### pad4-2 — PERFORM SETUP (PROG CHANGE + pad 4 again)

Configures the **current** performance without saving it by hand:

```
 P SETUP              P3 120bpm     the performance being configured · its tempo (K1)
 S3 + G5            pad=S CC=G      its sample bank + groove bank
 ┌──────┐┌──────┐┌──────┐┌──────┐
 │1     ││2     ││3  ▐S▌││4     │   S = its sample bank, G = its groove bank
 │5  ▐G▌││6     ││7     ││8     │   small dots = a sample bank / groove bank with that number exists
```

| Control | Action |
|---|---|
| **note pad** 1–16 | this performance uses **sample bank** 1–16 — loaded at once and remembered |
| **CC pad** 1–16 | this performance uses **groove bank** 1–16 — loaded at once and remembered |
| **K1** | the **tempo** of the performance |

**One tempo per performance.** Every groove of the performance plays at it, so they always stay in sync. Wherever
you change the tempo in an editor (GROOVE EDIT, GROOVE REC, tap tempo, this page) it is the performance's tempo
that changes, and it is saved with the performance. Loading a groove bank alone keeps the tempo. In the groove
player (GROOVES) a tempo change is live only.

The time signature is not a performance setting: every groove has its own (GROOVE REC, K2 / K3).

- Everything you change is saved where it belongs: pad settings to the sample bank in use, grooves to the groove
  bank in use, the tempo to the current performance. "Save as" writes the current state into another slot and continues there.
- A performance copies nothing: saving one only notes which two banks are in use. So a bank can belong to several
  performances, and a change to a bank shows in all of them.
- Grooves store pad numbers, not sounds. If your sample banks follow one layout (pad 1 kick, pad 2 snare, pad 3
  hi-hat …) one groove bank works with all of them; grooves made for special samples are best kept as a pair in a
  performance.
- PLAY shows the sample bank in its title (`PLAY S3`).

---

## 8. The groove programs (pad 5, pad 6)

A **groove** is a recorded or programmed loop of pad hits. A groove bank has 16 grooves. They share three programs:

| | Program | What for |
|---|---|---|
| **pad6-1** | GROOVE REC | choose a groove, set its meter / grid / length, **record** it by playing |
| **pad6-2** | GROOVE EDIT | **fix it step by step**: add / remove single hits, volume, pan, pitch, slice per hit |
| **pad5-1** | GROOVES | **play** grooves together, switched on and off in sync |

GROOVE REC and GROOVE EDIT are two pages of the same program and show the same picture; the groove chosen with
**K8** is the one both work on. There is one tempo for the whole performance (K1).
There is no swing setting and there are no track mutes: use the triplet grid, and switch grooves on and off.

---

## 9. pad6-2 — GROOVE EDIT (saved)

```
 G-EDIT               G3 pad 1      groove · selected pad
 B2 s5 v100 pad +0                  cursor: bar 2, step 5 of the bar · that hit: volume · pan ("pad" = the pad's) · pitch
 |▪  :   :▪ ┌┐:   |▪  :   :▪  :     the same picture as GROOVE REC: 16 rows = pads 1–16, 1 or 2 bars of steps
 |   :▪  :  ││:▪  |   :▪  :   :▪    | = bar, : = dotted beat line
 |▪  :   :  └┘:   |▪  :   :   :     the box = the cursor step (all pads); the selected pad's cell blinks
```

### Moving the cursor

| Control | Moves |
|---|---|
| **K2** | the **bar** |
| black keys C#3 D#3 F#3 G#3 A#3 C#4 D#4 F#4 | the **page** inside the bar (page 1–8) |
| white keys C3 … C4 | the **step** inside the page (1–8) |

A page is 2 beats if that is at most 8 steps (8 steps in 16ths, 6 in 8th triplets), otherwise 1 beat. So 4/4 in
16ths has 2 pages per bar, 4/4 in 16th triplets has 4. Keep the MPK octave on 0.

```
   ┌──┬─┬─┬─┬──┬──┬─┬─┬─┬─┬─┬──┬──┬─┬─┬─┬──┬──┬─┬─┐
   │  │#│ │#│  │  │#│ │#│ │#│  │  │#│ │#│  │  │#│ │
   │  │1│ │2│  │  │3│ │4│ │5│  │  │6│ │7│  │  │8│ │   black keys = PAGE in the bar
   │  └┬┘ └┬┘  │  └┬┘ └┬┘ └┬┘  │  └┬┘ └┬┘  │  └┬┘ │
   │ 1 │ 2 │ 3 │ 4 │ 5 │ 6 │ 7 │ 8 │cpy│clr│clr│   │   white keys = STEP in the page
   │   │   │   │   │   │   │   │   │bar│bar│pad│   │   D4 copy bar → next · E4 clear the pad in this bar · F4 clear the pad
   └───┴───┴───┴───┴───┴───┴───┴───┴───┴───┴───┴───┘
    C3  D3  E3  F3  G3  A3  B3  C4  D4  E4  F4
```

### Editing

| Control | Action |
|---|---|
| **note pad** | that pad's hit at the cursor **on** (pad velocity = volume) or **off**; the pad becomes the selected pad |
| **K6** | volume of the selected hit |
| **K7** | pan (unset = follows the pad) |
| **K5** | pitch −12 … +12 |
| **K3 / K4** | **slice** start / end: this hit plays only that part of the sample (shown on the waveform) |
| **SHIFT + K4** | length of the groove in bars |
| **SHIFT + note pad** | remove all hits of that pad |
| CC pad A1 | listen: play / stop |
| CC pad A2 | metronome on / off |
| CC pad A5 | clear the selected pad |
| CC pad A6 | copy the bar to the next bar |
| CC pad A8 | tap tempo |
| **K1** | tempo · **K8** choose the groove |

If there is no hit under the cursor the knob overlay says `off - pad = on`. Meter and grid are set in GROOVE REC.

**Slicing (breakbeats):** put a long sample (a 1-bar break) on a pad, set hits on several steps and give each a
different slice start (K3) → the break is re-sequenced; a short slice end (K4) gives stutters.

Only what differs from the pad is stored for a hit, so a groove file stays small.

---

## 9b. pad6-1 — GROOVE REC (saved)

Records what you play on the pads as a loop — a **groove**. 16 grooves per groove bank. A groove stores only the
hits; the sounds are the pads of the sample bank in use. Unlike GROOVE EDIT there is no step cursor: you just play.

Each groove has its own (all saved with it):

| | Values | |
|---|---|---|
| **beat unit** | 1/4 · 1/8 · 1/16, default 1/4 | what one beat is: a quarter, eighth or sixteenth note |
| **beats per bar** | 2 … 16, default 4 | with the unit this is the meter: 4/4, 3/4, 6/8, 7/8, 12/8, 16/16 … |
| **grid** | 8ths · 8th triplets · 16ths · 16th triplets · 32nds · 32nd triplets | what your hits are quantized to (only grids where a beat is a whole number of steps are offered) |
| **length** | 1, 2, 4, 8, 16 bars, default 2 | bars × steps per bar may not exceed 512 (dense bars get fewer bars) |
| **start** | beat · every 1, 2, 4, 8, 16 bars · **one round** (default) | when it starts in the player, see GROOVES |

```
 G-REC  ■             groove 3      ■ = beat light: flashes on every beat (big on beat 1), also during the count-in
 120 3/4 16t 4b REC           2.3   tempo · meter · grid (16t = 16th triplets) · length in bars · state · bar.beat
 ████████████▌                      fill bar (thin line): position in the whole groove, left = start, right = end
 ▪   ▪   ▪   ▪   ▪   ▪   ▪   ▪     16 rows = pads 1–16 (top = pad 1), columns = the steps of 1 or 2 bars
     ▪       ▪       ▪       ▪     the window follows the playhead (inverted column)
 |   :   :   |   :   :   |         | = bar line, : = dotted beat line (drawn through all rows)
```

| Knob | Action |
|---|---|
| **K1** | tempo |
| **K2** | **beats per bar** 2–16 |
| **K3** | **grid** |
| **K6** | **beat unit**: 1/4, 1/8, 1/16 |
| **K4** | **length** in bars |
| **K5** | **start** point for the player |
| **K8** | choose the groove 1–16 (stops the transport) |

K2, K3 and K6 work only while the groove is **empty** (the hits sit on the grid): otherwise the overlay says
`locked - clear groove first`.

| Pad | Action |
|---|---|
| CC pad A1 | **record**: count-in (1, 2 or 4 bars, see SETTINGS; one click per beat), then the groove loops with the metronome; again = stop |
| CC pad A2 | **listen**: play / stop the groove without recording (metronome only if it is switched on in GROOVE EDIT) |
| note pad | play the pad; while recording the hit is stored on the **nearest grid step** (velocity = volume) |
| CC pad A5 | clear the whole groove |
| **SHIFT held + note pad** | play the pad **without recording it** — try something out while the recording runs (to remove a pad's hits use GROOVE EDIT: SHIFT + note pad there) |
| **white key C3 … C4, held 3 s** | **remove the hits of pad 1 … 8** from the groove (with PAD BANK B: pads 9 … 16) — to record that pad again. A bar `clear pad 3 groove` fills while you hold; letting go earlier cancels |
| CC pad A8 | tap tempo |

The keys do not go to the synth in GROOVE REC and GROOVE EDIT (they are controls there).

Recording is **overdub**: the loop keeps going round, what is already recorded plays, new hits are added — e.g.
first the kick, next round the snare. A hit played slightly early, at the very end of the count-in, lands on step 1.
Grooves are saved 3 s after the last change.
Shortening a groove keeps the hits beyond the new length until the performance is loaded again.

---

## 9c. pad5-1 — GROOVES (groove player, live)

Each pad is one of the 16 grooves. A touch switches it on or off; several play at the same time on **one clock**
(e.g. a cymbal groove + a drum groove + a bass groove). Changing the program stops them.

```
 GROOVES ■      3: round 4 bars     ■ = beat light (silent): flashes on every beat, big on beat 1 · marked groove : its start point
 120 4/4 5.2             [███   ]   tempo (* = changed live) · meter + bar.beat of the marked groove · fill bar to
 ┌──────┐┌──────┐┌──────┐┌──────┐                                 its next start point
 │1 [██ ]││2 [   ]││3 [█  ]││4  ─  │   [██ ] fill bar = where the groove is in its loop (left = start, right = end)
 └──────┘└──────┘└──────┘└──────┘   [   ] = recorded but off · ─ = empty · blinking = waiting for its start point
 ...                                  double frame = marked
```

| Control | Action |
|---|---|
| note pad **or** CC pad | groove on / off (and mark it). The **first** groove starts at once and starts the clock; every further one **waits for its start point** and then begins at its step 1. Switching off also waits for the start point. A second touch while it blinks cancels. |
| **SHIFT + pad** | stop that groove **now** |
| **K8** | mark a groove without switching it |
| **K5** | **start point** of the marked groove — **saved with the groove** until you change it |
| **K1** | tempo — live only (hold sustain 3 s = back to the stored tempo) |

**Start point:** `beat` = the next beat (in time, but anywhere in the bar) · every `1`, `2`, `4`, `8`, `16` bars ·
`round` (default) = as many bars as the groove has beats per bar: 4 bars in 4/4, 3 bars in 3/4. Bars are counted in
the groove's own meter from the start of the clock.

**Mixing:** all grooves run on one clock of 24 ticks per quarter note, which every grid divides, so straight and
triplet grooves stay locked (straight drums + a triplet ride). Different meters can run together too: 2/4 and 4/4 always line up; 3/4 against 4/4 meets again
every 12 beats.

**Starting and stopping.** There is no separate play button: playing starts with the **first groove you switch
on** (it starts at once and starts the clock) and ends when the **last groove is off**. To stop quickly:
SHIFT + pad stops one groove now; **S2** on the Axoloti (panic) or any program change stops everything. The next
first touch starts again at bar 1. The beat light in the title shows the clock while it runs; it makes no sound.

Each groove loops on its own length. Which grooves are on is not saved.

---

## 10. B8 — SETTINGS

```
 SETTINGS   pad 8/4 5/1 K8
 select   +/-   value
▐rec threshold     -42 dB▌
 monitor level        50%
 metronome vol         24
 MIDI thru             on
 rec default         mono
                           (scrolls: output)
```

| Control | Action |
|---|---|
| pad 8 / pad 4 | cursor up / down |
| pad 5 / pad 1 | value + / − |
| **K8** | set the value directly (pickup) |

| Setting | Values (default) | Meaning |
|---|---|---|
| rec threshold | −60 … −20 dB (**−42**) | level that starts / ends a tap (auto-trim) recording |
| monitor level | 0 … 100 % (**50 %**) | Line In heard on the output |
| metronome vol | 0 … 64 (**24**) | click volume |
| MIDI thru | on / off (**on**) | keys → synth on DIN MIDI Out |
| rec default | mono / stereo (**mono**) | recording mode after power-on (sustain tap in SAMPLER switches it for the session) |
| output | stereo / mono (**stereo**) | sum everything to mono |
| master volume | 0 … 100 % (**100 %**) | the same value as SHIFT + K8 |
| count-in | 1 / 2 / 4 bars (**1 bar**) | clicks before a groove recording starts (accent on the first beat of each bar) |

Saved in `/SAMPLER/config.txt` 2 s after the last change.

---

## 11. Quick recipes

**Record a sample and play it**
1. PROG CHANGE + pad 2 (SAMPLER), CC on.
2. Hold CC pad 3 while playing into Line In, release. (Or tap it, then play — it starts by itself.)
3. CC off, hit pad 3.

**Put a library sample on a pad**
1. pad2-1 SAMPLER, hit the pad (marks it).
2. Hold sustain, turn K2 to the sample, release sustain.

**Build a beat**
1. pad6-1 GROOVE REC: K8 = groove 1, K4 = length. CC A1 = count-in, then play the kick; next round the snare …; CC A1 = stop.
2. pad6-2 GROOVE EDIT to fix it: K2 = bar, black key = page, white key = step, pad = that hit on / off.
3. pad5-1 GROOVES: touch pad 1 to play it; add more grooves — they come in at their start point.

**Play live, then go back**
1. pad1-1 PLAY / pad5-1 GROOVES: change volume, pan, pitch, tempo freely.
2. Hold sustain 3 s → everything back to the stored performance.

**Keep a version**: pad3-1 SAMPLE BANK or pad3-2 GROOVE BANK, CC pad = save as another number. pad4-1 PERFORMANCE, CC pad = remember this pair.

---

## 12. Files on the SD card

```
/start.bin, /start.bin_sram3                 startup patch (loaded at power-on before the internal flash)
/SAMPLER/last.txt                            performance, sample bank, groove bank loaded at power-on
/SAMPLER/config.txt                          SETTINGS
/SAMPLER/SAMPLES/<name>/take_N.wav           takes (16-bit WAV, mono or stereo), max 5 per sample
/SAMPLER/SAMPLES/<name>/take_N.conf          settings of that take: cut start/end, envelope
/SAMPLER/SAMPLES/<name>/sample.txt           active + latest take
/SAMPLER/BANKS/S01 … S16/pads.txt            sample bank: pad → sample, volume, pan, pitch
/SAMPLER/GROOVES/G01 … G16/groove01 … 16.txt groove bank: its grooves, CSV: line 1 `beats,grid,bars,start,unit`, then one line per hit
/SAMPLER/PERFORMANCES/P01 … P16/perf.txt     performance: `samples S` + `grooves G` + `bpm N` (the tempo lives only here)
```

A groove file, e.g. `groove03.txt` (4/4, 16ths, 1 bar, start = one round; pad 1 on beats 1 and 3, pad 3 on step 3
with pitch −5, pan 20 and a slice):

```
4,4,1,6,4               beats per bar, grid = steps per quarter note (2, 3, 4, 6, 8, 12), bars, start (0 beat, 1–5 = 1/2/4/8/16 bars, 6 = round), beat unit (4, 8, 16)
1,1,100                 step, pad, velocity
3,3,64,-5,20,10,90      … + pitch, pan, slice start, slice end — only for hits that differ from the pad (empty = the pad's value)
9,1,100
```

On a PC you can add WAVs (mono/stereo, 16/24 bit, ideally 48 kHz) as `SAMPLES/<name>/take_0.wav` with a
`sample.txt` (`active 0` / `latest 0`), rename sample folders (change the name in the `pads.txt` of the sample banks too) or back up
the whole `SAMPLER` folder.

---

## 13. Limits and troubleshooting

| | |
|---|---|
| Sample memory | 7.5 MB ≈ 82 s mono / 41 s stereo in total (no per-pad limit); bring samples pre-compressed / trimmed |
| Grooves | 16 per groove bank; 2–16 beats per bar of 1/4, 1/8 or 1/16; grids from 8ths to 32nd triplets; up to 16 bars (512 steps); about 6000 hits in total may have their own pitch / pan / slice |
| Voices | 48 (mono); stereo and pitched voices cost more — when the CPU budget is full the oldest voice stops |
| Nothing happens on a knob | it has not picked up yet: turn it through the value shown in the overlay |
| Pads do the "wrong" thing | check CC on/off and PAD BANK on the MPK; check the program name in the title |
| Output is mono | SETTINGS → output |
| Patch hangs at power-on | hold **S2** while powering on (skips the startup patch) |
| `SD` blinks | the card is busy (saving / loading) — don't pull the card |
