# Changes

## Unreleased

## 1.5
- Windows: dragging the window's corner is smooth again. One picture is stretched, and drawn sharp the moment you stop. <!-- no-announce -->

## 1.4
- Windows: the open window needs less CPU while knobs move, by automation or MIDI. It looks the same as before. <!-- no-announce -->
- While you drag the window's corner the panel is only stretched, and drawn sharp again the moment you stop. <!-- no-announce -->

## 1.3
- MIDI Learn keeps the channel: the same CC on two channels can drive two controls (CH1 CC45 and CH2 CC45); CCs learned before still answer on every channel <!-- no-announce -->
- Fix: a knob turned with the mouse wheel just before the window closes no longer loses its automation in the DAW <!-- no-announce -->

## 1.2
- Fix: knobs and the mouse wheel send the DAW one clean automation move each (no stuck touch, no jagged curve); trackpad scrolling no longer races; the phone remote keeps the order of quick moves. <!-- no-announce -->

## 1.1
- Fix: the window opens again at once - the drawn panel stays ready while the plugin is loaded instead of being drawn anew every time <!-- no-announce -->

## 1.0
- Version 1.0: version numbers are now the same scheme across all plugins. <!-- no-announce -->

## 0.2
- Windows: no longer needs the Visual C++ runtime installed – fixes the plugin not showing up in some DAWs (e.g. Ableton Live on Windows 10). <!-- no-announce -->

## 0.1.16
- Look: the Ko-fi cup has a rim now. <!-- no-announce -->

## 0.1.15
- New: a small Ko-fi button beside the ? (and "Support me on Ko-fi" in its menu). <!-- no-announce -->
- New: the Mac app has its own icon. <!-- no-announce -->
- Fix: built with JUCE 8.0.15 (window under Wine). <!-- no-announce -->

## 0.1.14
- Mac: the download is back (the previous version was released without it). <!-- no-announce -->

## 0.1.13
- Fix: a fast swipe on the phone remote could crash the DAW; a wrong key from one device no longer locks out your phone. <!-- no-announce -->
- Fix: program changes no longer click for a moment; MPE no longer switches itself on after a stuck note; MIDI Learn now writes clean automation; a project keeps its program by name. <!-- no-announce -->

## 0.1.12
- Fix: presets you moved or deleted (e.g. the Legacy folder) no longer come back on the next start or update. <!-- no-announce -->

## 0.1.11
- MIDI Learn in the plugin itself: right click on a control, "MIDI Learn", move a knob on your controller - works in every DAW (Ableton too) and the Standalone; "Forget MIDI" removes it; saved with the project <!-- no-announce -->

## 0.1.10
- Fixed: old hover-tip texts could stay on screen over the panel after the tip faded out (Windows, e.g. Studio One) until the window was resized. <!-- no-announce -->

## 0.1.9
- HiDPI screens (Cubase on Windows at 150 % or 200 %): the window fits the screen, resize corner included <!-- no-announce -->

## 0.1.8
- Fix: typing a note into TUNE (Ctrl/Cmd-click: "C3", "F#2", "Bb1", "A2 +12" with cents) now sets exactly that note - before, some notes landed somewhere else
- TUNE knobs: hold SHIFT for fine tuning, one cent per pixel - the note stays put while you set the cents; pressing or releasing SHIFT mid-drag no longer makes the knob jump

## 0.1.7
- Your own files (presets, settings) now live together in one main folder, Documents/swtdr34mz/<plugin>, instead of a folder per plugin directly in Documents. An existing folder moves in by itself on the first start. <!-- no-announce -->

## 0.1.6
- New: the manual is now inside the plugin. "?" → Manual opens it right on the panel, no internet needed (Esc or X closes it). The online manual with pictures is still one click away. <!-- no-announce -->

## 0.1.5
- Your own presets come back: sounds saved in another place (an older name of the plugin's folder, or Documents/AppData when one of them was blocked on a start) are gathered once into your presets, folders included; nothing is overwritten or deleted <!-- no-announce -->

## 0.1.4
- Mac: the standalone app no longer crashes when you press "Bluetooth MIDI" in the Audio/MIDI settings - macOS now asks once for Bluetooth access and Bluetooth MIDI devices work <!-- no-announce -->

## 0.1.3
- Your own presets can live in folders now: every subfolder of your preset folder (Bass, Pluck, Pads ...) shows up as its own category in the preset menu <!-- no-announce -->

## 0.1.2
- MOD and LINK are black buttons like SEL/DRONE now: lit, cyan glows out from under them

## 0.1.1
- Manual: the whole panel explained, the sequencer's recording step by step (the ? button opens it)
- Tooltips from the manual for every control

## 0.1.0
- First version: eight voices, stereo tube, filter with component cards, effects, modulation matrix
- Sound made for drones: every oscillator drifts like an analog one, two of them always beat slowly, the timbre breathes over minutes, the oscillators spread left and right (mono-safe), seven saws per voice in SUPER, a warm shelf and tape-like saturation after the filter
- Factory programs rebuilt as drones: slow swells, long tails, octaves and fifths, rooms and clouds on both sides
- No more clicks: the output guard glides its gain sample by sample into a soft knee (no steps, no hard clip), 3 dB more headroom; the echoes' time never sweeps fast (no chirp when an echo starts); SUPER's sub is a clean sine
- Sequencer: each voice records its own TUNE steps (up to 128, any length: polymetric), played to the host's clock or free at its tempo; rates from 4 bars to 1/16
- LFO sync: either LFO to the clock (8 bars to 1/32), in phase with the host's bars
- Panel: a painted panel with turning knobs, moving faders, flipping toggles, three living tubes (pulse, flicker, crackle) and a slowly breathing lamp behind the brass mesh

