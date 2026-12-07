# VST Plug-Ins

Bill Goyette's home-built VST3 effects, written with [JUCE](https://juce.com).
Each plug-in lives in its own folder under `plugins/`, and one shared build makes all of them.

| Plug-in | What it does |
|---|---|
| [Acoustic Conditioner](plugins/AcousticConditioner) | Tone shaping for DI (piezo or magnetic) or condenser-mic'd acoustic guitar, with Auto Learn, source voicing, tamers, EQ, saturation, exciter and compression |
| [Cross Delay](plugins/CrossDelay) | Tempo-synced stereo dual delay with cross-feedback, modulation, dirt and damping |
| [Four Line Delay](plugins/FourLineDelay) | Two tempo-synced series delay paths (L/R) with cross-feed, Analog / Digital / Tape types and modulation |
| [Twelve Machine Delay](plugins/TwelveMachineDelay) | Twelve delay machines (Digital, Dual, Pattern, Reverse, Ice, Duck, Swell, Trem, Filter, Lo-Fi, Tape, Bucket) with one pedal-style control set |
| [Echo Bank](plugins/EchoBank) | 30 delay models (MkII + Legacy banks) and 15 reverbs with pre/parallel/post routing, in the DL4 MkII layout |
| [Vocal Strip](plugins/VocalStrip) | All-in-one vocal channel: mic correction, HPF, gate, peak comp, EQ, de-esser, leveling comp (both comps with parallel mix), exciter, doubler, tempo-synced delay, slapback and reverb (series / parallel, ducking), Mic / Voice / Style setups, and Learn, which fits the setup to your take |
| [Harmony Prep](plugins/HarmonyPrep) | Makes harmonies pitch-shifted from the lead in Melodyne sound sung (clean notes, natural pitch movement and timing, lead's tone, quieter breaths), ready for ReSing. Lead goes in the sidechain |

## Getting the plug-ins (no compiler needed)

Every push to `main` builds the Windows VST3s on GitHub.

1. Open the **Actions** tab, click the latest green **Build plug-ins** run.
2. Under **Artifacts**, download **VST3-Windows** and unzip it.
3. Copy each `.vst3` folder (e.g. `Acoustic Conditioner.vst3`, `Cross Delay.vst3`, `Four Line Delay.vst3`, `Twelve Machine Delay.vst3`, `Echo Bank.vst3`, `Vocal Strip.vst3`, `Harmony Prep.vst3`) into
   `C:\Program Files\Common Files\VST3\`.
4. In Fender Studio Pro, rescan plug-ins. It shows up under the vendor **Bill Goyette**.

You can also start a build by hand: Actions → Build plug-ins → **Run workflow**.

## Building locally (optional)

Needs CMake 3.22+ and Visual Studio 2022 (Desktop C++ workload).

```
cmake -S . -B build -A x64
cmake --build build --config Release
```

JUCE 8.0.4 is downloaded automatically during the first configure.

## Adding another plug-in

Make `plugins/NewThing/` with its own `CMakeLists.txt` and `Source/`, give it a unique
4-character `PLUGIN_CODE`, and add `add_subdirectory(plugins/NewThing)` to the top-level `CMakeLists.txt`.
