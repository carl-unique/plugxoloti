#!/usr/bin/env python3
"""Build Ksoloti .axp patches that embed our own objects from lib/objects/ (so the patch works
without adding a library in Ksoloti) and can use factory objects by type.

    python3 tools/build_patch.py            # builds all patches defined in PATCHES below
    python3 tools/build_patch.py --check    # also syntax-checks the embedded C code with arm g++
    python3 tools/build_patch.py --force    # overwrite patches even if they were changed in Ksoloti
"""
import hashlib, json, os, re, shutil, subprocess, sys, tempfile
from xml.sax.saxutils import quoteattr

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LIB = os.path.join(ROOT, "lib", "objects")
OUT = os.path.join(ROOT, "patches")
KSO = os.path.expanduser("~/.local/opt/ksoloti/current")

# --- patch definitions -----------------------------------------------------------------------
# obj entries: (name, kind, ref, x, y, params, attribs)
#   kind "local" -> ref = path below lib/objects without .axo, gets embedded
#   kind "lib"   -> ref = (type, uuid) of a factory/contrib object
PATCHES = {
    "00_mpk_monitor": dict(
        comments=["Phase 0: MPK mini MIDI monitor. Go Live, then open the log window and press every pad/knob/button.",
                  "Turn on 'squash' before twisting knobs. 'hostonly' = only show the USB host port (MPK)."],
        objs=[("mpkmon", "local", "smp/mpk monitor", 14, 56, {"squash": 1, "hostonly": 0}, {})],
        nets=[]),
    "01_key_thru": dict(
        comments=["Phase 1: MPK keys (USB host, ch 1) -> DIN MIDI OUT. Notes only: pads, knobs, sustain stay here.",
                  "'block' toggle = simulate sequencer edit mode: keys are not forwarded, held notes are released."],
        objs=[("block", "lib", ("ctrl/toggle", "42b8134fa729d54bfc8d62d6ef3fa99498c1de99"), 14, 56, {"b": 0}, []),
              ("keythru", "local", "smp/key thru", 140, 56, {}, {"inch": 1, "outch": 1}),
              ("mpkmon", "local", "smp/mpk monitor", 14, 196, {"squash": 1, "hostonly": 1}, {})],
        nets=[(("block", "o"), [("keythru", "block")])]),
    "02_oled_test": dict(
        comments=["OLED test: GM009605 / SSD1306 128x64 on I2C. GND-GND, VCC-3.3V, SCL-PB8, SDA-PB9.",
                  "Dark? Try I2CADDR 0x3D on the OLED object, or type SH1106 (offset/garbled image)."],
        objs=[("i2c", "lib", ("gpio/i2c/config", "b095a33e56de5fcd23740a7d983bc0bafb315d81"), 14, 28, {}, []),
              ("demo", "local", "smp/oled midi demo", 14, 98, {}, {}),
              ("oled", "lib", ("tiar/HW/OLED128x64bigNoScope", "d61f4721-f7e2-4917-b3e9-627f3c3401f9"), 252, 98, {},
               [("combo", "type", "selection", "SSD1306"), ("combo", "I2CADDR", "selection", "0x3C")])],
        nets=[(("demo", "line%d" % i), [("oled", "line%d" % i)]) for i in range(1, 9)]),
    "03_cue_test": dict(
        comments=["Cue test: Line In L = stand-in for the sampler (main), metronome = cue.",
                  "Expect: Line Out L+R = line in only. Headphones: line in on both ears + click on the LEFT ear."],
        objs=[("in", "lib", ("audio/in stereo", "99848ad6d90a8e615e83b2e619cfc806f28e7281"), 14, 28, {}, []),
              ("metro", "local", "smp/metronome", 14, 98, {"on": 1, "bpm": 120, "volume": "32.0"}, {}),
              ("cue", "local", "smp/cue split", 252, 28, {}, {}),
              ("out", "lib", ("audio/out stereo", "a1ca7a567f535acc21055669829101d3ee7f0189"), 252, 98, {}, [])],
        nets=[(("in", "left"), [("out", "left")]),
              (("metro", "out"), [("out", "right")])]),
    "04_main_cue_test": dict(
        comments=["Main/cue test with the two output objects (no audio/out stereo, no cue split).",
                  "Line In (stereo, folded to mono) -> out main = Line Out + headphones. Metronome -> out cue = headphones left only."],
        objs=[("in", "lib", ("audio/in stereo", "99848ad6d90a8e615e83b2e619cfc806f28e7281"), 14, 28, {}, []),
              ("metro", "local", "smp/metronome", 14, 98, {"on": 1, "bpm": 120, "volume": "32.0"}, {}),
              ("main", "local", "smp/out main", 252, 28, {}, {}),
              ("cue", "local", "smp/out cue", 252, 140, {}, {})],
        nets=[(("in", "left"), [("main", "left")]),
              (("in", "right"), [("main", "right")]),
              (("metro", "out"), [("cue", "cue")])]),
    "05_line_out_test": dict(
        comments=["Line Out test: 'main' = LOW beep (300 Hz, 60 BPM) -> out main. 'click' = HIGH click (1000 Hz, 120 BPM) -> out cue.",
                  "Expect: Line Out = only the low beep. Headphones = low beep on both ears + high click on the LEFT ear only."],
        objs=[("main", "local", "smp/metronome", 14, 28, {"on": 1, "bpm": 60, "volume": "32.0", "pitch": 300}, {}),
              ("click", "local", "smp/metronome", 14, 168, {"on": 1, "bpm": 120, "volume": "24.0", "pitch": 1000}, {}),
              ("out_main", "local", "smp/out main", 252, 28, {}, {}),
              ("out_cue", "local", "smp/out cue", 252, 168, {}, {})],
        nets=[(("main", "out"), [("out_main", "left")]),
              (("click", "out"), [("out_cue", "cue")])]),
    "06_stereo_pingpong": dict(
        comments=["Stereo test WITHOUT cue mode: beep alternates LEFT (low) / RIGHT (high), 120 per minute.",
                  "Expect: Line Out and headphones both stereo - low beep only on the left side, high beep only on the right."],
        objs=[("pp", "local", "smp/pingpong", 14, 28, {"on": 1, "bpm": 120, "pitch": 600, "volume": "32.0"}, {}),
              ("out", "lib", ("audio/out stereo", "a1ca7a567f535acc21055669829101d3ee7f0189"), 252, 28, {}, [])],
        nets=[(("pp", "left"), [("out", "left")]),
              (("pp", "right"), [("out", "right")])]),
    "07_pingpong_cue": dict(
        comments=["Ping-pong + headphone-only metronome. The codec has only 2 channels, so the ping-pong is folded to MONO (out main).",
                  "Expect: Line Out = low/high beeps on BOTH sides, no click. Headphones = beeps on both ears + metronome click on the LEFT ear."],
        objs=[("pp", "local", "smp/pingpong", 14, 28, {"on": 1, "bpm": 120, "pitch": 600, "volume": "32.0"}, {}),
              ("click", "local", "smp/metronome", 14, 196, {"on": 1, "bpm": 90, "volume": "24.0", "pitch": 2000}, {}),
              ("outmain", "local", "smp/out main", 252, 28, {}, {}),
              ("outcue", "local", "smp/out cue", 252, 196, {}, {})],
        nets=[(("pp", "left"), [("outmain", "left")]),
              (("pp", "right"), [("outmain", "right")]),
              (("click", "out"), [("outcue", "cue")])]),
    "08_out_switch": dict(
        comments=["smp/out with switchable cue mode. Ping-pong = main (stereo), metronome = cue. Toggle 'cuemode' while it runs.",
                  "cuemode OFF: stereo ping-pong on Line Out + headphones, no click.  ON: Line Out mono beeps, headphones + click LEFT ear."],
        objs=[("pp", "local", "smp/pingpong", 14, 28, {"on": 1, "bpm": 120, "pitch": 600, "volume": "32.0"}, {}),
              ("click", "local", "smp/metronome", 14, 196, {"on": 1, "bpm": 90, "volume": "24.0", "pitch": 2000}, {}),
              ("cuemode", "lib", ("ctrl/toggle", "42b8134fa729d54bfc8d62d6ef3fa99498c1de99"), 252, 252, {"b": 0}, []),
              ("out", "local", "smp/out", 392, 28, {"cuetomain": 0}, {})],
        nets=[(("pp", "left"), [("out", "left")]),
              (("pp", "right"), [("out", "right")]),
              (("click", "out"), [("out", "cue")]),
              (("cuemode", "o"), [("out", "cuemode")])]),
    "09_input_check": dict(
        comments=["Input check: Line In (stereo) + ping-pong -> smp/out, metronome click -> cue. Toggle 'cuemode' while it runs.",
                  "cuemode OFF: Line In + ping-pong in STEREO, no click.  ON: both folded to mono on Line Out, click only on the LEFT headphone ear.",
                  "Mixer gains: Line In = 64 (unity), ping-pong = 32 (half). Turn the ping-pong gain down to hear only the input."],
        objs=[("in", "lib", ("audio/in stereo", "99848ad6d90a8e615e83b2e619cfc806f28e7281"), 14, 42, {}, []),
              ("pp", "local", "smp/pingpong", 14, 112, {"on": 1, "bpm": 120, "pitch": 600, "volume": "32.0"}, {}),
              ("click", "local", "smp/metronome", 14, 280, {"on": 1, "bpm": 90, "volume": "24.0", "pitch": 2000}, {}),
              ("mixl", "lib", ("mix/mix 2", "30c04239c88e09d3fa5c333b784ecf54f1b0e268"), 252, 42,
               {"gain1": ("frac32.u.map", "64.0"), "gain2": ("frac32.u.map", "32.0")}, []),
              ("mixr", "lib", ("mix/mix 2", "30c04239c88e09d3fa5c333b784ecf54f1b0e268"), 252, 182,
               {"gain1": ("frac32.u.map", "64.0"), "gain2": ("frac32.u.map", "32.0")}, []),
              ("cuemode", "lib", ("ctrl/toggle", "42b8134fa729d54bfc8d62d6ef3fa99498c1de99"), 252, 336, {"b": 0}, []),
              ("out", "local", "smp/out", 420, 42, {"cuetomain": 0}, {})],
        nets=[(("in", "left"), [("mixl", "in1")]),
              (("in", "right"), [("mixr", "in1")]),
              (("pp", "left"), [("mixl", "in2")]),
              (("pp", "right"), [("mixr", "in2")]),
              (("mixl", "out"), [("out", "left")]),
              (("mixr", "out"), [("out", "right")]),
              (("click", "out"), [("out", "cue")]),
              (("cuemode", "o"), [("out", "cuemode")])]),
    "10_oled_stack_test": dict(
        comments=["OLED stack test: same as 02_oled_test, but the tiar display object runs with a 512 byte thread stack (was 192).",
                  "Test: go Live, then stop / load another patch. Repeat a few times. Does the board still disconnect?"],
        objs=[("i2c", "lib", ("gpio/i2c/config", "b095a33e56de5fcd23740a7d983bc0bafb315d81"), 14, 42, {}, []),
              ("demo", "local", "smp/oled midi demo", 14, 112, {}, {}),
              ("oled", "local", "smp/oled tiar stack512", 252, 112, {},
               {"type": "SSD1306", "I2CADDR": "0x3C"})],
        nets=[(("demo", "line%d" % i), [("oled", "line%d" % i)]) for i in range(1, 9)]),
    "11_oled_gfx_demo": dict(
        comments=["Own graphics driver smp/oled gfx + 6 demo screens (title, pong, sequencer, waveform, recording, browser), 5 s each.",
                  "Drawing runs in the display thread at 10 fps, only changed bytes are sent. Watch fps / bytes / drawus on the driver."],
        objs=[("i2c", "lib", ("gpio/i2c/config", "b095a33e56de5fcd23740a7d983bc0bafb315d81"), 14, 42, {}, []),
              ("oled", "local", "smp/oled gfx", 14, 112, {}, {"type": "SSD1306", "address": "0x3C"}),
              ("screens", "local", "smp/oled demo screens", 252, 112,
               {"seconds": 5, "fps": 10, "hold": 0, "goto": 0}, {"display": "oled"})],
        nets=[]),
    "13_midi_check": dict(
        comments=["MIDI check. 1) din test: a note every second on DIN MIDI OUT (ch 1) - does the synth play? (no MPK needed)",
                  "2) monitor (hostonly): press keys on the MPK - which CHANNEL do they arrive on? Must be ch 1 for key thru.",
                  "3) key thru: hold a key - does its 'active' LED light up?"],
        objs=[("dintest", "local", "smp/din test", 14, 70, {"on": 1}, {"channel": 1}),
              ("mpkmon", "local", "smp/mpk monitor", 14, 196, {"squash": 1, "hostonly": 1}, {}),
              ("keythru", "local", "smp/key thru", 252, 70, {}, {"inch": 1, "outch": 1})],
        nets=[]),
    "14_midi_opendrain": dict(
        comments=["Same as 13_midi_check, plus smp/din opendrain: MIDI TX pin as OPEN DRAIN like the original Axoloti firmware.",
                  "Does the synth (Blofeld) play the C3/E3/G3 test notes and the MPK keys now?"],
        objs=[("odfix", "local", "smp/din opendrain", 14, 70, {}, {}),
              ("dintest", "local", "smp/din test", 14, 126, {"on": 1}, {"channel": 1}),
              ("mpkmon", "local", "smp/mpk monitor", 14, 252, {"squash": 1, "hostonly": 1}, {}),
              ("keythru", "local", "smp/key thru", 252, 126, {}, {"inch": 1, "outch": 1})],
        nets=[]),
    "15_sampler": dict(
        comments=["SAMPLER v3. PROG CHANGE pad = program, same pad again = next page: 1 PLAY, 2 SAMPLER / ENVELOPE, 3 SAMPLE BANK / GROOVE BANK, 4 PERFORMANCE / SETUP, 5 GROOVES (player), 6 GROOVE REC / EDIT, B8 SETTINGS.",
                  "Players change live values only (SHIFT + pad = reset pad, hold sustain 3 s = reset all); editors save. See smp/ctrl for all controls.",
                  "Sustain = SHIFT. Line In monitor level, metronome volume, compression, MIDI thru: SETTINGS (B8), saved in /SAMPLER/config.txt."],
        objs=[("i2c", "lib", ("gpio/i2c/config", "b095a33e56de5fcd23740a7d983bc0bafb315d81"), 14, 70, {}, []),
              ("oled", "local", "smp/oled gfx", 14, 140, {}, {"type": "SSD1306", "address": "0x3C"}),
              ("in", "lib", ("audio/in stereo", "99848ad6d90a8e615e83b2e619cfc806f28e7281"), 14, 294, {}, []),
              ("smp", "local", "smp/sampler", 150, 294, {"gain": "64.0", "thresh": "0.0"}, {}),
              ("seq", "local", "smp/seq", 150, 434, {"clickvol": "24.0"}, {"sampler": "smp"}),
              ("groove", "local", "smp/groove", 350, 434, {}, {"sampler": "smp", "seq": "seq"}),
              ("ctrl", "local", "smp/ctrl", 150, 520, {}, {"sampler": "smp", "seq": "seq", "groove": "groove", "storage": "store"}),
              ("store", "local", "smp/storage", 150, 600, {}, {"sampler": "smp", "seq": "seq", "groove": "groove", "sd": "sd"}),
              ("screen", "local", "smp/sampler screen", 252, 140, {},
               {"display": "oled", "ctrl": "ctrl", "sampler": "smp", "seq": "seq", "groove": "groove", "sd": "sd", "storage": "store"}),
              ("sd", "local", "smp/sd check", 252, 70, {}, {}),
              ("out", "local", "smp/out", 532, 294, {"cuetomain": 1}, {}),
              ("keythru", "local", "smp/key thru", 532, 490, {}, {"inch": 1, "outch": 1}),
              ("odfix", "local", "smp/din opendrain", 532, 574, {}, {})],
        nets=[(("in", "left"), [("smp", "inl")]),
              (("in", "right"), [("smp", "inr")]),
              (("smp", "left"), [("out", "left")]),             # samples + Line In monitor (SETTINGS)
              (("smp", "right"), [("out", "right")]),
              (("seq", "click"), [("out", "cue")]),
              (("ctrl", "cuemode"), [("out", "cuemode")]),
              (("ctrl", "mono"), [("out", "mono")]),
              (("ctrl", "edit"), [("keythru", "block")])]),
}
# the sampler under its own name (same definition as 15_sampler)
PATCHES["sampoloti"] = dict(PATCHES["15_sampler"])
PATCHES["sampoloti"]["comments"] = ["SAMPOLOTI - MPK mini sampler / groovebox for the Axoloti Core."] + PATCHES["15_sampler"]["comments"][1:]
# third-party copies: not syntax-checked (they need ChibiOS I2C headers and their own include files)
CHECK_SKIP = {"smp/oled tiar stack512"}
# ----------------------------------------------------------------------------------------------


HASHFILE = os.path.join(OUT, ".generated.json")


def load_hashes():
    try:
        return json.load(open(HASHFILE))
    except (OSError, ValueError):
        return {}


def save_hashes(h):
    json.dump(h, open(HASHFILE, "w"), indent=1, sort_keys=True)


def load_local(ref):
    src = open(os.path.join(LIB, ref + ".axo")).read()
    m = re.search(r'<obj\.normal ([^>]*)>(.*)</obj\.normal>', src, re.S)
    uuid = re.search(r'uuid="([^"]+)"', m.group(1)).group(1)
    return uuid, m.group(2), src


def param_xml(params, src):
    out = []
    for k, v in params.items():
        if isinstance(v, tuple):          # lib objects: (param type, value), e.g. ("frac32.u.map", "64.0")
            ptype, v = v
        else:
            ptype = re.search(r'<(\S+) name="%s"' % re.escape(k), src).group(1) if src else "bool32.tgl"
        out.append('         <%s name="%s" value="%s"/>' % (ptype, k, v))
    return "\n".join(out)


def attrib_xml(attribs, src):
    out = []
    for k, v in attribs.items():
        atype = re.search(r'<(\S+) name="%s"' % re.escape(k), src).group(1)
        key = {"spinner": "value", "objref": "obj", "table": "table"}.get(atype, "selection")
        out.append('         <%s attributeName="%s" %s="%s"/>' % (atype, k, key, v))
    return "\n".join(out)


def make(name, spec):
    """patch XML for one patch, with the @VERSION@ placeholder still in it"""
    lines = ['<patch-1.0 appVersion="1.1.0">']
    y = 14
    for c in spec["comments"]:
        lines.append('   <comment type="patch/comment" x="14" y="%d" text=%s/>' % (y, quoteattr(c)))
        y += 14
    for (oname, kind, ref, x, oy, params, attribs) in spec["objs"]:
        oy += y
        if kind == "local":
            uuid, body, src = load_local(ref)
            # include files ("./x.h") are resolved next to the patch for embedded objects: copy them there
            for inc in re.findall(r'<include>\./([^<]+)</include>', src):
                shutil.copy(os.path.join(LIB, os.path.dirname(ref), inc), os.path.join(OUT, inc))
            lines.append('   <patchobj type="patch/object" uuid="%s" name="%s" x="%d" y="%d">' % (uuid, oname, x, oy))
            lines.append("      <params>\n%s\n      </params>" % param_xml(params, src) if params else "      <params/>")
            lines.append("      <attribs>\n%s\n      </attribs>" % attrib_xml(attribs, src) if attribs else "      <attribs/>")
            lines.append('      <object id="patch/object" uuid="%s">%s</object>' % (uuid, body))
            lines.append("   </patchobj>")
        else:
            otype, uuid = ref
            lines.append('   <obj type="%s" uuid="%s" name="%s" x="%d" y="%d">' % (otype, uuid, oname, x, oy))
            lines.append("      <params>\n%s\n      </params>" % param_xml(params, None) if params else "      <params/>")
            if attribs:
                lines.append("      <attribs>")
                for tag, an, key, val in attribs:
                    lines.append('         <%s attributeName="%s" %s="%s"/>' % (tag, an, key, val))
                lines.append("      </attribs>")
            else:
                lines.append("      <attribs/>")
            lines.append("   </obj>")
    if spec["nets"]:
        lines.append("   <nets>")
        for (so, sl), dests in spec["nets"]:
            lines.append("      <net>")
            lines.append('         <source obj="%s" outlet="%s"/>' % (so, sl))
            for do, dl in dests:
                lines.append('         <dest obj="%s" inlet="%s"/>' % (do, dl))
            lines.append("      </net>")
        lines.append("   </nets>")
    else:
        lines.append("   <nets/>")
    lines += ["   <settings>", "      <subpatchmode>no</subpatchmode>", "   </settings>",
              "   <notes><![CDATA[Generated by tools/build_patch.py - edit lib/objects/ and rebuild]]></notes>",
              "   <windowPos>", "      <x>100</x>", "      <y>100</y>", "      <width>800</width>",
              "      <height>500</height>", "   </windowPos>", "</patch-1.0>", ""]
    for (oname, kind, ref, x, oy, params, attribs) in spec["objs"]:
        if kind == "local":
            for refname in re.findall(r'<objref name="([^"]+)"', load_local(ref)[2]):
                if refname not in attribs:
                    sys.exit("ERROR %s: object '%s' needs attribute '%s' (objref)" % (name, oname, refname))
    return "\n".join(lines)


VERSION_FILE = os.path.join(ROOT, "VERSION")
VERSION_STR = "0.0.0"


def update_version():
    """sampoloti vX.Y.Z: --major / --minor bump by hand; otherwise the patch number goes up whenever the generated
    sampoloti patch changes (hash of the patch with the placeholder, stored in .generated.json)"""
    global VERSION_STR
    ver = open(VERSION_FILE).read().strip() if os.path.exists(VERSION_FILE) else "1.0.1"
    major, minor, patch = (int(x) for x in ver.split("."))
    src = hashlib.sha256(make("sampoloti", PATCHES["sampoloti"]).encode()).hexdigest()
    hashes = load_hashes()
    last = hashes.get("_version_src")
    if "--major" in sys.argv:
        major, minor, patch = major + 1, 0, 0
    elif "--minor" in sys.argv:
        minor, patch = minor + 1, 0
    elif last is not None and last != src:
        patch += 1
    VERSION_STR = "%d.%d.%d" % (major, minor, patch)
    if VERSION_STR != ver or last != src:
        print("version", VERSION_STR if VERSION_STR == ver else "%s -> %s" % (ver, VERSION_STR))
    open(VERSION_FILE, "w").write(VERSION_STR + "\n")
    hashes["_version_src"] = src
    save_hashes(hashes)


def build(name, spec):
    path = os.path.join(OUT, name + ".axp")
    content = make(name, spec).replace("@VERSION@", VERSION_STR)
    # never clobber a patch that was edited/saved in Ksoloti since we last generated it
    hashes = load_hashes()
    if os.path.exists(path):
        current = hashlib.sha256(open(path, "rb").read()).hexdigest()
        identical = current == hashlib.sha256(content.encode()).hexdigest()
        if not identical and hashes.get(name) != current and "--force" not in sys.argv:
            print("SKIP  %s (changed outside build_patch.py; save your version under another name or use --force)"
                  % os.path.relpath(path, ROOT))
            return
    open(path, "w").write(content)
    hashes[name] = hashlib.sha256(content.encode()).hexdigest()
    save_hashes(hashes)
    import xml.dom.minidom
    xml.dom.minidom.parse(path)
    print("built", os.path.relpath(path, ROOT))


STUBS = r"""#include <stdint.h>
#include <string.h>
#include <math.h>
#include "midi.h"
extern "C" void LogTextMessage(const char*, ...);
extern "C" int chsnprintf(char*, size_t, const char*, ...);
extern void ADAU1961_WriteRegister(uint16_t, uint8_t);
extern int32_t sin_q31(int32_t);
#define BUFSIZE 16
extern int32_t AudioOutputLeft[BUFSIZE], AudioOutputRight[BUFSIZE];
#define __SSAT(x, n) (x)
/* ChibiOS (3.x with 2.x compatibility names, as used by Ksoloti objects) */
typedef int32_t msg_t; typedef msg_t (*tfunc_t)(void *); struct Thread; typedef struct Thread Thread;
typedef uint32_t systime_t;
#define MSG_OK 0
#define NORMALPRIO 64
#define CH_CFG_ST_FREQUENCY 10000
#define WORKING_AREA(s, n) uint8_t s[(n) + 64]
Thread *chThdCreateStatic(void *, unsigned, int, tfunc_t, void *); void chThdTerminate(Thread *);
msg_t chThdWait(Thread *); bool chThdShouldTerminate(void); void chThdExit(msg_t);
void chThdSleepMilliseconds(int); systime_t chVTGetSystemTimeX(void); void chSysLock(void); void chSysUnlock(void);
struct GPIO_TypeDef; extern GPIO_TypeDef *GPIOG, *GPIOA; void palSetPadMode(GPIO_TypeDef *, int, uint32_t);
bool palReadPad(GPIO_TypeDef *, int);
#define SW2_PORT GPIOA
#define SW2_PIN 10
/* FatFs R0.10b + Ksoloti sdcard.h */
typedef uint32_t DWORD; typedef uint8_t BYTE; typedef unsigned UINT; typedef char TCHAR;
typedef enum { FR_OK = 0, FR_DISK_ERR, FR_INT_ERR, FR_NOT_READY, FR_NO_FILE, FR_NO_PATH, FR_INVALID_NAME,
  FR_DENIED, FR_EXIST, FR_INVALID_OBJECT, FR_WRITE_PROTECTED, FR_INVALID_DRIVE, FR_NOT_ENABLED,
  FR_NO_FILESYSTEM } FRESULT;
typedef struct { BYTE fs_type; BYTE csize; } FATFS;
FRESULT f_getfree(const TCHAR *, DWORD *, FATFS **); FRESULT f_mkfs(const TCHAR *, BYTE, UINT);
FRESULT f_mkdir(const TCHAR *);
typedef struct { DWORD fptr; } FIL;
typedef struct { DWORD fsize; uint16_t fdate; uint16_t ftime; BYTE fattrib; TCHAR fname[13]; TCHAR *lfname; UINT lfsize; } FILINFO;
typedef struct { DWORD index; } DIR;
FRESULT f_opendir(DIR *, const TCHAR *); FRESULT f_closedir(DIR *); FRESULT f_readdir(DIR *, FILINFO *);
#define AM_HID 0x02
#define AM_DIR 0x10
#define FA_READ 0x01
#define FA_OPEN_EXISTING 0x00
#define FA_WRITE 0x02
#define FA_CREATE_ALWAYS 0x08
#define f_tell(fp) ((fp)->fptr)
FRESULT f_open(FIL *, const TCHAR *, BYTE); FRESULT f_close(FIL *); FRESULT f_read(FIL *, void *, UINT, UINT *);
FRESULT f_write(FIL *, const void *, UINT, UINT *); FRESULT f_lseek(FIL *, DWORD); FRESULT f_unlink(const TCHAR *);
FRESULT f_rename(const TCHAR *, const TCHAR *); FRESULT f_stat(const TCHAR *, FILINFO *);
extern bool fs_ready; void sdcard_attemptMountIfUnmounted(void); void sdcard_unmount(void);
#define PAL_MODE_ALTERNATE(n) ((n) << 7)
#define PAL_STM32_OTYPE_OPENDRAIN 4
#define PAL_STM32_OTYPE_PUSHPULL 0
#define PAL_STM32_PUDR_PULLUP 32
struct I2CDriver; extern I2CDriver I2CD1;
msg_t i2cMasterTransmitTimeout(I2CDriver *, uint8_t, const uint8_t *, int, uint8_t *, int, int);
void i2cAcquireBus(I2CDriver *); void i2cReleaseBus(I2CDriver *);
"""

CNAME = lambda n: re.sub(r'\W', '_', n.replace('_', '__'))   # Ksoloti: '_' -> '__', other non-word chars -> '_'


def object_class(ref, cls):
    """C++ class text for one object (stub i/o, attribute defaults), plus the include lines it needs."""
    _, _, src = load_local(ref)
    code = lambda t: (re.search(r'<code\.%s><!\[CDATA\[(.*?)\]\]>' % t, src, re.S) or [None, ""])[1]
    name = CNAME
    members = []
    for sec, prefix in (("inlets", "inlet_"), ("outlets", "outlet_"), ("displays", "disp_"), ("params", "param_")):
        m = re.search(r'<%s>(.*?)</%s>' % (sec, sec), src, re.S)
        body = m.group(1) if m else ""
        for n in re.findall(r'<[\w.]+ name="([^"]+)"', body):
            members.append("int32_t %s%s;" % (prefix, name(n)))
        for n in re.findall(r'<charptr32 name="([^"]+)"', body):
            members = [x for x in members if x != "int32_t %s%s;" % (prefix, name(n))]
            members.append("char *%s%s;" % (prefix, name(n)))
        for n in re.findall(r'<frac32buffer[.\w]* name="([^"]+)"', body):
            members = [x for x in members if x != "int32_t %s%s;" % (prefix, name(n))]
            members.append("int32_t %s%s[BUFSIZE];" % (prefix, name(n)))
    defs, undefs, objrefs = ["#define attr_parent %s" % cls], ["#undef attr_parent"], []
    m = re.search(r'<attribs>(.*?)</attribs>', src, re.S)
    ab = m.group(1) if m else ""
    for n, d in re.findall(r'<spinner name="([^"]+)"[^>]*DefaultValue="([^"]+)"', ab):
        defs.append("#define attr_%s %s" % (name(n), d)); undefs.append("#undef attr_%s" % name(n))
    for n, body in re.findall(r'<combo name="([^"]+)">(.*?)</combo>', ab, re.S):
        first = re.search(r'<CEntries>\s*<string>([^<]*)</string>', body).group(1)
        defs.append("#define attr_%s %s" % (name(n), first)); undefs.append("#undef attr_%s" % name(n))
    objrefs = re.findall(r'<objref name="([^"]+)"', ab)
    incs = ['#include "%s"' % os.path.join(LIB, os.path.dirname(ref), i[2:] if i.startswith("./") else i)
            for i in re.findall(r'<include>([^<]+)</include>', src)]
    txt = "\n".join(defs) + "\nclass %s { public:\n" % cls + "\n".join(members) + code("declaration")
    txt += "\nvoid Init(){" + code("init") + "}\nvoid dsp(){" + code("krate") + "}\n"
    txt += "void MidiInHandler(midi_device_t dev, uint8_t port, uint8_t status, uint8_t data1, uint8_t data2){"
    txt += code("midihandler") + "}\nvoid Dispose(){" + code("dispose") + "}\n};\n" + "\n".join(undefs) + "\n"
    return txt, incs, objrefs


# objects referenced through an objref attribute, for the syntax check: object -> {attribute: referenced object}
CHECK_OBJREFS = {
    "smp/oled demo screens": {"display": "smp/oled gfx"},
    "smp/seq": {"sampler": "smp/sampler"},
    # order matters: referenced objects first (seq itself uses attr_sampler)
    "smp/groove": {"sampler": "smp/sampler", "seq": "smp/seq"},
    "smp/storage": {"sampler": "smp/sampler", "seq": "smp/seq", "groove": "smp/groove", "sd": "smp/sd check"},
    "smp/ctrl": {"sampler": "smp/sampler", "seq": "smp/seq", "groove": "smp/groove", "sd": "smp/sd check", "storage": "smp/storage"},
    "smp/sampler screen": {"display": "smp/oled gfx", "sampler": "smp/sampler", "seq": "smp/seq", "groove": "smp/groove", "sd": "smp/sd check",
                           "storage": "smp/storage", "ctrl": "smp/ctrl"},
}


def check(ref):
    """Compile an object (and the objects it references) as C++ classes with stub i/o: arm g++ -fsyntax-only."""
    parts, incs = [], []
    for i, (attr, dep) in enumerate(CHECK_OBJREFS.get(ref, {}).items()):
        txt, inc, _ = object_class(dep, "D%d" % i)
        parts.append(txt + "D%d g_ref%d;\n#define attr_%s g_ref%d\n" % (i, i, CNAME(attr), i))
        incs += inc
    txt, inc, _ = object_class(ref, "T")
    parts.append(txt + "T t;\n")
    incs += inc
    cpp = STUBS + "\n".join(dict.fromkeys(incs)) + "\n" + "\n".join(parts)
    with tempfile.NamedTemporaryFile("w", suffix=".cpp", delete=False) as f:
        f.write(cpp)
    gxx = os.path.join(KSO, "platform_linux_x64", "bin", "arm-none-eabi-g++")
    r = subprocess.run([gxx, "-mcpu=cortex-m4", "-mthumb", "-mfloat-abi=hard", "-mfpu=fpv4-sp-d16", "-std=gnu++11", "-Wall", "-Wno-unused-variable",
                        "-fsyntax-only", "-I", os.path.join(KSO, "firmware"), f.name], capture_output=True, text=True)
    os.unlink(f.name)
    print(("ok   " if r.returncode == 0 else "FAIL ") + ref)
    if r.stderr:
        print(r.stderr)
    return r.returncode == 0


if __name__ == "__main__":
    update_version()
    for n, s in PATCHES.items():
        build(n, s)
    if "--check" in sys.argv:
        refs = sorted({o[2] for s in PATCHES.values() for o in s["objs"] if o[1] == "local"} - CHECK_SKIP)
        sys.exit(0 if all([check(r) for r in refs]) else 1)
