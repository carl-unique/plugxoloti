<p align="center"><img src="assets/logo.svg" alt="Plugxoloti" width="640"></p>

# Plugxoloti

A modular patcher in the style of the Axoloti/Ksoloti editor, as a plugin and a standalone app for Windows, Linux and Mac. It opens Axoloti patches (`.axp`, `.axs`, `.axh`) and modules (`.axo`).

<p align="center"><img src="assets/screenshot.png" alt="The standalone app playing the demo patch 303.axp: a step sequencer drives an acid synthesizer voice" width="900"></p>

| | Windows | Linux | Mac |
|---|---|---|---|
| Instrument and effect | VST3, LV2, CLAP | VST3, LV2, CLAP | VST3, LV2, CLAP, AU |
| Standalone app | yes, with ASIO | yes, ALSA and JACK | yes, Core Audio |

About 3,000 modules and nearly 800 patches are included, among them the Axoloti factory library, its demos and tutorials, and the community's contributions.

**Version 0.1.0 is a first pre-release.** A test program compiled and played all included modules and patches on Windows and Linux. The Mac version passes the automatic tests, but nobody has tried it by hand in a DAW yet. If something does not work, please open an [issue](https://github.com/carl-unique/plugxoloti/issues).

## Install
Download from the [releases](https://github.com/carl-unique/plugxoloti/releases): one package per system has everything; the smaller files have only one kind (VST3, LV2, CLAP, AU or the app). Unpack it, copy the plugins to the folder below and let your DAW scan again. `Plugxoloti` is the instrument, `Plugxoloti FX` the effect. The app runs from any folder.

| | Windows | Linux | Mac |
|---|---|---|---|
| VST3 | `C:\Program Files\Common Files\VST3` | `~/.vst3` | `~/Library/Audio/Plug-Ins/VST3` |
| CLAP | `C:\Program Files\Common Files\CLAP` | `~/.clap` | `~/Library/Audio/Plug-Ins/CLAP` |
| LV2 | `%APPDATA%\LV2` | `~/.lv2` | `~/Library/Audio/Plug-Ins/LV2` |
| AU | | | `~/Library/Audio/Plug-Ins/Components` |

Nothing else is needed: the modules and patches are inside each file (about 10 MB of it) and are unpacked at the first start. To begin, click **Open** and choose a demo, for example `demos/sequencing/303.axp`.

**On Windows** the files are not signed. If Windows stops the app at the first start, choose More info > Run anyway.

**On Linux** the released files need glibc 2.38 or newer: Ubuntu 24.04, Debian 13, Fedora 39 or later. On an older system, build it there.

**On a Mac** the files are not signed by a registered developer, so macOS blocks them at first. After copying them to their place, run `xattr -dr com.apple.quarantine <file>` in the Terminal. Modules are compiled while you work, so a DAW must allow plugins to do that; the standalone app always can.

## Where things are
Everything is in one folder; the **Library** button opens it. Windows: `%APPDATA%/Plugxoloti`. Linux: `~/.config/Plugxoloti`. Mac: `~/Library/Application Support/Plugxoloti`. The environment variable `PLUGXOLOTI_HOME` can name another one.

| Folder or file | Content |
|---|---|
| `library/` | bundled modules and patches; sources and licences are in `SOURCES.txt` |
| `modules/` | your own modules (`.axo`); the subfolder becomes part of the name |
| `patches/` | where Save starts |
| `sdcard/` | stands in for the SD card. Files a patch deletes move to `sdcard-deleted` |
| `library-changed/` | your versions of bundled files after "Put the originals back" |
| `approved-code.txt` | code you approved |
| `library.txt` | optional: the path of another library folder to use. It is not updated automatically |

- **Repair** (Library > Repair the bundled modules and patches) restores missing files. Files you changed are listed and kept; you can then choose to put the originals back. Files you added are never touched.
- **Update:** a newer Plugxoloti adds new files and renews bundled files you did not change. It does not bring back files you deleted.
- **After adding modules:** Library > Load new and changed modules. No restart needed.

## Using it
- **Add a module:** double-click the canvas, or press `N`. **Cable:** drag from port to port.
- **Edit a module's code:** double-click its title. `Ctrl+Enter` applies; only that module is compiled, in memory, in milliseconds. Changing cables never compiles anything.
- **Controls panel:** add knobs, sliders, buttons and toggles, or right-click any module knob. Each control is a DAW parameter ("Control 1-64") and can learn a MIDI controller or key. The module `ctrl/macro` turns a control into a signal you can cable.
- **MIDI... button:** opens a MIDI input or output directly, in addition to what the DAW sends.
- **Board pins:** a patch's analog inputs appear as knobs, digital inputs as buttons, digital outputs as lamps.
- **Stop:** the red button, or `Ctrl+.`, silences everything and unloads all modules. Start loads the patch afresh.
- **Code that is not verified** does not run until you approve it. Verified are only the bundled modules in `plugxoloti`, `factory`, `ksoloti` and `contrib`, and only while their content is exactly as shipped. Code inside a patch, `community/` modules, your own files and changed files ask. A page shows the full code of each module and marks the places worth checking. An approval is valid for exactly this code. The same page asks before a patch uses the network.
- **Show code:** right-click a module. Library modules that consist of a patch, such as `TSG/fx/tapedelay`, open as a patch.
- **Audio between instances:** `link/audio send` and `link/audio receive` (32 stereo channels) connect plugins, effects and several standalone apps on one computer. Examples: `library/patches/plugxoloti/`.
- **Audio between computers:** `link/udp send` and `link/udp receive`. Type the name or IP address of the receiving computer into the sender and use the same port on both sides. Windows may ask once whether Plugxoloti may receive.
- **Display:** a patch that drives an SSD1306 or SH1106 OLED gets a screen on the canvas. Drag it, pull its corner to resize, right-click for colours. The Screen button hides it.
- **CV between instances:** `cv/send` and `cv/receive` (64 channels) connect all running copies: plugins, effects and the app. `cv/in` and `cv/out` use the plugin's eight CV inputs/outputs if your DAW can route them.
- **Standalone audio:** Options > Audio/MIDI Settings > Audio device type, on Windows for example ASIO.

## Limits
- 55 patches and modules of the Axoloti contrib library need sample or MIDI files. Neither these files nor the patches are included.
- Approved module code runs as native code without a sandbox: it can do whatever your DAW can do. The check marks suspicious places, but it cannot prove that code is harmless.
- Stop cannot interrupt a module that hangs in an endless loop.
- Modules and patches that do not load or that crash are left out; `library/EXCLUDED.txt` names each one with the reason. Most need board hardware, or a module or header that its author did not publish.
- Modules for SPI, PWM, DAC, serial and I2C (except OLED displays), and those in `library/unsupported.txt`, are hidden in the browser. Patches that use them still load.
- The board's modulation table (a knob's list of modulation sources) and the presets inside a patch do not exist here: patches that use them load and play without them.
- A module can read or write memory that is not its own. A little beyond its own data does no harm, as on the board; far beyond can crash the DAW.
- `cv/receive` delays the signal by about one audio buffer.
- `link/audio receive`: no more than one buffer inside a DAW. Between two programs about the buffers of both plus a few ms, over the network a few ms more. If you hear gaps, set a larger `reserve`.
- The network link is uncompressed (about 3 Mbit/s) and not encrypted. When a DAW exports faster than real time, links to other programs or computers do not work.
- The instrument plugin has its audio input as a side chain, which the DAW switches on. The effect and the app always have an input.
- Background threads of a module pause while the DAW's audio is off.
- Variables that a module never sets start at 0. On the board they hold whatever was in memory before.

## Building
You need Git and a compiler. Python is needed only if CMake or Ninja is missing.

- **Windows:** Visual Studio with "Desktop development with C++" (tested with 2026).
- **Linux:** GCC 13 or newer and the packages listed in `.github/workflows/build.yml`.
- **Mac:** a current Xcode.

1. `setup.bat` (Linux and Mac: `bash setup.sh`) downloads JUCE and clap-juce-extensions in the tested versions into `.tools` and applies `tools/juce-cv-flag.patch` (marks the CV buses as control voltage in VST3).
2. `build.bat` (`bash build.sh`) builds everything. `build.bat PlugxolotiSynth_CLAP PlugxolotiFX_CLAP` builds only the CLAP versions. The results are in `build/PlugxolotiSynth_artefacts/Release`, `PlugxolotiFX_artefacts` and `PlugxolotiApp_artefacts`.
3. `bash tools/package.sh` puts them in `dist/`: one archive with everything and one for each kind.

`tools/packlib.cpp` packs `library/` into the binaries; `library/axoloti_sampler` is not packed.

**Tests**
- `plugtest <folder> [library|trust|language|link|oled|stop|main]`: plugin and UI, saves screenshots. The parts can run side by side; `link` is best run alone.
- `plugtest --asio`: lists ASIO drivers (Windows).
- `plxtest compile [?]<folder>...`: compiles every module (`?` for community modules). A module that refers to another one is compiled together with a suitable one. `PLX_REPORT=<file>` writes the result of each module as a table, `PLX_FAILLIST=<file>` only the failures.
- `plxtest run <that table> <first> <last> <folder>...`: runs the modules: alone, with ordinary signals, with extreme ones. A crash ends the program; the last line names the module.
- `plxtest render <file with library folders> <folder for WAV files, or -> <patch>...`: plays patches and lists what did not load. `PLX_RUN_PATCH_CODE=1` also runs code that comes with the patches.
- `plxtest source <module> <folder>...`: shows the C code a module becomes.
- `plxtest sd <empty folder>`, `plxtest cv send|receive <seconds>`.

**GitHub Actions**
`.github/workflows/build.yml` builds and tests every push to `main` and every pull request on Windows, Linux and Mac. The results are under Actions > the run > Artifacts. A tag such as `v0.1.0` also creates a draft release with all files, marked as a pre-release. The tag must fit the version in `CMakeLists.txt`.

## Sources and credits
None of the third-party modules and patches were changed. The commit is the exact version they were taken from.

**Modules and patches**

| Source | Used in `library/` | Licence |
|---|---|---|
| [axoloti/axoloti-factory](https://github.com/axoloti/axoloti-factory) (`78cb74b`) | `factory/`, `patches/demos`, `patches/tutorials` | GPL-3.0 |
| [axoloti/axoloti-contrib](https://github.com/axoloti/axoloti-contrib) (`798166f`) | `contrib/`, `patches/contrib` | stated in each module: mostly BSD, also LGPL, GPL, MIT and CC0 |
| [ksoloti/ksoloti-objects](https://github.com/ksoloti/ksoloti-objects) (`0ee0fd1`) | `ksoloti/`, `patches/ksoloti` | GPL-3.0 |
| [ksoloti/ksoloti-contrib](https://github.com/ksoloti/ksoloti-contrib) (`8658963`) | `community/`: `a_cap`, `altcircuits`, `kso`, `rec`; patches | GPL-3.0 |
| [ndlopes-github/axoloti-playground](https://github.com/ndlopes-github/axoloti-playground) (`b141d95`) | `community/dev`; patches | MIT |
| [scjurgen/axoloti-guitar-amp](https://github.com/scjurgen/axoloti-guitar-amp) (`51dccaf`) | `community/`: delay, reverb, filter and mixer modules; one patch | MIT |
| [SmashedTransistors/PrototypingOnTheAxoloti](https://github.com/SmashedTransistors/PrototypingOnTheAxoloti) (`b34dce3`) | `community/SmashedTransistors` | LGPL, stated in each module; `sineft.h` has its own terms |
| [sebiik/community.axoloti.com.backup](https://github.com/sebiik/community.axoloti.com.backup), uploads of the Axoloti forum | `community/`: `smoothgate`, `smoothgate8`, `dynamic counter` | BSD, stated in each module |
| [OVNI-CODE/Axoloti-Analogue-Monophonic-Synth-](https://github.com/OVNI-CODE/Axoloti-Analogue-Monophonic-Synth-) (`801bbae`) | patches | GPL-3.0 |
| [antonelse/axoloti-patches](https://github.com/antonelse/axoloti-patches) (`9394d48`) | patches | GPL-3.0 |
| [maceq687/axoloti](https://github.com/maceq687/axoloti) (`398200e`) | patches | GPL-3.0 |
| [michaeldonovan/SynthGuitar](https://github.com/michaeldonovan/SynthGuitar) (`9e1f37a`) | patches | MIT |
| [sabeiro/viudi-axoloti](https://github.com/sabeiro/viudi-axoloti) (`ff0d729`) | patches | GPL-3.0 |
| [sangibeaud/axoloti-patches](https://github.com/sangibeaud/axoloti-patches) (`1ae60db`) | patches | CC0-1.0 |
| Written for Plugxoloti | `plugxoloti/`, `patches/plugxoloti` | GPL-3.0 |
| sampoloti, a sampler for the Axoloti board | `axoloti_sampler/` | BSD; its `oled tiar` module is LGPL, the 5x7 font comes from X11 (public domain) |

Community patches are in `patches/community/<name>`, each with the licence file of its repository.

**Authors of the modules**, as named in the files: Johannes Taelman, Remco van der Most, Smashed Transistors (Thierry Rochebois), Robert Schirmer, Are Leistad, Sputnki, Ksoloti, Jaffasplaffa, Mark Harris, Philoop, Simon Iten, Paul, Albert van der Zee, Mattilyn Mattroe, JLS, Oscar Abraham, Jürgen Schwietering, Johannes Elliesen, Jan Vantomme, AndyCap, Ricard Wanderlof, Jérôme Burlando, Jason Harris, Gavin, toneburst, Jan Hofmann, Phil Julian, Peter Witzel, Jeppe Rasmussen, Djeremaille, Alt Circuits and others. Each `.axo` file names its author and licence.

Some modules contain code by other projects, for example Mutable Instruments (Émilie Gillet, MIT) and [Dexed](https://github.com/asb2m10/dexed) (GPL-3.0).

**Code**

| Source | Used for | Licence |
|---|---|---|
| [axoloti/axoloti](https://github.com/axoloti/axoloti), [ksoloti/ksoloti](https://github.com/ksoloti/ksoloti) (`27530cd`) | oscillators, filters and tables in `third_party/axoloti_dsp`; the patch and module format | GPL-3.0 |
| [vnmakarov/mir](https://github.com/vnmakarov/mir) (`ed184d2`) | C compiler in `third_party/mir`; changes: compiled code cannot open files, all data of a module lies in one block with free space around it, the bits of a float can be read as an integer (`*(int*)&f`), and ARM64 accepts shifts by a negative constant | MIT |
| Mutable Instruments Braids, Clouds, Elements, Rings, Streams, Warps by Émilie Gillet, from the firmware of [ksoloti/ksoloti](https://github.com/ksoloti/ksoloti) (`27530cd`) | `third_party/mutable_instruments`, compiled into the plugin because they are C++ templates; changes: delay lines keep their memory in the object, and the samples of Elements are built in | MIT |
| [JUCE](https://github.com/juce-framework/JUCE) 9.0.7 (`2c30378`) | plugin formats, audio, UI. Contains the VST3, LV2 and ASIO SDKs | AGPL-3.0; the ASIO SDK is used under GPL-3.0 |
| [clap-juce-extensions](https://github.com/free-audio/clap-juce-extensions) (`b37119e`) | CLAP version | MIT |

The logo was drawn for this project.

## Licence
GPL-3.0, see `LICENSE`. The Axoloti and Ksoloti code and modules are GPL-3.0, so anything distributed from this project must be too. "Axoloti" and "Ksoloti" are the names of their projects; Plugxoloti is not connected with them.

---
<sub>Most of the recoding and transpiling work was done by Claude Opus 5.6.</sub>

I used my last tokens (before departing with patriot LLMs), to create a remnant out of what Johannes Taelman and the community did. I bought multiple Axoloti's and i fooled around alot with them when i was studying, till i got distracted by work (and hobbyist music was not the sole driver anymore). I hope that future kids can fool around with what was created, in a virtual way. And for the ones who have Ksoloti or Axoloti hardware laying around, to re-use it there on the road. 
