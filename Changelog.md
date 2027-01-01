# Vortex — Changelog

## v1.34.0 — Template v0.1.91 sequencer, envelope follower and hard steps (2027-01-01)

- Add the shared ENV follower panel: independent power, INT/EXT detector-only sidechain, live graph, sensitivity, attack/release, detection HP/LP, bipolar depth and 16 bipolar target slots. Save the selected bank, ENV view and expansion state per DAW instance. Add two theme colour roles.
- Introduce Env Played, Env Step, Normal, Played and Step Direction Modes for all three banks, with the existing traversal directions and alphabetical menus. Migrate legacy Played to Forward + Played; preserve its reserved automation index. MIDI chords advance only once per phrase. ENV triggers use the shared hysteresis and edge summary.
- Use the shared mirrored response for switch and choice targets in all polarities, including shaped Depth/Offset; evaluate Bypass in Power space without changing its stored parameter. All thirteen FX power LEDs, main Power and Chorus 1/2 can be dragged and animate. Preserve all 132 original target indices and append ten new destinations.
- Bypass ordinary parameter ramps for active targets at zero SQ ATT/REL or in Step modes; retain normal automation and intrinsic effect transitions. GT ATT/REL now start at 0 ms, exactly bypassing both Gate envelope stages for the corresponding edge while retaining their nonzero behaviour. Keep Vortex's wet-bus routing, thirteen engines, Chorus 2, guides, mixer and FX page recall.
- Copy the Template circular Seq Link design, bounded LED glows, smooth GUI knob travel and centre-detent interaction. Keep continuous knobs unquantised; older presets continue loading with factory defaults for missing values and save complete state. State schema 12 maintains the existing IDs and verified legacy compatibility.
- Standalone C++17/UBSan checks passed 36,360 mirrored-selector/Bypass cases and 2,000,000 Gate frames against Template, plus shaped Depth, MIDI phrase clocks, ENV detector, target catalogue, hard ramps and actual extracted preset functions. Parameter-layout comparison confirmed all 477 legacy IDs/defaults and 59 added parameters. The actual processing callback also passed stand-in JUCE checks for MIDI chords, mirrored FX/Bypass, hard ramps, Chorus mode, INT/EXT detector, sidechain isolation and native bypass. Windows JUCE compilation, actual host audio and enlarged GUI verification remain outstanding.

## v1.33.6 — FX page selection recall (2026-12-28)

- Keep the selected FX page in processor-owned instance state so closing or recreating the editor after focus loss no longer resets the radio buttons and panels to page 1. Save the page with DAW project state, independent of sound presets and other instances. Older states without the field leave the current page unchanged; new instances start on page 1.
- Standalone extracted-state tests passed selection and host-state round trips for all four pages, instance independence, invalid/legacy fields, host change notification and preset isolation. Full Windows/PHI GUI behaviour remains to be verified. No DSP, parameter, schema or layout changes.

## v1.33.5 — Chorus mode tooltip cleanup (2026-12-28)

- Remove the repeated Chorus 1/2 names from the mode-selector tooltips, retaining the capitalised heading and description. No DSP or control changes.

## v1.33.4 — Earlier Chorus 2 response and continuous knobs (2026-12-28)

- Retain the measured Chorus 2 sound with a progressive Depth response. The user's previous 23.70 ms setting is reproduced at 15.00 ms using the same other controls. Full Depth extends the previous amount by 25% for stronger modulation; cap the feedback loop multiplier at its former maximum. Keep exact dry output at zero, live delay guides and Chorus 1 DSP.
- Remove fixed-step quantisation from continuous effect, sequencer/Gate, mix, output and theme rotaries. Retain previous display precision, existing normalised skew and range limits, bipolar-only centre detents (including the encoded MIX neutral), Shift-fine adjustment and all parameter IDs. True voice/repeat counts and choice parameters remain stepped; sequencer step/target data is unchanged.
- Standalone old/new engine comparison on the supplied dry phrase at the user's screenshot settings gave approximately 0.016% relative RMS error for old Depth 23.70 versus new 15.00. Passed 4,411,392 C++17/UBSan Chorus frames, preset/detent checks and an extracted parameter-layout comparison (stand-in JUCE interfaces: 99 formerly quantised continuous rotary parameter entries). Windows build/UI and host listening remain to be verified. Existing Chorus 2 presets keep their stored Depth value but will sound stronger; lower Depth to recover the previous amount.

## v1.33.3 — Chorus 2 measured reference model (2026-12-28)

- Identify the Chorus 2 reference against the repeated dry input, including its delay trajectory and direct/delayed signal levels. At full Depth with reference settings: 0.5 direct gain, 1.0 delayed gain, 22.5 ms delay centre, +/-3 ms sinusoidal sweep at 5 Hz, and quadrature stereo phase. Depth jointly scales the delay, excursion, rate and signal blend; other controls still adjust these independently.
- Restore reference-style linear fractional-delay interpolation, preserve slew limiting and smoothing for discontinuous LFO shapes, and retain separately normalised additional voices and independent feedback. No changes to Chorus 1, mixer routing, presets, parameter IDs or GUI layout.
- Document the reference test settings and bipolar MIX behaviour. For an isolated Chorus 2 comparison, use MIX +100%, Chorus LEVEL 100%, and zero Feedback rather than the factory -30% MIX.
- Phase-aligned actual C++ engine replay at the reference maximum, including the recording's clipping only in the comparison, gave approximately 0.055% relative RMS error against the recorded reference (previous engine approximately 82%). Passed 4,411,392 standalone C++17/UBSan Chorus frames, voice-count comparisons and preset/detent checks. Full Windows JUCE build and host listening remain to be verified.

## v1.33.2 — Chorus 2 reference-based retuning (2026-12-28)

- Retune the independent Chorus 2 from measurements of the supplied repeating reference phrase. Replace the faint delayed layer with a prominent, depth-controlled moving signal and a decreasing direct contribution; use a shorter, depth-dependent sweep and centre delay.
- Depth now also progressively raises the base modulation speed. Rate remains independently controllable and the primary pair retains its level regardless of VOICES; additional voices remain a separate layer. Preserve zero-depth transparency, mode switching, live guides, Chorus 1 DSP, parameter IDs and preset compatibility.
- Updated Chorus control tooltips to describe the two modes. Passed 4,411,392 standalone C++17/UBSan Chorus frames and preset/detent regression checks. At high Depth on the repeated reference input, the relative RMS change from dry increased from approximately 0.53 to 1.12 (reference 0.93); these measurements are not proof of an identical sound. Windows JUCE build and listening verification remain outstanding.

## v1.33.1 — Chorus 2 audibility and voice layering (2026-12-28)

- Keep the main stereo chorus voice at constant gain independently of the selected voice count. Additional voices form a separately normalised layer, retaining the main sweep rather than averaging it away.
- Make Chorus 2 more audible at low and moderate Depth settings using a progressive amount and excursion curve. Retain exact zero-depth transparency, all seven controls, independent feedback and the original Chorus 1.
- Smooth the short-delay modulation using quadrature stereo motion and four-point cubic interpolation.
- Standalone C++17/UBSan regression passed 4,411,392 Chorus frames and preset/detent tests. Reference-input measurement at default modulation controls showed approximately 3.7 times the previous stereo side RMS with eight voices; increasing voice count no longer weakened the measured sweep. Windows JUCE build and subjective sound remain to be verified in the host.

## v1.33.0 — Second Chorus mode, legacy preset completion and centre detents (2026-12-28)

- Add an independent reference-inspired Chorus 2 mode with its own short-delay feedback and modulation engine, zero-depth transparency, progressive stereo spread, all existing Chorus controls, live delay markers and a 25 ms crossfade between modes. Two numbered, mutually exclusive LEDs use the Afterglow Multi-Tap LED style. Chorus 1 remains the original default; shared controls retain stable IDs, and the mode is saved and host-automatable.
- Restore old presets/projects with missing parameter children, missing or blank values and missing schema metadata using immutable factory defaults. Verified schemas 5–10 retain valid target choices; schema 6 restores factory Wave settings for the four incompatible continuous Shape controls. Unverified catalogues default numeric target assignments while preserving compatible stable-ID values. Save/Save As writes complete current schema 11; retain project-only MIDI and global theme separation.
- Port identical Template v0.1.82 centre-detent headers to every attached bipolar rotary and explicit MIX neutral (50 internally). Normal, fine drag and scroll catch zero, without snapping typed, automated or restored values.
- Standalone C++17/UBSan tests passed 4,411,392 Chorus 2 frames across sample rates, waveforms, voice counts and depth settings, plus stereo growth, zero-depth, missing-field, completed-state reload, invalid data rejection and centre-detent tests. Original Chorus DSP arithmetic and other effect parameters are retained. Windows JUCE build and subjective match to the supplied Whisk recording still require host verification. Resources excluded.

## v1.32.2 — Build warning fix (2026-12-21)

- Address MSVC C4723 (potential divide by zero) in the modulation-wave smoothing helper with an explicitly nonzero denominator. Preserve the zero-delay Phaser path and existing delay slew limiting.
- Standalone optimized C++17 and UBSan tests passed 1,700,000 exact output comparisons and 100,000 zero-scale Phaser comparisons. Windows warning-free rebuild remains to be confirmed. No GUI, parameter, routing or preset changes.

## v1.32.1 — GUI version fix (2026-12-21)

- Display the build version automatically in the GUI using the exact Template version-label implementation, replacing the outdated hardcoded version.
- Keep GUI, CMake, build banner and README version in sync. No DSP, parameter, layout or state changes. Source consistency and ZIP integrity verified; Windows build not tested.

## v1.32.0 — Three sequencers, independent Gate and global themes (2026-12-17)

- Port Template v0.1.80's three independent 32-step sequencers, per-target Depth/Phase, bank controls, final Gate envelope, shared clock and final-sample markers; preserve Vortex's 13 effects, movement guides, FX mixer and pinned LEVEL controls.
- Add exclusive target ownership, Move/Keep confirmation, compatible state completion, compact dropdown arrows, inactive colours and shared Gate attack/release (1–100 ms).
- Gate INPUT now gates the wet input rather than the dry branch to match Template. EFFECT and OUTPUT use the final click-reduced route envelopes; Gate remains active independently of the modulation banks.
- Preserve original 118 target IDs and append 14 destinations; current schema 10 loads verified schemas 5, 7, 8 and 9. Schema 6 is incompatible with the discrete Wave choice format. Preserve project-only MIDI maps and saved FX pins.
- Create Default/INIT from factory values if missing. Preserve existing INIT. Prefer background.png, fallback to existing Vortex artwork; continuous artwork-to-gradient THEME and outline-free independently hideable bar.
- Share complete active theme across all Vortex instances and host sessions, including THEME position, Hide Bar, all colours and named-file association. Named presets/themes are never overwritten automatically; old theme omissions default to factory values.
- Standalone C++17/UBSan tests using stand-in JUCE interfaces passed 1,728,000 routed Gate frame comparisons, phase/ownership, compatible-state, theme persistence and backdrop checks. Shared-source, original FX headers/parameter definitions, target-index and source ZIP checks passed. Windows JUCE build, visual checks and DAW/audio tests remain outstanding.

## v1.31.1 — Pumper zero-time de-click (2026-12-12)

- Round the existing 1.5 ms Pumper gain slew with a 2 ms running-average window, reducing abrupt gain-slope changes at zero attack/release and transport phase jumps. Preserve the editable envelope, all parameter ranges, live actual-gain marker, and exact stationary silence/unity. A full gain jump settles in approximately 3.5 ms; very short rhythmic cycles may have reduced peak attenuation.
- Allocate the small gain history only in prepare; constant-time audio processing and logical reset without clearing buffers. No changes to Stutter, other engine DSP, GUI, presets, MIDI or sequencer.
- Standalone C++17 tests at 44.1, 48, 96 and 192 kHz passed: 12 isolated edge tests, 4,608 clock/tempo/rate/envelope combinations, 47,014,086 Pumper test frames and 1,520,400 sample-exact Stutter channel comparisons. Worst isolated-edge second-difference energy was under 1% of the previous implementation. Windows compilation and audible click elimination remain to be confirmed in the host.

## v1.31.0 — Template v0.1.57 consistency (2026-12-12)

- Ported Template v0.1.57 non-destructive positive/negative sequencer depth, step scrolling and live value help, Shift precision controls and polarity-independent scroll direction.
- Added alphabetical direction selector with note-triggered ONCE playback; retained existing raw choice IDs. Added compact bipolar DEPTH/OFFSET rotaries and signed MIX display without changing the stored mix value.
- Added independently clickable 8 px green SEQ header power LED, green panel ON and orange HOST SYNC. Matched the shared 46 px SEQ button, preset browser and header geometry to the Template.
- Ported per-instance DAW MIDI mapping persistence, state restore and capture generation handling. Legacy global maps are ignored; preset loads leave mappings intact. Arrow/hand cursor follows the actual overlay hit area; separate pinned LEVEL and duplicated power targets are preserved.
- Updated the relative CMake path to 4.5.1. Retained all 13 effects, artwork, movement guides, FX MIX and pin layout. No effect DSP changes.
- Standalone C++17 checks passed: 5,772,690 depth/offset comparisons and 8,992 ONCE phase checks. Shared-source identity, unaffected DSP, pin geometry and state routing checks passed. Windows compilation and host UI/DAW persistence testing outstanding.

## 1.30.3 — Pinned level spacing — 8 December 2026

- Move all 13 FX MIX pin LEDs 3 design pixels to the right, closer to their corresponding knobs; retain the 8 px LED diameter and restricted hit area.
- Move the FX heading and radio group 15 px right, and move the first pinned level 15 px right to preserve the group-to-knob spacing. Reduce the pinned level pitch from 65 to 63 px, bringing the fifth level 7 px closer to the preset label.
- Keep all knob sizes, pin layout state, parameters, DSP and other GUI geometry unchanged. Static geometry and ZIP integrity checked; Windows compilation and host appearance remain unverified.

## 1.30.2 — Pinned FX mixer levels — 8 December 2026

- Add a small green pin LED to the left of each of the 13 FX MIX knobs. Up to five selected levels appear in click order in the toolbar with matching abbreviated headers, no value boxes and shared parameter attachments. Unpin to remove and compact; a sixth selection leaves existing pins intact.
- Store the ordered pin layout as additive UI metadata in both preset and DAW state; an unset layout has no pins. Keep state schema 9 and every audio parameter, MIDI assignment and sequencer target unchanged. Keep separate MIDI Learn hit areas for duplicate controls.
- Preserve all DSP, Pumper geometry, movement bars, master controls and Template features. Resources excluded. Windows compilation and host visual/interaction testing remain unverified.
- Standalone C++17 exhaustive checks passed: 173,486 valid ordered layouts, 875,090 malformed layouts rejected, 2,255,318 toggle transitions; geometry, DSP source equality and archive checks passed.

## 1.30.1 — Stutter reliability and FX mixer — 8 December 2026

- Replace Stutter's compulsory live-capture gaps with continuously recorded pre-Stutter wet input history and constant-time buffer swaps. Start from recent audio when available; wait for a valid signal after silence instead of freezing an empty slice. Refresh at repeat boundaries without an intervening dry phrase when sufficient live history exists. Preserve reverse, gate, depth, freeze and fade controls; apply rate/tempo changes after a completed repeat.
- Allocate the extra stereo history buffer in prepare, with no allocation, copying or large clears on the audio thread. Memory increases by up to 12 seconds of stereo float history (approximately 4.4 MiB at 48 kHz). Disabled Stutter performs only inexpensive input-history recording.
- Reduce Pumper to the standard left-panel width, preserving its draggable envelope, movement guide and six non-level controls. Add FX MIX in the right panel with all 13 existing level knobs, full-name help, value readouts and inactive-engine dimming. Move the original toolbar levels and the expansion-panel levels into this single mixer. Preserve master MIX/OUT, level semantics, parameter IDs, MIDI Learn and sequencer targets; keep development state schema 9 unchanged.
- Preserve the other twelve DSP engines and original four effect panels; retain all movement guides and Template features. Resources excluded.
- Standalone C++17 tests passed at 44.1, 48, 96 and 192 kHz: 76 targeted Stutter checks, 4,427,808 rhythm test frames and 896,000 sample-exact channel comparisons of the unchanged eight standalone engines (including Pumper). Source geometry, parameter wiring and archive checks passed. Windows compilation, actual host listening, GUI and CPU measurements remain unverified.

## 1.30.0 — Stutter and Pumper — 8 December 2026

- Add two independently switchable rhythmic wet-bus inserts, after Tremolo and Auto Pan: Stutter and Pumper. Both are off by default.
- Stutter captures tempo-length audio slices, repeats them up to 64 times or indefinitely in Freeze, and provides repeat depth, gate, reverse blend, crossfade and level. Rate/tempo changes apply at slice boundaries; capture begins when enabled. The guide shows slice playback position and repeat activity.
- Pumper follows host beat phase while playing, with a host-tempo/free-running fallback. Attack, hold, release and release curvature shape its attenuation envelope; the dedicated fourth page adds a draggable theme-coloured envelope with live gain/phase feedback. A 1.5 ms gain slew limits abrupt transitions.
- Fill the final slot of FX page 3 with Stutter, enable the fourth FX radio option and retain the other eleven engine panels and movement bars. Add 14 knobs, two power controls and 16 appended sequencer target IDs (103–118); all new parameters are saved, host-automatable and MIDI-learnable. The 32-step/16-slot sequencer is unchanged.
- Keep original four-engine processor DSP and the seven prior expansion-engine formulas unchanged. Rhythm capture storage is prepared outside the audio thread; disabled rhythmic engines reset their logical capture state without clearing large buffers on the audio thread.
- Increment the development state schema to 9, with no migration. Build requires the new VortexRhythm.h. Resources remain excluded.
- Standalone C++17 tests at 44.1, 48, 96 and 192 kHz passed: 4,480,000 sample-exact channel comparisons with the previous seven expansion engines, 56 knob-response tests, 1,024 extreme combinations, 5,002,021 finite new-effect frames, capture/reverse/freeze/gate endpoints and Pumper full-depth/host-phase checks. ASan/UBSan passed. Windows compilation, host GUI, actual listening, tempo/transport integration and CPU measurement remain unverified.

## 1.29.3 — Windows build fix — 8 December 2026

- Protect the wet-bus `std::max` call from the Windows SDK `max` macro, resolving MSVC C2589 at PluginProcessor.cpp:2456. No DSP, parameter, preset schema or layout changes.
- Verify the corrected expression in a standalone C++17 test with a Windows-style `max` macro. Full Windows VST3 compilation remains unverified.

## 1.29.2 — Wet-bus modulation strength and waveform smoothing — 8 December 2026

- Place Tremolo and Auto Pan after the parallel wet bus (Tremolo first) so other active effects cannot fill in their attenuation or stereo movement. Preserve master MIX, the original parallel branch calculation, individual levels and power fades, and existing gate modes.
- Increase usable depth at moderate settings; use sinusoidal movement for Sine and smoothed gain transitions for all eight amplitude-modulation waveforms. Use continuous equal-power pan gains with finite slopes at hard pan.
- Strengthen Dimension with four complementary delay voices, expanded rate/depth/delay ranges, and a wider decorrelated side field. Update its movement-guide scale and help text.
- Limit abrupt fractional-delay read-head motion on non-sine Chorus, Flanger and Vibrato waveforms. Avoid snapping to sine at a waveform change in Chorus, Phaser and Flanger. Preserve Vibrato's steady sine response and Ring Mod DSP.
- Keep all GUI positions, movement bars, parameter IDs, MIDI Learn and sequencer targets. Increment development state schema to 8 due to range/routing changes; no migration.
- Standalone tests passed at 44.1, 48, 96 and 192 kHz: zero wet-gain troughs and hard-pan endpoints, bounded waveform gain transitions, Dimension side-energy checks, 1,600 waveform/extreme combinations, 1,596,420 abrupt-edge read-head samples (maximum movement 0.451 samples per sample), and 3,420,900 sample-exact comparisons of default Vibrato sine and all eight Ring Mod waves. AddressSanitizer and UndefinedBehaviorSanitizer passed. Full Windows compilation and in-host listening are not yet verified.

## 1.29.1 — Modulation intensity and build warnings — 8 December 2026

- Correct MSVC C4244 in the sine-table initializer and C4456 in the expansion guide help declaration.
- Strengthen Ensemble, Rotary, Tremolo and Auto Pan, extend rate/depth ranges where applicable and retain the original four engines, movement bars and parallel routing.
- Use fixed-size draggable captions and main dial readouts, compact abbreviations and complete parameter help. No horizontal font compression for knob headers.
- Use the original eight WAVE choices (Sine, Tri, Saw, Ramp, Exp, Inv Exp, Random, Rnd Sq) in Tremolo, Auto Pan, Vibrato and Ring Mod; harmonic-limited periodic Ring Mod carrier and smoothed random/LFO changes.
- Replace the cycling page button with a Template-styled FX radio selector beside the logo: pages 1–3 active and page 4 disabled until populated.
- Bump unreleased preset schema to 7; retain parameter IDs and target indices.
- Stutter and Pumper are reserved for a separate development stage.
- Standalone DSP checks passed 40,526,864 sample frames, 196 control comparisons, 112 non-default waveform comparisons and 3,584 extreme combinations in mono and stereo at 44.1, 48, 96 and 192 kHz. Endpoint and all-wave extreme tests passed under ASan/UBSan. Windows build and in-host listening/visual checks remain unverified.

## 1.29.0 — Eleven-engine modulation expansion — 8 December 2026

- Add independent Ensemble, Rotary, Tremolo, Auto Pan, Vibrato, Dimension and Ring Mod engines in two additional FX pages. All seven default to off.
- Keep the original four-engine layout, controls, DSP and live movement guides; add actual signal/modulation guides for each new effect.
- Add 49 saved knobs and seven power parameters with MIDI Learn and 56 appended sequencer targets (102 total; 32 steps and 16 target slots unchanged).
- Share one prepared input-history ring for new delay engines. Skip inactive engine processing; preserve the original parallel wet calculation when the new effects are off.
- Retain the Template v0.1.41 theme, browser, zoom, sequencer and gate interface. Use schema 6 for the expanded development parameter layout; older schema files are rejected.
- Standalone numerical tests of seven DSP engines and all new controls at 44.1, 48, 96 and 192 kHz passed. Windows VST3 build and DAW listening, visuals and CPU measurements remain unverified.

## 1.28.0 — Template theme, zoom and gate consistency — 8 December 2026

- Ported the exact Template v0.1.41 theme editor: XML files, recursive folder menus, associated-file Save with confirmation, zoom scaling and editable RGB hex preview with paste.
- Matched the Template logo zoom menu font, row sizing, header and current zoom percentage; retained Vortex colours and zoom defaults.
- MIDI Map icon uses the same selected colour as the other toolbar icons.
- ANIMATE, HOST SYNC and polarity LEDs use 8 px rather than the ON LED's 10 px; hit testing matches.
- Gate Mode is a four-choice compact radio group (INPUT, EFFECT, OUTPUT, OFF), preserving its parameter and MIDI Learn ID.
- DSP, sequencer engine and artwork/palette roles unchanged.

## 1.27.0 — Component theme editor — 3 December 2026

- Ported the floating theme editor, gear icon, swatches, colour picker, reset, copy/paste, theme file operations and default palette persistence from Template v0.1.34.
- Adapted the palette to Vortex's solid surround, theme bar, target depth, effect headings and sweep guides; retained independent HSL colours and existing artwork blending.
- Removed MIDI Learn from HUE, SAT and LUM only; existing mappings to those controls are ignored. Other assignments and nudge behaviour remain unchanged.
- Adjusted the preset toolbar to accommodate the theme gear and coordinated theme-window stacking with preset/sequence dialogs.

## 1.26.0 — Template v0.1.28 interface consistency — 1 December 2026

- Port independent absolute MIDI CC STEPS and GATE nudge actions and shared circular 32-cell rotation, retaining existing MIDI assignment IDs and file format.
- Use the solid Theme bar accent for the TARGETS depth ring and amount arc.
- Match Template LED-to-label hit areas; additionally constrain Vortex-specific power/status LEDs and custom target-label rows. Retain control styling and positions.
- Port Template preset overwrite confirmation and Copy / Paste / separator / Delete menu, with confirmed Recycle Bin or Trash deletion and safe modal cleanup.
- No changes to audio DSP, sequencer playback, parameter layout, preset format or Resources. Windows compilation and host/MIDI testing pending.

## 1.25.4 — Solid theme bar — 30 November 2026

- Remove the horizontal gradient from the coloured Theme bar, retaining its existing colour, dimensions, rounded ends and THEME-controlled opacity.
- No changes to DSP, sequencer, MIDI Learn, other GUI elements or Resources.

## 1.25.3 — Match Transform's sequencer drag handles — 28 November 2026

- Replace the custom four-dot vector `::` markers next to sequencer-draggable parameter labels with Transform v1.43.25's actual font-glyph `::` rendering, spacing and fitting logic.
- Keep captions centred over the knobs, retain sequencer drag behaviour, target highlight colours and all current panel geometry.
- No DSP, MIDI Learn, presets, GUI zoom, theme, resource assets or processor changes. Source ZIP excludes Resources.

## 1.25.2 — Transform-matched yellow button style — 28 November 2026

- Apply Transform v1.43.25's yellow-active rendering to Vortex's existing PRESET, SEQ, MIDI Learn and sequencer START/END link buttons: dark amber-brown fill (#47432C), gold outline and gold foreground rather than the bright solid-yellow fill.
- Keep the existing inactive button style, sizes, layout, click behaviour, controls, MIDI Learn, sequencer and audio DSP unchanged.
- Preserve the confirmed JUCE image-lifetime shutdown repair. Source package excludes all Resources files.

## 1.25.1 — MSVC build corrections — 28 November 2026

- Change the sequencer DIRECTION dropdown to the shared `SteppedComboBox` type, matching Transform and fixing the mixed pointer initializer-list compiler errors (C3535/C2440) in `PluginEditor.cpp`.
- Use the shared `DetentedSlider` for HUE, SAT and LUM, matching Transform and resolving C2664 errors from the saved-state/factory reset handlers.
- Save `- Build.bat` with Windows CRLF line endings to keep failure labels and double-click build behavior reliable.
- No changes to audio DSP, MIDI mapping logic, layout, sequencer engine or local `Resources`.

## 1.25.0 — Shared interface and MIDI Learn updates — 28 November 2026

- Match Transform v1.43.25's MIDI Learn architecture and control overlay: 26px vector MIDI icon, outlined controls, bottom-centred CC badges, learn/clear interactions, persistent `MidiLearn.ini`, and editor-independent CC processing. Extend learning to WAVEFORM and USER with dynamic list sizes and message-thread-only sequence loads.
- Match its compact GUI Zoom popup (75px minimum, 19px rows), titled GUI Zoom, logo-sized hand-cursor hotspot and click-to-toggle dismissal. Save zoom in DAW instance state; only Set as Default updates global Settings.ini.
- Add the small HSL colour lock to the right of LUM, retaining a global default colour independently from effect presets and storing the lock state per instance. Keep fully opaque dark effect panels.
- Add middle-click factory reset, constrain preset-state reset to left double-click, unify menu border colour, brighten active PRESET/SEQ/Start-End-link controls, and fade the top theme strip to both sides.
- Preserve the existing DSP, voice behaviour, CPU optimisations, sequencer engine and VST3 ImageCache shutdown repair. Resources are never included in source updates.

## 1.24.19 — More expressive multi-voice Doubler Detune — 20 November 2026

- Make the eight Doubler detune offsets less symmetrically paired while retaining the maximum +/-36 cents and the original first two voice offsets.
- Stagger the overlap-add detune cycles for voices 3-8 (with corresponding read-head span compensation), keeping their intended pitch offsets and smooth wraps.
- Redistribute voice gains toward the wider offsets in a level-balanced way as DETUNE increases; 0.0c retains existing rendering. This is most apparent with four to eight voices.
- Preserve RATE, DEPTH, VOICES and DETUNE control ranges, all other DSP, sequencer, background rendering, host-shutdown fix, and GUI layout.

## 1.24.18 — Clearer WAVE tooltips — 20 November 2026

- Expand `Rnd Sq` to `Round Square` in the Chorus, Phaser and Flanger WAVE tooltip descriptions only.
- Keep the compact `Rnd Sq` waveform knob readouts, all audio processing, parameters, sequencer targets, GUI layout and existing resources unchanged.

## 1.24.17 — Consistent control layout and Doubler Detune readout — 20 November 2026

- Doubler DETUNE displays 0.0–36.0 cents rather than 0–100%, reflecting the maximum positive/negative per-voice offsets. Keep the underlying 0–100 parameter, smoothing, sequencer and DSP unchanged; host text entry is converted from cents back to the internal value.
- Align stereo-related controls (Chorus WIDTH, Phaser SPREAD, Flanger PHASE, Doubler SPREAD) in knob position 4.
- Align Chorus/Doubler VOICES and Phaser STAGES in position 5, retain RATE/DEPTH/FEEDBK in their existing first-three positions, and keep WAVE in position 7 for Chorus, Phaser and Flanger.
- Swap Flanger TONE and WAVE (positions 6 and 7). Reorder Doubler to RATE, DEPTH, TIGHT, SPREAD, VOICES, DETUNE, TIMING.
- GUI-only knob placement and numeric presentation update; preserve audio DSP, plugin parameter IDs, all 82-pixel panels, shutdown repair, CPU optimisations, guides and Resources.

## 1.24.16 — Chorus per-voice guide and feedback knob order — 20 November 2026

- Replace the two near-static Chorus extrema markers with one moving dot per active voice (1–8), each located at that voice's current stereo-average delay time. Dots use the already calculated tap delays from the final audio sample in each block; no DSP changes or extra delay reads.
- Preserve the fixed 0–115 ms grey scale and the existing expected red sweep range; Phaser, Flanger and Doubler guides remain unchanged.
- Move Chorus and Phaser FEEDBK knobs immediately after their respective DEPTH knobs, keeping all seven controls, positions, sizes and parameter/sequencer IDs.
- Update guide hover help and README control order/marker documentation; preserve the ImageCache shutdown fix, CPU optimisations and all Resources files.

## 1.24.15 — Accurate modulation guides and README installation notes — 20 November 2026

- Chorus live guide markers now represent the current minimum and maximum delay taps across all active voices and available channels, instead of only the first voice.
- Doubler live guide markers now represent the current outermost delay positions across all active voices, instead of the first two voices. Existing red range calculations (including timing crossfade heads) remain unchanged.
- Retain the fixed grey scales and existing true modulation-range bars for Phaser and Flanger; no artificial stretching to full width.
- Document all four guide scales, colours and marker meanings in README, add installation requirements, and match the documented Doubler control order.
- Preserve audio output/DSP, sequencer, CPU optimisations, Theme, 82-pixel panels and the verified host-shutdown fix. No Resources files included.

## 1.24.14 — Doubler control order — 20 November 2026

- Move the existing Doubler RATE and DEPTH knobs to the leftmost two positions, followed by TIGHT, DETUNE, SPREAD, TIMING and VOICES, matching the other effects.
- Preserve all seven knob dimensions, spacing, labels, parameter IDs, sequencer targets, audio processing, CPU optimisations, and the v1.24.13 host shutdown fix.
- No `Resources` files changed or packaged.

## 1.24.13 — Host shutdown investigation and compiler warnings — 20 November 2026

- Avoid the global `juce::ImageCache` singleton and the function-local static background image. Decode the embedded PNG once per editor using `juce::ImageFileFormat::loadFrom`, and share a lightweight JUCE image reference with the sequencer. The image is released with the editor; no additional cache/timer is started just for the background. This targets a plausible Windows host-exit hang but still requires PHI and SAVIHost validation.
- Fix MSVC warning C4458 by renaming the `TwoLineHelpLabel::paint` local `font` to `helpFont` (including its lambda capture).
- Fix MSVC warning C4456 by renaming the inner Chorus `voicePan` lookup to `chorusVoicePan`, avoiding shadowing the outer Doubler lookup.
- No changes to DSP calculations, waveforms, effect/sequence parameters, theme appearance, panel geometry, plugin identity, or `Resources`.

## 1.24.12 — Shutdown diagnostic: display-synchronised GUI updates — 20 November 2026

- Replace the editor's 30 Hz `juce::Timer` with an editor-owned `juce::VBlankAttachment` limited to approximately 30 updates/second, to test a possible JUCE TimerThread-related host shutdown hang.
- Release the VBlank attachment first in the editor destructor, before freeing other editor members.
- No DSP, parameter, sequencer processing, artwork or interface geometry changes. This is a diagnostic candidate until tested with PHI and SAVIHost on Windows.

## 1.24.11 — Modulation DSP CPU reduction — 20 November 2026

- Use 65,536-sample sine and rounded-square lookup tables prepared in `prepareToPlay()` for the four modulation engines, replacing repeated expensive trigonometric calculations in the audio callback. All eight waveform selections, their phase/rate behaviour, crossfades and routing remain the same; only minute floating-point differences from interpolation are expected.
- Move the Phaser sweep guide's two exponential calculations from every audio sample to once per processing block, using the final active smoothed values as before. This is a display-only change and does not alter its filter DSP or visual range.
- Standalone waveform checks: sine worst error 4.2e-7, rounded-square 1.3e-6, with relative waveform RMS differences below -134 dB. An isolated eight-voice Chorus audio comparison found approximately -84.5 dB relative RMS difference at 44.1, 48 and 96 kHz. **Not bit-identical**, but intended to retain audible character.
- Isolated Linux C++ microbenchmarks measured approximately 2.1–2.5x faster sine evaluation and 5.9x faster rounded-square evaluation. Those are hot-kernel figures, **not** measured full-VST3 or PHI CPU reductions.
- No changes to the GUI, JUCE plugin identity, parameters, preset schema, gate, sequencer, effect bypass or Resources. The Windows build, whole-plugin CPU reduction, and DAW sound comparison remain to be verified.

## 1.24.10 — Audio engine CPU optimisation — 20 November 2026

- Phaser: replace 12 per-stereo-sample tangent calculations for the six all-pass pairs with a 16,384-step coefficient lookup precomputed at `prepareToPlay()` for the current sample rate. Preserve the original stage structure, resonance, feedback, and smoothing. A standalone high-feedback Phaser simulation found an RMS difference of about -109 to -118 dB relative to the original signal at 44.1–192 kHz.
- Chorus, Phaser and Flanger: skip evaluating a second LFO shape when the selected waveform blend is exactly zero; keep the existing waveform definitions and smooth transitions.
- Flanger: reuse the tone-filter coefficient while TONE is stationary; recompute on the very next changed sample.
- Doubler: cache stationary pitch-depth/rate calculations and stereo pan weights; avoid unused Timing/Tightness crossfade reads once the transition is finished, and avoid duplicate detune-head reads when both heads coincide. Crossfades, independent voices and delay state remain intact.
- All delay engines: replace integer modulo wrapping in the fractional delay reader and ring write indices with equivalent conditional wrapping. Calculate per-voice gain normalization only once per processing block.
- Preserve all four effect algorithms, wet/dry and gate routing, smoothing, bypass fades, sequencer assignments, GUI, settings and embedded artwork. No new parameters or dependencies.
- Standalone numerical and hot-path tests passed; the complete Windows VST3 was not compiled or DAW/CPU-benchmarked in this environment. Test sound, CPU use and long playback at 44.1/48/96 kHz before release.

## 1.24.9 — Three-stage Theme background control — 19 November 2026

- Make THEME 0% display the existing vortex backdrop at full artwork strength, fading it out to the original plain charcoal surround at 50%.
- From THEME 50% to 100%, fade in the original solid aqua surround colour; preserve the 100% default and settings storage.
- Keep one image spanning the two separate background panels, with opaque inner controls and the dark dividing gap unchanged.
- Update the Theme contextual help; no DSP, sequencer, parameter IDs, layout, or Resources changes.

## 1.24.8 — Compact contextual help — 19 November 2026

- Show contextual tooltips as `PARAMETER NAME | Description` on one line whenever the full text fits.
- Wrap longer help at word boundaries onto a second line only; preserve the existing font size and prevent a third line from being drawn.
- Keep the GUI layout, effects, sequencer and all DSP processing unchanged.

## 1.24.7 — Single-image background and opaque controls — 19 November 2026

- Render the single existing `Resources/vortex_backdrop.png` image across the combined main and sequencer backgrounds in one consistent coordinate space; crop each panel to its respective portion rather than repeating the artwork twice.
- Preserve the eight-pixel dark gap between background panels and make all inner effect, mix and sequencer control panels completely opaque.
- No changes to the image asset, Resources folder, DSP, sequencer, controls, or layout.

## 1.24.6 — Artwork location and Windows build fix — 19 November 2026

- Move the new, embedded layered aqua background artwork from `source/vortex_backdrop.png` to `Resources/vortex_backdrop.png`; CMake now embeds it from there.
- Fix Visual Studio C3480/C4573/C2439/C2064 in `PluginEditor.cpp` by capturing `this` instead of trying to capture the `presetBrowserOpen` member directly in the panel-drawing lambda.
- Add an explicit missing-background check to the Windows build script. The source ZIP contains only the newly introduced resource image, not the user's existing logo or screenshots.
- No changes to DSP, sequencer, controls or GUI layout.

## 1.24.5 — Layered aqua vortex artwork — 19 November 2026

- Rebuilt from the untouched v1.24.0 source, not from any v1.24.1–v1.24.4 background experiments.
- Added a high-quality aqua vortex texture embedded directly from `source/vortex_backdrop.png` (never from `Resources`).
- Rendered inside the two existing, separately clipped aqua background panels; preserved their 8px gap, the dark control surfaces and the original layout.
- No changes to effect DSP, routing, sequencer, controls or plugin identifiers.

## 1.24.0 — Version milestone — 18 November 2026

- Bump version metadata and display from 1.23.6 to 1.24.0 to mark the expanded Chorus, Phaser and Flanger waveform controls.
- No DSP, controls, parameter IDs, sequencer, plugin identity, or layout changes from v1.23.6.

## 1.23.6 — Unified WAVE controls — 18 November 2026

- Rename the visible Flanger SHAPE knob, host-facing parameter name and sequencer label to WAVE; preserve the existing `flangerShape` parameter ID and target 43.
- Add a seventh, identical-size WAVE knob to Phaser, with the same eight choices as Chorus and Flanger. Phaser's original Sine sweep is the default, and the new shapes sweep the actual all-pass filter frequencies.
- Give Phaser a private deterministic Random LFO, independent left/right phases, and smoothed modulation for stepped shapes. Preserve Chorus, Flanger, Doubler DSP and all four 82px panels.
- Append Phaser WAVE as sequencer target 46, preserving targets 1-45 and all 16 slots. Bump the pre-release state schema to 5; older prototype presets are not migrated.
- Static source/layout/waveform checks and ZIP integrity verified; Windows VST3 compilation and DAW audition remain outstanding.

## 1.23.5 — Fix eight-wave Flanger build error — 18 November 2026

- Fix Visual Studio C2665 at `PluginProcessor.cpp:353`: construct the Flanger SHAPE wave-list parameter with `juce::AudioParameterChoice`, not `juce::AudioParameterFloat`.
- Remove the now-unused `channelPhase` local at the Chorus render loop, eliminating warning C4189.
- No waveform algorithms, parameter IDs, defaults, sequencer targets, control geometry, state schema or logo logic changed. This is a compile repair only.
- Source/static and ZIP checks passed; a Windows JUCE VST3 build and DAW validation are still required.

## 1.23.4 — Matching eight-wave Chorus and Flanger LFOs — 18 November 2026

- Add Rounded Square as the eighth choice on the existing Chorus WAVE knob.
- Replace Flanger SHAPE's 0-100% three-wave blend with the same eight selectable LFO shapes: Sine, Triangle, Saw, Ramp, Exponential, Inverse Exponential, Random, and Rounded Square. Preserve Flanger's original sine at the default and its rounded-square character at the last position.
- Both choices have 60 ms smoothed transitions. Flanger uses deterministic, smoothly interpolated Random values and an 8 ms waveform smoothing stage to keep delay read-head motion controlled on stepped shapes.
- Keep Chorus and Flanger control placement, seven full-size knobs per panel, all four 82 px panels, unchanged sequencer targets (43 for Flanger SHAPE and 45 for Chorus WAVE), and existing audio routing. Increase the pre-release state schema to 4 because Flanger SHAPE changes parameter type; no preset compatibility is required.
- Source integrity, range, and waveform checks completed; Windows VST3 build and DAW audio tests remain unverified.

## 1.23.3 — Seven-knob Chorus layout and custom logo support — 18 November 2026

- Replace the Chorus header LFO dropdown with a seventh full-size WAVE knob, matching Doubler's size and equal 58 px spacing. Preserve all four 82 px panels and existing effect knob fonts; restore Chorus's full-width header sweep guide.
- Keep the seven DSP LFO shapes, 0.01–10 Hz RATE, voice-count improvements, host automation and sequencer target 45 from v1.23.2. Abbreviate the knob's choice readouts so values fit without shrinking fonts.
- Prefer an embedded `Resources/logo.png` as the Vortex GUI logo when supplied locally. Fall back to the existing `Resources/logo.svg` if PNG is absent. Keep the logo zoom hotspot and surrounding layout unchanged.
- No changes to active-effect DSP, sequencer routing, gate, other three effect sections or VST3 identity. The user's custom PNG was not part of the uploaded ZIP, so the image must be present locally before building.
- Source/static and ZIP tests completed; Windows VST3 compilation and DAW visuals/audio remain unverified.

## 1.23.2 — Chorus LFO shapes and stronger voice differentiation — 18 November 2026

- Add a compact seven-shape Chorus LFO selector (Sine, Triangle, Sawtooth, Ramp, Exponential, Inverse Exponential and Random) to the existing 82 px panel header. The red Chorus sweep guide is shortened; all six effect knobs and all four panel heights are untouched.
- Retain existing Chorus RATE (0.01–10 Hz) as the LFO speed control, rather than duplicate it.
- Add host-automatable `chorusLfoShape`, with 60 ms shape morphing, a smoothed transition for discontinuous waveforms and independently evolving deterministic Random waveforms per voice.
- Increase Chorus voice delay separation from 4 ms to 12 ms and introduce voice-dependent L/R placement so VOICES 1–8 changes ensemble density and stereo character more noticeably. Maintain fade-smoothed voice-count changes.
- Append `Cho LFO Shape` as sequencer target 45, retaining all 44 existing target assignments and all 16 target slots. Bump preset schema to 3 (pre-release migration not required).
- No changes to Phaser, Flanger, Doubler audio engines, gate routing or GUI panel sizing. Static checks performed; Windows VST3 compilation and actual audio/visual validation outstanding.

## 1.23.1 — First-release version and portable data folder — 18 November 2026

- Set the plugin version to `1.23.1` consistently in CMake/JUCE metadata, the GUI, build script and documentation.
- Rename the portable runtime data root beside the VST3 from `Vortex` to `Vortex_Data`; Settings, Presets and Sequences stay under this new root.
- Do not import or migrate pre-release `Vortex` data. The plugin identity (`sl23` / `vtx1` / `com.sl23.vortex`), DSP, GUI, sequencer and audio routing remain unchanged.
- Source consistency and ZIP integrity checked; Windows compilation and DAW validation pending.

## 0.1.23 — Fix v0.1.22 Windows compilation error — 18 November 2026

- Move the existing eight-voice Doubler `voicePitchSpeed` constant array to a shared scope so both its audio rendering and LFO phase-advance code can reference it.
- Fix Visual Studio error C2065 at PluginProcessor.cpp line 1651 (and its dependent C2064 error).
- Retain all v0.1.22 CPU gating behaviour, DSP values, effect controls, GUI alignment, and sequencer without intentional functional changes.
- Static source checks passed; Windows compilation and DAW tests pending.

## 0.1.22 — Centred version label and bypass-aware CPU processing — 18 November 2026

- Centre the displayed version text horizontally over the existing 30px master bypass/power button; do not move the button or the main layout.
- Skip Chorus voice reads, Phaser all-pass stages, Flanger wet/filter processing, and Doubler pitch/timing voice reads once the respective effect's smoothed enable gain reaches silence.
- When the whole plugin is fully bypassed, suspend the same heavy engine processing while still keeping parameter smoothers and sequencer timing current.
- Keep chorus, flanger and doubler input delay rings updated at low cost while effects are off, so re-enabling does not retrieve stale input. Clear small Phaser and Flanger feedback/filter states once after disabling; retain existing effect-enable fades.
- Leave DSP calculations for active effects, gate mode routing, sequencer assignments, 82px panels and all effect controls unchanged. During off periods, modulation phases pause and resume on enable; disabled effect tails are not calculated once fully faded out.
- Source/static/ZIP checks only; Windows compilation and DAW audio/CPU verification pending.


## 0.1.21 — Make Flanger controls audibly effective — 18 November 2026

- Eliminate the Flanger's hidden 50% internal dry blend. The master MIX alone controls dry/wet, so OFFSET, PHASE, SHAPE and FEEDBK have a stronger effect. With a single Flanger enabled, MIX around 50% is the recommended test point.
- Extend Flanger FEEDBK from -85..+85% to -100..+100%, using a stronger, sign-preserving perceptual response below 60%. Internal gain stays bounded at 0.96, below unity, to avoid uncontrolled regeneration.
- Extend SHAPE from sine -> triangle -> smoothly rounded-square modulation, retaining sine at 0% and avoiding a hard LFO step.
- Replace the subtle, fixed 1.7 kHz tone blend with a continuously adjusted two-pole low-pass, from 160 Hz at 0% to unfiltered at 100%. Tone also colours the feedback path; smooth existing per-sample parameter interpolation is retained.
- Replace non-ASCII symbols in the editor's tooltips/readouts/help messages with portable plain text; enable MSVC /utf-8 to prevent Windows codepage-dependent display corruption.
- Keep the four 82px panels, every knob/LED position, sequencer target IDs and all other engines unchanged. The Flanger feedback range and response and Flanger sound behaviour intentionally change before release.
- Static and isolated mathematical checks only; Windows compilation and DAW audio evaluation outstanding.


## 0.1.20 — Restore Phaser and Flanger controls — 18 November 2026

- Corrected the editor effect dial array from 20 to 24 entries so four added Flanger controls no longer overwrite the adjacent Phaser dial pointers.
- Added compile-time consistency assertions for effect-control IDs, captions, help descriptions and dial capacity to prevent this regression.
- Restore six Phaser controls (RATE, DEPTH, STAGES, FREQ, FEEDBK, SPREAD) in Phaser, and seven Flanger controls (RATE, DEPTH, FEEDBK, PHASE, OFFSET, SHAPE, TONE) in Flanger.
- All four effect panels remain 82px; no DSP, parameter schema, sequencer target, or audio routing changes.
- Static source checks passed; Windows VST3 compilation and DAW visual/audio tests pending.


## 0.1.19 — Two-line contextual tooltips — 18 November 2026

- Restrict the bottom contextual-help strip to exactly two text rows, even when a control description is long; prevent extra lines from clipping vertically.
- Shorten the longer FX help descriptions while retaining control ranges and meaning, without reducing label/value font sizes.
- Preserve all other GUI geometry, four 82-pixel effect panels, sequencer and DSP behaviour.
- Static source checks only; Windows VST3 compilation and DAW visual validation outstanding.

## 0.1.18 — Aligned header controls and expanded Flanger — 18 November 2026

- Widened the four top LEVEL labels while retaining font size and 75-px spacing; draw the `::` target marker with four vector dots to avoid clipping.
- Match each top LEVEL label's normal colour to its respective effect header (Chorus cyan, Phaser lilac, Doubler green, Flanger orange). Existing sequencer-assignment highlighting still takes priority.
- Centred the six Chorus knobs horizontally with equal 68-px spacing; all four panels remain exactly 82 px tall.
- Restricted the logo-click zoom area to the visible VORTEX wordmark, approximately 170 px instead of 280 px.
- Added four Flanger controls: PHASE 0–180 degrees, OFFSET 0–12 ms, SHAPE 0–100% sine-to-triangle blend and TONE 0–100% dark-to-bright wet/feedback damping.
- Updated the Flanger modulation guide and delay-line allocation for the extended offset range; defaults reproduce the previous Flanger character.
- Appended sequencer targets 41–44 for the new Flanger controls, preserving the previous 40 assignments and all 16 target slots.
- No intentional changes to Chorus, Phaser, Doubler or global mixing DSP. Source checks only; Windows VST3 build and DAW listening remain to be done.


## 0.1.17 — Correct gate routing and add four effect LEVEL trims — 18 November 2026

- Gate OFF leaves both dry and processed audio alone; INPUT gates the original dry path only (effect feeds and tails remain live), EFFECT gates only the complete wet bus, OUTPUT gates the final dry/wet signal.
- Prevent dry fallback leakage when the last effect is bypassed and the gate is in INPUT mode.
- Add CHORUS, PHASER, DOUBLER and FLANGER top-row LEVEL knobs, matching THEME knob dimensions (30×30) and label styling, between logo and preset selector. Controls remain visible in preset-browser mode.
- All new levels are wet-only, smoothly adjusted 0–200% with 100% default/unity, and appended to sequencer targets without disturbing existing assignments.
- Levels are editable but dimmed when their own engine is bypassed; four 82-pixel main effect panels remain unchanged.
- No change to Chorus, Phaser, Doubler or Flanger processing algorithms.
- Source/static checks only; Windows compile and DAW audio/GUI verification still required.


## 0.1.16 — Editable dimmed controls during effect bypass — 17 November 2026

- Keep knobs and parameter-drag labels fully interactive while their effect's amber LED is off; apply 58% alpha to the existing knob/label/value colours instead of disabling components.
- With an effect bypassed, display its actual adjustable parameter positions rather than sequencer-animation overrides; preserve assignments and restore animation when re-enabled.
- The inactive effect's header guide remains a static grey track; no change to its existing bypass/audio routing.
- Preserve all four 82 px panels, controls, text sizes, LED and guide positions, DSP and sequencer logic.
- Source checks completed; Windows VST3 compilation and DAW performance tests remain outstanding.

## 0.1.15 — Greyed-out bypassed FX controls and inactive guides — 17 November 2026

- Bypassing Chorus, Phaser, Flanger or Doubler via its amber LED greys out and disables that engine's knobs, labels and value readouts; re-enabling immediately restores them.
- An inactive effect's header guide shows only its grey track (no red sweep range or moving markers). Live movement resumes upon re-enabling.
- Appearance follows the four APVTS enable parameters at 30 Hz, including changes from preset loading and host automation.
- Clear sequencer-animation visual overrides for controls that are disabled, without changing sequencer target assignments or audio processing.
- No changes to panel geometry (four 82 px panels), knob/LED positions, parameter schema, DSP, routing, sequencer or plug-in identity.
- Source checks completed; Windows VST3 build and DAW visual/automation tests remain outstanding.

## 0.1.14 — Inline live guides for all four effects — 17 November 2026

- Added compact red swept-range guides alongside the CHORUS, DOUBLER and FLANGER headings, using the same style as the Phaser guide.
- Chorus shows the current stereo voice-1 delay taps and possible active-voice delay range (ms); Flanger shows live L/R tap delays and its modulation range (ms).
- Doubler shows the first two voice delays and total active read-head timing spread (ms), with a low-delay-friendly logarithmic scale.
- Displays read atomic snapshots of smoothed audio-DSP values once per block. No GUI-only oscillator, new plug-in parameters or audio algorithm changes.
- Kept all four effect panels exactly 82 px high, all knob/LED/label/value dimensions and positions unchanged, as well as sequencer, routing and plugin identity.
- Repaint only the two title-row strips at 30 Hz; no expanded panel or new monitor row.
- Windows build and DAW visual tests remain outstanding.

## 0.1.13 — Equal-height effect panels and inline Phaser frequency guide — 17 November 2026

- Restored identical 82 px heights for Chorus, Phaser, Doubler and Flanger panels, with both rows aligned. No additional top-panel height or other interface expansion.
- Moved the red Phaser frequency-range guide into the same title row as PHASER and shortened the guide to fit. L/R frequency markers and live DSP-derived range calculations are unchanged.
- Aligned all six Phaser knobs with the Chorus knob row, keeping the established identical knob sizes, label sizes and value sizes. Aligned the Doubler and Flanger rows.
- Shifted the four amber effect on/off LEDs left by 6 px, setting a matching 3 px top/left inset in each panel without resizing the LEDs.
- Preserved all DSP, parameters, 32-step sequencer, routing, presets, plugin identity and existing 0.1.12 C4458 warning fix.
- Source layout and archive checks passed; Windows build and DAW visual validation remain outstanding.

## 0.1.12 — Simplified Phaser layout and permanent parallel routing — 17 November 2026

- Removed Motion Map completely, including its XY and enable parameters, LED, GUI component, automated routing, and sequencer targets.
- Retained the existing equal-weight, enabled-engine parallel wet bus as the permanent routing mode; master MIX and OUT remain unchanged.
- Restored separate Chorus/Doubler and Phaser/Flanger rows. Expanded the right-hand panels into the former Map area so all six Phaser knobs fit on one row at unchanged font and knob size.
- Moved the live red Phaser frequency-range monitor above its six knobs; removed the MORE/BACK controls and the Flanger-overlapping expansion mode.
- Fixed MSVC C4458 in PluginEditor.cpp by renaming the local `constrainer` variable to `editorConstrainer`.
- Preserved the 32-step sequencer and 16 assignable target slots. The target list is now 36 entries (two retired Map choices removed); pre-release preset/host-state compatibility is intentionally not guaranteed. Schema version advanced to 2.
- Windows/DAW compilation and visual/audio validation outstanding.

## 0.1.11 — Phaser character and live LFO-frequency guide — 17 November 2026

- Expanded Phaser controls: Centre Frequency (75 Hz–7.5 kHz), signed Feedback (−90–90%) and Stereo LFO Phase (0–180°), with sample-smoothed changes.
- Reworked the phaser's all-pass pole spacing and selectable 2/4/6/8/10/12 stages to produce a greater range of subtle and resonant notches.
- Removed the internal 50% dry blend from the phaser engine; Vortex's global MIX now performs dry/wet mixing once, producing deeper notches at around 50% MIX.
- Phaser shows four equal-sized knobs (Rate, Depth, Stages, Centre Frequency) plus a red frequency-range bar with moving stereo markers. MORE/BACK reveals Feedback and Stereo Phase without shrinking any knobs; it temporarily covers Flanger controls, while Flanger audio stays active.
- Added a 30 Hz red range guide showing the DSP-calculated current frequency limits and moving L/R sweep positions, including sequencer-modulated controls.
- Added the new Phaser controls to the existing sequencer target menu without changing the 32-step/16-slot system.
- Adjusted version/build labels; pre-release parameter compatibility is not required.
- Static source and DSP mathematical checks performed; not compiled or auditioned as Windows VST3 in this environment.

## 0.1.10 — Doubler wet-output balance — 17 November 2026

- Increased only the Doubler's processed (wet) output by +2.5 dB (1.3335x), equally in mono and stereo.
- The adjustment is after voice summing and before both Motion Map and manual parallel routing, so it applies consistently in either mode.
- No changes to dry volume, MIX, OUT, other DSP engines, knob controls, parameter IDs, sequencer, GUI layout, or the v0.1.9 stronger Chorus feedback.
- Source-level checks and ZIP integrity passed; Windows/DAW compilation and audible level/clipping checks remain outstanding.

## 0.1.9 — Stronger Chorus Feedback — 17 November 2026

- Strengthened the Chorus Feedback response across its existing 0–100% control while retaining a below-unity maximum coefficient.
- Replaced the fully averaged multi-voice feedback source with a stable blend of 75% dedicated primary delay tap and 25% normalised multi-voice output. Adding Voices no longer progressively weakens regeneration.
- Soft-bounded the signal stored in the feedback path, allowing more obvious resonant and watery chorus effects without uncontrolled level growth.
- Kept the existing parameter ID, range, default, sequencer target, layout and state schema unchanged.
- Corrected the visible GUI version text from the stale v0.1.7 label to v0.1.9.

## 0.1.8 — Fix frozen target knob graphics during bypass — 17 November 2026

- While Vortex is bypassed, sequencer-assigned knob graphics display their actual host parameter values rather than cached animated positions.
- On re-enabling Vortex, sequencer animation resumes without changing target assignments, modulation, DSP, presets, or control layouts.
- Applies to main controls and sequencer-panel targets through the shared animated-value accessor.
- Source inspection and archive checks passed; Windows/DAW validation still required.

## 0.1.7 — Yellow knob indicators — 17 November 2026

- Changed the shared knob-indicator colour to the same muted yellow (`#D2B84F`) used by Afterglow and the supplied Dusk template.
- HUE, SAT and LUM sequencer knobs retain their dynamically selected HSL accent colours.
- No DSP, parameter, layout, sequencer, preset, logo or plugin-identity changes.
- Windows/DAW build not verified in this environment.

## 0.1.6 — Doubler detune and effect-panel layout — 16 November 2026

- Replaced Doubler's very subtle detune-only delay wobble with independent, paired positive/negative pitch offsets up to approximately +/-36 cents, using two 220 ms overlap-add read heads per voice. Detune works independently of Pitch Depth/Rate and is smoothed with the existing Detune parameter.
- Reordered Doubler's adjacent pitch controls to P RATE before P DEPTH; no change to their parameter IDs or sequencer target assignments.
- Swapped the entire Doubler and Flanger panel locations. The left column is wider, with Chorus above Doubler; the right column is narrower, with Phaser above Flanger.
- Replaced the Doubler Voices dropdown with a full-size seventh knob. All effect labels, knob sizes and numeric readout sizes remain identical; the Voices control remains bound to the same host/sequencer parameter.
- No intentional changes to Chorus, Phaser, Flanger DSP, Motion Map, gate sequencer, 32-step sequencer or preset browser.
- Pre-release: existing preset compatibility is not required. Windows/DAW compilation and audible artifact checks are still outstanding.

# Vortex — Changelog

## 1.29.0 — Eleven-engine modulation expansion — 8 December 2026

- Add independent Ensemble, Rotary, Tremolo, Auto Pan, Vibrato, Dimension and Ring Mod engines in two additional FX pages. All seven default to off.
- Keep the original four-engine layout, controls, DSP and live movement guides; add actual signal/modulation guides for each new effect.
- Add 49 saved knobs and seven power parameters with MIDI Learn and 56 appended sequencer targets (102 total; 32 steps and 16 target slots unchanged).
- Share one prepared input-history ring for new delay engines. Skip inactive engine processing; preserve the original parallel wet calculation when the new effects are off.
- Retain the Template v0.1.41 theme, browser, zoom, sequencer and gate interface. Use schema 6 for the expanded development parameter layout; older schema files are rejected.
- Standalone numerical tests of seven DSP engines and all new controls at 44.1, 48, 96 and 192 kHz passed. Windows VST3 build and DAW listening, visuals and CPU measurements remain unverified.


## 0.1.5 — Doubler engine overhaul — 16 November 2026

- Replaced the former two-tap Doubler with eight independently modulated voices and actual stereo panning.
- Added a 1-to-8 Voices selector in the Doubler header, keeping all six knob labels and value sizes uniform.
- Extended Pitch Depth to 0-250%, Pitch Rate to 0-100% and Timing to 0-800 ms. Pitch Depth maps to approximately +/-120 cents at maximum in Vortex, not the undisclosed AIR algorithm.
- Removed the 8 ms pitch-sweep limiter that weakened the old algorithm, enlarged delay buffers and added crossfaded Timing/Tightness delay-head changes.
- Smoothed changes to the number of active voices; added voice-count sequencing.
- Four engines, Motion Map, zoom and 32-step sequencer otherwise unchanged.
- Windows/DAW compilation, audibility and click-freedom have not been verified.

# Vortex — Changelog

## 1.29.0 — Eleven-engine modulation expansion — 8 December 2026

- Add independent Ensemble, Rotary, Tremolo, Auto Pan, Vibrato, Dimension and Ring Mod engines in two additional FX pages. All seven default to off.
- Keep the original four-engine layout, controls, DSP and live movement guides; add actual signal/modulation guides for each new effect.
- Add 49 saved knobs and seven power parameters with MIDI Learn and 56 appended sequencer targets (102 total; 32 steps and 16 target slots unchanged).
- Share one prepared input-history ring for new delay engines. Skip inactive engine processing; preserve the original parallel wet calculation when the new effects are off.
- Retain the Template v0.1.41 theme, browser, zoom, sequencer and gate interface. Use schema 6 for the expanded development parameter layout; older schema files are rejected.
- Standalone numerical tests of seven DSP engines and all new controls at 44.1, 48, 96 and 192 kHz passed. Windows VST3 build and DAW listening, visuals and CPU measurements remain unverified.


## 0.1.4 — Chorus Feedback and Pre-Delay — 16 November 2026

- Changed Chorus Feedback to unipolar 0–100% (default 0%), including parameter range, modulation and randomisation.
- Normalised the Chorus feedback signal by the sum of active voice gains and limited its internal coefficient to 0.95 at the 100% knob position.
- Added Chorus Pre-Delay from 0 to 50 ms (default 18 ms), smoothed per sample and assignable to the existing sequencer slots.
- Added a sixth Chorus knob without changing the font size, readout size, panel dimensions or the other effects.
- Ensured Chorus tap times remain positive, including when Pre-Delay is 0 ms and Depth is high.
- No further tuning of the Chorus character or other DSP engines in this revision.
- Pre-release parameters may change; preset compatibility is not guaranteed.

## 0.1.3 — Chorus character and consistent typography — 16 November 2026

- Fixed identical font size, knob geometry, and value textbox sizes across all 17 engine knobs. Added compact `ct` readout for Doubler Pitch Depth rather than shrinking its font.
- Added amber Motion Map On/Off LED; ON uses XY blending; OFF gives equal-weight parallel blending of enabled effects. Mode switch is sample-smoothed. The Map becomes non-interactive while disabled.
- Rebuilt Chorus modulation with independently drifting voice clocks, differing delay centres, soft waveform asymmetry, stereo phase offsets, and energy-aware wet gain. Removed the fixed coherent voice sweep that produced robotic ensemble movement.
- Chorus Feedback now defaults to 0%, suitable for comparing with the provided AIR Chorus reference.
- Kept all four FX LED switches, sequencer and logo zoom menu intact.
- Pre-release: preset / host automation compatibility is not a release requirement; no preset compatibility is claimed.

# Vortex Changelog

## 0.1.2 — Dusk-style zoom, effect LEDs and audio adjustment smoothing — 16 November 2026

- Matched Dusk's dark, headed GUI Zoom popup (75%-300% in 25% increments).
- Added four amber effect on/off LEDs with smooth dry-signal crossfading.
- Added Chorus Feedback, Width and Voices up to 8; Chorus Rate now 0.01-10 Hz and Depth 0-24 ms.
- Added Doubler Pitch Depth (cents), Pitch Rate (Hz) and Timing (ms).
- Smoothed all effect control changes per audio sample to reduce zipper/click artifacts, notably Doubler Tightness and Detune.
- Smoothed the Chorus voice activation and Phaser stage selection instead of discontinuously reconfiguring active voices/stages.
- Preserved original host parameter order and all original 24 sequencer target indices; new parameters and targets were appended.
- **Compatibility note:** Chorus Depth retains its parameter ID but now uses milliseconds instead of percent; legacy settings must be checked.
- **Validation:** Source consistency reviewed; Windows build and live DAW listening not yet completed.

## 0.1.1 — Zoom popup cleanup — 16 November 2026

- Simplified the logo-triggered native Windows menu to percentage-only entries (75–300%), with the selected level checked.
- Kept the existing zoom and pixel-size feedback outside the popup, including tooltip and manual resize information.
- No changes to DSP, sequencer, parameter identities, plugin IDs or saved data formats.

## 0.1.0 — Initial source preview — 16 November 2026

- Forked the uploaded Dusk v0.1.1 source, preserving the 32-step sequencer/gate sequencer and 16 target slots.
- Isolated product identifiers, settings/preset/sequence storage, data formats and plugin bundle identity under Vortex / `sl23`.
- Removed the Dusk distortion bank and placeholder dual-filter model, replacing them with Chorus, Phaser, Flanger and Doubler engines.
- Added a four-corner, draggable Motion Map with bilinear blending between the four effect engines.
- Arranged all twelve effect knobs on the left and Motion Map directly before MIX and OUT on the right.
- Added a native Windows logo-triggered zoom menu from 75% to 300%, displaying percentage and current window dimensions.
- Retained the existing expandable sequencer interface, data routines and drag-and-drop target assignment.
- This source package is **not yet compile-tested or host-tested**.
