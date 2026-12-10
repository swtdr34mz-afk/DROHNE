# HANDOFF – DROHNE

Stand: 9.12.2026 · Grundgerüst auf Branch `grundgeruest` (PR als Entwurf mit Label `hold`) · GUI steht (Edelstahl-Look), nächster Schritt: Feinschliff nach Toms Feedback

## Was steht (Branch grundgeruest)
- Infrastruktur aus SOLARIUM-23A übernommen: CMake/JUCE 8, CI (privat → nur Linux), Auto-Release/Automerge, Mac-.pkg, Phone-Remote
- `dsp/`: Engine komplett (8 Stimmen × 3 Osz., 6 Modi, Touch-Hüllkurve, DRONE, MOD-Stimme als LFO, 2 FX-Slots/Stimme,
  Röhre + SVF mit 7 Karten L/R, LINK, Routing STEREO/DUAL MONO/CHAIN, Quantisierung inkl. EDOs, KEYS VOICE/PITCH, 2 LFOs,
  Matrix 8 Slots, Gehörschutz −3 dBFS, 8 Einzelausgänge), 179 Parameter (`tools/gen_params.py`), 12 Presets
- Knackser-Fix (10.12.2026, Tom hörte sie in der Demo): Ursache war der Limiter (Verstärkung sprang je 16er-Block + harter Clip bei 0.7).
  Jetzt Rampe je Sample + weiches Knie, 3 dB mehr Luft hinter der Wärme-Stufe. Test „no clicks“ (HF-Bursts, 3. Differenz) fängt das ab.
- **Referenzklang (Tom, 10.12.2026: „genau diesen Sound“): Stand von Commit 4541719** – Demo = `tools/demo/drone_demo.cpp`, Programme 1,2,3,5,7,9,11 je 16 s überblendet.
  Künftige Klangänderungen daran messen (Bänder/Korrelation/Bewegung nicht verschlechtern), nichts davon zurückbauen.
- Klang auf Drones getrimmt (10.12.2026, Recherche: Schwebung durch leichte Verstimmung, langsame Bewegung, lange Hüllkurven,
  Wärme = Bässe/Mitten präsent + Höhen sanft, Analog-Drift, Stereo-Breite): Drift + Toleranz je Oszillator, Mindest-Schwebung ~3 Cent,
  Timbre-Atmen, Stereo-Anteil je Stimme (x.side, L+/R−), SUPER = 7 Saws, Warm-Tiefpass 8,5 kHz je Stimme, nach dem Filter
  Low-Shelf +2,5 dB/140 Hz, −3 dB über 6 kHz, Tape-Sättigung; Cutoff wandert je Seite langsam. Defaults: ENV 0.7, CTL2 0.4, CUT 0.68, BITE 0.32.
  Presets alle als Drones. Demo/Messung: `tools/demo/drone_demo.cpp` (WAV je Programm + Pegel, Bänder, L/R-Korrelation, Bewegung).
- `tests/engine_tests.cpp`: alles grün (Presets, Blockgrößen, Sweeps, Modi/FX/Karten/Routing, Screaming-Patch, langes Release, MOD stumm, DRONE, PITCH, Drone-Breite/Mono/Bewegung je Modus, jedes Programm langsam an- und abschwellend)
- GUI = Toms gemaltes Panel-Bild (tools/panel/source.png, 1536 x 1024, 9.12.2026 "das ist cleaner"). `python3 tools/panel/make_background.py`
  macht daraus res/panel.jpg (Fader, Kippschalter, Knopf-Zeiger, falsche/verwürfelte Schriften raus; Orange/Rot → Cyan),
  res/tubeglow.png (Lichtmaske der drei Röhren) und src/ui/PanelGeo.h (Knopfpositionen per Hough-Kreisen gemessen).
  Der Code zeichnet darauf: Zeiger (drawPointer), Fader (Schlitz + FRANZBÄR-Kappe), SOLARIUM-Kippschalter, LEDs, Tasten-Druck,
  Touch-Plate-Glow, Seg/OLED, Lampentasten, alle Band-Beschriftungen neu (Patchfeld, Ziffern, FX/SEQ…), echter Maker-Tag.
  Kippschalter: eigener Renderer drawBrushedToggle, vernickelt und satiniert, nicht heller als das Panel (Scheibe + Sechskantmutter fein gebürstet, Gewindebuchse, Hebel nach Toms Referenzfoto: schlank, zum abgerundeten Ende voller, Mulde; 10.12.). Lampe hinterm Messinggitter bleibt orange (Wunsch, Ausnahme von Cyan),
  MeshGlow pulsiert langsam (res/meshglow.png). TubeLight: eigener 30-fps-Takt, je Röhre Atmen/Flackern/Einbrüche, Plasma-Band, Brutzel-Bögen + Funken, stärker mit proc.light.
  Neues Bild: Koordinaten in make_background.py und oben in PluginEditor.cpp neu messen (Raster-Crops), Skript laufen lassen.
  Grenze: Bild ist 1536 px breit → bei Zoom > 100 % / HiDPI weicher als reiner Code.
- Screenshot: `cmake -B b -DDROHNE_SNAPSHOT=ON && cmake --build b --target DrohneShot && xvfb-run -a b/DrohneShot_artefacts/Release/DrohneShot out.png 1.0 1 [page] [line]`, `ZOOM=n` für eine Sektion, `TUBES=n [TUBESTEP=k]` Röhren-Einzelbilder tubes_<i>.png
- 0.1.0 released 10.12.2026 (Homepage-Karte, Discord-Post). Manual: tools/manuals/content.py M['drohne'] im Homepage-Repo, Seite manuals/drohne/.
  Tooltips per tips.py; Handschlüssel am Ende von TipsText.h. Fenstergröße: src/WindowMath.h + Test.
- Offen: nichts Dringendes + Tooltips aus dem Manual, Homepage-Karte, MPC-Skin?
- Sequencer wie Elmyra 2 (10.12.2026): je Stimme aufgenommene TUNE-Schritte (bis 128, polymetrisch), Params SEQ_PLAY/SEQ_RATE angehängt,
  Daten im Projekt-State ("seq"), Prozessor setSeq/getSeq (SpinLock, try-lock im Audio-Thread). Bedienung: FX/SEQ-Seite, Zeile SEQ = Aufnahme
  starten; dann TUNE drehen, FX/SEQ = Schritt (Lampe blinkt), BACK/MULT = speichern; SEQ CLEAR. Abspielen: OPT/CFG > SEQ PLAY.
  LFO1/2_SYNC angehängt (Rate-Knopf = Teilung 8 Bars..1/32, phasengleich mit dem Host). Tests dafür vorhanden.

## Was DROHNE ist
Drone-Synth-Plugin im Geist des Neutral Labs **Queen Elmyra** (Nutzerwunsch eines Supporters).
Formate wie immer: VST3/LV2/Standalone (Win/Mac/Linux), Mac-.pkg. **Kein MPE.**
Repo privat → vorerst nur Linux-Builds; beim Öffentlichmachen kommen Windows/Mac dazu.

**Vor dem Start:** Skill `swtdr34mz-plugin-standard` lesen (v. a. Abschnitt 2a + GUI-Lehren aus F1VE) und befolgen.

## Klang / Funktionen
- **8 Stimmen**, je bis zu **3 Oszillatoren**; Modi: Wavetable, FM, Resonator (+ weitere)
- Pro Stimme: TUNE, WAV, CTL1, CTL2, AMP-Fader, PAN, ENV (Attack/Release), SEL/DRONE-Taste, MOD-Kippschalter
- **MOD-Programme** pro Stimme (aus Elmyra 2): Detune, Sub, Chord (1-5-8, Dur, Moll, dim, sus2, sus4, aug, maj7, 7, m7 – reine Stimmung), Shaper, Saturator, Bitmangler, Sample-Rate-Reduktion, Noise, LPF, HPF
- Quantisierung: chromatisch + mikrotonal (7/9/12/15/17-EDO), Portamento
- **MOD-Schalter an:** Stimme wird stumm und zur Modulationsquelle (LFO-/Hüllkurven-/Zufalls-Modi) in der Mod-Matrix
- **2 Effektplätze pro Stimme** (Stereo): Delay, Reverb, Chorus, Phaser, Filter, Distortion …
- Global, **Stereo L/R getrennt** (rechte Seite per Kippschalter an links koppelbar): BITE, RESO, CUTOFF, CTL1, CTL2, MIX
- Signalweg: Stimmen → **Röhre (Stereo)** → **Multimode-Filter LP/BP/HP (Stereo)** → **FX (Stereo)** → Out
- Routing-Schalter: **Stereo / Dual Mono / Kette L→R**
- **Bauteil-Karten** (virtuell) färben Filter-Resonanz und BITE: Diode, Kondensator, LED, LDR, Widerstand
- **Sequencer pro Stimme** (bis 128 Schritte, eigene Länge je Stimme), Sync an Host-Clock oder frei
- Reiche **Mod-Matrix**: Quellen 2 LFOs (+S&H/S&G), Touch-Hüllkurven, Stimmen im MOD-Modus, Velocity, Aftertouch, Modwheel
- Ausgänge: Stereo-Mix + **8 Einzelausgänge**

## Spielen
- **Touch-Plates** mit der Maus: Klickhöhe = Druck
- Zwei Modi (umschaltbar):
  - **Taste = Stimme** (Standard): 8 Tasten ab **C3** lösen Stimme 1–8 aus, Velocity/Aftertouch = Druck, Tonhöhe vom TUNE-Regler
  - **Taste = Tonhöhe**: 8 Mono-Synths, normales Spielen
- Funktioniert mit Keyboard und Pad-Controllern

## Klangcharakter (aus Referenzaufnahmen)
- Grundtöne tief, ca. 45–110 Hz
- Starke ungerade Obertöne (3., 5.) → Röhre warm-sättigend, nicht harsch
- Sehr breites Stereo (Effekte pro Stimme)
- Grundsound eher dunkel; Biss erst über BITE/FX

## GUI (nach den Herstellerfotos)
- Spiegelsymmetrisch: links Stimmen I–IV, rechts V–VIII, Mitte Röhrenfenster mit 2 glühenden Röhren
- Pro Stimme von unten nach oben: Touch-Plate-Paar (gebürsteter Stahl, orange leuchtendes Lochgitter dazwischen), SEL/DRONE + kleiner ENV-Regler, TUNE/WAV/CTL1/CTL2, Zeile AMP-Fader · LED · PAN · MOD-Kippschalter
- Mitte unten: gelbes OLED-Display (Ruhebild = eigenes Symbol, z. B. stilisierte Biene), 2 Encoder, Tasten FX/SEQ, BACK/MULT, OPT/CFG
- **Patchbuchsen oben als Optik behalten** (2 Reihen pro Stimme + Filter LP/BP/HP + Bauteil-Steckplätze). Klick auf Buchse öffnet den passenden Eintrag der Mod-Matrix.
- Material: graues mattes Pulver-Panel, schwarze Regler mit weißem Strich, Bambus-Seitenteile
- Kippschalter fotorealistisch (Maßstab SOLARIUM-23A)
- Eigenes Branding – kein Neutral-Labs-Name/-Logo
- Panel wird durch die Buchsen hoch → beim ersten Start klein genug öffnen

## Referenzen (nicht im Repo, fremdes Material)
- Herstellerseite: https://neutral-labs.com/queen-elmyra (Fotos: queen-frontal2.jpg, queen-closeup.jpg, queen-top.jpg …)
- Elmyra-2-Manual v2.2 (MOD-Programme, Filtertypen, Codes)
- Fotos und Audio-Referenzen ggf. im neuen Chat erneut anhängen

## Nächster Schritt
GUI nach Abschnitt 2/2a des Baustandards (Vorlagen F1VE `Look.cpp`, SOLARIUM `src/ui`, Kippschalter ULIS-DMNA, SectionZoom JD-NEIN,
WindowSize, SwtdHelp/Tooltips, tools/panel-Screenshots). Dann Sequencer, Manual, Homepage-Karte. Erst danach `hold` entfernen.
