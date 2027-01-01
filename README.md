# Vortex

<div align="center">

[![Release](https://img.shields.io/github/v/release/sl2365/Vortex?style=for-the-badge-square&logo=github&logoColor=white&color=008B8B)](https://github.com/sl2365/Vortex/releases/latest/download/Vortex.rar)
[![Release Date](https://img.shields.io/github/release-date/sl2365/Vortex?style=for-the-badge-square&logo=github&logoColor=white&color=yellow)](https://github.com/sl2365/Vortex/releases)
[![Latest Asset Downloads](https://img.shields.io/github/downloads/sl2365/Vortex/latest/Vortex.rar?style=for-the-badge-square&logo=github&logoColor=white&label=downloads-latest&displayAssetName=false&color=blue)](https://github.com/sl2365/Vortex/releases/latest)
[![Total Downloads](https://img.shields.io/github/downloads/sl2365/Vortex/total?style=for-the-badge-square&logo=github&logoColor=white&label=downloads-total&color=blue)](https://github.com/sl2365/Vortex/releases)

</div>

![Vortex](Resources/Vortex1.jpg)

![Vortex](Resources/Vortex2.jpg)

# Introduction

Vortex is a Windows x64 VST3 modulation effect that combines **Chorus, Phaser, Flanger, Vocal Doubler, Ensemble, Rotary, Tremolo, Auto Pan, Vibrato, Dimension, Ring Mod, Stutter and Pumper** in one plug-in. Use an individual effect for traditional modulation, or enable several at once to build layered textures.

Each effect has its own controls, on/off switch, live modulation guide and level, while three independent 32-step parameter sequencers and a shared Gate offer more elaborate rhythmic movement.

The interface is designed for immediate adjustment: the four original effects remain visible together on FX page 1, while pages 2–4 provide the additional engines, and the more powerful modulation and gate tools can be opened when needed. Click the Vortex logo for a zoom menu offering **75% to 300%**, in 25% increments. Manual window resizing is also supported; the selected size is saved for later use.

Credits: Many thanks to Artvera for the logo and background graphics.

## Requirements

- Windows x64
- A 64-bit VST3 host
- A writable VST3 folder if Vortex's portable settings, presets and sequences are to remain beside the plug-in

## Usage

**Jump to:** [Quick start](#quick-start) · [Signal flow](#signal-flow) · [Effects](#effect-reference) · [Sequencer](#32-step-sequencer) · [Presets](#presets-and-sequences) · [Interface](#interface-and-customisation) · [MIDI Learn](#midi-learn)

### Quick start

1. Load Vortex as an audio effect on a track in your VST3-compatible Windows DAW.
2. Switch on **CHORUS**, **PHASER**, **FLANGER** or **DOUBLER** using the amber LED at the top-left of its panel. Switch the other effects off to hear one at a time.
3. Set the main **MIX** control to **0%** (equal dry/wet) as a starting point, and use **OUT** to adjust overall output level.
4. Turn **RATE** and **DEPTH** to explore the modulation. Chorus, Phaser and Flanger also have a **WAVE** knob to choose the movement shape.
5. Enable additional effects and adjust their **LEVEL** knobs on the FX 4 mixer. Choose **FX 1**, **2**, **3** or **4** using the radio selector beside the logo. All enabled engines remain active, including those on hidden pages. Open the sequencer when you want programmed changes.

### Find your effect

| FX page | Effects | Typical uses |
|---|---|---|
| 1 | Chorus, Phaser, Flanger, Doubler | Width, sweeps, metallic movement, thickening |
| 2 | Ensemble, Rotary, Tremolo, Auto Pan | Layered voices, rotating speakers, rhythmic volume and panning |
| 3 | Vibrato, Dimension, Ring Mod, Stutter | Pitch movement, stereo width, metallic tones, repeats |
| 4 | Pumper, FX MIX | Rhythmic ducking and balancing all effects |

### Signal flow

```mermaid
flowchart TD
    A[Audio input] --> D[Dry signal]
    A --> I[INPUT gate]
    I --> P[Parallel effects: Chorus, Phaser, Flanger, Doubler, Ensemble, Rotary, Vibrato, Dimension, Ring Mod]
    P --> T[Tremolo]
    T --> N[Auto Pan]
    N --> S[Stutter]
    S --> U[Pumper]
    U --> E[Wet signal / EFFECT gate]
    D --> M[Master MIX]
    E --> M
    M --> O[OUT]
    O --> G[OUTPUT gate]
    G --> Z[Audio output]
```

*Only enabled effects process the signal. Gate modes are mutually exclusive; the diagram shows their possible routing positions.*

Chorus, Phaser, Flanger, Doubler, Ensemble, Rotary, Vibrato, Dimension and Ring Mod run in parallel. Tremolo, Auto Pan, Stutter and Pumper are wet-bus inserts, in that order, so other enabled effects cannot fill in their gain or stereo modulation. The main MIX sets the overall dry/wet balance.

For full tremolo silence and hard-left/right Auto Pan, set MIX to 100%; lower MIX values deliberately retain unmodulated dry signal. Individual LEVEL controls adjust their effect's processed sound.

### Power, levels and toolbar pins

The **amber LED** in each panel switches that effect on or off. When an effect is off, its knobs and readouts are **dimmed but still adjustable**. This lets you prepare a different sound while the effect is silent, then bring it back in for performance.

The **FX MIX** panel on the right of FX page 4 contains all thirteen effect LEVEL knobs in two rows. Each runs from **0% to 200%**, with **100%** as unity gain. The abbreviated captions have full effect names in the help strip. Inactive effects are dimmed but remain editable.

Parallel-engine levels control their contribution to the wet bus; insert-engine levels scale the processed bus, so turning an active insert to 0% silences that bus rather than bypassing the insert. Use each effect’s power LED to bypass it. The main MIX and OUT still control the overall dry/wet balance and final output level.

Click the small green pin LED to the left of any FX MIX knob to show a second copy of its header and rotary control in the top toolbar (no value box). Pin up to five levels, in the order selected; click a lit LED to remove that pin and close the gap. Once five are pinned, unpin one before adding another.

Both copies adjust the same parameter, and the toolbar stays accessible across all FX pages and the preset browser. The pin layout is stored in presets and DAW instance state, independent of effect power. Save or Save As to keep the layout with a preset.

The master power button bypasses Vortex's effect processing as a whole. Disabled effects and a fully bypassed plug-in also avoid unnecessary expensive DSP calculations to reduce CPU use.

### Effect reference

#### FX page 1 — Classic modulation

##### Chorus

Adds moving, layered copies of the original sound. Use the numbered LEDs next to CHORUS to select one mode:

- **1:** Original Vortex multi-voice chorus.
- **2:** Independent short-delay stereo chorus with a prominent quadrature stereo delayed voice, retuned against the supplied dry and effected reference. DEPTH increases delayed signal, delay centre, excursion and modulation speed together; zero DEPTH is transparent.

Both modes share the existing knobs and LEVEL. Selecting a mode is saved with the preset/project; switching crossfades the two engines without changing the Chorus power state.

| Control | What it does |
|---|---|
| **RATE** | Sets modulation speed, 0.01 to 10 Hz. Mode 2 scales its sweep speed with DEPTH; RATE 0.65 gives a 5 Hz sweep at approximately 15.34 ms DEPTH; the upper range extends beyond the original reference. |
| **DEPTH** | Mode 1: delay-time modulation, 0–24 ms. Mode 2: progressively increases the delayed signal level, centre delay, sweep (up to 3.75 ms either side of centre) and modulation speed. The previous 23.70 ms setting is now reached at 15.00 ms. |
| **FEEDBK** | Adds regeneration, from 0 to 100%, for more pronounced modulation. |
| **WIDTH** | Sets stereo width, from 0 to 200%. |
| **VOICES** | Selects 1 to 8 chorus voices; more voices can produce a denser, wider sound. Mode 2 adds layers without reducing the main chorus voice. |
| **PRE DLY** | Sets the starting delay, from 0 to 50 ms. Mode 2 scales this setting into its depth-dependent delay centre. |
| **WAVE** | Selects one of eight LFO shapes. |

Continuous knobs throughout Vortex move without fixed-step snapping; bipolar knobs retain their centre detent, and discrete counts and choices retain their steps. For a gentle chorus, begin with low Feedback and moderate Rate and Depth. For a bigger ensemble, increase Voices and Width before adding Feedback. To hear Mode 2 at its reference settings, enable Chorus only, select mode 2, set RATE to 0.65 Hz, PRE DLY to 18 ms, VOICES to 1, WIDTH to 100%, FDBK to 0%, WAVE to Sine and Chorus LEVEL to 100%. Set master MIX to +100% (0% is half wet) and sweep DEPTH from 0 to about 15.34 ms for the original reference, or higher for more intense modulation. Adjust OUT for headroom.

##### Phaser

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

##### Flanger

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

##### Doubler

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

### FX pages 2–4 — Additional modulation

Select FX pages 1–4 using the radio group beside the logo. The selected page is remembered for each plug-in instance, including when its editor is closed and reopened or its DAW project is restored; effect presets do not change it. All additional engines start off and have six controls, a power LED, live guide and separate LEVEL on FX 4.

All knobs and power switches are host-automatable. Knobs support MIDI Learn and assignment to any of the 16 slots in each sequencer (132 available targets). Randomise affects the current page while preserving power, levels and shared controls.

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

Live guides show actual delay, rotor, gain, pan or carrier positions. The parallel engines feed the wet-bus inserts, whose depth is not diluted by other effects. With no expansion engine active, the original parallel wet-bus calculation is retained.

Non-sine delay waveforms use bounded read-head movement. Ring Mod uses harmonic-limited periodic shapes and smooth random movement, but is not oversampled; extreme audio-rate sidebands may alias.

#### Stutter

On FX page 3, enable Stutter and try RATE at 1/16. Recent wet-bus audio is retained even while Stutter is off. Repeats begin immediately when a valid slice exists; otherwise the engine waits for audio and captures a complete slice.

| Control | What it does |
|---|---|
| **RATE** | Slice length: 1/2–1/128, including triplets. Changes take effect at the next repeat boundary. |
| **DEPTH** | Blends the repeated slice with live wet input. |
| **REPS** | 1–64 repeats before refreshing the capture. Freeze holds the slice indefinitely; increase REPS to resume capture. |
| **GATE** | Shortens each repeat. |
| **REV** | Blends forward and reversed playback. |
| **FADE** | Crossfades dry/repeat boundaries to reduce clicks. |
| **LEVEL** | Adjusts processed output on FX page 4. |

Fresh history allows capture without a compulsory dry gap. Stutter follows host tempo (120 BPM fallback), not bar boundaries. The guide shows slice position and repeat activity. Set master MIX to 100% for full repeats.

#### Pumper

On FX page 4, choose a note division and raise DEPTH for rhythmic ducking.

| Control | What it does |
|---|---|
| **RATE** | Cycle length: 1/1–1/128, including triplets. |
| **DEPTH** | Amount of attenuation. |
| **ATTACK** | Time taken to lower gain, as a percentage of the cycle. |
| **HOLD** | Duration of attenuation, as a percentage of the cycle. |
| **REL** | Recovery duration, as a percentage of the cycle. |
| **SHAPE** | Release curvature: negative recovers faster, positive slower. |

ATTACK, HOLD and REL scale proportionally if their sum exceeds 100%. Drag the three graph nodes horizontally to edit durations, or the first vertically to adjust DEPTH. The second curve and moving dot show actual smoothed gain.

Pumper follows the host beat grid when available, otherwise host tempo (120 BPM fallback). Zero ATTACK and REL are supported; smoothing reduces clicks but may reduce peak attenuation at very short cycles. Set MIX to 100% for complete attenuation.

### Waveforms and live modulation guides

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

The red section is the expected delay/frequency span from the current settings, rather than a historical record of all positions reached. For Doubler it also accounts for the read-head positions used while timing and detuning changes are crossfaded.

An effect may legitimately use only part of its fixed scale even at maximum DEPTH, because its other controls (such as PRE DLY, OFFSET, FREQ or TIMING) also determine the range.

When an effect is switched off, its guide becomes a stationary grey track without live dots.

### 32-step sequencer

Open the expandable sequencer panel to automate Vortex's controls rhythmically. It provides **three independent banks**, each with **32 steps**, **16 parameter target slots**, individual target Depth and Phase, host sync or free-run timing, direction and waveforms. The Gate pattern is shared, and the independent ENV follower provides signal-driven modulation.

1. Click SEQ to open the panel. The green LED in the SEQ button powers modulation globally. Use the SEQ 1/2/3 radios to choose which bank to edit, and each adjacent green LED to enable that bank. All enabled banks play together. SEQ 1 starts enabled, SEQ 2/3 disabled, with Sine selected in each bank.
2. Draw a pattern by clicking or dragging vertically in the step grid, scroll to raise or lower a step in any polarity, or choose a waveform preset. Hover or edit a step to see its number and value. Hold Shift before dragging, or while scrolling, for one-fifth sensitivity.
3. Drag a supported parameter label's `::` assignment handle or an FX power LED, Chorus 1/2 LED or the main Power button into a target slot. Each parameter can belong to only one bank; dropping an owned target onto another bank offers Keep or Move, with its Depth, Phase and enabled state retained.
4. Enable the target and set its individual Depth to decide how strongly the pattern moves that parameter. Phase offsets the pattern position by 0–360° (360° is equivalent to 0°).
5. Adjust the step range, direction, attack, release, depth and offset to refine the movement. ONCE plays the selected range once per MIDI note-on, then stops modulation; the shared Gate returns to open when SEQ 1 finishes its one-shot. Forward is the former Loop direction. The circular Link button locks the Start/End range. DEPTH and OFFSET are bipolar knobs: DEPTH at 0% restores the original curve, -100% contracts toward neutral, and 100% expands every step to full magnitude without rewriting the stored pattern. Both knobs display 0% at centre and one decimal place elsewhere. With SQ ATT and SQ REL both at zero (or in Step modes), owned targets with nonzero target depth bypass ordinary parameter ramps; engine-specific transitions remain intact. Hard steps can intentionally create audible clicks.

Switch and selector targets follow the magnitude of the shaped pattern in all three polarities. At 100% target depth, a binary switch is on at or beyond ±50% and off below it. Power uses this convention even though its stored Bypass parameter is inverted. Assigned radio LEDs and enabled FX powers animate without rewriting their manual settings.

#### Direction and Direction Mode

Each bank has two menus. Direction chooses the pattern traversal (Bounce, Forward, Once, Random or Reverse); Direction Mode determines what drives it.

| Direction Mode | Behaviour |
|---|---|
| **Env Played** | Runs the chosen direction from the beginning while the ENV detector is active. |
| **Env Step** | Advances one step per ENV rising trigger, then holds. |
| **Normal** | The default continuous clock, host-synced or free-running; Once triggers on MIDI note-on. |
| **Played** | Starts on a new MIDI phrase and runs until its held notes are released. |
| **Step** | Advances a single step per MIDI phrase/chord and holds until the next phrase. |

Older saved Played directions migrate to Forward + Played. ENV trigger thresholds are 50% rising and 45% rearm; detector-trigger summaries are consumed on the following audio callback.

#### Envelope follower

Click **ENV** beside the SEQ selectors to open the independent envelope follower, and its green LED to enable it. The panel has a live detector/envelope graph, INT (main input) / EXT (optional detector-only sidechain), SENS, ATT, REL, HP, LP and bipolar DEPTH. Drag supported effect parameters into its sixteen target slots; target Depth is bipolar and each slot can be enabled independently. ENV follows sequencer modulation but never feeds its targets back into sequence or Gate controls. Its own controls can be assigned to the sequencers; ENV also drives Env Played and Env Step. The detector can be used with the SEQ master off. The lower-panel view and selected bank are remembered per DAW instance, separately from sound presets.

The sequencer has its **own pattern waveforms**; these are separate from the Chorus, Phaser and Flanger WAVE knobs. Assigned effects can also be adjusted manually. When an effect is switched off, its knobs display the actual editable values rather than frozen sequencer-animated positions.

#### Gate routing

The sequencer's gate section has four mutually exclusive radio choices: INPUT, EFFECT, OUTPUT and OFF.

| Gate mode | What is gated |
|---|---|
| **OFF** | Nothing. The gate pattern has no effect on the sound. |
| **INPUT** | The input to the wet effect bus. The original dry branch remains unaffected; effect tails can continue. |
| **EFFECT** | Only the combined effected (wet) signal. |
| **OUTPUT** | Both dry and effected signals together. |

Create a gate pattern with open and closed steps, then choose the routing mode that suits the result. The Gate has separate SHORT (10–60%) and LONG (65–95%) step lengths, plus GT ATT and GT REL (0–100 ms, default 2 ms). At zero, the corresponding opening or closing edge is instantaneous; nonzero values retain the two-stage envelope, including route changes and Gate OFF. Gate uses SEQ 1 timing but runs independently of the master and all three modulation-bank LEDs. Gate OFF does not stop modulation.

### Presets and sequences

The top-row preset area allows you to step through presets, open the preset browser and use **Save** or **Save As**. The browser includes folders and favourites. SAVE and SAVE AS ask for confirmation before replacing an existing preset.

Right-click a preset for Copy, Paste, a separator and Delete; confirmed deletion moves the file to the system Recycle Bin or Trash. Vortex preset files use the `.vortexpreset` extension and are kept in the plug-in's portable Presets folder.

Old presets load using the original factory defaults for any missing parameter or blank value, not the settings of the currently loaded sound. Saving the preset writes all current parameters, including newly added controls. See file compatibility below.

To save a sequencer pattern, use **Save Sequence...** in the step-grid menu. Saved `.vortexseq` files appear in the sequencer's **USER** selection list. Sequences are stored separately from complete effect presets.

#### Portable data location

Vortex keeps its data in a `Vortex_Data` folder beside the `Vortex.vst3` plug-in:

```text
Vortex.vst3
Vortex_Data/
    Settings/
    Presets/
        Default/
            INIT.vortexpreset
    Sequences/
    Themes/
```

The folder is created when needed, including a Default preset folder and factory INIT preset if missing. Existing INIT files are never replaced. `Settings` holds interface settings such as zoom; `Presets` contains full plug-in presets; and `Sequences` stores saved step patterns. Keep `Vortex_Data` with the plug-in when transferring a portable installation.

### Interface and customisation

- **THEME:** At **0%**, the background artwork is fully visible. At **50%**, artwork and the selected two-colour gradient are blended equally; at **100%**, only the gradient is visible. The dark effect/knob panels remain opaque and the surrounds retain their separate boundaries. Middle-click or double-click restores 50%.
- **Context help:** Move the pointer over a control to read its short explanation at the bottom of the interface.
- **Bypassed effects:** Their controls stay editable, although the knobs and guides are dimmed.

- **Fine adjustment:** Hold Shift before dragging or while scrolling a rotary or individual sequencer target Depth or Phase for one-fifth sensitivity. All bipolar rotaries catch their exact neutral position during drag or scroll; fine adjustment can leave the centre by one legal increment. The master and browser MIX display dry as -100%, centre as 0%, and wet as 100%, with the original internal mix range unchanged.

- **Middle-click** any supported knob to restore its original INIT/default parameter value. **Left double-click** restores the value in the loaded/saved preset state. Right or middle double-click does not trigger this preset reset.
- **GUI Zoom:** Click the logo (hand cursor) for the compact GUI Zoom menu, 75–300% in 25% increments. The header displays the current zoom percentage, including custom sizes set by dragging the bottom-right resize handle; a matching menu option is ticked. Click the logo again to dismiss the popup. Ordinary resizing and menu selection affect this DAW instance; **Set as Default** is the only action that changes the global initial zoom in `Vortex_Data/Settings/Settings.ini`.
- **Theme strip:** Uses the selected Right gradient top / colour bar colour at full opacity at all THEME positions, without an outline. Select that role in the Theme Editor to show Hide Bar. The checkbox hides the strip only; the gradient and target Depth/Phase arcs remain unchanged.

#### Theme Editor

Click the gear beside the preset browser to open the component-colour editor. Select a role, edit or copy/paste its swatch, or enter a six-digit RGB hex code (with or without #). Reset individual roles or the entire palette.

| Action | Function |
|---|---|
| **Load** | Browse compatible `.xml` files and nested folders in `Vortex_Data/Themes`. |
| **Save** | Confirm and overwrite the associated theme, or open Save As. |
| **Save As** | Choose a destination; confirms overwrites. |
| **Set as Default** | Store the complete default theme in `Vortex_Data/Settings/Theme.xml` (user-settings fallback if needed). |

The editor follows GUI zoom. All Vortex instances share one active theme, including every component colour, THEME position, Hide Bar and the current named-theme association. Edits and theme selection update other instances. The complete last-used theme is stored in `Vortex_Data/Settings/ActiveTheme.xml` and restored after host restart, independently of DAW projects and sound presets. Named theme files are never silently overwritten; Save or Save As writes them explicitly. Missing fields in older themes use factory defaults (50% blend, visible bar). Use Vortex-specific themes, including effect-header and sweep-guide roles.

#### Sequencer Colours

The global Theme Editor contains Sequencer 1, Sequencer 2, Sequencer 3, Envelope detector input and Envelope follower / targets colour roles. The selected bank colour is used for its steps and assigned parameter headings. Gate steps always use Sequencer 1's colour. The old preset HSL controls and colour lock have been removed.

### MIDI Learn

Click the MIDI socket icon immediately left of Random. Outlines highlight learnable controls. Left-click a highlighted control and move a MIDI CC to assign it; right-click to clear. Assigned controllers show a blue CC-number badge at the bottom of their knob circle or dropdown rectangle.

HUE, SAT and LUM are not MIDI Learn targets; existing assignments to those three controls are ignored. Assignments are saved only in the DAW project state of the individual plugin instance, never in effect presets or global settings. New instances and older projects without a saved map start unassigned. The old `MidiLearn.ini` is ignored.

Assignments operate with the GUI closed. The cursor is an arrow outside the outlines and a hand inside them. Incoming CC does not cause audio-thread file access or parameter notifications.

- **STEPS/GATE MIDI nudge:** Assign an absolute MIDI CC encoder or knob independently to each arrow pair. Learning establishes the starting position without moving the pattern. Each CC increment or decrement rotates the corresponding 32-cell pattern by one cell, including wraparound. Existing mouse arrows use the same rotation.
- **WAVEFORM/USER MIDI control:** Both sequencer dropdowns are learnable. CC 0–127 maps across the 14 generated waveforms or the current number of saved USER sequences. If USER is empty, it does nothing. The selected name and step graph update in the editor. The same stepped wheel behaviour applies to WAVEFORM, USER and DIRECTION.

## Build

### Build requirements

- **Platform:** Windows x64, VST3-compatible DAW.
- **Source framework:** JUCE 9.0.4 and C++17.
- **Build environment:** Visual Studio Community 2026, Windows SDK and CMake 4.5.1, as expected by the included build script.
- **Project layout:** `_Projects\Vortex` beside `_Projects\_Tools`.
- **Shared tools:** `_Projects\_Tools\JUCE\_9.0.4` and `_Projects\_Tools\cmake\_4.5.1`.

### Building from source

1. Place the source files in `_Projects\Vortex` and keep your existing `_Projects\Vortex\Resources` folder intact.
2. Confirm that `Resources\logo.png` or `Resources\logo.svg` exists. The build embeds `logo.png` if available, otherwise it uses the SVG fallback. Use `Resources\background.png` for the background; the existing `Resources\vortex_backdrop.png` is supported as a fallback. If neither is available, Vortex displays the gradient.
3. Double-click `_Projects\Vortex\- Build.bat`.
4. Read `_Projects\Vortex\Results.log` if the build fails. A successful build writes `dist\Vortex.vst3`.

The build script does **not** install the plug-in automatically. The README screenshots (`Resources/Vortex1.jpg` and `Resources/Vortex2.jpg`) are separate from the artwork embedded in the plug-in.

### Technical details

| Item | Value |
|---|---|
| Current version | **v1.34.0** |
| Plug-in format | Windows x64 VST3 audio effect |
| Company | Dead Channel Audio |
| Manufacturer / plug-in codes | `sl23` / `vtx1` |
| Bundle identifier | `com.sl23.vortex` |
| State root | `VortexParameters` |
| Preset extension | `.vortexpreset` |
| Sequence extension | `.vortexseq` |
| Runtime data folder | `Vortex_Data` beside the VST3 |
| Audio framework | JUCE 9.0.4 |

## Testing

Standalone C++17/UBSan checks using stand-in JUCE interfaces passed 1,728,000 routed Gate frame comparisons against Template, phase/ownership tests, compatible-state checks, theme persistence and backdrop rendering logic. Chorus 2 also passed standalone checks covering 4,411,392 frames, with additional voice-count tests and source-aligned measurements using the supplied reference recording. The prior reference amount is reachable at about 15.34 ms; the supplied Vortex screenshot setting of 23.70 ms in v1.33.3 now corresponds to 15.00 ms in v1.33.4 (standalone comparison on the recorded input: approximately 0.016% relative RMS error). An extracted C++ parameter-layout check with stand-in JUCE interfaces verified unchanged IDs, ranges, defaults and skew, with continuous rotary parameters and preserved discrete selections. For v1.34.0, shared C++17/UBSan tests passed 36,360 mirrored selector/Bypass comparisons and 2,000,000 Gate frames against Template v0.1.91. The extracted parameter layout retained all 477 legacy IDs/defaults, and extracted preset functions passed schema 11 migration, missing values and ENV assignment validation. Actual JUCE UI and full host audio rendering were not tested. The source has undergone static consistency checks, but the **v1.34.0 Windows build and complete DAW regression test have not been independently verified in this environment**. Before publishing a release, check all thirteen engines, live guides, waveform changes, gate routing, sequencer target assignments, presets, zoom, CPU use and stereo/mono behaviour in the intended hosts.

The thirteen-engine parameter layout uses state schema 12, adding Direction Mode and ENV. Verified schemas 5–11 load by stable IDs; schema 6 uses factory defaults for its four obsolete continuous Shape values rather than interpreting them as discrete WAVE choices. All 132 existing target indices are unchanged; Bypass, eight ENV controls and Chorus Mode extend the catalogue to 142. Older or schema-less files retain compatible settings; unverified numerical target assignments default rather than risk addressing a different parameter. Missing values use factory defaults. Legacy duplicate targets retain their first owner; duplicate current-schema assignments, malformed values, future schemas and unrelated files are rejected. Save/Save As writes the complete current state.

### Release checklist

- [ ] Build successfully and load `dist/Vortex.vst3` in a Windows x64 VST3 host.
- [ ] Check each of the thirteen engines individually and in combination, including stereo and mono behaviour.
- [ ] Verify live guides, waveform changes, FX levels and toolbar pins.
- [ ] Check all four gate modes, sequencer assignments and timing.
- [ ] Save and reload presets, sequences and DAW projects; verify instance-specific MIDI Learn.
- [ ] Check zoom, resizing, themes and control resets.
- [ ] Measure CPU usage with active and bypassed engines. Full Windows VST3 CPU measurements remain outstanding.

Development history is maintained separately in [Changelog.md](Changelog.md).
