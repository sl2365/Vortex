# Vortex

<div align="center">

[![Release](https://img.shields.io/github/v/release/sl2365/Vortex?style=for-the-badge-square&logo=github&logoColor=white&color=008B8B)](https://github.com/sl2365/Vortex/releases/latest/download/Vortex.rar)
[![Release Date](https://img.shields.io/github/release-date/sl2365/Vortex?style=for-the-badge-square&logo=github&logoColor=white&color=yellow)](https://github.com/sl2365/Vortex/releases)
[![Latest Asset Downloads](https://img.shields.io/github/downloads/sl2365/Vortex/latest/Vortex.rar?style=for-the-badge-square&logo=github&logoColor=white&label=downloads-latest&displayAssetName=false&color=blue)](https://github.com/sl2365/Vortex/releases/latest)
[![Total Downloads](https://img.shields.io/github/downloads/sl2365/Vortex/total?style=for-the-badge-square&logo=github&logoColor=white&label=downloads-total&color=blue)](https://github.com/sl2365/Vortex/releases)

</div>

![Vortex](Resources/Vortex.jpg)

Vortex is a Windows x64 VST3 modulation effect that combines **Chorus, Phaser, Flanger, Vocal Doubler, Ensemble, Rotary, Tremolo, Auto Pan, Vibrato, Dimension, Ring Mod, Stutter and Pumper** in one plug-in. Use an individual effect for traditional modulation, or enable several at once to build layered textures. Each effect has its own controls, on/off switch, live modulation guide and level, while a shared 32-step parameter sequencer offers more elaborate rhythmic movement.

The interface is designed for immediate adjustment: the four original effects remain visible together on FX page 1, while pages 2–4 provide the additional engines, and the more powerful modulation and gate tools can be opened when needed. Click the Vortex logo for a zoom menu offering **75% to 300%**, in 25% increments. Manual window resizing is also supported; the selected size is saved for later use.

Credits: Many thanks to Artvera for the logo.

## Requirements

- Windows x64
- A 64-bit VST3 host
- A writable VST3 folder if Vortex's portable settings, presets and sequences are to remain beside the plug-in

## Getting started

1. Load Vortex as an audio effect on a track in your VST3-compatible Windows DAW.
2. Switch on **CHORUS**, **PHASER**, **FLANGER** or **DOUBLER** using the amber LED at the top-left of its panel. Switch the other effects off to hear one at a time.
3. Set the main **MIX** control to **0%** (equal dry/wet) as a starting point, and use **OUT** to adjust overall output level.
4. Turn **RATE** and **DEPTH** to explore the modulation. Chorus, Phaser and Flanger also have a **WAVE** knob to choose the movement shape.
5. Enable additional effects and adjust their **LEVEL** knobs on the FX 4 mixer. Choose **FX 1**, **2**, **3** or **4** using the radio selector beside the logo. All enabled engines remain active, including those on hidden pages. Open the sequencer when you want programmed changes.

Chorus, Phaser, Flanger, Doubler, Ensemble, Rotary, Vibrato, Dimension and Ring Mod run in parallel. Tremolo, Auto Pan, Stutter and Pumper are wet-bus inserts, in that order, so other enabled effects cannot fill in their gain or stereo modulation. The main MIX sets the overall dry/wet balance. For full tremolo silence and hard-left/right Auto Pan, set MIX to 100%; lower MIX values deliberately retain unmodulated dry signal. Individual LEVEL controls adjust their effect's processed sound.

## The original four effects

### Chorus

Adds moving, layered copies of the original sound. Use it for subtle width, lush ensembles or stronger swirling modulation.

| Control | What it does |
|---|---|
| **RATE** | Sets modulation speed, from 0.01 to 10 Hz. |
| **DEPTH** | Sets delay-time modulation, from 0 to 24 ms. |
| **FEEDBK** | Adds regeneration, from 0 to 100%, for more pronounced modulation. |
| **WIDTH** | Sets stereo width, from 0 to 200%. |
| **VOICES** | Selects 1 to 8 chorus voices; more voices can produce a denser, wider sound. |
| **PRE DLY** | Sets the starting delay, from 0 to 50 ms. |
| **WAVE** | Selects one of eight LFO shapes. |

For a gentle chorus, begin with low Feedback and moderate Rate and Depth. For a bigger ensemble, increase Voices and Width before adding Feedback.

### Phaser

Creates moving frequency cancellations and peaks. It can produce a subtle sweep or more pronounced resonant movement.

| Control | What it does |
|---|---|
| **RATE** | Controls the speed of the frequency sweep. |
| **DEPTH** | Controls how far the sweep travels. |
| **FEEDBK** | Adds positive or negative feedback, from -90% to +90%. |
| **SPREAD** | Sets left/right LFO phase difference, from 0 to 180 degrees. |
| **STAGES** | Selects the phaser's all-pass stages (2 to 12 poles). |
| **FREQ** | Sets the centre frequency, from 75 Hz to 7.5 kHz. |
| **WAVE** | Selects one of eight LFO shapes. |

Start with a slow Rate and moderate Depth. Increase Feedback to accentuate the effect, or adjust FREQ to move the sweep into a different frequency region.

### Flanger

Uses a short, changing delay to generate a sweeping comb-filter effect. It can range from mild movement to pronounced metallic resonance.

| Control | What it does |
|---|---|
| **RATE** | Controls sweep speed. |
| **DEPTH** | Controls delay-time sweep depth. |
| **FEEDBK** | Sets negative or positive feedback, from -100% to +100%. |
| **PHASE** | Offsets the left/right LFOs, from 0 to 180 degrees. |
| **OFFSET** | Sets base delay time, from 0 to 12 ms, changing the comb-filter position. |
| **TONE** | Ranges from heavily low-pass filtered at 0% to unfiltered at 100%. |
| **WAVE** | Selects one of eight LFO shapes. |

Try changing OFFSET and TONE with Feedback raised to explore different resonances. Very high feedback can be intense, so monitor the output level.

### Doubler

Creates up to eight additional, independently moving voices. It is intended for thickening vocals, synths, guitars and other sounds, rather than precise, formant-preserving pitch correction.

| Control | What it does |
|---|---|
| **RATE** | Sets the speed of the pitch movement. |
| **DEPTH** | Sets the amount of pitch movement. |
| **TIGHT** | Adjusts how closely the simulated doubles follow the source. |
| **SPREAD** | Separates the voices across the stereo field. |
| **VOICES** | Selects 1 to 8 doubled voices. |
| **DETUNE** | Sets the maximum per-voice pitch difference from 0 to +/-36 cents. The knob displays cents; individual voices use different sharp/flat offsets and staggered pitch cycles for a fuller ensemble at high voice counts. |
| **TIMING** | Adds delay offsets, from 0 to 800 ms. |

For a natural double, start with several voices, moderate Spread and short Timing. Larger Timing settings can sound like distinct repeats rather than tightly layered performances.

## Waveforms and live modulation guides

Chorus, Phaser, Flanger, Tremolo, Auto Pan and Vibrato share eight **WAVE** choices: **Sine, Triangle, Sawtooth, Ramp, Exponential, Inverse Exponential, Random and Rounded Square**. Their individual RATE knobs control how quickly those waveforms move.

Each effect panel has a live modulation guide beside its heading. It measures the effect's actual timing or frequency behaviour; it is **not a level meter**:

- **Grey track:** The complete fixed display scale, which does not change when DEPTH changes.
- **Red section:** The available modulation range at the current settings. It usually becomes shorter as DEPTH decreases, and does not need to reach either end of the grey track.
- **Moving dots:** The current modulation positions. **Chorus displays one dot per active voice** (1–8), at the average of that voice's actual left and right delay times, or the single delay time in mono. **Doubler** shows the minimum and maximum active voice delay times; **Phaser and Flanger** show their left/right positions. The dots need not touch the red range's ends at every instant.

| Effect | What the grey track measures | Scale |
|---|---|---|
| **Chorus** | Delay time | 0–115 ms, linear |
| **Phaser** | All-pass sweep frequency | 25–12,000 Hz, logarithmic |
| **Flanger** | Short delay time | 0–18 ms, linear |
| **Doubler** | Delay time of the generated voices | 0–1,350 ms, logarithmic-style (`log1p`) |

The red section is the expected delay/frequency span from the current settings, rather than a historical record of all positions reached. For Doubler it also accounts for the read-head positions used while timing and detuning changes are crossfaded. An effect may legitimately use only part of its fixed scale even at maximum DEPTH, because its other controls (such as PRE DLY, OFFSET, FREQ or TIMING) also determine the range.

When an effect is switched off, its guide becomes a stationary grey track without live dots.

## Switching and balancing effects

The **amber LED** in each panel switches that effect on or off. When an effect is off, its knobs and readouts are **dimmed but still adjustable**. This lets you prepare a different sound while the effect is silent, then bring it back in for performance.

The **FX MIX** panel on the right of FX page 4 contains all thirteen effect LEVEL knobs in two rows. Each runs from **0% to 200%**, with **100%** as unity gain. The abbreviated captions have full effect names in the help strip. Inactive effects are dimmed but remain editable. Parallel-engine levels control their contribution to the wet bus; insert-engine levels scale the processed bus, so turning an active insert to 0% silences that bus rather than bypassing the insert. Use each effect’s power LED to bypass it. The main MIX and OUT still control the overall dry/wet balance and final output level.

Click the small green pin LED to the left of any FX MIX knob to show a second copy of its header and rotary control in the top toolbar (no value box). Pin up to five levels, in the order selected; click a lit LED to remove that pin and close the gap. Once five are pinned, unpin one before adding another. Both copies adjust the same parameter, and the toolbar stays accessible across all FX pages and the preset browser. The pin layout is stored in presets and DAW instance state, independent of effect power. Save or Save As to keep the layout with a preset.

The master power button bypasses Vortex's effect processing as a whole. Disabled effects and a fully bypassed plug-in also avoid unnecessary expensive DSP calculations to reduce CPU use.

## Additional effects

Select FX page 1, 2, 3 or 4 using the radio group beside the logo. The original page and all four original movement guides remain in their original positions. Page 2 contains Ensemble, Rotary, Tremolo and Auto Pan; page 3 contains Vibrato, Dimension, Ring Mod and Stutter; page 4 contains Pumper on the left and the centralized FX MIX panel on the right. Each new engine is initially off and has six effect controls, a power LED, a live guide and a separate LEVEL knob on page 4. Every knob and power switch is host-automatable; knobs can be dragged into any of the existing 16 sequencer slots, and MIDI Learn is available. The sequencer has 118 available targets in total. The randomiser operates on the current page, preserving power, levels and shared controls.

| Engine | Controls and operation |
|---|---|
| Ensemble | RATE, DEPTH (ms), DELAY (ms), SHIM (Shimmer: independent random drift), VOICES (1–8), WIDTH. Independent slow/fast modulation, staggered delay voices, stronger stereo placement and random drift. Rate 0.03–8 Hz; Depth 0–20 ms. |
| Rotary | RATE, DEPTH, BALANCE, DIST, DRIVE, ACCEL. Separate bass and treble rotor clocks, Doppler delays, directional gain and soft saturation. RATE 0.05–15 Hz; ACCEL (0.03–8 s) changes how quickly the rotors reach a new target speed. |
| Tremolo | RATE, DEPTH, WAVE, STEREO, HARM, CURVE. Rate 0.02–40 Hz; eight named waveforms, strong gain curvature, alternating low/high-band modulation and full wet-bus attenuation. |
| Auto Pan | RATE, DEPTH, WAVE, PHASE, CENTRE, SPREAD. Rate 0.02–30 Hz; full-field stereo source panning across the wet bus, pronounced pulse shapes and independent phase; has no effect on mono hosts. |
| Vibrato | RATE, DEPTH (ms), DELAY (ms), DRIFT, STEREO, WAVE. Moving delay for pitch modulation. Try MIX at 100% for isolated vibrato. |
| Dimension | RATE, DEPTH (ms), DELAY (ms), WIDTH, TONE, CROSS. Four complementary modulated taps, rate 0.05–6 Hz, depth 0–10 ms and base delay 5–35 ms, with stronger controllable stereo separation and crossfeed. |
| Ring Mod | RATE (Hz), DEPTH, WAVE, STEREO, BIAS, TONE. Bipolar carrier multiplication with optional unipolar AM component. |
| Stutter | RATE (1/2–1/128 including triplets), DEPTH, REPS (1–64 or Freeze), GATE, REV, FADE. Capture a slice of the wet bus and repeat, reverse or gate it. |
| Pumper | RATE (1/1–1/128 including triplets), DEPTH, ATTACK, HOLD, REL, SHAPE. Host-synchronised pumping with an editable duck/hold/recovery envelope. |

Live bars represent actual delay positions, rotor positions, amplitude gains, pan positions or carrier gains as appropriate. The new delay and carrier engines share the parallel wet bus; Tremolo, Auto Pan, Stutter and Pumper act on the combined wet signal before the existing gate/mix/output stages. Their effect depth is not diluted by the other enabled wet branches. Non-sine delay waveforms use bounded read-head movement to reduce sharp transitions. The original parallel wet-bus calculation is retained when no expansion effect is active. Tremolo, Auto Pan and Vibrato use the same eight named modulation waveforms as the original effects. Ring Mod has those same carrier choices with harmonic-limited periodic shapes and smooth random movement. Ring Mod is not oversampled; audio-rate sidebands may still alias at extreme settings.

### Stutter

On FX page 3, switch Stutter on and select RATE (try 1/16). Stutter continuously retains recent input at its wet-bus position, including when switched off. With a valid recent slice, it begins repeating immediately; if the input has been silent it waits for audio and captures a complete slice. REPS chooses how many times to repeat before refreshing from the live input history, with no compulsory dry capture gap when fresh history is available. At the lowest REPS setting, **Freeze** holds the captured slice indefinitely; increase REPS to resume fresh captures. Rate or material tempo changes take effect at the next repeat boundary. GATE shortens each repeat, REV continuously blends the forward and reversed slice, and FADE adjusts the dry/repeat boundary crossfade to soften clicks. DEPTH blends the repeat with the live wet input; LEVEL adjusts the processed output. The guide displays slice position and repeat activity. Stutter matches the host tempo (120 BPM fallback) but does not wait for a host bar boundary. Use master MIX at 100% to hear the full repeats.

### Pumper

On FX page 4, choose a note division and adjust DEPTH for the amount of ducking. ATTACK lowers the gain, HOLD retains the attenuation, and REL restores unity; the three durations are percentages of the cycle and are scaled proportionally if their sum exceeds 100%. SHAPE adjusts release curvature rather than selecting an LFO waveform. Negative values recover faster; positive values recover more slowly. Drag the three nodes horizontally to edit the envelope durations, or the first node vertically to adjust DEPTH. The main curve shows the editable envelope; the second curve and moving dot show the effective modulation and actual smoothed gain while enabled. Pumper follows the host's beat grid when transport timing is available; otherwise it runs at the host tempo, or 120 BPM if unavailable. Zero ATTACK and REL remain selectable; short gain smoothing rounds their abrupt edges to reduce clicks. Use MIX at 100% for complete attenuation. At extremely short cycles, smoothing can reduce peak attenuation.

## Using the 32-step sequencer

Open the expandable sequencer panel to automate Vortex's controls rhythmically. It provides **32 steps**, up to **16 parameter target slots**, adjustable target depths, host sync or free-run timing, direction, step shapes and gate patterns.

1. Switch the sequencer on and choose host sync or a free-running rate. The green LED in the SEQ button controls the same power parameter as the panel ON LED; clicking SEQ itself opens or closes the panel.
2. Draw a pattern by clicking or dragging vertically in the step grid, scroll to raise or lower a step in any polarity, or choose a waveform preset. Hover or edit a step to see its number and value. Hold Shift before dragging, or while scrolling, for one-fifth sensitivity.
3. Drag a supported parameter label's `::` assignment handle into a target slot, or select a target in the slot controls.
4. Enable the target and set its individual depth to decide how strongly the pattern moves that parameter.
5. Adjust the step range, direction, attack, release, depth and offset to refine the movement. ONCE plays the selected range once per MIDI note-on, then stops modulation and bypasses Gate. DEPTH and OFFSET are bipolar knobs: DEPTH at 0% restores the original curve, -100% contracts toward neutral, and 100% expands every step to full magnitude without rewriting the stored pattern. Both knobs display 0% at centre and one decimal place elsewhere.

The sequencer has its **own pattern waveforms**; these are separate from the Chorus, Phaser and Flanger WAVE knobs. Assigned effects can also be adjusted manually. When an effect is switched off, its knobs display the actual editable values rather than frozen sequencer-animated positions.

### Gate routing

The sequencer's gate section has four mutually exclusive radio choices: INPUT, EFFECT, OUTPUT and OFF.

| Gate mode | What is gated |
|---|---|
| **OFF** | Nothing. The gate pattern has no effect on the sound. |
| **INPUT** | Only the dry signal; sound feeding the effects continues, so the effect tails can pass through. |
| **EFFECT** | Only the combined effected (wet) signal. |
| **OUTPUT** | Both dry and effected signals together. |

Create a gate pattern with open and closed steps, then choose the routing mode that suits the result. The gate has separate short and long step lengths.

## Presets and sequences

The top-row preset area allows you to step through presets, open the preset browser and use **Save** or **Save As**. The browser includes folders and favourites. SAVE and SAVE AS ask for confirmation before replacing an existing preset. Right-click a preset for Copy, Paste, a separator and Delete; confirmed deletion moves the file to the system Recycle Bin or Trash. Vortex preset files use the `.vortexpreset` extension and are kept in the plug-in's portable Presets folder.

To save a sequencer pattern, use **Save Sequence...** in the step-grid menu. Saved `.vortexseq` files appear in the sequencer's **USER** selection list. Sequences are stored separately from complete effect presets.

### Portable data location

Vortex keeps its data in a `Vortex_Data` folder beside the `Vortex.vst3` plug-in:

```text
Vortex.vst3
Vortex_Data/
    Settings/
    Presets/
    Sequences/
```

The folder is created when needed. `Settings` holds interface settings such as zoom; `Presets` contains full plug-in presets; and `Sequences` stores saved step patterns. Keep `Vortex_Data` with the plug-in when transferring a portable installation.

## Interface tips

- **THEME:** At **0%**, the original vortex image is fully visible across the two backgrounds. Turning toward **50%** fades the image to the plain charcoal surround. From **50% to 100%**, the solid theme colour fades in (aqua by default). The dark effect/knob panels remain opaque throughout. The two background panels retain their separate boundaries and dark gap.
- **Zoom:** Click the Vortex logo and choose 75%–300% in 25% increments. You can also resize the window manually.
- **Context help:** Move the pointer over a control to read its short explanation at the bottom of the interface.
- **Bypassed effects:** Their controls stay editable, although the knobs and guides are dimmed.
- **MIX / OUT:** MIX balances the original sound against the combined effects; OUT controls the final output level.
- **Sequencer assignments:** Parameter labels with `::` can be used to assign modulation targets.

---

## Interface controls and MIDI Learn

- **Fine adjustment:** Hold Shift before dragging or while scrolling a rotary or individual sequencer target depth for one-fifth sensitivity. The master and browser MIX display dry as -100%, centre as 0%, and wet as 100%, with the original internal mix range unchanged.

- **Middle-click** any supported knob to restore its original INIT/default parameter value. **Left double-click** restores the value in the loaded/saved preset state. Right or middle double-click does not trigger this preset reset.
- **GUI Zoom:** Click the logo (hand cursor) for the compact GUI Zoom menu, 75–300% in 25% increments. The header displays the current zoom percentage, including custom sizes set by dragging the bottom-right resize handle; a matching menu option is ticked. Click the logo again to dismiss the popup. Ordinary resizing and menu selection affect this DAW instance; **Set as Default** is the only action that changes the global initial zoom in `Vortex_Data/Settings/Settings.ini`.
- **Theme strip:** Uses a uniform colour across its full width, with maximum opacity at THEME 50%. Its colour also drives sequencer target-depth indicators.
- **Theme Editor:** Click the gear next to the preset browser button to open the floating component-colour window. Select a component, edit its colour, copy/paste swatches, or reset one or all colours. Click the colour preview to type or paste an RGB hex code (six digits, with or without #); valid codes apply immediately. The editor scales with GUI zoom. Load lists `.xml` theme files recursively in `Vortex_Data/Themes`, with nested folders displayed as submenus. Save confirms and writes the associated file, or opens Save As if none is associated. Save As selects a destination and confirms an overwrite. Use only current-format `.xml` theme files. Save Default writes `Vortex_Data/Settings/Theme.xml` (with the Template's user-settings fallback if needed) for new instances. The palette and file association remain with the live processor when the editor closes; they are separate from presets, DAW state, artwork blend and sequencer HSL. Vortex includes its own effect-header, sweep-guide, solid surround and bar roles; use Vortex theme files rather than another plugin's different role schema.
- **Sequencer Colour Lock:** Click the small padlock beside LUM to save the current HSL as the global default and lock it against subsequent effect-preset loads. Yellow means locked; grey means unlocked. Editing away from the saved HSL unlocks; returning to the saved HSL locks again. The DAW retains each instance's actual HSL and lock state. The independent default lives in `Vortex_Data/Settings/SequencerColour.xml`.
- **MIDI Learn:** Click the MIDI socket icon immediately left of Random. Outlines highlight learnable controls. Left-click a highlighted control and move a MIDI CC to assign it; right-click to clear. Assigned controllers show a blue CC-number badge at the bottom of their knob circle or dropdown rectangle. HUE, SAT and LUM are not MIDI Learn targets; existing assignments to those three controls are ignored. Assignments are saved only in the DAW project state of the individual plugin instance, never in effect presets or global settings. New instances and older projects without a saved map start unassigned. The old `MidiLearn.ini` is ignored. Assignments operate with the GUI closed. The cursor is an arrow outside the outlines and a hand inside them. Incoming CC does not cause audio-thread file access or parameter notifications.
- **STEPS/GATE MIDI nudge:** Assign an absolute MIDI CC encoder or knob independently to each arrow pair. Learning establishes the starting position without moving the pattern. Each CC increment or decrement rotates the corresponding 32-cell pattern by one cell, including wraparound. Existing mouse arrows use the same rotation.
- **WAVEFORM/USER MIDI control:** Both sequencer dropdowns are learnable. CC 0–127 maps across the 14 generated waveforms or the current number of saved USER sequences. If USER is empty, it does nothing. The selected name and step graph update in the editor. The same stepped wheel behaviour applies to WAVEFORM, USER and DIRECTION.

## Build and development information

### Build requirements

- **Platform:** Windows x64, VST3-compatible DAW.
- **Source framework:** JUCE 9.0.4 and C++17.
- **Build environment:** Visual Studio Community 2026, Windows SDK and CMake 4.5.1, as expected by the included build script.
- **Project layout:** `_Projects\Vortex` beside `_Projects\_Tools`.
- **Shared tools:** `_Projects\_Tools\JUCE\_9.0.4` and `_Projects\_Tools\cmake\_4.5.1`.

### Building from source

1. Place the source files in `_Projects\Vortex` and keep your existing `_Projects\Vortex\Resources` folder intact.
2. Confirm that `Resources\logo.png` or `Resources\logo.svg` exists. The build embeds `logo.png` if available, otherwise it uses the SVG fallback. Also keep the new `Resources\vortex_backdrop.png` image; it is embedded during the build.
3. Double-click `_Projects\Vortex\- Build.bat`.
4. Read `_Projects\Vortex\Results.log` if the build fails. A successful build writes `dist\Vortex.vst3`.

The build script does **not** install the plug-in automatically. The documentation image at the top of this README uses `Resources/Vortex.jpg`, while the plug-in interface embeds `Resources/logo.png` (or the SVG fallback); these are separate files.

### Technical details

| Item | Value |
|---|---|
| Current version | **v1.31.1** |
| Plug-in format | Windows x64 VST3 audio effect |
| Company | Dead Channel Audio |
| Manufacturer / plug-in codes | `sl23` / `vtx1` |
| Bundle identifier | `com.sl23.vortex` |
| State root | `VortexParameters` |
| Preset extension | `.vortexpreset` |
| Sequence extension | `.vortexseq` |
| Runtime data folder | `Vortex_Data` beside the VST3 |
| Audio framework | JUCE 9.0.4 |

The project was developed from the stripped Dusk/Afterglow interface template. It retains the original 32-step sequencer and 16 assignable target slots, with additional targets for Vortex's effects and waveforms. The delay and carrier engines use parallel wet routing, followed by the Tremolo, Auto Pan, Stutter and Pumper wet inserts, with parameter smoothing and per-engine bypass fades. Inactive effects continue to skip their expensive DSP once their bypass fades finish. This version also reduces active-engine CPU work through cached stationary control calculations, cheaper delay-buffer indexing, an accurately interpolated phaser coefficient lookup, and fewer redundant Doubler reads. Isolated numerical tests passed; full Windows VST3 CPU measurements remain outstanding.

### Verification and compatibility

The source has undergone static consistency checks, but the **v1.31.1 Windows build and complete DAW regression test have not been independently verified in this environment**. Before publishing a release, check all thirteen engines, live guides, waveform changes, gate routing, sequencer target assignments, presets, zoom, CPU use and stereo/mono behaviour in the intended hosts.

The current thirteen-engine parameter layout uses state schema 9. Older development preset and DAW state files using schema 8 or earlier are rejected; no migration is supplied. The existing parameter IDs and first 102 sequencer target choices remain unchanged.
