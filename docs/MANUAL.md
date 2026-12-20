# MANIFOLD — User Guide

**Generative just-intonation firmware for the M-VAVE FM-1**

![The Perform page](img/manual/perform.png)

MANIFOLD turns the FM-1 into a self-playing instrument. Two **layers** of moving points wander over a map of a
scale, and every note they pass near sounds, as loud as the points near it. Nothing is sequenced: there are no steps,
no patterns and no note triggers. The motion is continuous, the loudness is continuous, and the rhythm is a
continuous landscape the motion is shaded by. You steer it with four performance knobs, play into it with the keys,
roll new patches with one button, and dig into every part of it from the page buttons.

Everything is in tune in a strict sense. Every note is a whole-number ratio of the scale's root (just intonation),
and every partial of every note is a whole-number multiple of that note, so chords fuse instead of beating.

This guide covers installing the firmware, playing it, and every page and setting. The last part,
[For developers](#for-developers), gives the mathematics of each generator and how the code is organised.

---

## Contents

1. Quick start
2. Install
3. How MANIFOLD thinks
4. The screen
5. Controls at a glance
6. The Perform page
7. Playing the keys
8. Rolls, styles, locks and undo
9. Patches and scenes
10. Scale (SEL)
11. Recall: your own playing (SEL)
12. Voice 1 and Voice 2 (ENV)
13. Fast edits (EDIT)
14. Layers (ARP)
15. Drums and rhythm (SEQ)
16. Modulation (LFO)
17. Effects (FX)
18. Infinite and song mode (GLO)
19. Setup (HOME twice)
20. MIDI
21. Bluetooth audio
22. USB audio
23. Recipes
24. Troubleshooting
25. For developers

---

## Quick start

### Make music in a minute

1. **Press PLAY.** The patch plays itself: two layers of points move over the scale and every note they pass sounds.
   PLAY again stops it.
2. **Turn PRESET** to pick a style (Wild, Hip-hop, Linear, Ambient, Cosmic, House, Machine, Breakbeat, Funk, Latin,
   Indie, Dub, Afrobeat, Gamelan, Iqa, Drum Kit). Once the knob rests it rolls a new patch in that style.
3. **Tap REC** until you hear something you like. Each tap is a new sound over the same scale.
4. **Turn K1–K4** to steer it while it plays.
5. **Play the keys** over it. A key sounds its note and pulls the moving points toward it, so the music bends around
   what you play.
6. **Hold SAVE and press a key (1–16)** to keep the patch. **Hold HOME and press the key** to load it again.

### How the rolls work

A roll makes a whole patch from a random **seed**, shaped by the **style**. The same seed and style always give the
same patch, and a roll glides into the new patch over about 1.5 s instead of jumping.

| Do | Rolls |
| --- | --- |
| REC (tap) | the sound: both voices, both layers, the rhythm and the drums. The scale, the effects, the matrix and the knobs stay. Two rolls in five are **Dry** (the effects set to nothing, the Space knob becomes Shape) |
| REC (double tap) | everything except the scale |
| REC (hold) | a mutation: every setting nudged a little from where it is |
| REC + a page button | only that page. **REC + SEL** rolls the scale |
| PRESET / ALGO | a new patch in the chosen style, keeping the scale / the next or previous seed: the whole patch, the scale too |

**SAVE + a page button** locks that page so rolls leave it alone: keep a scale or a voice you like and roll the rest.
**Hold PLAY and press key 13** to undo the last roll.

### The performance knobs

On the Perform page, K1–K4 are **Timbre** (the voices' tone), **Groove** (the rhythm and the drums), **Space** (the
effects; **Shape** in a Dry patch: the drums' envelopes as a kit) and **Motion** (how the layers move). The centre is
the patch as rolled. Each knob is not a single setting but a **path** through a dozen or more: every setting on it
goes its own way, so a full turn travels through several sounds. **REC + HOME** rolls new paths; **SAVE + HOME** locks
them. Hold PLAY for the performance keys: scenes 1–4 (tap to recall, hold to store), tap tempo, fill, freeze, latch,
mutes, undo and panic.

### Play it as a synth

The keys always play, with or without PLAY. **Stopped**, nothing plays by itself: MANIFOLD is a polyphonic synth,
every key a note of the scale (key 1 the root, each key up the next note, never one twice), always in tune with the
patch. The generators keep moving, silent, so whatever they modulate (the matrix, the synced LFOs) still moves under
your notes (**Setup → Keys → Stopped: Still** stops them as before 1.0.12). The 27 keys are three registers of nine,
bass, middle and top: **OCT − and OCT +** spread them apart (the top nine up an octave a step, the middle half as far)
or bring them back together, the root staying where it is; at 1–6 octaves the patch stays in that range and the keys
still have 27 notes of their own (see [Playing the keys](#playing-the-keys)). Each
layer's **Contour** (ARP, the *L1 Envelope* and *L2 Envelope* tabs, K3) shapes its notes: high is struck (a fast rise and fall), low is
bowed (a slow rise, long hold and slow release); about three rolls in ten are **crisp** (both layers sharp, plucked).
**Pluck** (ENV, the *V1 Colour* and *V2 Colour* tabs, K2) shapes the partials: right of the middle the top fades first, as a plucked
string's; left of it is **Bow**, the top coming in slowly and staying while the note is held. The voices (ENV)
set the tone and the effects (FX) are as they are in the patch. **Setup → Keys** chooses which layer the keys
play (or the drums), and **Latch** (PLAY held, key 8) holds notes for a drone. MIDI notes in (USB, Bluetooth or the TRS
jack) play the scale note nearest their pitch, with velocity, within the instrument's range. Press PLAY to let the
patch play around you again.

### Tuning: just or equal

MANIFOLD tunes in **just intonation**: every note is a whole-number ratio of the scale's root (3/2, 5/4, 7/4…), and
every partial of every note a whole-number multiple of it, so chords fuse instead of beating, and intervals outside
the piano's, such as the natural seventh (7/4), are notes of their own. Most other instruments use **12-tone equal temperament**, where every semitone is the
same size and every interval but the octave is slightly out of tune. **Temper** (SEL, the *Temper & surface* tab, K1)
moves every note continuously from its just ratio (Just) to the nearest equal-tempered pitch (Equal (12-tone)). The
root is always an equal-tempered pitch at A = 440 Hz, so even in Just the root agrees with other instruments.¹

¹ **To play with other synths or a band in 12-tone equal temperament:** SEL, *Temper & surface* tab, turn K1
fully right (the screen shows **Equal (12-tone)**); on the *Tuning* tab set **Root** (K3) to the song's key; for MIDI
out to other hardware choose Setup → MIDI out → **Tuning: Standard** (MPE sends the just pitches as pitch bends).
Temper is never rolled or put on a knob, so it stays while you roll; it is stored with a patch, and a fresh power-on
patch starts at Just. Scales built on high harmonics move furthest (the 7th harmonic by about a third of a semitone,
the 11th by half) and lose their character; a mode or the Chromatic scale gives a conventional keyboard.

---

## Install

MANIFOLD is a single firmware file, `manifold-VERSION.fwsc`. Installing it replaces the FM-1's current firmware;
you can go back to the stock firmware or any other FM-1 firmware the same way.

**From the web installer** (Chrome or Edge, desktop):

1. Connect the FM-1 to the computer with a USB data cable and switch it on.
2. Open the installer page on the MANIFOLD site and press **Connect**. Pick the FM-1 when the browser asks.
3. Press **Install** and wait for it to finish. The FM-1 restarts into MANIFOLD.

**From the command line** (with [fm1-base](https://github.com/charlesvestal/fm1-base) checked out):

```
python3 tools/fm1_install.py manifold-VERSION.fwsc
```

**Try it first in the browser.** The MANIFOLD site has the whole firmware running in WebAssembly on a drawn FM-1
(the *emu* page): click the buttons, drag the knobs, play the keys with the mouse or the computer keyboard. It
sounds the same as the FM-1, and patches you store there are kept in the browser.

**After installing**, the FM-1 starts on a fresh patch every time: a Groove-style roll on the 1-3-5-9 hexany with
its root on A1. It is silent until you press PLAY (the keys play at once).

---

## How MANIFOLD thinks

### The scale is a map

The notes of the scale are laid out like a tongue drum: the root (the **tonic**) and the scale's notes over one to
seven octaves (up to 32 notes; one to six octaves, or the keys' three registers spread apart; the keys get notes of their own over a narrow patch). Each note has a place on a **Tonnetz**, a map where neighbours are consonant: fifths run along one
axis, major thirds at 60°, natural sevenths at −60°. On the Perform page this map is the square on the left; each
small square is a note.

### Two layers of moving points

Each **layer** is a **generator**: one to eight **points** that move across the map along a **motion** (a
continuous function of time: an orbit, a chaotic flow, a run up the scale, a chord progression…). Each point also
carries an **envelope**, a loudness that changes continuously (a pulse, a swell, its own speed, the rhythm…).

A note sounds as loud as the points near it, weighted by their envelopes. A point sitting on a note is that note; a
point between two notes sounds both, crossfaded; a point crossing the map glides from note to note. **Reach** sets
how far a point's influence spreads.

Layer 1 is drawn as crosses, layer 2 as dots. The layers can also act on each other instead of both playing (see
[Route](#route-one-layer-shaping-the-other)).

### Each layer has a voice

Every sounding note is a bank of up to 16 oscillators at exact harmonics of the note. A layer's **voice** (Voice 1,
Voice 2) is one smooth function that sets all their levels and phases from a few controls: its slope, a formant that
fattens or thins it, its stride, its phase pattern, its weight. Anything can move these while notes ring and the tone
follows without a seam. Since 1.0.9 the voice **fuses**: where the ear would pick a harmonic out on its own (the
resolved harmonics, 800 Hz – 8 kHz), it is turned down, up to 9 dB, so the partials give a note its character
without being heard as separate tones.

### The rhythm is a landscape, not a grid

There is no step sequencer. The rhythm is a **stream**: a sum of smooth peaks at the bar, the half bar, the beat and
faster divisions (in twos, in threes, or both). It shades every envelope (Grip) and its peaks above a threshold are
**events** that the **drums** play. Swing, three-against-four, rotation and long-form variation are all continuous
controls on that one function.

### The drums ride the synth

The four drums (kick, snare, hat, tom) make no sound of their own and never change a note's pitch. A hit puts an
envelope and a change of colour (brighter, snappier) on a note that the synth is already playing. So the drums are
always in tune and always part of the same sound.

---

## The screen

![A typical page](img/manual/voice1-1.png)

Every page has the same three parts.

**Header.** The page's name and the part of it you are on. On the right: the **tempo** in BPM and the **transport**
(a triangle while it runs, a square when stopped), plus **BT** while Bluetooth audio streams. On the Perform page, a
**battery** gauge sits left of the tempo: 0–3 bars, amber at one bar or none, or **USB** when a computer powers the
FM-1. When you change something, its name and new value show in the header for a moment.

**Middle.** Four rows, one for each knob, K1 at the top. Each row shows the setting's name, its value in real units
(Hz, ms, BPM, notes, names) in large type and a bar under it (1.2.0: larger text, the rows taller). A dash means the
knob does nothing on this tab.

- **A dim row** (1.2.0) is a setting that does nothing in the patch as it is, with the reason where its bar was:
  "Lock engine only", "Drum choice Count only", "patterned drums only", "a Percussion layer only" and so on. It still
  turns, so you can set it before you switch to where it acts.
- **"~LFO 3"** after a setting's name (1.2.0) means the matrix moves it, from that source; a white tick on its bar
  shows where the route has it now. (The Perform page has no knob rows since 1.4.0: a knob shows its level in the
  header as it turns, and EDIT → Surface shows all four with their ticks.)

**Footer.** The tab shown and its neighbours; **SELECT** moves between them. On the right, where you are: the tab's
place among the page's tabs (3/10), or on the pages in groups (Drums: Rhythm, Arrange, Sound; Layers: Layer 1, Layer
2) the group and the tab's place in it ("Rhythm 2/10"). A fast turn of SELECT jumps to the next group or back.

**Help** (1.2.0). Hold a page button on its own for about 0.7 s: the screen lists what its gestures do on that page
(REC + the button, SAVE + the button, and the rest). Let go to return. This replaces the reminder that used to sit
under the tabs, and makes room for the larger rows. **Setup → Shortcuts** (1.4.0, Setup's last tab) lists every
gesture and performance key in one place.

![Holding SEQ](img/manual/help-drums.png)

**Color themes.** Nine: Glacier, Ember, Moss, Rose, Violet, Sunset, Lagoon, Gold and Mono (Setup → General → K1).

---

## Controls at a glance

### Knobs

| Control | On the Perform page | On any other page |
| --- | --- | --- |
| K1–K4 | the performance knobs: Timbre, Groove, Space, Motion | the four rows of the tab shown |
| SELECT | tempo (one BPM a detent) | the tabs |
| PRESET | choose a style and roll a patch in it (once the knob rests) | same |
| ALGO | the next / previous seed: a new patch, the same one every time for a given seed | same |

### Page buttons

| Button | Opens | What is there |
| --- | --- | --- |
| HOME | Perform (from Perform: Setup) | (1.4.0) the surface in 3-D, what is playing, the chips |
| SEL | Scale | scale, rotation, root, octaves; temper, surface; (1.4.0) Recall |
| ENV | Voices | (1.3.0) both voices: Voice 1's five tabs, then Voice 2's |
| EDIT | Edit | (1.2.0) the fast edits: 36 macros on nine tabs, then the Surface (1.4.0: in 3-D) |
| SEQ | Drums | the rhythm and the four drums |
| ARP | Layers | (1.2.0) both layers: motion, points, envelope, notes; layer 1's path view |
| LFO | Modulation | the modulation matrix, LFO 1–6 |
| FX | Effects | fuzz, filter, delay, reverb, compressor, output |
| GLO | Modes | (1.3.0) infinite mode (the walk) and its Harmonograph, then song mode (the bank played as a song) |

### Buttons and gestures

| Gesture | Does |
| --- | --- |
| PLAY (tap) | start / stop the generators and the rhythm (the keys always play) |
| PLAY (hold) | the performance keys appear on the white keys (see below) |
| PLAY held + white key 16 | (1.4.0) Recall on / off (see [Recall](#recall-your-own-playing-sel)) |
| REC (tap) | roll the sound: both voices, both layers, the rhythm and the drums (never the scale, effects or knobs; two times in five it makes the patch Dry, which sets the effects to nothing; from a Dry patch to a wet one it rolls the effects too, unless they are locked) |
| REC (double tap) | roll everything except the scale |
| REC (hold 0.7 s) | mutate: a small nudge to every continuous setting |
| REC + a page button | roll only that page (REC + FX or REC + LFO: the matrix, the LFOs and the effects together) |
| REC + HOME | roll the performance knobs' paths |
| REC + EDIT | (1.2.0) on the Edit page: roll the tab's four macros (on Surface, all of them); from any other page: all 36 |
| SAVE + EDIT | (1.2.0) the sound as it is becomes the macros' centre: every macro reads Patch again |
| REC + ARP, SAVE + ARP | (1.2.0) on the Layers page: roll or lock the layer shown; from any other page: both layers |
| REC + ENV, SAVE + ENV | (1.3.0) on the Voices page: roll or lock the voice shown; from any other page: both voices |
| PLAY on GLO | (1.3.0) start or stop the song (Song tabs) or the walk (Infinite tabs). While either runs, PLAY on any other page stops everything and ends it |
| REC + GLO | (1.3.0) a new shuffle (Song tabs) or a new seed (Infinite tabs) |
| a page button, held alone | (1.2.0) what its gestures do on that page (let go to return) |
| LFO held + a knob | (1.2.0) a route from an LFO to the setting on that knob's row (see [Routing with LFO held](#routing-with-lfo-held)) |
| REC + SEL | roll the scale (the only way a roll changes it) |
| SAVE (tap) | the Patches page: the banks and their slots (tap again: back to the page you were on) |
| SAVE + a page button | lock / unlock that page: rolls leave a locked page alone |
| SAVE + HOME | lock / unlock the performance knobs |
| SAVE + key 1–16 | store the patch in that slot of the active bank |
| HOME + key 1–16 | load the patch in that slot of the active bank |
| SAVE + OCT+ | keep the settings (theme, octave, MIDI, Bluetooth, keys); SAVE + OCT− does nothing |
| OCT − / OCT + | the scale's Octaves: 1–6 octaves (the keys keep 27 notes), then the keys' three registers in a row and spread 1–3 apart; on the Patches page, choose the bank |

---

## The Perform page

![Perform](img/manual/perform.png)

**The surface** (left, 1.4.0). The shape the notes sit on, drawn in 3-D: a **Plane** (a gridded sheet, tilted, that
sways slowly), a **Torus** (a ring, tilted so you see the hole) or a **Sphere** (a globe, low pitches to the south).
Every note sits where the engine places it and lights up as it sounds (brighter is louder; a held key is white and
larger). Layer 1's points are crosses, layer 2's are dots, each brighter while its envelope is up, each with a short
fading trail. The torus and the sphere turn to keep layer 1's path facing you; the far side is drawn dimmer. The
wireframe is in the colour theme's accent.

**What is playing** (right, top to bottom; a long name takes two lines):

- the **scale**;
- the rhythm's **engine** (Threshold or Lock) and the **surface** (Plane, Torus, Sphere);
- the **layers**: "Orbit / Drift" when both play; when one layer shapes the other, the carrier and how it is
  shaped: "Lorenz x Pass" (multiplies), "Lorenz + Pass" (adds), "Ladder on Orbit" (moves);
- the **style** and the **seed** (#34334), or the **patch** number if one is loaded.

**Chips** (1.4.0: three rows across the bottom; a chip is dim when off, in the accent colour when on, bright when lit):

| Row | Chips |
| --- | --- |
| The performance keys | **LATCH**, **FREEZE**, **FILL** and **DRUM KEYS** lit while on; **SCENE** shows the scene recalled ("SCENE 2") |
| What sounds | **L1**, **L2**, **GEN**, **DRM** on while layer 1, layer 2, the generators and the drums play (DRM lights on each hit); **RECALL** on while Recall is, lit while it plays |
| How it plays (Setup) | **KEY LOCK** (Setup → Keys), **CLOCK** (a MIDI clock followed), **LOCKS** (any page, or the knobs, locked against rolls), **DRM MIDI** (the drums to MIDI only) |

**The performance knobs** have no bars here since 1.4.0: turning one shows its name, its level and how many settings
ride it in the header. EDIT → Surface shows all four as bars beside the surface.

![Turning a knob](img/manual/perform-knob.png)

While the transport runs, the screen redraws the surface and the chips ten times a second and the rest once a second
(1.4.0): the text is drawn only when it changes, which leaves the main loop more time on a busy patch.

### The performance knobs

Each knob rides a **path** through most of the settings of its part of the instrument. Turning it does not just
scale one value: every setting on the path goes its own way, and the half-way point can lean somewhere different
from the end, so a full turn is a journey through several different sounds. The header shows how many settings ride
the knob as you turn it.

| Knob | Part of the instrument | Always on its path |
| --- | --- | --- |
| **Timbre** | both voices (their Colour too), both layers' Balance, the drums' Bright | Tone, Formant at, Formant, Tilt, Depth and Weight of the voices; Balance |
| **Groove** | the rhythm and the drums (the hits' Pluck and Odd / even too), the drums' levels (±4 dB at most) | Density, Swing, the drums' levels; in a genre style, each pattern (to its busier or sparser relatives, a few lines along the library) |
| **Space** | the effects | filter cutoff and resonance, reverb mix, size, decay and damp, delay send and feedback |
| **Motion** | both layers, the path view and the LFOs, the patterns' rotations and fills, the layers' levels (±3 dB at most, one up as the other goes down: which layer leads) | layer 1's Rate and Reach, the layers' levels; in a genre style, often the hat's and the fourth part's rotation (by 8ths) |

**A Dry patch** (two rolls in five; a quarter before 1.0.7) starts with its effects doing nothing: no fuzz, the filter wide open, nothing
sent to the delay or the reverb. An effect set so is not run at all, which leaves the FM-1 more headroom (the delay and
the reverb stop once their tails have rung out; the filter glides out over about 30 ms). They are still there: turn one
up on its FX page and it runs as in any patch. The Space knob becomes **Shape** (FX → Output, K4, **Space knob does**:
Shape or Effects): the room the instrument makes itself instead of an effect's.

| Knob (Dry) | Part of the instrument | Always on its path |
| --- | --- | --- |
| **Timbre** | as above, but for the voices' Width, Spin and Pluck | as above |
| **Groove** | as above, but for the drums' envelopes, Snap, Pluck and the duck; with the compressor's **Pump** | Density, Swing, Pump, the drums' levels |
| **Shape** | each drum's Attack, Hold, Decay, Curve, Settle, Snap and Pluck; the kick's duck; the layers' Contour; the voices' Pluck, Width and Spin; the compressor's attack | the drums' envelopes as a kit: one way the kick and the tom bloom long and open while the snare and the hat stay tight and snappy, the other way it all pulls in close (which way, and how far, is rolled); the layers' Contour; the voices' Width |
| **Motion** | as above, but for the layers' Contour | as above |

A Dry roll also sets the kit's roles: the kick and the tom long, the snare and the hat short and snappy. Its routes
in the matrix go nowhere near the effects.

The master, the drum bus level and Temper are never on a knob. **REC + HOME** rolls new paths; **SAVE +
HOME** locks them so rolls keep them. The knobs can also be turned by the modulation matrix: see
[Knobs as destinations](#knobs-as-destinations). On EDIT → Surface a white tick on a knob's bar shows where the matrix
has it.

### The performance keys

![PLAY held](img/manual/perform-keys.png)

Hold **PLAY**: the white keys become the performance keys and the screen shows the map. Let go of PLAY to return.

| White key | Does |
| --- | --- |
| 1–4 | **Scenes 1–4**: tap to recall (a 1.2 s morph); hold a second to store the current sound in it (see [Scenes](#scenes)) |
| 5 | **Tap** tempo: from the second tap, averaged over the last four; a pause of over 2 s starts again (so taps reach down to 30 BPM; SELECT goes to 10) |
| 6 | **Fill**: both layers' energy up while held |
| 7 | **Freeze**: the reverb holds what it has, forever, until pressed again |
| 8 | **Latch**: keys stay on after you let go (press a latched key again to release it) |
| 9 | mute / unmute **Layer 1** |
| 10 | mute / unmute **Layer 2** |
| 11 | mute / unmute the **Generators** (the keys still play) |
| 12 | **Drums** on / off |
| 13 | **Undo** the last roll, mutation or seed |
| 14 | **Panic**: everything off |
| 15 | **Drum keys**: the keys play the drums, and back |
| 16 | **Recall** on / off (1.4.0): your own playing, continued (see [Recall](#recall-your-own-playing-sel)) |

Under the map, a reminder: a scene key held a second stores the scene.

---

## Playing the keys

![A held key](img/manual/perform-key.png)

**The keys play the scale, not the chromatic keyboard.** Key 1 is the root and each key up is the next note of the
scale in pitch order, so every key is in tune with the patch, and no two keys play the same note. **OCT − and OCT +**
step through the scale's **Octaves** (SEL → Octaves, K4), in this order:

- **1–6 octaves**: the patch (the generators, the drums' notes) stays in that range; the keys still get **27 notes**,
  the patch's and then their own above it. A patch can stay deep and dark under a melody you play over it. (A wide
  scale gets fewer octaves: 32 notes at most. 5 and 6 octaves came back in 1.0.12.)
- **Keys in a row** and **Spread 1–3**: the keys and the patch share the scale's 32 notes in three registers, keys 1–9
  the bass, starting on the root, 10–18 the middle and 19–27 the top; Spread lifts the top nine an octave a step and
  the middle half as far.

OCT − / OCT + pass over a step that would make the same notes as the one before it (a 12-note scale has no room past
2 octaves; the harmonic series stops at 16 partials; a Spread too wide for the root comes in), and the screen names
what you get. The keys stop at about E8: past it (a two-note scale, a high root) the top keys are silent. With the
harmonic series the keys go on past the 16th partial with the upper partials' octaves (18, 20 … 32). (Key octave, in
Setup, is gone since 1.0.12: Octaves and Root do what it did, without repeating notes.)

**A key is an input into the system, not a note-on.** Pressing a key sounds its note directly (with the key's
velocity) and **pulls the layer's points toward that note** over about 0.15 s, so the motion bends around what you
play; it lets go when you release. The patch's own envelope shapes the key's note: a sharp Contour gives a struck
note (fast rise and fall, a release of a few tens of ms), a soft one a bowed note (slow rise, long hold, slow release:
up to a second's rise and seconds of release). Since 1.0.9 about three rolls in ten (Ambient and Cosmic about one in
seven) are **crisp**: both layers' Contour near sharp and a Pluck on each, so the keys play quick and tight. For your
own patch, turn both layers' Contour up (or set Setup → Keys to the layer that is sharp). While the generators run, a
held key also breathes with the layer's envelope.

**Which layer the keys play** is set in Setup → Keys: Layer 1, Layer 2, Both layers, or Drums. Since 1.1.0 it is
the patch's own, and a roll sets it (see Where the keys go, below). **Whether a key pulls the moving points** toward its note is the patch's own setting (ARP, *L1 Notes*, K2): off,
a key plays exactly its note, for melodic lines.

**Drum keys** (performance key 15, or Keys play → Drums): the keybed is split into the four drums, the kick at the
bottom, then the tom, the snare and the hat at the top (about seven keys each; MIDI notes above the keybed play the
hat). Each key plays its drum on its own note, at its velocity, on the drum layer; on a Percussion layer it strikes the
body there, the transport running or not (1.1.0; before, key k played drum k mod 4 on whatever note the drum chose).
When both layers play **Percussion** the keys always play the drums this way (Setup → Keys shows "Drums (Perc)").
With MIDI out on, a drum key sends only its drum's note (1.2.0; before, it sent the key's own note as well).

**Where the keys go** (1.1.0) is the patch's own: saved with it, back when it loads, and set by every roll: the
drums when both layers play Percussion, the synth layer when one does, both layers when neither does. Keys play (or the
drum-keys key) changes it for the patch in hand, until the next roll or load. A patch saved before 1.1.0 takes what a
roll would give it.

**Latch** (performance key 8) holds every key you press until you press it again.

---

## Rolls, styles, locks and undo

A **roll** makes a new patch from a random **seed**, shaped by the current **style**. The same seed and style always
give the same patch.

| Style | Character |
| --- | --- |
| **Wild** | everything anywhere: the whole range of every setting (45–165 BPM); a quarter of the rolls take genre patterns too, from any of the ten genres |
| **Hip-hop** | dusty, mellow keys through a filtered sampler, a heavy low bass, a touch of saturation; minor pentatonic, Dorian, blues; boom-bap, lo-fi, West Coast, trap and Southern [patterns](#patterns), heavily swung (about 62–100 BPM); a long deep kick, short hats |
| **Linear** | rhythmic and bright, runs and loops on the beat, drums on most of the time, MANIFOLD's own linear drumming rather than a genre's patterns (80–132 BPM). (1.0.15) Each roll draws the rhythm's pulses: each one's fraction of the bar (1, 1/2, 1/3 … 1/20, 1/32) picked as often as the pattern library's hits land on it, every genre but Gamelan counted equally; a fraction picked twice is twice as strong. Called Groove before 1.0.14 (the Groove *knob* is another thing) |
| **Ambient** | slow, soft, wide; swells and drifts, down to a single slow note; drums rarely (40–90 BPM) |
| **Cosmic** | strange scales and combs, passing motions, anything from sparse and slow to dense (60–135 BPM) |
| **House** | warm, round chords and stabs over a deep bass, the compressor pumping; minor and Dorian; classic, deep, tech, techno, garage and disco patterns: the kick on every beat, the clap on 2 and 4, off-beat and 16th hats (112–142 BPM) |
| **Machine** | glassy, metallic, hollow combs and twangs; the harmonic series, whole tone, the hexany; an IDM rhythm, drums always on, the matrix moving the rhythm's own controls firmly (80–170 BPM) |
| **Breakbeat** | bright and edgy rave stabs, a growling bass, drive often; minor, Phrygian, Hijaz; the classic breaks, big beat and nu-skool (mostly 96–140 BPM), a third of the rolls jungle and drum'n'bass at 160–178 |
| **Funk** | clavinet and slap-bass tones, bright, buzzy and plucked, loud notes snapping open; Dorian, Mixolydian, minor pentatonic, blues; six eras equally: James Brown, New Orleans second line, P-Funk, go-go, Minneapolis, modern funk and neo-soul (82–130 BPM); a tight kit, ghost notes everywhere |
| **Latin** | struck wood and tuned bars (marimba, vibes), a montuno's keys, a round tumbao bass, a warm room; major, harmonic minor, Phrygian dominant; seventeen styles equally: son montuno, salsa, mambo, cha-cha-chá, songo, rumba guaguancó, bembé (6/8), samba, bossa nova, baião, partido alto, samba-reggae, reggaeton, merengue, bachata, cumbia, tango and habanera. The kick is the bass drum (bombo, surdo, tumbao), the snare's part the rim or clave, the hat a shaker, cáscara or güira, the fourth the congas, tamborim or bongos |
| **Indie** | guitars, jangly to fuzzed, strummed and ringing, drive on more often than not, a big room; major, Mixolydian, Aeolian; seven styles equally: straight 8ths, motorik, dance-punk, post-punk, garage rock, dream pop and shoegaze, punk (66–180 BPM); now and then 7/8, 5/4 or 7/4 |
| **Dub** | (1.0.11) the skank's short, muted chords and an organ's bubble over a deep, round bass, dark and plucked, a lot of space, a spring's room and the delay thrown long (a dotted 8th or a beat) and fed into the reverb; minor, Dorian, minor pentatonic, lovers rock's major; Jamaica to the sound systems: ska, rocksteady, one drop, rockers, steppers, flying cymbal, nyabinghi, rub-a-dub, lovers rock, digital dancehall, UK steppers, dub techno and dubstep (mostly 66–150 BPM); a deep, long kick and a rim's crack |
| **Afrobeat** | (1.0.11) highlife's and soukous's ringing, picked guitars, horn stabs and an organ over a busy, round bass, a live room; major, Mixolydian, the pentatonics, Dorian; West Africa's bell patterns in 12/8 (agbekor, adowa, the Mande djembe), kpanlogo, highlife, Tony Allen's afrobeat, jùjú, soukous, makossa, mbalax, and South Africa's kwaito, amapiano and gqom, afro house and afrobeats (78–148 BPM); a kit's punch, a crisp snare, a shaker, a bell or congas on the fourth |
| **Gamelan** | (1.0.11) bronze, struck and ringing, hollow and metallic, the paired instruments' beating (wide Spin), a long, open room; pelog, slendro, selisir and their Japanese kin; the gong cycles of Java (lancaran, gangsaran, ketawang, ladrang, srepegan, sampak, the kendhang's ciblon), Bali (gong kebyar, baleganjur, legong, kecak, gender wayang) and Sunda (degung, jaipongan), from the slow ladrang (30–46 BPM, a 16th to each beat of the cycle) to the battle music of sampak: the gong on the kick's part, the kendhang on the snare's, the kethuk and kotekan on the hat's, the kenong and kempul on the fourth |
| **Iqa** | (1.0.11) the takht's oud and qanun, plucked and ringing, and a ney's held line over the darbuka, riq and tabl, a warm, close room; the maqam (Rast, Bayati, Saba, Sikah, Huzam) and Hijaz, Phrygian dominant, the double harmonic; the iqa'at of the Arab world, Turkey, Persia and North Africa in their own meters: maqsum, baladi, saidi, wahda kabira, sofyan, mahraganat, ayyoub, malfuf, fallahi, khaliji, masmudi kabir, chiftetelli and gnawa (4/4 and 2/4), sama'i darij, yürük semai, the Persian six and Moroccan chaabi (3/4 and 6/8), aksak, karşılama and the Roman havası (9/8), sama'i thaqil and aksak semai (10/8), dawr hindi and devr-i hindi (7/8), türk aksağı (5/8) and curcuna (10/16), mostly 84–140 BPM. The kick is the dum, the snare the tek and its ka ghosts, the hat the riq, the fourth the sagat or tabl |
| **Drum Kit** | (1.0.14) a drum machine made of the patch: each roll takes one of eight genres (Afrobeat, Funk, Hip-hop, Dub, Breakbeat, House, Indie, Latin) and is that genre's roll through and through (its scales, sounds, patterns and tempo), never a mix as in Wild; then [Percussion](#percussion) goes on one layer, on both about a third of the time, struck by the drums. The seed picks the genre, so ALGO steps through them; the Perform page shows it ("Kit: Funk") |

The genres (Hip-hop, House, Breakbeat, Funk, Latin, Indie, Dub, Afrobeat, Gamelan, Iqa, and Drum Kit's) build their drums from a
**pattern library trained on 1,928 genre patterns**, 150 or more different ones for each (see [Patterns](#patterns)). Each roll walks a decision tree through its
genre's corpus: a root pattern (an era or sub-style, all of a genre's equally likely in Funk, Latin and Indie), a kick,
then a snare that goes with that kick, then hats that go with both, then the swing those hats are played with. The
parts mostly keep to the root's style (three times in four or more), and now and then borrow from another of the
genre's. Most rolls are combinations the corpus never has, but they keep its rules. The 6/8 feels (bembé) are played
with triplet swing: each beat's two 8ths land on the first and third triplet. An odd meter (an iqa's 9/8, Afrobeat's
12/8 bells, Indie's 7/8) is rolled whole: every drum in the root's meter, each line looping at its own length.

**Scales in the new styles.** PRESET keeps the scale you have, in every style. Gamelan and Iqa sound most like
themselves in their own scales (pelog, slendro and selisir; the maqam): roll one with **REC + SEL**, or step **ALGO**,
which rolls the whole patch, scale included.

**Percussion in rolls** (1.0.14). Outside Drum Kit, about one layer in thirteen plays [Percussion](#percussion) in
the rhythmic styles (a third as often in Ambient and Cosmic, two thirds in Machine, Breakbeat and Gamelan), on Hold or
Organ, with few points' reach. The drums then ride the Percussion layer (both Percussion: Split; 1.0.15, before the
other layer), so they strike its body and the other layer has none. (1.0.15) A rolled Percussion layer sits on the full thud at the Motion knob's centre (Q at its least, 2; Body
at the boom, 1200 Hz), and its Q, Sympathy, Body, Reach and Energy always ride Motion, each its own way at each end: Q
rises both ways, Body falls, the others wherever the roll sends them.

**Sound categories in rolls** (1.0.14). Half the rolls do not draw a voice's settings one by one, which lands most
patches in the middle and alike: each layer takes one of seventeen **categories** (Pure, Hollow, Nasal, Brass, Bowed,
Saw, Square, Organ, Mallet, Pluck, Glass, Metal, Pad, Sub, Whistle, Air, Buzz), a corner of the sound where a dozen
settings agree, and draws within it. The style weights them, a low layer leans to Sub, Pad, Organ, Bowed and Pure and
a high one to Pluck, Mallet, Glass and the bright ones, and the two layers never take the same. A category that wants
struck, held or swelling notes moves the layer's envelope into that family. The knobs' paths are then fitted round the
sound rolled: a path that would run into the end of a setting's range turns, so both ends of a knob still move it.

**The matrix in rolls.** Every curated style rolls 3–10 routes (Machine up to 12: two to four more on the rhythm's own controls) to a wide list of musical places
(the voices, the motions, the path, the rhythm, the drums, the effects), deep enough to be heard, each limited so
nothing shuts or runs away. A route that would feed a layer back into itself (its own envelope moving its own path)
is never rolled. The genre styles sometimes route a slow LFO or the bar's random to a pattern, so it walks among its
relatives.

**What a roll changes:**

- **REC (tap)** rolls the sound: both voices, both layers, the rhythm and the drums, and Dry or not (two in five Dry).
  Its knobs' paths stay as they were; a double tap (or REC + HOME) gives a Dry patch Shape's kit paths too.
- **REC (double tap)** rolls everything but the scale: the sound, the matrix, the LFOs, the effects and the knobs.
- **REC + a page button** rolls only that page. **REC + SEL** is the only roll that changes the scale.
- **PRESET** rolls everything but the scale in the chosen style; **ALGO** steps through seeds (the whole patch, the
  scale too).
- **REC (hold)** mutates: every continuous setting moves a little from where it is.

**Locks.** Hold **SAVE** and press a page button to lock that page: rolls and mutations leave it alone. The header
shows LOCKED on a locked page. Lock the scale, a voice you like, or the matrix (SAVE + LFO) and keep rolling the
rest.

**Undo.** Performance key 13 undoes the last roll, mutation or seed change.

**Morphs.** A roll glides into the new patch (about 1.5 s; 0.3 s in Wild) instead of jumping. Settings that rebuild
the map (scale, rotation, root, octaves, surface) cause a short silence of about 15 ms.

---

## Patches and scenes

![Patches](img/manual/patches.png)

**Patches.** 64 slots: four banks (A–D) of 16, one slot per key. **SAVE + key** stores everything in that slot of
the active bank: every setting, the matrix, the knobs' paths and positions, the locks and the four scenes. **HOME +
key** loads it. While SAVE or HOME is held (or the Patches page is open), the keys that hold a patch in the active
bank light up, and the key of the patch you are playing (the one you last loaded or saved) **blinks**, so you can see
where SAVE would put it back; after a roll nothing blinks, as that sound is not stored yet. The Perform page
shows "patch B5" while a loaded patch is unchanged by rolls. If a patch was the last thing you loaded, it comes back
at power-on, with its bank active; otherwise the FM-1 starts on a fresh roll.

**The Patches page.** A tap on **SAVE** opens it; another tap goes back to the page you were on (HOME and the page
buttons leave it too). It shows the four banks with how many patches each holds, and the active bank's 16 slots:
a stored patch lit, the one playing bright.

| On the Patches page | |
|---|---|
| K1, or OCT − / OCT + | choose the bank (A–D) |
| SAVE + key 1–16 | store in that slot of the bank shown |
| HOME + key 1–16 | load from it |
| K4 (turn right) | keep the settings; the row says "unsaved" when there is something to keep |

The bank stays active when you leave the page, so SAVE + key and HOME + key work on it from any page. Storing over a
slot that holds a patch replaces it, without asking.

**Patches and firmware updates.** Updates keep the patches and the settings. 1.0.4 moved the patches into a shared
area of the flash to make room for 64: the 16 slots of earlier versions become bank A by themselves at the first
power-on. Do not go back to a version before 1.0.4 afterwards: it would miss some patches and forget the Bluetooth
speakers, and storing a patch there could overwrite others.

**Patches from before 1.0.5** load: the patterns' settings are new and arrive off (every drum Linear), with the keys'
pull on, and each layer's Balance at Balanced. They may sound different: the voices themselves changed in 1.0.5. A patch saved by 1.0.5 is in a newer format that 1.0.4 cannot read (it shows those slots as
Empty), so stay on 1.0.5 or later once you have saved with it.

**Patches from 1.0.5** load in 1.0.6 as they were (wet, Drum notes at Follow). A patch saved by 1.0.6 is in a newer
format again, which 1.0.5 shows as Empty. **1.0.7** keeps 1.0.6's format: patches move between them both ways. **1.0.8**'s pattern library is larger, so its
patches are in a new format again: 1.0.5–1.0.7 patches load with exactly the drum patterns they had (each moved to the
same line in the new library), but a patch saved by 1.0.8 shows as Empty in 1.0.7 and earlier.

**Patches in 1.0.9.** Every earlier patch loads, but it plays through the new voice (fusion, the formant both ways,
Weight), so it can sound different: usually fuller in the bass and softer at the top. Each patch keeps what it had
where the meaning of a setting moved: the same scale (six were added in the list), the same envelope (nine were
added), the same Pluck (now the right half of the knob), its Center and Band as the same formant, and its Octaves
(5 octaves becomes the keys' registers in a row, 6 and 7 Spread 1 and 2). A patch saved by 1.0.9 shows as Empty in
1.0.8 and earlier.

**1.0.10 keeps your saves.** On the FM-1, 1.0.8 and 1.0.9 erased the patches they had saved at the next power-on.
1.0.10 fixes that and keeps 1.0.9's patch format, so patches move between 1.0.9 and 1.0.10 both ways, but only 1.0.10
keeps them across a power-off. Patches already lost this way cannot be brought back.

**Patches in 1.0.11.** The pattern library is larger and there are eight more scales, so 1.0.11 saves in a new format.
Every earlier patch loads with exactly the drum patterns it had (each moved to the same line in the new library, with
its scenes, its knobs' paths and its routes to them), and the same scale. A patch saved by 1.0.11 shows as Empty in
1.0.10 and earlier.

**Patches in 1.0.12.** Every earlier patch loads as it was: a synced LFO keeps the period it played (its rate is now a
musical division), and Octaves keeps its setting in the longer list (5 and 6 octaves were added). 1.0.12 keeps the
format's name, so 1.0.11 opens its patches, but reads their Octaves and synced LFO rates wrongly: stay on 1.0.12 once
you have saved with it. **Settings**: Key octave is gone (its place is Velocity, Normal); the new Keys settings start
at Drums Sound, Stopped Moving, Key lock Off.

**Patches in 1.0.13.** The format is 1.0.12's: patches move between them both ways and nothing in them changes. They
play through a revoiced low and top end, so they sound different: cleaner in the bass, more open at the top, the drums
quieter in the mix (see [Setup → EQ](#setup-home-twice) for the room). The settings from 1.0.12 are kept; the EQ starts
flat.

**Patches in 1.0.14.** Every earlier patch loads as it was: its voices on **Natural** partials (as they sounded), its
Phrase at 1 bar, its scale the same one (the list is in a new order, and four duplicate names are now one scale each:
Lydian hexad is Golden Gate, Dorian hexad is Celtic minor, Kurd is Minor (Kurd), Hijaz is Phrygian dom (Hijaz)). The
style called Groove is now Linear. A patch saved by 1.0.14 shows as Empty in 1.0.13 and earlier.

**Patches in 1.0.15.** Every earlier patch loads as it sounded: no FBAM, the rhythm's fixed pulses (a Linear patch
from before keeps them; a new Linear roll draws its own), its drum layer as saved. A Percussion layer plays 6 dB louder
than in 1.0.14. A patch saved by 1.0.15 shows as Empty in 1.0.14 and earlier. The settings carry over; the voice and
partial caps that were on Setup → Load are gone (every layer plays its 8 voices and 16 partials a note).

**Patches in 1.1.0.** The format is 1.0.15's: patches move between them both ways and sound the same. A 1.1.0 patch
also keeps where the keys go (Keys play); an earlier patch takes what a roll would give it (Drums with Percussion on
both layers, the synth layer with Percussion on one, both layers otherwise), and 1.0.15 ignores it. The settings carry
over.

**Patches in 1.2.0.** Every earlier patch loads and sounds as it did, with no pulse set by hand. A 1.2.0 patch keeps
the pulses you set by hand on the Drums page's *Pulses* tabs (12 bytes more); 1.1.0 and 1.0.15 read it without them.
The fast edits are not stored: a patch saves the sound they made, and loads with every macro at Patch. The settings
carry over.

### Scenes

Four snapshots inside the current patch, on performance keys 1–4 (white keys 1–4 while PLAY is held).

- **Store:** hold PLAY, then hold a scene key for about a second. The scene keeps every setting and the four
  performance knobs' positions.
- **Recall:** hold PLAY and tap the key. The continuous settings glide to the scene over 1.2 s; the discrete ones (an
  envelope, a pattern, the engine) switch at once. The Perform page's header shows "SCN 2" while you are on it.
- Scenes are saved with the patch, and Key lock (Setup → Keys) keeps the scale, rotation and root as they are.
- A turn of the fast edits (EDIT) goes back to Patch on a recall: the scene is the sound.

1.2.0 fixes a short tap storing the scene instead of recalling it: a tap always recalls, and only a hold of a second
stores.

A way to use them: store a sound you like as scene 1, push the knobs and the settings somewhere wilder and store that
as scene 2, then move between them while you play: the glide makes a sweep, not a jump.

**Settings** (theme, velocity, MIDI channel, output and clock in, Bluetooth, keys, the EQ, the style) are kept with
**SAVE + OCT+** (hold SAVE first), or K4 on the Patches page. The SAVE button lights while there are changes not kept
yet; without keeping them, the next power-on brings back the settings as they were. Storing a patch keeps them too.

---

## Scale (SEL)

![Scale: Tuning](img/manual/scale-1.png)
![Scale: Temper & surface](img/manual/scale-2.png)

| Tab | Knob | Setting | Range | What it does |
| --- | --- | --- | --- | --- |
| Tuning | K1 | **Scale** | 56 scales | the set of notes (below) |
| | K2 | **Rotation (the tonic)** | each note of the scale | which note is the root: the same notes, another mode (named "/2", "/3"…) |
| | K3 | **Root** | A0–A3 | the tonic's pitch |
| | K4 | **Octaves** | 1–6 octaves, Keys in a row, Spread 1–3 | 1–6: the patch's notes, the scale over as many octaves, every note (at most 32: a wide scale gets fewer octaves); the keys still play 27 notes, their own above the patch's (1.0.12). Then the scale's 32 notes from the tonic in three registers, the keys' 9 low, 9 middle and 9 top with 5 more above them for the motion: **Keys in a row** one after the other; **Spread 1–3** the top an octave higher a step and the middle half as far. The top note stays under about 5.3 kHz (a spread too wide for the root comes in a step). Also **OCT − / OCT +**, which pass over a step that makes the same notes as the one before; the value shows what you get (the series: its partials). Rolls (1.0.14): Keys in a row a third of the time, 1–6 octaves half of it (with the wider partials one octave of notes is plenty), Spread 1 one in ten, Spread 2 one in fifteen |
| Temper & surface | K1 | **Temper** | Just … Equal (12-tone) | moves every note continuously from its just ratio to the nearest equal-tempered pitch, to play along with other instruments |
| | K2 | **Surface** | Plane, Torus, Sphere | the shape of the map: the plane reflects at its edges, the torus wraps around, the sphere has no edge (a path over a pole comes down the other side) |

Changes to Scale, Rotation, Root, Octaves and Surface take effect when the knob rests (about 0.3 s) and rebuild the
map (a moment of silence). Temper retunes without a rebuild.

**The 56 scales**, in order by kind (1.0.14), each kind from the plainest to the most coloured, so turning Scale
moves through relatives:

- **Pentatonic and smaller**: Fifths, Suspended, Major pentatonic, **Yo** (1 9/8 4/3 3/2 5/3, open, no third; also
  Ritusen), Egyptian, Minor pentatonic, **Man Gong** (1 6/5 4/3 8/5 9/5: soft and dark, no seconds), **Major 9th**
  (1 9/8 5/4 3/2 15/8), Kumoi (Dorian pentatonic), In.
- **The hexany and its kin**, six notes as close to it as just tunings come: Hexany 1-3-5-9, Hexany pentatonic (the
  hexany without its 4/3), Hexany major 7 (the hexany and 15/8), Golden Gate (Euler's Lydian hexad: 1 9/8 5/4 45/32
  3/2 15/8), Major hexatonic, **Mixolydian hexatonic** (1 9/8 5/4 4/3 3/2 16/9, no sixth), Celtic minor (Amara, the
  Dorian hexad: 1 9/8 6/5 4/3 3/2 9/5), Blues.
- **Modes**, bright to dark, then the coloured ones: Lydian, Major, Mixolydian, Dorian, Minor (Kurd), Phrygian,
  Melodic minor, Harmonic minor, Acoustic (overtone), Phrygian dom (Hijaz), Double harmonic.
- **The harmonic series and the septimal**: Harmonic pentatonic, Septimal pentatonic, Harmonic hexatonic
  (8:9:10:12:14:15), Harmonics 4-8, 6-12 and 8-16, Harmonic series (the tonic's partials 1, 2, 3…, not folded into an
  octave), Odd harmonics, Hexany 1-3-5-7 (Erv Wilson's septimal hexany: 1 15/14 5/4 10/7 3/2 12/7), **Utonal
  pentatonic** (1 8/7 4/3 8/5 16/9: the harmonic pentatonic upside down), Undertones 8-16.
- **Tongue drum and handpan** tunings, by their makers' names: Pygmy, Akebono, Integral, Sabye, Aegean.
- **Symmetric**: Whole tone, Diminished, Chromatic.
- **Maqam and gamelan** (1.0.11): **Rast**, **Bayati**, **Saba**, **Sikah** and **Huzam**, the maqam's neutral
  (three-quarter-tone) steps as 11-limit ratios (12/11, 11/9, 18/11, 11/6: each within a few cents of the Arab
  quarter-tone grid), and Java's and Bali's **Slendro** (five near-equal steps of about 240 cents), **Pelog** (seven
  unequal ones, small and wide) and **Selisir** (the gong kebyar's five of pelog), in 7-limit just intonation after Lou
  Harrison's. Temper moves the neutral steps to the 12-tone note a Western player uses for them (Rast's neutral third
  as E, Bayati's second as E flat). Gamelan and Iqa roll these; the other styles do not.

New in 1.0.14 are Yo, Man Gong, Major 9th, Mixolydian hexatonic and Utonal pentatonic; four names that were the same
notes as another scale are now that scale. **Blues** is 1 6/5 4/3 7/5 3/2 9/5 (the minor pentatonic and its blue
note); before 1.0.14 its seventh was 7/4, a fifth 49 cents flat over the 6/5, which made it sound out of tune.

Why the 1-3-5-9 hexany sounds so musical for a scale built from arithmetic: it uses only 3 and 5 (no 7, 11 or 13),
its smallest step is 112 cents (nothing crowds), it holds a pure major triad on the tonic and its relative minor, and
its second is 10/9 rather than 9/8, which makes the chord on the second a pure minor triad too. Of every six-note set
tried, its intervals are the simplest on average. Its minor mirror (1 6/5 4/3 3/2 8/5 9/5) is Rotation 6 of it.

**The genres' scales** (1.0.14). Besides its own scales, every genre takes a consonant one in two rolls of five (Gamelan
and Iqa one in seven): the bright genres (House, Funk, Latin, Indie, Afrobeat) from Golden Gate, Sabye, the major and
Mixolydian hexatonics, Hexany major 7, Major 9th, Aegean, Yo, the hexany, Major pentatonic and Harmonic hexatonic; the
dark ones (Hip-hop, Breakbeat, Machine, Dub) from Celtic minor, Pygmy, Integral, Akebono, Man Gong, Kumoi, the hexany
and its pentatonic, Minor pentatonic, Suspended and Egyptian.

Every note is a whole-number ratio of the tonic (1/1). Notes that hold the key more strongly (the tonic, its fifth, its
third) have more **tonal weight**: the motions lean toward them. Each layer's **Balance** (ARP, the *Notes* tabs) decides how
its loudness spreads over the notes' range: evenly, toward the bass, or toward the middle.

---

## Recall: your own playing (SEL)

![Recall](img/manual/recall-1.png)
![Recall memory](img/manual/recall-2.png)

**Recall** (1.4.0) listens to everything you play, all the time, and plays it back to you: not as a recording, but as
a continuation, phrase after phrase in your own manner. There is nothing to arm and nothing to record. Noodle for a
while, then press **PLAY + white key 16** (or turn on SEL → Recall → K1): at the next bar Recall plays your strongest
phrase and goes on from there, in the scale, the root and the tempo playing now. Press it again and it stops at once.
If the transport was stopped, starting Recall starts it.

**What it hears.** The keys and MIDI in, as notes: which note, how hard, when in the beat and how long. It cleans what
it hears as it goes: a key doubled within 30 ms counts once, a quick slip to the neighbouring note (a short note
corrected within 60 ms) becomes the note you meant, and a soft, very short brush of a key is dropped. It does not
listen while Recall itself plays (so it never learns from itself) or while the keys play the drums.

**What it plays.** Recall weighs every four-note fragment of your history: one you have played more often than chance
would give it (a Poisson test against how common its notes are) counts as yours, and the noodling between fades out.
Then, like a pianist continuing a phrase, it looks at the last few notes it played, finds where you played the same
notes and chooses what came next, more often the fragments you returned to. **Every stretch it plays is one you
played.** Notes are kept by their place in the scale (octave and step), so a phrase played in one scale moves into
another; timing by its place in the beat and bar, so it follows any metre. Recall's notes play both layers as the
keys do (the Velocity curve applies) and go out on MIDI as key notes. Panic (performance key 14) stops it.

| Tab | Knob | Setting | What it does |
| --- | --- | --- | --- |
| **Recall** | K1 | **Recall** | **Off** / **On** (**On, playing** while it plays; **Off (nothing yet)** until it has heard a few notes). The same as performance key 16; not kept by SAVE + OCT+ |
| | K2 | **Freedom** | 0–100 (50): low, it follows long stretches of your playing closely and seldom leaves a phrase; high, it matches on fewer notes and jumps between your phrases more often. Even at 100 every stretch is yours |
| | K3 | **Memory** | what it draws on: the last **5 min** or **30 min** of playing (time actually playing, not the clock), this **Session** (since power-on, the default) or **All** it has kept. Recent playing counts a little more than old |
| | K4 | **Quantize** | **Off** (as you played it), **1/16**, **1/8**, **1/8T**, **1/4**: the notes pulled to that grid as they play (the history is never changed) |
| **Recall memory** | K1 | **Learn** | **On** (the default) / **Off**: whether it listens |
| | K2 | **Keep history** | **On** (the default): what it hears is kept in the flash across power-off. **Off**: nothing more is written (what is there is still used) |
| | K3 | **Forget** | turn right ("SAVE to forget"), then press **SAVE** within 6 s, with the sound stopped: the whole history goes, in the flash and in memory. Turn left or wait to cancel |
| | K4 | **Room** | the notes kept, and how many are not saved yet; its bar, how full the history is |

**Saving.** Recall writes to the flash only when it cannot be heard: the transport stopped, nothing held or sounding
for 5 s, at least 64 new notes, and not within 5 min of the last save. On a Recall tab, **SAVE** saves at once (with
the sound stopped). Until then new notes wait in memory (about 1,000; if you play longer than that without a pause,
the oldest unsaved ones go first, never the saved history).

**How much it keeps.** About 21,900 notes: about two hours of ordinary playing, three when sparse, three quarters of an
hour of nonstop fast runs. When it is full, the oldest go first. It uses its own part of the flash, never the patches'.
If another firmware's data is found there, Recall writes nothing until you Forget (Keep history reads **Off (other
data)** and Room **Other data**).

**In infinite mode.** **Recall** is a target (GLO → Targets, off by default): the walk turns Recall on in parts of its
map (more of it with more Amount) and moves its Freedom. Starting or stopping Recall yourself while the walk runs
overrides the walk until the walk ends.

---

## Voice 1 and Voice 2 (ENV)

![Voice: Tone](img/manual/voice1-1.png)
![Voice: Spectrum](img/manual/voice1-2.png)
![Voice: Voice](img/manual/voice1-3.png)

Voice 1 is layer 1's sound, Voice 2 is layer 2's. (1.3.0) Both are on ENV, the way ARP holds both layers: Voice 1's
five tabs (V1 Tone … V1 Partials), then Voice 2's (V2 Tone … V2 Partials); a fast SELECT turn jumps between the two,
and the footer says which voice you are on. REC + ENV and SAVE + ENV roll or lock the voice shown (from another page:
both). The two voices' tabs are the same. Every note is up to 16 oscillators at the
note's exact harmonics (which ones: **Partials**, below); these settings shape all of them at once, live, and the
sound is normalised so they change the colour, not the volume.

**Fusion (1.0.9).** The ear hears a note's low harmonics as one tone, but picks the higher ones out one by one where
it is keenest (roughly 800 Hz – 8 kHz) and where they are far enough apart to resolve. There each harmonic is turned
down, by up to 9 dB (the 2nd half as much), note by note from its own pitch: the harmonics still colour the note, but
they no longer ring out of it. High notes lose more than low ones (their harmonics are all in that range), so chords
in the upper octaves stay smooth instead of shrill. It costs nothing while playing: worked out once a note's pitch
moves.

| Tab | Knob | Setting | Range | What it does |
| --- | --- | --- | --- | --- |
| Tone | K1 | **Tone** | 250 Hz – 16 kHz | where the partials stop: above it they fall 12 dB an octave (24 before 1.0.13: the top is more open). Not a filter: each partial's level is set by its own frequency, so nothing rings |
| | K2 | **Tilt** | 0–100 % | the spectrum's slope: dark (k^−1.6) through a saw's slope (k^−1) to bright (k^−0.4 at 75 %, k^−0.2 at the top) |
| | K3 | **Detune** | 0–100 % | doubles each note's first three partials with a copy up to 14 cents away (each note its own amount and side): slow beating and stereo movement. 0 = no copy |
| | K4 | **Wave** | 0–100 % | each oscillator from a sine to a richer wave (adds its own 2nd and 3rd harmonics) |
| Spectrum | K1 | **Formant at** | 2 octaves under … partial 12 | where the formant sits, in the note's own series: under the fundamental (on the undertones), at it, or up among the harmonics |
| | K2 | **Formant** | Cut 18 dB … None … Lift 9 dB | a cut (under the middle) or a lift (over it) around that place, about an octave wide: lift at the fundamental or under it to **fatten** the bass, cut there to **thin** it; up among the harmonics it colours. The note keeps its energy. None at the middle |
| | K3 | **Stride** | every partial … every 4th | thins the spectrum: 2 = odd partials only (hollow, clarinet-like), 3 = every third… continuous between |
| | K4 | **Phase** | 0–100 % | the phase pattern across the partials: aligned (a sharp, buzzy pulse), Schroeder at 50 % (smooth, glassy), then dispersed (a twangy, stiff-string quality) |
| Voice | K1 | **Weight** | Hi −1.5 dB/oct … Hi −5.3 Lo +4.5 | how the notes' loudness follows their pitch: notes over 350 Hz turned down by **Hi** dB an octave, and the bass (under 120 Hz) up by **Lo** dB, as much as 4.5 (1.0.13: half as far as before; on a big system the ear's loudness curves are flatter, and +9 dB was boom). Deep, heavy bass at one end, an even keyboard at the other. Weight moves loudness, never how many partials play. On the Timbre knob |
| | K2 | **Width** | 0–100 % | stereo: each note is panned by its place on the map |
| | K3 | **Register** | Octave down, As tuned, Octave up | the whole layer an octave down or up |
| | K4 | **Layer level** | 0–100 % | the layer's volume |
| Colour | K1 | **Odd / even** | 0–100 % | the partials above the fundamental blended toward a square's (odd, falling 1/k: hollow, reedy) under 50 %, toward the even ones (octaves: nasal, organ-like) over it. 50 % is the bank as it is; the fundamental is never changed |
| | K2 | **Pluck** | Bow 1.5 s … Off … Pluck 25 ms | **right of the middle, Pluck**: after a note's level rises (or a drum hits it), its upper partials fade faster than the lower: the top first, as a plucked or struck string. Further right is faster (1.5 s … 25 ms). It also lightens the load: fewer partials sound. The undertones do not fade. **Left of the middle, Bow** (1.0.9): the upper partials come in after the note starts, stay while it is held, and leave first as it falls, over 25 ms … 1.5 s (further left is slower). The middle is off. A knob or an LFO moves Pluck toward off and back, never across into Bow |
| | K3 | **Depth** | 0–100 % | how much of each note reaches below it: its undertones an octave, two and three down (in tune). At 100 % the first is as loud as the fundamental. The low end's weight; on the Timbre knob. Since 1.0.13 an undertone sounds only between about 45 and 160 Hz, where it gives weight: not as rumble under that, nor as mud over it from a middle note |
| | K4 | **Bloom** | 0–100 % | louder is brighter, note by note: quiet notes lose their upper partials |
| Partials | K1 | **Partials** | Natural, Genus, Wide | (1.0.14) which harmonics a note's 13 harmonic oscillators play (the strip under it shows them on an axis of six octaves). **Natural**: 1 to 13, the series as it is. **Genus**: only the harmonics that land on the scale, seen from its tonic (k, brought into the octave, is one of its notes), up to the 24th: every note carries the scale's own shape (Major: 1 2 3 4 5 6 8 9 10 12 15 16 18, no 7th, 11th or 13th; a scale with fewer leaves the rest silent). **Wide**: 1 2 3 4 5 6 8 10 12 16 18 20 24, up to four and a half octaves over the note, 5-limit only, the top ones close together (a band the ear hears as brightness). A series scale plays Natural in Genus. A change rebuilds the map (a moment of silence) |
| | K2 | **Clarity** | Open … 100 % | how many partials, of all the layer's notes, each octave may hold: the low octaves the fewest. Up, the low end belongs to the lowest notes and the chords above stay clear; Open, everything reaches down. On no knob: it switches partials, so set it by hand (a turn can step) |

![Colour](img/manual/voice1-4.png)
![Partials](img/manual/voice1-5.png)

Rolls set the Colour per layer: Odd / even is left as it is in about half of them (Ambient gently either way), Pluck
in about half the rhythmic rolls (Machine's fast, Hip-hop's slower, a slow one sometimes in Ambient), a Bow in about
two in five layers on a held or swelling envelope, and a Pluck on both layers in every crisp roll. Wild takes
anything. Rolls also set the formant per layer (a bass layer often fattened, sometimes thinned) and its Weight by style,
and Partials: Natural about half the time, Genus a third, Wide one in ten (a bright or metallic category leans to Wide,
a plain or struck one to the scale's own).

A layer plays up to 8 notes at once, each with up to 16 partials. When more want to sound, the quietest fade out over 8 ms; no
note is ever cut.

---

## Fast edits (EDIT)

![Edit: Sound](img/manual/edit-sound.png)
![Edit: Envelope](img/manual/edit-envelope.png)
![Edit: Surface](img/manual/edit-surface.png)

The Edit page (1.2.0) is a quick way to change the whole sound without going page by page: **36 macros**, four to a
tab, each moving a group of settings that belong together, across both voices or both layers at once. The last tab,
**Surface**, is the map on the whole screen.

**How a macro moves.** Every macro starts at **Patch**: the sound as it is. Turned to ±100, its main setting goes all
the way to the end of its range, and the others on it go part of the way, each from where the patch has it, so two
layers that start in different places move differently. Back at 0 the patch is exactly as it was. Settings that
several macros share take each in turn. A setting you change by hand while a macro is turned keeps the macro's offset
on top of your change.

**REC + EDIT** on a tab rolls its four macros (each 15–50 % of the way, either side); on Surface, or from another page,
it rolls all 36. Turn each back to 0 for the patch. **SAVE + EDIT** makes the sound as it is the new centre: every
macro reads Patch again. A roll, a mutation, a patch load, a scene recall and undo also set them back to Patch.
A macro that reaches a locked page is left alone by REC + EDIT.

| Tab | K1 | K2 | K3 | K4 |
| --- | --- | --- | --- | --- |
| **Drums** | **Busy**: density, the drums' shares, ghosts and fills | **Feel**: swing, threes, turn, accent | **Punch**: attack, snap, the duck, Grip, the curves | **Tone**: the drums' Bright, Odd / even, Pluck and FBAM |
| **Kit** | **Ring**: the drums' decays, holds and settles | **Weight**: the kick and the tom up, the hat and the snare down | **Wander**: Form, Motion, Feedback, Evolve, Pull | **Notes**: Drum notes and each drum's Voice |
| **Sound** | **Bright**: tone, tilt, formant at, bloom (both voices) | **Body**: weight, depth, formant | **Pluck**: pluck and phase | **Width**: width, spin (detune), wave |
| **Colour** | **Hollow**: odd / even, stride | **Formant**: where the formant sits and how deep | **Layers**: layer 1 against layer 2 (their levels) | **Balance**: both layers' Balance |
| **Envelope** | **Type**: both layers' envelope, a shape a detent | **Length**: the envelopes' rate (longer to the right) | **Curve**: both layers' Contour | **Energy**: both layers' Energy |
| **Pitch** | **Register**: the voices' register, an octave a step | **Place**: where the motions sit on the map (Path x and y) | **Span**: the path's scale and rotation | **Points**: how many points each layer has |
| **Motion** | **Speed**: both layers' rate and the six LFOs' | **Spread**: the points' spread and reach | **Character**: both motions' A and B | **Depth**: every route's depth (0 at −100, twice at +100) |
| **Space** | **Wet**: reverb and delay sends, delay into reverb | **Size**: reverb size, decay, predelay, mod, damp | **Echo**: delay feedback, time, tone | **Dirt**: fuzz mix, sustain, tone |
| **Shape** | **Filter**: cutoff and type | **Resonance** | **Glue**: the compressor's threshold, ratio, mix | **Pump**: pump, the compressor's attack and release |

**Type** steps each layer's envelope one shape a detent and shows both ("Piano / Pad"). Each layer stays within its
own kind and moves from its own envelope: the shapes from struck to held (Strike, Pluck, Piano, Pulse, Brass, Organ,
Bowed, Swell, Pad, Reverse), or the followers (Drums, Stream strike, Stream, Speed, Pass, Height, Hold). **Register**
steps too, a few detents a step. **Points** goes no higher than a roll would (more points cost the most), unless the
patch already has more.

Not on any macro: the scale, its root and Temper (the tuning), Clarity and Partials (a change rebuilds the voice), the
motions and the patterns themselves, and the master. Those are set on their own pages.

**Surface.** The surface in 3-D as on the Perform page (1.4.0), as large as the screen allows, with its name in the
corner: every note lit by how much it rings, layer 1's points as crosses and layer 2's as dots, with their trails. K1–K4 are the **performance knobs** here (Timbre, Groove, Space, Motion),
each with its bar at the side, and **LFO held + a knob** routes an LFO to that knob, as on Perform.

## Layers (ARP)

![Layer: Motion](img/manual/layer1-1.png)
![Layer: Points](img/manual/layer1-2.png)
![Layer: Envelope](img/manual/layer1-3.png)
![Layer: Path view](img/manual/layer1-4.png)

Both layers are on **ARP** (1.2.0; layer 1 was on EDIT): the tabs *L1 Motion, L1 Points, L1 Envelope, L1 Path view,
L1 Notes*, then *L2 Motion, L2 Points, L2 Envelope, L2 Notes*, in two groups the footer names. **REC + ARP** on a
layer 1 tab rolls layer 1 alone, on a layer 2 tab layer 2 alone, and from any other page both; **SAVE + ARP** locks
the layer shown the same way (the header's LOCKED is that layer's). The two layers are the same, except that
**Path view** is on layer 1's tabs and moves both.

| Tab | Knob | Setting | What it does |
| --- | --- | --- | --- |
| Motion | K1 | **Motion** | the function the points follow (13, below) |
| | K2 | **A** | the motion's first control (its name changes with the motion) |
| | K3 | **B** | the motion's second control |
| | K4 | **Rate** | how fast: cycles per bar, from 1 per 64 bars to 4 a bar, snapped to whole-number ratios so a repeating motion lines up with the rhythm. On Percussion it is **Body** (below) |
| Points | K1 | **Points** | 1–8 points: how many notes the layer can sound at once |
| | K2 | **Spread** | how far apart the points are along the motion (0 = all together) |
| | K3 | **Reach** | how far a point's sound spreads to nearby notes: 0 = mostly the note it is on, 100 % = its neighbours at about half |
| | K4 | **Energy** | the layer's drive (also the depth when it shapes the other layer) |
| Envelope | K1 | **Envelope** | how each point's loudness moves (17, below) |
| | K2 | **Envelope rate** | for Pulse, Swell and the nine shapes of 1.0.9 (Strike … Reverse): 1 per 16 bars to 4 a beat (exact ratios to the bar). For Drums: which drum |
| | K3 | **Contour** | the envelope's shape: soft and broad … sharp and narrow |
| | K4 | **Route** | Plays, or shapes the other layer (below) |
| Path view | K1 | **Path scale** | how much of the map the motions cover (1.0 = all the notes) |
| | K2 | **Path rotation** | turns every motion on the map: a different set of neighbours along the same path |
| | K3, K4 | **Path x, Path y** | slides the motions across the map |
| Notes | K1 | **Balance** | **Dark** … **Balanced** … **Bright**. How the layer's loudness spreads over its notes. A motion visits some notes more than others (some the frame's edge, some its centre, some the low notes); Balanced divides that out, so over a long run every note of the range sounds about as much. Dark leans toward the bass (at 100 %, about 4 dB an octave), Bright toward the middle of the range (its ends down). The layer's loudness is kept. On the Timbre knob |
| L1 Notes | K2 | **Keys pull** | **On**: a key sounds its note and pulls the nearest point toward it (the music bends round what you play). **Off**: a key plays just its note, the points carry on around it: for melodic lines |

![Layer 1: Notes](img/manual/layer1-5.png)

**Keys pull** (the points toward a key) is part of the patch, and rolls switch it off in a share of patches (half in the beat
styles). It applies to both layers.

When a motion's discrete choice changes (a ratio, a figure, the motion itself, the number of points), each point
glides from where it is onto the new path over about 0.3 s. A point never jumps.

### The thirteen motions

| Motion | What you hear | A | B |
| --- | --- | --- | --- |
| **Orbit** | a closed loop (a Lissajous figure): an ostinato that returns every cycle | **Ratio** (1:1, 2:1, 3:2, 4:3, 5:4, 5:3, 3:1, 5:2): the figure | **Phase**: opens it from a line to a loop |
| **Ladder** | runs through the notes in pitch order, resting on each: scales and arpeggios by step | **Span**: 3–12 notes | **Contour**: up, up and down, down |
| **Swarm** | the points are coupled oscillators: they gather into a chord, then scatter | **Coupling**: how strongly they pull together | **Spread**: how different their speeds are |
| **Lorenz** | chaos with two lobes: circles one group of notes, then flips to the other | **Chaos** (ρ 20–50): how often it flips | **Zoom**: how much of the attractor fills the map |
| **Motif** | a small figure stated at the tonic, again, answered away, then home (A A B A) | **Figure**: the figure's shape (a ratio) | **Answer**: at the fifth, at the third, or alternating |
| **Drift** | a smooth random walk: slow, aimless, never repeating | **Detail**: a finer wander on top | **Density**: how many turns a cycle |
| **Billiard** | straight runs that bounce off the edges and a central bumper: arpeggios that fold back | **Angle**: the heading (0–180°) | **Bumper**: its size; with it, the runs never repeat |
| **Gravity** | the point orbits the key's own notes, falling toward the tonic, swinging round and away | **Wells**: the tonic; tonic and fifth; tonic, fifth and third | **Energy**: low = tight orbits, high = wide swings |
| **Stride** | moves only as the rhythm's stream peaks and turns while it rests: a melody that steps with the beat | **Turn**: how much and which way it turns | **Stride**: how far each step goes |
| **Loops** | each point is a tape loop on its own note, of lengths 5, 7, 8, 11, 13, 17, 19, 23: they never line up twice | **Notes**: how many of the key's notes they share (2–6) | **Swell**: how long each note sounds in its loop |
| **Erode** | one six-note figure repeated, wearing away note by note (weakest first), then renewed | **Life**: passes until renewal (4–64) | **Wear**: how much of it is worn away |
| **Chords** | the points are a chord and the chord changes: harmonic rhythm, four chords a cycle | **Progression**: I IV V I, I VI IV V, I III IV II, I V VI IV, I I IV I, I VII VI V | **Voicing**: thirds, fourths, fifths |
| **Percussion** | (1.0.14) the layer is one drum: the drums strike its notes and they ring as a resonant body (below) | **Q**: 2 (a thud) … 400 (a tuned ring) | **Sympathy**: how much of the scale rings with a struck note: Dry, Octaves and fifths, Thirds too, The whole scale |

### Percussion

![Percussion](img/manual/layer-perc.png)

**Percussion** (1.0.14) turns a layer into a drum head made of the patch's own scale. It does not move by itself: the
drums strike it. Each hit lands on the note the drums give it (their **Drum notes**, Follow or Fixed: the kick low, the
tom low in the middle, the snare high, the hat at the top), and that note rings, with the notes that share its partials
ringing in sympathy, as a sitar's free strings answer a note. **Sympathy** (B) sets how far that reaches: at Dry only
its octaves, then its fifths, its thirds, and at the top the whole scale. With the drums off, the stream's events
strike it instead (the strongest as a kick, the weakest as a hat). The points sit on the notes ringing most (up to
**Points** of them), at the ring's level, so Hold (or Organ) is the envelope for it.

Every struck note's partials are each a resonance of the body, falling away from the strike. **Q** (A) sets how fast:
low, they last a few cycles each, so the hit is **in tune but not tuned** (every partial on its note's harmonic, too
short for the ear to hear a pitch above a few hundred hertz: a drum); high, they ring, a tuned drum or a struck chord.
The screen shows Q ("6: a thud", "90: tuned"). **Body** (Rate's place) sets where the ringing turns into a snap:
150 Hz (tight: little but the hit) to 1.2 kHz (a boom: the toms' and the snare's bodies ring too). Under it the
partials hold (a deep kick's thump), over it they fall away fast (the snare's wires, the hat), as a real membrane's
losses grow with frequency. Each drum excites its own part of the spectrum: the kick the lowest partials, the tom the
low middle, the snare the middle, the hat the top.

A note struck while it still rings keeps ringing and takes the new hit on top, as a drum head does; a note struck from
silence starts its partials together. Nothing is ever cut, so a strike never clicks. The drums' own sound plays on
the same layer, on the notes they strike (rolls put them there; 1.0.15, before on the other layer). Rolls set the
full thud at the Motion knob's centre (Q 2, Body at the boom) and turn away from it either way: Q rises both ways,
Body falls, Sympathy, Reach and Energy go wherever the roll sends them. A Percussion layer is 6 dB louder than other
layers (1.0.15: the struck body sat under the mix).

**FBAM** (1.0.15, Drums → FBAM: the snare's and the hat's) is feedback amplitude modulation on a Percussion layer's
snare and hat strikes: the sound of each, sample by sample, through y = u (1 + b y[−1]). On one partial that is an
exactly harmonic series of it; on the struck chord, its sums and differences: grit and brightness all on the scale's
lattice, never noise. It follows the strike: its envelope, its velocity, the drum's Level, so it bites hardest at the
hit and on the harder hits and is gone as the ring falls. Where a hit rides a note it shares, only the hit's part goes
through it. Rolls set it in about half the rolls that play Percussion. It does nothing on other Motions.

### The seventeen envelopes

| Envelope | Loudness follows… | Contour |
| --- | --- | --- |
| **Pulse** | a periodic peak at Envelope rate, locked to the bar | soft swell … sharp attack and narrow peak (the steepest rise is still a few ms, never a click) |
| **Swell** | a periodic raised-cosine swell at Envelope rate | how narrow the swell is |
| **Speed** | the point's speed: loud while it moves, quiet while it rests | how steep |
| **Pass** | nearness to a note: it sounds as it passes through notes, silent between | how narrowly |
| **Height** | the motion's third dimension (a flow's height, the distance from the centre, the speed round a well) | how steep |
| **Hold** | steady (the motion alone shapes the music) | — |
| **Stream** | the rhythm's stream itself: it sounds where the drum events are | only the strongest events … all of them |
| **Drums** | a drum's envelope (Envelope rate picks kick, snare, hat, tom, or all) | how sharp |
| **Strike** | (1.0.9) a quick rise at the start of each cycle (Envelope rate), then a fall | how fast it falls |
| **Pluck** | a quick rise, then a longer fall | how fast it falls |
| **Piano** | a quick rise, then a fall in two parts: a fast one and a long tail | how fast both fall |
| **Organ** | a gate: on for part of the cycle, off for the rest, edges smoothed | how much of the cycle it is on |
| **Brass** | a push past its level at the start, settling, held, then let go | how long the push and the hold |
| **Bowed** | a slow rise, held, a short fall | how slow the rise |
| **Pad** | slow both ways | — |
| **Reverse** | grows toward the end of its time, then stops quickly | how long it grows |
| **Stream strike** | Stream, each of its events a strike that falls away inside it | how fast it falls |

The nine shapes of 1.0.9 are the point's envelope over the same clock as Pulse and Swell, so the notes sound where and
when they did; each is on for no more of its cycle than the old envelope of its kind (the struck ones than Pulse, the
swells than Swell, the held ones than Hold, Stream strike than Stream), so they cost nothing more. Rolls keep each
style's mix of characters (struck, held, swelling, the stream, the motion) and within a character pick every envelope
of it alike; a layer that modulates the other, or plays Loops or Erode, keeps the envelope it was rolled with.

Every envelope is also accented by the rhythm's stream, by the amount set with **Grip** (Drums → Lock & motion).

### Route: one layer shaping the other

With **Route** set to anything but Plays, a layer falls silent and acts on the other one instead. Its **Energy** is
the depth. Point *j* of the played layer takes point *j* of the shaping layer (wrapping around).

| Route | What it does | Example |
| --- | --- | --- |
| **Plays** | both layers sound | — |
| **Moves** | its path is added to the other's path | a Lissajous loop carried along a Lorenz orbit |
| **Adds to** | its envelope is added to the other's | Stream accents on a chaotic swell |
| **Multiplies** | its envelope gates the other's | a chaotic flow gated by a pulse |

If both layers are set to route, layer 2 shapes and layer 1 plays ("Plays (2 routes)").

---

## Drums and rhythm (SEQ)

The Drums page has 30 tabs in three groups (1.2.0): **Rhythm** (Live, Patterns, Pulses 1-4, 5-8 and 9-12, Groove,
Feel, Rhythm, Drum choice, Lock & motion), **Arrange** (Drums, Levels, Mix, Place, Follow, Rotate, Length, Chokes,
Shape, duck, notes) and **Sound** (Kick, Snare, Hat, Tom, Hold, the four drums' sound, Odd / even, FBAM). A fast turn
of SELECT jumps from group to group.

![Live](img/manual/drums-live.png)
![Patterns](img/manual/drums-patterns.png)
![Drums](img/manual/drums-drums.png)
![Mix](img/manual/drums-mix.png)

### The Live view

![Live, a House roll](img/manual/drums-live-house.png)

The first tab (1.2.0) shows the rhythm as it plays. At the top, the **stream** over the bar (R) and the
**threshold** (TH) as the generators, Density and Form move it: every peak above the line is an event. Under it, a
lane for each drum: a patterned drum's steps, each hit as it sounds, and the playhead. K1–K4 are the Groove tab's
(Density, Swing, Threes, Fine), so you can turn them and watch what they do.

### How the rhythm works

The rhythm is a **stream**: a smooth curve over the bar that peaks at the downbeat, the half bar and the beats, and
(depending on the Groove settings) at eighths, sixteenths, triplets or both. It never stops changing smoothly; there
is no grid.

- In the **Threshold** engine, every peak of the stream above a threshold is an **event** with a strength. **Density**
  sets the threshold. **Drum choice** decides which drum plays each event.
- In the **Lock** engine, each drum is its own oscillator at a whole-number rate (kick 2 a bar, snare 2 offset by
  half, hat 8, tom 3), slightly detuned, and **Pull** couples them back into step: strongly pulled they lock to the
  grid; loosely, they slip and catch again.

The stream also shapes the synth: **Grip** accents every envelope with it, and the **Stream** envelope and **Stride**
motion follow it.

### Patterns

Each drum can either take part in the choice above (**Linear**: one drum per event, MANIFOLD's own drumming) or
play a **pattern**: a line from a library trained on 1,928 house, techno, breakbeat, drum'n'bass, hip-hop, funk, Latin,
indie, dub, afrobeat, gamelan and iqa patterns (211 kick lines, 269 snare, 81 hat, 174 percussion, each one or two bars
of 16ths, or since 1.0.11 a cycle of its own length: an odd meter). The two live side by side,
a drum at a time: a patterned kick and snare with a linear hat and tom is the stream's own drumming over a genre
skeleton.

![Patterns](img/manual/drums-patterns.png)
![Feel](img/manual/drums-feel.png)
![Rotate](img/manual/drums-rotate.png)
![Chokes](img/manual/drums-chokes.png)

**It is not a step sequencer.** A pattern says where in the metre a drum plays; when is still the stream's:

- **Swing** bends the steps as it bends the stream (at the 16ths or the 8ths, **Swing on**): the second of each
  pair moves from half way to two thirds (triplet swing) to three quarters, continuously.
- **Density** thins a pattern from its weakest steps: a step sounds only if the stream without swing is strong enough
  at its place in the bar (the 16ths go first, then the off-beats; the downbeat last). Ghost notes need more.
- **Fills**: on the second half of every fourth bar (with a Phrase, its last bar), a drum may play a busier relative
  of its line instead (one in the same meter).
- **Phrase** (1.0.14): the bars as a phrase of one to four: **1 bar** (as before), **AB**, **AAB**, **AAAB**, **ABAB**,
  **AABA**, **ABAC**. **A** is the groove as rolled (its repeat, A′, a little sparser); **B** answers it: each patterned
  drum moves to its nearest relative in the library, the linear drums trade the kick's place for the snare's, the Lock
  engine's snare and tom move a quarter on; **C** takes the next relative and shifts the threes against the twos. The
  last bar of the phrase carries the fill, and Form drifts less under a phrase (it is the form). Rolls: four-bar plans
  in the dance styles, call and answer (AB, ABAB) in Hip-hop, Dub, Latin and Afrobeat, three and four gently in Ambient
  and Cosmic, the gong's cycle in Gamelan.
- **Ghosts**: the patterned drums also take part in the linear choice, quietly: MANIFOLD's own fills between the
  pattern's hits.
- **Rotate** delays a line by 16ths (the hats moved by two are off-beat hats); **Length** loops it over its first
  2–32 steps against the bar (a 12-step percussion line over a 16-step bar drifts round it: polymeter).
- **Odd meters** (1.0.11): a line of 10, 12, 14, 18, 20 or 28 steps (5/8, 6/8, 7/8, 9/8, 10/8, 7/4, counted in 8ths
  of two steps) loops at its own length against the bar, so an aksak's 2+2+2+3 or a 12/8 bell turns over the 4/4 bar
  and comes round as itself. Its accents and Density follow its own cycle (each step as loud each time round), it
  swings at the 16ths, and a roll keeps every drum in it. The melodic layers keep the 4/4 bar.
- **Chokes** (called Mutes before 1.2.0): a drum that plays silences another on the same instant: the kick clearing the hat, an open hat (the fourth
  part) choking the closed one, the snare clearing the linear drums under it.

The library is ordered from sparse to busy, with similar lines next to each other, so turning a pattern (by hand, with
the Groove knob or from the matrix) moves to a close relative, never a random jump. A pattern moved by a knob or a
route never falls back to Linear; only setting it to Linear by hand does. Since 1.0.11 the library is grouped by
meter too, and a line moved by a knob, a route or a fill stays in its set line's meter: a 4/4 groove never lands on a
9/8 line. The Groove knob's paths to a pattern count in lines (2–5 either way).

### The pulses

![Pulses 1-4](img/manual/drums-pulses.png)

The stream is a sum of **pulses**: each a train of smooth peaks at a rate, so many a bar. A genre's patch uses the
same twelve (1, 2, 4, 8, 16, 32 a bar; the threes 3, 6, 12, 18, 24; and the **off-beat**, 4 a bar moved by Swing),
weighted by Threes, Fine, Swing, Turn and Form; a Linear roll draws its own rates (see **Pulse draw** below).

The **Pulses 1-4, 5-8 and 9-12** tabs (1.2.0) set each pulse by hand: **Off**, or 1–10, 12, 14, 16, 18, 20, 24 or 32 a
bar, in any style, so a 5 or a 7 against the bar (a polyrhythm) is a turn away. The strip under each shows where its
peaks fall in the bar. A pulse set by hand is marked "*"; turned back to where the roll had it, it is the roll's again.
A roll of the rhythm puts every pulse back; a patch keeps the ones you set. Only the weights' controls above shape a
pulse set by hand, as they shape the rest.

### All the drum settings

| Tab | Knob | Setting | What it does |
| --- | --- | --- | --- |
| **Groove** | K1 | **Density** | how many events: the threshold the stream must cross |
| | K2 | **Swing** | the off-beat's timing: straight (0 %), triplet swing (about 67 %), hard (100 %) |
| | K3 | **Threes** | twos (eighths, sixteenths) … 3 against 4 (50 %) … threes (triplets). (1.0.15) On a Linear roll it is **Pulse draw** ("Pulses" before 1.2.0): the fractions of the bar the stream's pulses drew (8: eighths), the one drawn most first; turning it draws another set (255 of them, kept with the patch) |
| | K4 | **Fine** | how far the subdivisions go: beats only … sixteenths and thirty-seconds |
| **Live** | K1–K4 | as Groove | the rhythm as it plays (above) |
| **Patterns** | K1–K4 | **Kick, Snare, Hat, Tom** | Linear, or a line of the library (1 … its count; "2 bars", or an odd meter as "9/8"): the strip under it shows the steps, the ghosts dimmer, the step playing now white |
| **Pulses 1-4, 5-8, 9-12** | K1–K4 | **Pulse 1 … 11, Off-beat** | each pulse's rate, or Off (above) |
| **Feel** | K1 | **Ghosts** | how much the patterned drums also take the linear layer's events (quietly) |
| | K2 | **Fills** | how often the fill bar plays a busier relative (the second half of a fourth bar, or a phrase's last) |
| | K3 | **Swing on** | the level Swing bends for the patterns: 8ths or 16ths |
| | K4 | **Phrase** | (1.0.14) 1 bar, AB, AAB, AAAB, ABAB, AABA, ABAC: how the bars answer each other (above) |
| **Drums** | K1–K4 | **Kick, Snare, Hat, Tom** density | each drum's share of the events (0 = that drum off) |
| **Levels** | K1–K4 | **Kick, Snare, Hat, Tom** level | each drum's level (Off … 0 dB). A light by the name flashes on each hit |
| **Mix** | K1 | **Drums** | on / off |
| | K2 | **Drum layer** | which layer's notes the drums ride: Layer 1, Layer 2, or **Split** (kick and tom on the lower-sounding layer, snare and hat on the higher) |
| | K3 | **Drum level** | all the drums |
| | K4 | **Accent** | how much an event's strength sets the hit's velocity |
| **Kick / Snare / Hat / Tom** | K1 | **Voice** | which of the drum layer's sounding notes the hit rides: lowest note … highest note |
| | K2 | **Attack** | 1–20 ms |
| | K3 | **Decay** | 20 ms – 3 s (to −35 dB) |
| | K4 | **Curve** | the decay's shape: exponential … straight |
| **Rhythm** | K1 | **Tempo** | 10–180 BPM |
| | K2 | **Rhythm** | the engine: Threshold or Lock |
| | K3 | **Form** | long-form variation: slow functions move the threshold, the sixteenths, the three-feel and the drum choice, so the pattern evolves over many bars (with all of it, it repeats only after 6,720 bars) |
| | K4 | **Turn** | shifts the threes against the twos by up to a third of a bar: every rotation is a different rhythm |
| **Drum choice** | K1 | **Drum choice** | **Select**: each drum bids for each event by its strength (Place) and the selector; **Count**: hat on every event, kick every n-th, snare between kicks, tom on strong leftovers |
| | K2 | **Selector** | the selector's speed (Select): 1 per 2 bars … 3 a bar; it makes kick and snare answer each other |
| | K3 | **Feedback** | (Select) how much a drum that just played steps back for the others |
| | K4 | **Kick every** | (Count) the kick every 2–8 events |
| **Lock & motion** | K1 | **Pull** | (Lock) how strongly the drum oscillators lock to the grid |
| | K2 | **Motion** | layer 1's path moves the threshold: the melody makes the rhythm busier or sparser |
| | K3 | **Evolve** | a slow random wander of both layers' A and B (and looser Lock timing) |
| | K4 | **Grip** | how strongly the stream accents every synth envelope |
| **Hold** | K1–K4 | per drum | how long the envelope holds at full level after the attack (0–50 ms) |
| **Place** | K1–K4 | per drum | which events it prefers: Strongest … Weakest (kick strongest, hat weakest). When a drum follows a layer: which point it follows |
| **Shape, duck, notes** | K1 | **Shape by** | None, Layer 1, Layer 2: every drum is multiplied by that layer's envelope, and its decays lengthen in a swell and shorten in a trough |
| | K2 | **Shape depth** | how much |
| | K3 | **Kick duck** | sidechain: the kick ducks the synth |
| | K4 | **Drum notes** | **Follow** … **Fixed**: from each hit riding one of the notes the motion is sounding (Voice: lowest .. highest) to a kit, each drum on its own pitch (see below). On the Groove knob |
| **Follow** | K1–K4 | per drum | **The stream** (the rhythm decides), or **Layer 1 / Layer 2**: the drum fires when one point's envelope of that layer rises past 1 − its density. A silent, shaping layer works too. A drum with a pattern plays its pattern instead |
| **Rotate** | K1–K4 | per drum | its pattern delayed by 0–15 16ths |
| **Length** | K1–K4 | per drum | its pattern looped over its own length, or its first 2–32 steps |
| **Chokes** | K1–K4 | per drum | what it silences on the instants it plays: Nothing, the kick, the snare, the hat, the tom, or the linear drums (Mutes before 1.2.0) |
| **Kick / Snare / Hat / Tom sound** | K1 | **Bright** | Dark … As is … Bright. Bright: the hit tilts the note's partials up at its start (up to +3 dB an octave); Dark: down toward its undertones, bringing them in (an octave down at up to the fundamental's level): a hit that starts low and settles up, the fall a pitch sweep gives a kick or a tom. The note's energy is kept and its fundamental never drops more than 6 dB. On the Timbre knob |
| | K2 | **Settle** | how fast that brightness settles (300 ms … 9 ms) and how far |
| | K3 | **Snap** | a push on the voice's Wave at the hit, past Wave's own top: a bite on the attack. It lasts as Settle says: 71 ms at 0, 25 ms in the middle, 9 ms at full |
| | K4 | **Pluck** | the hit plucks the note it rides: its upper partials fade first after the hit, as the layer's own Pluck does (1.5 s … 25 ms). Off: the layer's own. The note stays plucked until it rises by itself (or, 2 s without a plucking hit, lets go over a second) |
| **Odd / even** | K1–K4 | per drum | the hit pushes its note's colour toward hollow or even (as the layer's Odd / even), settling as its Bright does. None: the note's own |
| **FBAM** | K2, K3 | snare, hat | (1.0.15) feedback amplitude modulation on the snare's and the hat's hits on a [Percussion](#percussion) layer only (elsewhere it does nothing; rolls set it only where a layer plays Percussion): where a hit rides a note, only the hit's share of it (by the snare's or hat's envelope) goes through y = u (1 + b y[-1]), the note itself stays clean, and nothing else (the kick, the toms, the motion) is ever touched. It adds harmonics of its own partials, their sums and differences, all on the scale's lattice: grit and brightness that are the hit's own, strongest at its peak and gone as it falls. Off … 100 % ("no Perc" after it when neither layer plays Percussion: it does nothing then). Patches from before 1.0.15 have none. On the Timbre knob |

**Drum notes** (1.0.6) runs from **Follow** to **Fixed**. Each drum has a pitch and a band, after the TR-808's: the
**kick** 45–76 Hz (the 808's is tuned near 56), the **tom** 90–185 Hz (its three toms), the **snare** 200–320 Hz (its
body near 238), and the **hat** the top octave of the layout (up to 4 kHz); each drum's **Voice** sets its pitch in its
band. At **Fixed**, a hit takes a note the motion is sounding inside its band (the one nearest its pitch), or else the
scale's nearest note to its pitch, sounding or not: always in tune, always in its range. Turned toward **Follow**, the
band widens (an octave each way at the middle), so the drums ride more of what the motion plays; at Follow they ride
it as before. Half way, a kick locks to the bass notes near it and falls back to its own pitch when there are none.
Toward Fixed each drum also takes its own spectrum while its hit settles: the kick and the tom a round **body** (the
fundamental, a little of the 2nd and 3rd, an undertone under the kick), the snare a **crack** (its middle partials,
3rd to 9th), the hat **sizzle** (only its partials above 4.5 kHz, the 7th, 11th and 13th included, which clash like the
808's six square waves). Odd / even still colours them, and a hit is no louder for its spectrum. Rolls: Fixed about a
quarter of the time in House, Hip-hop, Machine, Breakbeat, Funk and Indie (a third in Latin), between (0.3–0.8) about 45 %, seldom either in Ambient
and Cosmic. The kit's levels: the snare about 8 dB under the kick, the tom 6, the hat 13; the hat's decay a closed
hat's (20–60 ms, longer only where a style opens it).

![Kick](img/manual/drums-kick.png)
![Rhythm](img/manual/drums-rhythm.png)
![Kick sound](img/manual/drums-kick-sound.png)
![Odd / even](img/manual/drums-oddeven.png)

**Dim rows** (1.2.0). A drum setting that does nothing in the patch as it is shows dim, with why: Pull with the
Threshold engine ("Lock engine only"); Drum choice, Selector, Feedback and Kick every with Lock, and Selector and
Feedback with Count, Kick every with Select; Swing on and Ghosts with no patterned drum; Rotate and Length on a linear
drum; Fills with no pattern and no phrase; FBAM with no Percussion layer; a drum's Place when its pattern plays instead
of the layer it follows.

**The drums never change pitch.** A hit swells a note that is already sounding and colours it, its undertones (Depth)
with it, so a kick on any note has weight. If the drum
layer is silent, the hit lands on the note under its loudest point.

With the drums on, the synth sits about 2.5 dB lower to make room (not with Drums at MIDI only, where nothing sounds
here), and the drums sit about 3 LU over it. (1.0.13: they were 7–8 LU over the synth and set the whole mix's
loudness; 1.0.12 turned the synth down 4.4 dB.) Each drum's Level and the kit's still set them from there.

---

## Modulation (LFO)

### The matrix: Routes

![Routes](img/manual/mod-routes.png)
![A route selected](img/manual/matrix-route.png)

The first tab of the LFO page, **Routes** (1.2.0; "Matrix" before). Up to **24 routes**, each a **source** onto a
**destination** at a **depth**, shown as a list: every route in use ("LFO 3 → L1 reach −37 %"; V1, V2, L1, L2 for the
voices and layers), then **+ New route** last.

| Knob | Does |
| --- | --- |
| K1 **Route** | moves through the list; **+ New route** at the end starts one |
| K2 **Source** | what modulates. **None** clears the route |
| K3 **Destination** | what is modulated |
| K4 **Depth** | −100 % … +100 % of the destination's range (on a knob: of its full turn) |

A new route starts at +25 % onto the Timbre knob. Every setting a route moves shows "~" and its source after its name
on its own page, and a white tick on its bar where the route has it now.

### Routing with LFO held

![Holding LFO and turning a knob](img/manual/lfo-assign.png)

(1.2.0) On any page, **hold LFO and turn a knob**: a route from an LFO to the setting on that knob's row, its depth
by how far you turn (the header shows "LFO 1 > Filter cutoff +6 %"). Turn the other way to bring the depth down; at 0
the route is gone. The LFO is the one whose tab you last opened (LFO 1 at first). On the Perform page and the Edit
page's Surface the knob itself is the destination. A setting the matrix cannot move (the master, a choice) says so.

**Sources**

| Source | Range | What it is |
| --- | --- | --- |
| LFO 1–6 | −1 … +1 | the six LFOs |
| Timbre / Groove / Space / Motion knob | −1 … +1 | where your hand has the knob |
| Output level | 0 … 1 | the instrument's loudness (an envelope follower) |
| Layer 1 onsets | 0 … 1 | a pulse each time layer 1's notes rise |
| Random (a bar) | −1 … +1 | a new random value each bar, reached smoothly across the bar |
| Path X, Path Y | −1 … +1 | where layer 1's main point is on the map |
| Velocity | 0 … 1 | the last key's velocity |
| Layer 1 motion, Layer 2 motion | 0 … 1 | that layer's loudest point's envelope: the generators as modulators |

Sources marked 0 … 1 push one way only from where the destination is set: use a negative depth to pull it down.

**Destinations**, in this order: the four **performance knobs**, the **LFO rates**, **Layer 1** (with the path view),
**Layer 2**, **Voice 1**, **Voice 2**, the **drums**, the **rhythm**, and the **effects**. Names say where each one is:
"Kick decay", "LFO 3 rate", "Layer 2 rate", "Voice 1 tilt". Every continuous setting is there except the master level.

### Knobs as destinations

A route onto a knob turns that knob for you, so every setting on its path moves together, exactly as if a hand were
turning it. A white tick on the Perform page shows where the matrix has the knob. Your hand still sets the centre
the route moves around. Knob sources always read your hand, never the routed position, so knob → knob routes cannot
loop. Rolls never route onto the knobs.

### Generators as sources

**Layer 1 motion** and **Layer 2 motion** let the generators modulate anything: the drums' envelopes, a voice, an
effect, a knob. Rolls with the drums on often add one or two Motion → drum routes. Two things to know:

- A layer's motion routed onto **its own** generator (its rate, energy, reach…) or onto the Motion knob is a feedback
  loop. It is bounded and stable, but it can settle at an extreme (rate pinned high, say).
- A route onto a knob moves every setting on that knob's path at once.

**Rolls and the matrix.** Rolling the LFO page (or REC + FX, or a double tap) rewrites the matrix, and mutation nudges
its depths. **SAVE + LFO** locks it so your routes survive both.

### LFO 1–6

![LFO 1](img/manual/mod-lfo1.png)

Each LFO's tab (1.2.0) draws it as it moves, and under its knobs lists where it **goes to**, with each route's depth.

| Knob | Setting | Range | What it does |
| --- | --- | --- | --- |
| K1 | **Rate** | 0.01–12 Hz, or (synced) 16/1 … 1/16 | speed; synced, a musical length (1.0.12): 16/1, 8/1, 4/1, 3/1, 2/1 (bars of 4/4), 1/1., 1/1, 1/2., 1/2, 1/4., 1/2T, 5/16, 1/4, 1/5, 1/8., 1/4T, 1/8, 1/8T, 1/16 (a dot: dotted, T: triplet), one a detent |
| K2 | **Shape** | Sine, Triangle, Saw, Square, Step random, Smooth random, Chaos, Rhythm, Follower | Chaos is a logistic map (a new value each cycle); Rhythm a fixed 8-step pattern; **Follower** (called Shape 9 before 1.2.0) follows the output level |
| K3 | **Sync** | Free, Tempo | Tempo: one cycle the length Rate shows, **locked to the bar**: a cycle starts on the downbeat when the transport starts, and stays in step as the tempo moves (MIDI clock too). Free LFOs drift toward each other with Coupling; a synced one keeps the beat |
| K4 | **LFO coupling** | 0–2 (shared by all six) | the LFOs pull on each other's phases (Kuramoto coupling): at higher values they drift into step |

---

## Effects (FX)

![Fuzz](img/manual/fx-1.png)
![Reverb](img/manual/fx-5.png)

The chain: **fuzz → filter → delay and reverb sends → compressor → master → limiter**.

| Tab | Knob | Setting | What it does |
| --- | --- | --- | --- |
| **Fuzz** | K1 | **Fuzz mix** | wet/dry (0 = bypassed) |
| | K2 | **Fuzz sustain** | drive (24–52 dB): a two-stage, Big-Muff-style fuzz on the whole mix. On a just scale its sum and difference tones land back on the harmonic series |
| | K3 | **Fuzz tone** | dark … scooped … bright |
| **Filter** | K1 | **Filter cutoff** | 60 Hz – 18 kHz |
| | K2 | **Filter resonance** | 0–0.95 |
| | K3 | **Filter type** | Low-pass → band-pass → high-pass, continuously |
| **Delay** | K1 | **Delay send** | |
| | K2 | **Delay time** | in ten tempo divisions: 0 % = 1/16, then 1/8 triplet, dotted 1/16, 1/8, 1/4 triplet, dotted 1/8, 1/4, 1/2 triplet, dotted 1/4, 100 % = 1/2 (at most 3 s) |
| | K3 | **Delay fb** | feedback (above 100 % it grows) |
| | K4 | **Delay tone** | the repeats' brightness (a tape-like, darkening delay) |
| **Delay 2** | K1 | **Delay tap** | a second tap at a fraction of the time: 1 of 5 = the same time, then 3/4, 2/3, 1/2, 4/5 |
| | K2 | **Delay into reverb** | how much of the delay feeds the reverb |
| **Reverb** | K1 | **Reverb mix** | |
| | K2 | **Reverb size** | room size |
| | K3 | **Reverb decay** | 0.3–60 s |
| | K4 | **Reverb damp** | how long the top of the tail rings against the rest: as long at 0 (a plate's), a quarter as long at full (a soft room's). The screen says how long ("Top 55 % as long"); on the Space knob |
| **Space** | K1 | **Predelay** | 0–100 ms |
| | K2 | **Reverb mod** | slow movement in the tail (chorus-like) |
| | K3 | **Reverb tuned** | On: the reverb's delay lines snap to periods of the scale's notes, so the tail rings in key |
| | K4 | **Reverb freeze** | On: the reverb holds what it has, indefinitely (also performance key 7) |
| **Compressor** | K1–K4 | **Threshold, Ratio, Attack, Release** | the bus compressor (−36–0 dB, 1–20:1, 0.5–80 ms, 20–800 ms) |
| **Output** | K1 | **Comp mix** | parallel compression: dry … fully compressed |
| | K2 | **Pump** | the compressor ducks on layer 1's onsets |
| | K3 | **Master** | the output level (0–150 %) |
| | K4 | **Space knob does** | **Effects**: the third performance knob is Space; **Shape**: it is Shape (a Dry patch's). See [The performance knobs](#the-performance-knobs) |

After the master, a look-ahead **limiter** holds peaks at −0.5 dBFS, and a soft clip catches anything that still gets
past. Patches come out loud (about −14 dBFS on average) without distorting.

## Infinite and song mode (GLO)

(1.3.0) GLO holds two ways for the instrument to play on by itself: **infinite mode** walks through the sound, the
rhythm and the key without end, the engine's own motion carried up to the form of the piece; **song mode** plays the
active bank as a song. One page, two groups of tabs: **Infinite**, **Targets** and **Harmonograph** first (the walk),
then **Song** and **Join** (the song). A fast SELECT turn jumps between the groups;
GLO held shows the gestures of the group you are on. One mode runs at a time: starting one stops the other.

While either runs, a chip in the header of every page says so: **SONG 2/9** (its place in the order) or an infinity
sign for the walk. **PLAY on another page** stops everything and ends the mode; the next PLAY there plays the patch in
hand the ordinary way. **Taking over** without stopping (a manual load, HOME + key, a roll, an undo) pauses the mode
instead: the chip says PAUSED, the transport runs on, and PLAY on GLO resumes it at the next bar. The sound stays where
the mode took it (it is the live patch): HOME + key reloads a patch as saved, and **undo** (PLAY + key 13) steps back to
just before the mode started.

### Infinite mode: the walk

![Infinite](img/manual/glo-infinite.png)
![Targets](img/manual/glo-targets.png)
![The Harmonograph](img/manual/glo-harmonograph.png)

Infinite mode puts the instrument on two-dimensional maps with no edge (tori, like the surface's) and walks a point
across each one, driven by the music's own movement: the motion that shapes the notes over seconds shapes the form over
minutes and hours. There are three maps, one per pace: **Fast** (a change every few bars), **Medium** (every few
phrases) and **Slow** (every few minutes). Every target the walk moves rides one of them, each with a field of its own
laid out by the seed, so targets on the same map still move independently and a small step is a small change.

**What it moves: the Targets list.** One row per target, as the Routes list on LFO: K1 chooses the row, K2 turns it on
or off, K3 sets its Amount (0–100 % of Reach), K4 its Pace. The settings are the instrument's (SAVE + OCT+ keeps them).

| Group | Targets | Out of the box |
| --- | --- | --- |
| Sound, Colour | EDIT's Bright, Body, Pluck, Width, Hollow, Formant, Layers, Balance | on, Fast |
| Envelope | Envelope type, length and curve; Energy | on, Fast |
| Pitch | Register, Place, Span, Points | on, Fast; Register off (octave jumps are opt-in) |
| Motion | Speed (the LFOs' rates), Spread, Character, Route depth | on, Medium |
| Drums, Kit | EDIT's eight drum macros | on, Medium |
| Form | **Pulses**, **Motions**, **Drums in/out**, **Tempo**, **Key** (below) | Pulses, Drums in/out Slow; Motions Medium; Tempo and Key off |
| Space, Shape | Wet, Size, Echo, Dirt, Filter, Resonance, Glue, Pump | the effects off (yours to set); Glue and Pump on, Fast |
| Recall | **Recall** (1.4.0): your own playing, on and off, and its Freedom (see [Recall](#recall-your-own-playing-sel)) | off, Medium |

The Form targets:

| Target | What it does |
| --- | --- |
| **Pulses** | the drum function's pulses, one at a time and at most one every 16 bars: toward sparse the fastest drop out first (32, 24, 18, 16 a bar), toward dense they come back; in a small part of the map, never a dense one, one pulse moves to its odd neighbour (4 → 5, 6 or 8 → 7, 12 → 14 a bar): a polyrhythm against the bar, not a change of metre. Pulses you set by hand (Drums → Pulses) and the swing's off-beat are left alone. Off: they go back to the patch's, one at a time |
| **Motions** | each layer's motion, among its own and two others (Percussion among them), on 8-bar phrases; never both layers struck at once, and a layer that starts on Percussion stays on it |
| **Drums in/out** | the drums leave and come back, on 4-bar sections, with a fill as they return. Never a layer: both layers always play (muting one is yours, from the performance keys). Drums you turned off yourself stay off. Off: the drums back in |
| **Tempo** | the tempo, within 8 % (at full Amount) of where it was set; following a MIDI clock, never |
| **Key** | the root, by fifths from where it began, at most two steps away, on 4-bar sections. Each change rebuilds the voices (a moment of silence) |

The walk moves the same macros you turn on EDIT and adds its share to yours: EDIT shows where it has taken them, and a
macro you turn by hand keeps your turn. A target turned off goes back at once to the patch (or to your turn). The four
macros that move in steps (Envelope type and length, Register, Points) are cells: one step at most every 16 bars, Type
at most one envelope from the patch's own, and **Points** never more than one point above the patch's own count (more
points is more voices: the one target that adds audio work). The cells change only once the point is well inside a new
one, so a walk along a border does not flip back and forth. A page locked the usual way (SAVE + its button) is left
alone, as by a roll. The scale, its tuning and the partials never move. When the walk stops, the sound stays where it
is and becomes the macros' centre (EDIT reads Patch again), and the drums play again if it took them out. The walk never
mutes a layer, and its share of the **Layers** macro (the two layers' levels against each other) never takes either
layer below half its level.

**Speed comes from the music, the heading does not.** How far the walk goes follows how much the source moves (smoothed
over about a bar, with a floor so it never stalls and a cap so it never races); which way it goes is each map's own slow,
seeded wander, so no motion can trap it in a loop. A Lorenz patch makes a restless piece, an Orbit patch a calm one.

| Do | On the Infinite, Targets or Harmonograph tab |
| --- | --- |
| PLAY | walk the seed shown, from its start (or stop) |
| REC + GLO | a new seed (from the moment you pressed) |
| ALGO | the next or previous seed |
| the keys | steer the walk (Keys steer on): each key pushes it faster and turns it toward the key's direction |

| Tab | Knob | Setting | Values | What it does |
| --- | --- | --- | --- | --- |
| Infinite | K1 | **Travel** | Still, 1 … 10 | how far the walk goes for how much the music moves (5: as designed; each step either way about 1.4 times as far) |
| | K2 | **Source** | Layer 1, Layer 2, Drums, Loudness | what the walk's speed comes from: a layer's lead point (a Percussion layer uses the drums instead), the drums' events, or the output level |
| | K3 | **Keys steer** | On, Off | On: the keys you play push and turn the walk, so it breathes with you. Off: they play but leave it alone |
| | K4 | **Reach** | None, 1 … 10 | how far the walk takes the sound from the patch: 5 (the default) about half of each macro's travel either way, 10 all of it; each target's Amount is a share of it. None: the macros stay at the patch (the Form targets still walk) |
| Targets | K1 – K4 | **Target, on, Amount, Pace** | | the list above |
| Harmonograph | K1 | **Travel** | | as on the Infinite tab |

**Keeping a moment.** SAVE + key during a walk saves the sound as it is now in that slot, as always: a place the walk
found, kept as a patch.

**Seeds.** The walk is worked out from its seed: the same seed is the same piece, to play again or share (the source's
movement, and your keys if Keys steer is on, shape each performance of it). PLAY continues the seed shown; ALGO steps
through seeds; REC + GLO picks a new one.

**The Harmonograph** draws the walk as a two-pendulum harmonograph, the Orbit motion's family: the maps' positions set
its frequency ratios, phases, decay and spread, so a small step bends the figure, a Key change switches its ratio, and
playing makes it flare. It draws in the theme's colours (Setup → General): the accent, toward white as it flares,
dimmer as it decays. The three small squares under it are the maps, each point with its trail.

### Song mode: the bank is the song

![Song](img/manual/glo-song.png)
![The song from another page](img/manual/glo-chip.png)
![Join](img/manual/glo-join.png)

There is no song to build: the active bank's patches are the song, played in an order you choose, each for a while,
the changes on the bar line. **PLAY on the Song tab** and the bank plays itself, from the top. If a patch is already
playing, the song starts at the next bar with no gap; PLAY again stops it.

| Do | On the Song or Join tab |
| --- | --- |
| PLAY | start the song, or stop it |
| REC + GLO | a new shuffle (Order becomes Shuffle; the new order is kept until you change it) |
| a key (1–16) | leave that patch out of the song, or put it back in (lit = in; the one playing blinks) |
| HOME + key | while the song plays: that patch next, at the next bar (the order goes on from it) |
| OCT − / OCT + | another bank: its patches, its own song settings |

The Song tab shows the play order (the patch playing filled, the next one outlined), a countdown of the patch's bars and
what comes next. While the song plays, every page's footer says what comes next and when ("Next A7, 3 bars").

| Tab | Knob | Setting | Values | What it does |
| --- | --- | --- | --- | --- |
| Song | K1 | **Order** | In order, Shuffle, By style, Flow | **In order**: keys 1 to 16, as you saved them. **Shuffle**: a seeded random order, kept until REC + GLO. **By style**: each style together, each group from its slowest tempo to its fastest. **Flow**: each next patch the one nearest the one before (tempo, key and style), so every change is a small step |
| | K2 | **Each plays** | Auto, 4 … 128 bars | how long each patch plays. **Auto**: four of its own phrases (a 4-bar phrase: 16 bars), so changes land on phrase boundaries |
| | K3 | **Scenes** | Off, Walk, Random | **Walk**: each patch plays its stored scenes in turn across its time (the patch as saved first, then scene 1, 2…: sections inside a patch). **Random**: a stored scene at random each time it comes round. A patch with no scenes plays as it is |
| | K4 | **Drift** | Off, 1 … 10 | how strongly each patch drifts each time the song comes round (Off, the default: never). Every pass, every patch comes back mutated a little more (the REC-hold mutation, by this much); the nudges add up without limit, so the song slowly evolves away from the bank and never repeats exactly. Each patch's nudges are worked out again from the saved patch, a few at a time while the patch before it plays, the same way every time, so nothing is stored. The key and anything structural never drift |
| Join | K1 | **Key** | As is, Same root, Same mode, Root and mode, Near | the key the song holds to. Its anchor is the key playing when PLAY starts the song (what SEL shows); turning Root or Scale on SEL during the song moves the whole song with it. **As is**: each patch in its own key. **Same root**: the same root note, not the same pitch: each patch keeps its own register (the octave nearest its own root), so a deep patch stays deep. **Same mode**: the same scale and rotation (A minor stays A minor, not C major in disguise); each patch keeps its root. **Root and mode** (the default): both. **Near**: each patch keeps its scale, and its root moves to the one closest to the previous patch's (a fifth either way, two fifths, or the relative), never more than two steps from the anchor; the song comes home to the anchor when it starts again |
| | K2 | **Tempo** | As is, Glide, Match | **As is**: each patch's own tempo, at the change. **Glide** (the default): each patch arrives at the tempo playing and eases to its own over its first bar, as a DJ would. **Match**: one tempo throughout, the one playing at PLAY (tap tempo or SELECT on Perform changes it during the song). Following a MIDI clock, the clock's tempo wins |
| | K3 | **Change** | Cut, Glide | **Cut**: the new patch lands on the downbeat. **Glide**: its settings glide in over 0.6 s |
| | K4 | **At the end** | Loop, Stop, Hold last | **Loop**: from the top again (with Drift, a little changed). **Stop**: the transport stops after the last patch. **Hold last**: the song ends and the last patch plays on |

Key lock (Setup → Keys) applies outside song mode only: in a song, the Join tab's Key rules. With **Root and mode** and
patches that share their structure, changes need no rebuild of the voices, so there is no dip at all. A change that
does rebuild them (another scale, octaves or surface) has the usual moment of silence.

Rules: changes land on the bar line, never mid-bar; the new patch starts its phrase from the top and the outgoing one
finishes its bar. An empty slot is skipped, and re-saving a slot changes what the song plays. Each patch plays once a
pass (save it in two slots to hear it twice). Song changes do not fill the undo history. The song's settings follow the
bank and are kept with the instrument's settings: the SAVE light shows changes not kept yet, and SAVE + OCT+ keeps them.

![GLO held: the gestures](img/manual/help-glo.png)

---

## Setup (HOME twice)

From the Perform page, press **HOME** again for Setup. **SAVE + OCT+** keeps these settings.

![General](img/manual/setup-1.png)
![Bluetooth audio](img/manual/setup-2.png)
![Load](img/manual/setup-3.png)
![Keys](img/manual/setup-5.png)
![EQ](img/manual/setup-eq.png)
![Shortcuts](img/manual/setup-shortcuts.png)

| Tab | Knob | Setting | What it does |
| --- | --- | --- | --- |
| **General** | K1 | **Color theme** | nine themes |
| | K2 | **Velocity** | **Soft** (a light touch plays louder), **Normal**, **Hard** (it takes more), **Fixed** (every key at 100): the keys' response, for the sound and for MIDI out (1.0.12; Key octave was here) |
| | K3 | **MIDI channel** | Omni or 1–16, for MIDI in (and the knobs' CCs out, in Standard) |
| | K4 | **Clock in** | **Follow** (the default) or **Off**: follow a MIDI clock (see [MIDI clock in](#midi-clock-in)); it reads **Following** while one is |
| **Bluetooth audio** | K1–K4 | | see [Bluetooth audio](#bluetooth-audio) |
| **Load** | K1 | **Second core** | a status, not a control: **Layer 2 on core 2** (always, since 1.0.5), or **Given up: one core** if the second core ever failed (fm1-base then renders both layers on the first core until power-off, which crackles: power off and on) |
| | K2 | **Peak** | the worst block since reset; turn to reset |
| **Keys** | K1 | **Keys play** | Layer 1, Layer 2, Both layers, Drums: the patch's (1.1.0: a roll sets it, a patch keeps it; see Drum keys) |
| | K2 | **Drums** | **Sound**, or **MIDI only**: the drums are silent here but every hit still goes out on MIDI (to a sampler), and the kick still ducks the mix. Turn on drum notes in MIDI out (1.0.12) |
| | K3 | **Stopped** | **Moving** (the default): stopped, the generators keep moving, silent, so what they modulate (Motion, Random, the synced LFOs, the drums' Shape) still moves while you play; the sequence mute (PLAY + key 11) silences them the same way. **Still**: they stop with the transport, as before 1.0.12 |
| | K4 | **Key lock** | **On**: loading a patch, recalling a scene, undo, a roll of everything and a mutation keep the scale, its rotation and the root you have (Tuning's knobs still change them) |
| **MIDI out** | K1–K4 | | see [MIDI out](#midi-out) |
| **MIDI out notes** | K1–K3 | | |
| **MIDI out channels** | K1–K4 | | |
| **MIDI out drum notes** | K1–K4 | | |
| **EQ** | K1 | **Low cut** | **Off** (the default), **25**, **30**, **40** or **60 Hz**: a steep (4th-order) cut under it, for speakers or rooms that boom (1.0.13) |
| | K2 | **Bass** | −9 … +6 dB, a shelf under about 100 Hz |
| | K3 | **Mud** | 0 … −9 dB, a cut about 280 Hz (an octave or so wide): the boxy, muddy band |
| | K4 | **Air** | −6 … +9 dB, a shelf over about 8 kHz |
| **Shortcuts** | K1 | **Scroll** | (1.4.0) every gesture, the sixteen performance keys, Recall's and GLO's, one list |

**The EQ** (1.0.13, the last tab but Shortcuts: turn SELECT all the way right, then one back) is the instrument's, not the patch's: set it once
for your speakers and room, and every patch, scene and roll plays through it. It starts flat. It shapes each partial's
level where the voices make it (worked out when a note's pitch moves), so it costs no processing and the effects take
what it gives them; the drums, riding the voices' notes, go through it too. A change sounds at once on every note.

### The load page

The Load tab shows a live profiler: the share of each audio block spent on **Control** (smoothing, LFOs, the matrix,
tables; "of it, gens" is the generators' part), **Layer 1**, **Layer 2** (on core 2) and how long core 1 waited for
it, **Drums + FX**, and the **Total**. **Peak** is the worst block, **Platform** the USB and Bluetooth work,
**Xruns** the blocks that ran out of time, **over 90 %** the blocks close to it, and **voices** the notes sounding
over the current caps, layer 1's and layer 2's (for example "voices 9/8+6").

If the audio ever runs out of time, MANIFOLD drops a voice at once (a thinner chord, never a click) from the layer
running more oscillators (each core renders one layer, so that is the core running long), and gives voices back one
at a time once 4 s have passed without an overrun and the load is under 75 %. "OVER n" in the Perform page's header
counts these moments.

---

## MIDI

MANIFOLD is a USB MIDI device, and a Bluetooth MIDI device.

**In** (on the MIDI channel set in Setup, or any channel at Omni):

| Message | Does |
| --- | --- |
| Note on / off | plays the scale note nearest the incoming pitch, as a key does (velocity included). Only within the instrument's notes (1.0.12): a note under the lowest, over the highest or in the gap between two Spread registers is ignored, so the range moves with Octaves and Spread |
| CC 1 | the Timbre knob |
| CC 21, 22, 23, 24 | the Timbre, Groove, Space and Motion knobs |
| CC 120, CC 123 | everything off |

### MIDI clock in

With Setup → **Clock in** at Follow (the default), MANIFOLD follows a MIDI clock from the TRS jack, USB or
Bluetooth: the first one to arrive (one at a time). **Start** starts the patch at the top of a bar, **Stop** stops it
where it is, **Continue** goes on from there; with no Start (a clock already running), PLAY joins it. The tempo comes
from the clock (read within half a beat, then smoothed, so a jittery clock does not wobble) and the bar stays locked to the clock's
count to a few milliseconds. The header shows the tempo in the accent colour and the tempo row reads "N BPM, clock";
SELECT and tap tempo then do nothing. If the clock goes away for 2 s, the patch's own tempo is back (while playing, it
plays on at the clock's last tempo). MIDI clock out is never sent back where the clock comes from. A synced LFO
follows the clock's bar too. Clock in Off ignores the clock (and Start, Stop, Continue).

MANIFOLD's bar is 4/4; an odd-meter pattern runs its own cycle inside it, as it does on the internal clock.

### MIDI out

What MANIFOLD plays can go out over USB and Bluetooth MIDI: the layers' notes, the keys, the drums, the knobs and the
clock. **It sends only while something listens**: a computer (or another USB host) that has set up USB MIDI, or a
Bluetooth MIDI link. A USB charger or power bank does not count. With nothing listening, MIDI out is idle. When a
link arrives it is given the MPE set-up (in MPE), the knobs' CCs, a Start at the next bar (if MANIFOLD is playing)
and then the notes as they sound; when it goes, it is forgotten. (The TRS jack is MIDI in only: the FM-1 has no
output on it. For 5-pin DIN out, go through a USB host MIDI box.)

![MIDI out](img/manual/setup-midi.png)

| Tab | Knob | Setting | What it does |
| --- | --- | --- | --- |
| **MIDI out** | K1 | **Notes** | **Keys + layers** (the default), **Keys**, or **Off** |
| | K2 | **Tuning** | **Standard**: each note as its nearest equal-tempered pitch. **MPE (just)**: each note on its own channel with a pitch bend that puts it at its exact just pitch |
| | K3 | **Drums** | **Kit** (the default: General MIDI notes), **Pitched** (each hit as the pitch of the note it lands on), or **Off** |
| | K4 | **Knobs and clock** | **Knobs + clock** (the default), **Knobs**, **Clock**, or **Off** |
| **MIDI out notes** | K1 | **Note floor** | −12 … −36 dB (default −18): how far under the layer's loudest note a note must rise to start |
| | K2 | **Notes a second** | the most new notes a layer starts in any second: 6, 12, **24** (the default: 32nd notes at 180 BPM), 48, 96, or no cap |
| | K3 | **Level** | **Off** (the default) or **On**: each note's level as it moves, as channel pressure (MPE) or polyphonic aftertouch (Standard), 20 times a second |
| **MIDI out channels** | K1–K4 | **Layer 1, Layer 2, Keys, Drums** | Standard: 1, 2, 3 and 10 by default. In MPE the notes take channels 2–15 and the kit 16 |
| **MIDI out drum notes** | K1–K4 | **Kick, Snare, Hat, Tom** | the kit's notes: 36, 38, 42 and 45 by default |

**The layers' notes.** A layer's notes swell and fade without beginning or end, so MIDI out decides: a note starts
when it rises above the **Note floor** under the layer's peak (its loudest note, held and let down over about a
second and a half), with a velocity from its level (30 at the floor, 127 at the peak), and stops 12 dB under the
floor (so it does not flicker at the edge). A note lasts 30 ms at least. **Notes a second** caps how many new notes
a layer starts in any second; a note the cap holds back waits its turn, the loudest first, so fast motions come out
thinned rather than as a flood. Stopped (PLAY), the layers send nothing; the keys still do.

**MPE.** One zone: channel 1 is its master, channels 2–15 its 14 notes (shared by the layers, the keys and pitched
drums). Each note's pitch bend, sent just before its note-on, is set for a bend range of ±48 semitones, MPE's
standard (0.6 cents a step). MANIFOLD sends the MPE configuration message when a link arrives and when you choose MPE,
and most MPE instruments set themselves up from it; on one that does not, set its pitch-bend range to 48. With 14
notes sounding, a key, or a layer note louder than the quietest one, takes the quietest one's channel. The kit goes
on channel 16, outside the zone.

**The drums** go out when the hit sounds (timed to the audio within a millisecond), each as a 20 ms note. A key
playing the drums (drum keys) sends its drum's note only (1.2.0). A drum keeps sending at Level Off (a drum mixed out is
still played); to hear the drums only from the sampler they drive, set Setup → Keys → **Drums: MIDI only** (the kick's
duck stays).

**The knobs** you turn go out as CC 21–24 (Timbre, Groove, Space, Motion: the numbers MANIFOLD takes in), on the MIDI
channel (channel 1 at Omni, and in MPE), 30 times a second at most. A knob moved by a scene, a roll or incoming MIDI
is not sent, so a DAW playing back what it recorded does not fight itself. Nothing MANIFOLD receives is sent back.

**The clock:** 24 pulses a quarter note at MANIFOLD's tempo, Start when it starts (at the beginning of a bar) and
Stop when it stops. Swing is not in the clock. Over Bluetooth a computer receives MIDI in steps of about 7.5 ms, so
for tight sync use USB. Following a MIDI clock (Clock in), MANIFOLD passes it on everywhere but back where it comes
from.

**No stuck notes.** Every note sent is kept until its note-off; a link takes a note-on only while its queue has room
for every note-off it may owe. Releasing a latched key (a second press, or Latch off) sends its note-off, and
**Panic** lets every note go and sends All Notes Off on each channel used. A roll, a patch load or a change of these
settings lets the notes go first.

---

## Bluetooth audio

MANIFOLD can **send** its audio to Bluetooth headphones and speakers. It cannot receive audio.

![Bluetooth audio](img/manual/setup-2.png)

1. Press **HOME** twice for Setup, then **SELECT** to *Bluetooth audio*.
2. **K1** turns Bluetooth on.
3. Put the speaker or headphones in pairing mode and press **REC** to scan (about 10 s).
4. **K2** picks the device.
5. Turn **K3** right to connect (left to hang up).
6. **K4** sets whether the last device is called again at power-on.

Four devices are remembered. While it streams, the FM-1's own output is muted and the header shows **BT**. Bluetooth
audio arrives 150–300 ms late (the receiver's buffer), so it suits listening more than playing in time.

The FM-1 sends SBC at 44.1 kHz, joint stereo. It works both with devices that wait for the source to set up the
stream and with those that set it up themselves after pairing (most speakers do; 1.0 refused those). If a device
will not connect, put it back in pairing mode, connect again, then open the web installer's **Read the crash report**
straight away: it lists each step of the Bluetooth set-up and whether the FM-1 or the device turned it down.

**A device that once paired with the FM-1** may keep that pairing when the FM-1 no longer has it (a set-up that
failed half way, or the device forgotten on the FM-1). Such a device can stop part way through pairing again; since
1.0.6 the FM-1 gives up after 8 s and the crash report says so. Remove the FM-1 from the device's paired devices (for
headphones and speakers, usually a reset of their pairings), then connect again. Since 1.0.6 the FM-1 also asks each
of a device's audio inputs in turn for SBC, so a device that offers AAC or its own codec first is no longer refused.

---

## USB audio

The USB cable carries audio both ways as well as MIDI, with no driver to install: the FM-1 is a class-compliant USB
audio device (UAC1) named **MANIFOLD FM-1**, for macOS, Windows and Linux, and most tablets and phones that take USB
audio.

**Record the FM-1 on a computer.** Connect it with a USB data cable and choose **MANIFOLD FM-1** as the input in your
recording software (or in the system's sound settings). It sends the FM-1's stereo output, 16-bit, at 44.1 kHz (the only
rate it offers: a session at 48 kHz is converted by the computer). What is recorded is
exactly what the speaker plays, after the effects and the limiter, at the **MASTER** knob's level. Turn MASTER most of
the way up while recording: with 16 bits, a quiet setting records a quiet, noisier signal. The recording never
contains the computer's own audio (below), so a computer playing back what it records makes no loop.

**Play the computer through the FM-1.** Choose **MANIFOLD FM-1** as the output too: the computer's audio is mixed
into the FM-1's speaker and headphones (44.1 kHz too), also at MASTER's level, and goes out over Bluetooth audio if that is
streaming. Use it to play along with a track, or to monitor a recording through the FM-1's headphones.

Notes:

- Both directions work alongside USB MIDI in and out, Bluetooth MIDI and Bluetooth audio. A USB charger or power bank
  carries no audio: it takes a computer (or another USB audio host).
- While Bluetooth audio streams, the FM-1's own speaker and headphones are muted (see [Bluetooth audio](#bluetooth-audio))
  but the USB recording continues.
- The USB recording is the lowest-latency way to hear the FM-1 on a computer; Bluetooth audio arrives 150–300 ms late.

---

## Recipes

**A slow ambient bed.** PRESET → Ambient. On Layer 1: Motion Drift or Gravity, Envelope Swell at 1 per 4 bars,
Contour low. Drums off (performance key 12). FX: Reverb decay 20 s, Reverb tuned On. Turn Space up.

**A pulse that plays the scale.** Layer 1: Motion Ladder (Span 8, up and down), Rate 1 a bar, Envelope Pulse at
2 a beat, Contour high. Layer 2: Route Multiplies, Envelope Stream: the run is gated by the rhythm.

**Drums from the melody.** Drums → Follow: set the hat to Layer 2, Place to point 1. The hat now fires when layer 2's
first point swells. Set layer 2's Route to Adds so it shapes layer 1 silently while it drives the hat.

**The melody makes the groove.** Drums → Lock & motion: Motion up. As layer 1 moves across the map, the rhythm gets
busier on one side and sparser on the other.

**A generator turns a knob.** LFO page, Routes, + New route: Source Layer 2 motion, Destination Space knob, Depth +40 %. Layer 2's
swells now open the reverb and delay. Lock the matrix with SAVE + LFO.

**A house groove from scratch.** PRESET → House. Drums → Patterns: if the kick is not four on the floor, turn K1
to a neighbour that is. Feel: Ghosts 0 for a clean groove, 30 % for MANIFOLD's own fills between. Chokes: the
tom (an open hat) chokes the hat.

**A boom-bap loop you can play over.** PRESET → Hip-hop. Layers → L1 Notes: Keys pull Off, so the keys play
exactly their notes over the beat. Turn Groove to move the patterns to busier or sparser relatives.

**Long-form evolution.** Drums → Rhythm: Form high. Drums → Lock & motion: Evolve around 30 %. Leave it running.

**Explore a sound fast.** EDIT: turn the Envelope tab's Type to try each envelope, Length and Curve to reshape it, then
Sound and Space for its colour and room. Like it? SAVE + EDIT makes it the centre; SAVE + a key keeps it.

**A polyrhythm under any groove.** Drums → Pulses 1-4: set Pulse 3 to 5 a bar (or 7) and watch it on the Live tab; the
linear drums and the ghosts start answering it.

**Play along with other instruments.** Scale → Temper: Equal (12-tone). Root to match the song.

---

## Troubleshooting

**Nothing records over USB.** Choose MANIFOLD FM-1 as the recording input, check the cable carries data (charging-only
cables do not), and turn MASTER up: the recording follows it.

**No sound.** Press PLAY (the generators start stopped). Check Master (FX → Output) and the layer levels. Check the
performance-key mutes (hold PLAY: L1, L2, GEN on the Perform page should be lit). If BT shows in the header, the
sound is going to Bluetooth.

**A key does nothing.** Setup → Keys: is it set to Drums, or to a muted layer? Latch may be holding the key: press it
again, or performance key 14 (Panic). Past about E8 (a two-note scale, a high root) the top keys have no note.

**The tempo will not change, or the patch started by itself.** A MIDI clock is being followed (the header's tempo in
the accent colour): Setup → General → Clock in Off to ignore it.

**The drums are silent but the sampler still plays.** Setup → Keys → Drums is at MIDI only.

**It booms or sounds muddy on big speakers or in a small room.** Setup → EQ: a Low cut of 30–40 Hz, Bass down a few
dB, Mud 3–6 dB. On small speakers that lack bass, Bass up instead. A patch's own Weight and Depth (Voice 1 and 2) set
how much bass it asks for.

**It stopped changing when I roll.** A page may be locked: LOCKED shows in its header. SAVE + its button unlocks it.

**"OVER" in the header.** The audio ran out of time and a voice was dropped for a few seconds (it comes back on its own).
Since 1.0.15 the voice and partial caps are fixed at their full 8 and 16: they are no longer settings.

**The scale did not change on a roll.** Only REC + SEL rolls the scale.

**Recall plays nothing, or reads "Off (nothing yet)".** It needs some of your playing first: play a while (Learn on,
SEL → Recall memory). With Memory at 5 min or 30 min, only that much recent playing counts; Session starts empty at
power-on. It does not learn while it plays, or while the keys play the drums.

**Recall's history was lost at power-off.** It saves only once the sound has been stopped and quiet for 5 s (at least
64 new notes). Stop, wait a moment, or press SAVE on a Recall tab before powering off. Keep history must be On.

**A Bluetooth speaker says connected but plays nothing, or the screen says REFUSED.** Update to 1.0.2 or later (1.0
refused speakers that set up the stream themselves). Then see [Bluetooth audio](#bluetooth-audio) for reading the
set-up's log.

**Saved patches or settings are gone after power-off.** FM-1s sold since autumn 2026 carry a different flash chip
(UC25HQ80). MANIFOLD before 1.0.3 did not recognise it and kept everything in memory only. Install 1.0.3 or later.

**The battery gauge.** It reads the battery once at power-on and then every 10 s (in a slot of the key scan that no
key uses, so playing is never affected), averaged over about 40 s. On USB power it shows USB.

---

## For developers

MANIFOLD is open source (MPL-2.0) and builds on [fm1-base](https://github.com/charlesvestal/fm1-base). This part
describes the engine's mathematics and the code's organisation.

### Building

```
git clone https://github.com/stets43/Manifold
git clone --recursive https://github.com/charlesvestal/fm1-base
cd fm1-base
git checkout 2d8ed74 && (cd bsp && git checkout 773b0b9)
git apply ../Manifold/patches/fm1-base.patch
(cd bsp && git apply ../../Manifold/patches/felucca-bsp.patch)
python3 tools/build.py ../Manifold --host        # the host simulator: any Linux or macOS
../Manifold/build/host/manifold_host ../Manifold/tests/basic.txt ../Manifold/build/host
tools/get_toolchain.sh                           # JieLi's clang for pi32v2
export JIELI_TOOLCHAIN=~/.jieli/toolchain AC79_SDK=/path/to/fw-AC79_AIoT_SDK
python3 tools/build.py ../Manifold --release 1.0.11 # -> build/manifold-1.0.11.fwsc
```

MANIFOLD needs a few changes to fm1-base (a larger RAM code window for its control tick, the battery read in the key
scan's pot slot, Bluetooth audio's acceptor role, both flash chips, and the store's `APP_STORE_POOL_FOREIGN`); they are
in `patches/`, against the fm1-base and felucca-bsp commits above.

**The store.** The 64 patch slots and the Bluetooth record share fm1-base's pool (`APP_STORE_POOL`, app.h): 69
sectors from 0x97000, one copy per sector, the newest valid copy of an object winning, so a power cut during a save
leaves the previous copy. 1.0's 16 slot pairs sat at the pool's first 32 sectors and are read as pool copies as they
are; the Bluetooth record's pair at 0xDE000 moves in at the first boot. A slot's current copy that is not a MANIFOLD
patch (another firmware's record of the same format) is erased at boot. A patch is 3052 bytes.

The device build needs three files from JieLi's AC79 SDK (`cpu/wl82/tools/uboot.boot`, `cfg_tool.bin`,
`cfg/eq_cfg_hw.bin`; Apache-2.0). `tests/basic.txt` is the host test suite (311 checks: every page, rolls, locks,
the performance keys, scenes, undo, patches, MIDI, the matrix, the profiler). `hosttest/render.c` is a desktop
render harness (single patches, sweeps, a tour).

### Architecture

The audio runs at 44.1 kHz in blocks; everything that is not per-sample runs in a **control tick** every 64 samples
(1.45 ms): parameter smoothing, the LFOs, the matrix, the rhythm, both generators, the drums' envelopes and the
voices' spectra. Layer 2's voices run on the FM-1's second core while core 1 renders layer 1. The UI talks to the
engine only through a lock-free command queue drained at the start of each audio block.

| File | Contents |
| --- | --- |
| `app.c`, `app.h`, `fm1.toml` | the app on fm1-base: UI, pages, performance keys, scenes, patches, MIDI, Bluetooth audio |
| `glo.h`, `glo_draw.h` | (1.3.0) song mode and infinite mode, and their screens (part of `app.c`; main loop only: the engine hears patch loads, parameters and fast edits through the queue) |
| `dsp/gen.c` | the thirteen motions (Percussion's strikes too), the seventeen envelopes, routes, keys, the drive |
| `dsp/rhythm.c` | the stream, events, drum choice, the patterns, mutes, the Lock engine |
| `dsp/patterns.c` | the pattern library and corpus entries (generated by `tools/patterns/train.py` from `tools/patterns/corpus.py`) |
| `dsp/drums.c` | drum triggers, envelopes and character (on the synth's voices) |
| `dsp/voice.c` | the oscillator banks, their spectral function, the Partials maps, Percussion's resonances |
| `dsp/engine.c` | the surfaces, the Tonnetz layout, tuning |
| `dsp/scales.c` | the scale library, tonal weights |
| `dsp/mod.c` | LFOs, the matrix, the knobs' paths |
| `dsp/fx.c` | fuzz, filter, delay, reverb, compressor, limiter |
| `dsp/params.c` | the parameter table, rolls and styles, the patterns' decision tree |
| `dsp/synth.c` | the top level: the block, the tick |

Parameters are stored normalised (0…1) in `target` (what is set), `base` (smoothed toward it) and `mod` (base plus
the matrix and the knobs' paths, recomputed each tick). Structural parameters (scale, rotation, root, octaves,
surface) rebuild the engine in the main loop. Code that runs in the audio interrupt is placed in RAM (`DSP_CTL`,
`DSP_INL`); the rest runs from flash (`DSP_FAR` calls). The audio path never allocates and never calls into flash.

### The drive: from points to loudness

Each layer has points *j* = 1…*n* at positions **q**ⱼ(*t*) with envelopes *e*ⱼ(*t*). Each note *i* sits at **p**ᵢ on
the surface with tonal weight *w*ᵢ. The note's drive is

```
u_i(t) = w_i · b_i · Σ_j  A · e_j(t) · g(t) · φ(|q_j(t) − p_i|)

φ(d) = (1 − (d/R)²)²  for d < R,  else 0          R = s · (0.6 + 1.2 · Reach)
```

where *s* is the layout's mean spacing between notes of different pitch classes, *A* = 0.35 + 0.65·Energy and
*g*(*t*) the stream's accent: g = (1 − γ) + γ · clamp(0.25 + 1.5 R̂(τ), 0, 1), γ = 0.7·Grip. φ is a smooth bump with
a continuous slope that is exactly zero beyond *R*, so the drive is C¹ in the points' positions. Distances are on the
surface: Euclidean on the plane, wrapped on the torus, chordal on the sphere. The keys add their own input:
*u*ᵢ += *k*ᵢ(*t*). Loudness is the drive through a 3 ms symmetric smoother.

Point *j*'s phase along the motion is *t*·Rate + Spread·*j*/*n*, with Rate snapped to the nearest of 1/64 … 4 cycles a
bar (whole-number ratios). Motions output (*x*, *y*) in [−0.45, 0.45]² and a third coordinate *h* ∈ [0, 1]. The
**path view** maps them onto the surface:

```
X = c_x + o_x + k · (x cos θ − y sin θ),    Y = c_y + o_y + k · (x sin θ + y cos θ),    k = (f / 0.45) · scale
```

with (*c*ₓ, *c*ᵧ) and *f* the centre and half-extent of the notes' frame (so scale 1 covers every note), θ the path
rotation and *o* the path offset. The plane folds at its edges, the torus wraps, and on the sphere crossing a pole
flips longitude by half a turn, so every path stays continuous.

When a motion's discrete choice changes, the point's offset from the new path decays with a 0.1 s time constant: the
position is always continuous.

### The motions

Below, *t* is the point's phase in cycles, sn(*z*) = sin 2π*z*, cs(*z*) = cos 2π*z*, and A, B ∈ [0, 1] the two controls.

**Orbit** (Lissajous). With ρ chosen from {1, 2, 3/2, 4/3, 5/4, 5/3, 3, 5/2} by A:

```
x = 0.45 sn(t),   y = 0.45 sn(ρt + B/4),   h = ½ + ½ sn(ρt/2)
```

**Ladder.** The notes sorted by pitch; a window of M = 3 + round(9A) notes, each point starting two notes higher.
The position along the run is u = φM (up), (1 − |2φ − 1|)(M − 1) (up and down) or (1 − φ)M (down), φ = t mod 1. Between
note *i* and *i*+1 the point rests and then moves: f = smoothstep((frac(u) − 0.55)/0.45).

**Swarm** (Kuramoto). Each point *j* has a phase θⱼ on a circle of radius 0.2 + 0.25 j/(n − 1):

```
dθ_j/dt = ω_j + K (Im(Z) cos 2πθ_j − Re(Z) sin 2πθ_j),   Z = (1/n) Σ_q e^{2πiθ_q}
K = 3A,   ω_j = 1 + B/2 · ξ_j  (ξ_j ∈ [−1, 1] fixed per point),   h = |Z|
```

Above a critical coupling the phases lock (the points gather into a chord); below it they scatter.

**Lorenz.** Integrated with Heun's method (RK2), steps ≤ 0.004:

```
ẋ = 10(y − x),   ẏ = x(ρ − z) − y,   ż = xy − (8/3)z,   ρ = 20 + 30A
position = (x, z − ρ + 1) / (35 + 30(1 − B)),   h = z / 1.6ρ
```

**Motif.** A small Lissajous figure of ratio *r* (from A) around a centre that moves each quarter cycle through
home, home, answer, home (A A B A). "Home" is the tonic, the "answer" the next strongest note of the key (its fifth),
the third, or alternating (B). The centre glides over the last 15 % of each quarter.

**Drift** (value noise). Two octaves of hashed random knots joined by the quintic w = 6f⁵ − 15f⁴ + 10f³, at 1 + 3B
knots a cycle, the second octave three times denser at amplitude 0.6A:

```
x = 0.9/(1 + 0.6A) · Σ_o a_o [ (1 − w) N(n) + w N(n + 1) − ½ ]
```

**Billiard** (Sinai). A point moves in straight lines at constant speed in the box |x|, |y| ≤ 0.45, reflecting off
the walls and off a central circular bumper of radius 0.28B (mirroring the velocity in the bumper's tangent). The
heading turns with changes of A. Without the bumper the paths close into figures; with it the billiard is chaotic.

**Gravity.** Up to three wells at the key's strongest notes (the tonic, then its fifth, then its third: W = 1…3 from
A), each of mass GM = 0.25/W, softened by ε² = 0.0064:

```
a = −Σ_k GM (q − w_k) / (|q − w_k|² + ε²)^{3/2}
```

integrated with symplectic Euler (steps ≤ 0.01). To keep the orbit bounded without damping it, the speed is eased
toward the value the target energy E = −GM·W·(0.8 + 3(1 − B)) asks for at the current potential:
v² → 2(E − Φ), by at most 10 % a step. h is the speed.

**Stride.** A heading θ and a speed *v* = R̂^{3/2}·(2 + 8B), with R̂ the rhythm's normalised stream: the point moves only
as the stream peaks, and turns while it rests: dθ = (A − ½)·3·(1 − R̂)·dt. Walls reflect.

**Loops.** Point *j* sits on its own note of the key (the strongest 2 + round(4A), each in its own octave) and swells
once per loop of length Lⱼ ∈ {5, 7, 8, 11, 13, 17, 19, 23} quarter cycles:

```
ψ_j = frac(4t / L_j + 0.37 j),   e_j = ½ − ½ cos(2π ψ_j / w)  for ψ_j < w,  w = 0.12 + 0.5B
```

The lengths are pairwise coprime, so the whole pattern returns only after their product.

**Erode.** A six-note figure (scale steps 0, 2, 4, 3, 5, 1 from a low note) repeated every cycle. Over a life of
4·2^{4A} cycles a wear level rises to 0.25 + 0.75B and then renews over the last tenth. Each note *i* fades when the
wear passes its threshold (0.95, 0.35, 0.6, 0.15, 0.8, 0.5), so the weakest notes go first.

**Chords.** Four chords a cycle from a progression (A): I IV V I, I VI IV V, I III IV II, I V VI IV, I I IV I,
I VII VI V. Point *j* holds the chord's root + *j* × 2, 3 or 4 scale steps (B: thirds, fourths, fifths), from an octave
and a half above the tonic, gliding to the next chord over the last 20 % of each quarter.

**Percussion** (1.0.14). A strike on note *s* by drum *d* with velocity *v* rings note *i* to

```
E_i ← max(E_i, v · w_i · (1 − δ²)²),   w_i = 2^{−k·HD(s, i)},   k = 4·2^{−3B},   δ = (λ_i − λ_s) / (W_d (0.6 + 0.8B))
```

HD Tenney's harmonic distance with the octaves taken out (log₂ of the odd parts of the two notes' ratio in lowest
terms: the octave 0, the fifth 1.58, the third 2.32), λ a note's pitch in octaves, W_d the drum's window (kick 1.2,
snare 1.5, hat 0.9, tom 1.5 octaves). Each E_i falls away with a time constant of the ring (the drum's 0.2, 0.25,
0.09, 0.5 s, longer with Sympathy and Q), the high notes sooner; the points sit on the notes with the largest E. A struck note's
partial at frequency F then falls from the strike as

```
a(F, t) = R_d(F) · g(Q) · 2^{−t·log₂e·(1/(0.08 Q) + π F² / (Q · F_b))},   Q = 2·2^{7.64A},   F_b = 150·2^{3·Body} Hz
R_d(F) = 0.3 + 0.7 / (1 + ((F/F_d − F_d/F)·w_d)²),   F_d = 70, 1500, 7000, 180 Hz,   w_d = 1, 0.44, 0.69, 0.69
g(Q) = clamp((60/Q)^{0.12}, 1, 1.6)
```

e^{−at} is the exact envelope of a resonance a/π wide about the partial's own frequency, so a low Q is a band of noise
centred on each harmonic, made of one oscillator: in tune, too short to be pitched. The damping's F² term is a
membrane's (σ₀ + σ₂F²): under F_b a constant Q holds, over it the hit snaps. g keeps a short ring about as loud as a long
one. A note sounding from silence starts every partial at phase zero (one impulse into the body, the phase law aside);
a note struck again keeps its phase, its levels ramping across the block from where its ring had fallen. Its rise is a
step (one block), its fall smoothed.

### The envelopes

Each point's envelope eⱼ(*t*) ∈ [0, 1] (Adds may reach 1.2), with Contour C ∈ [0, 1]:

| Envelope | Formula |
| --- | --- |
| Pulse | e = sin(π ψ′)^p,  ψ′ = ψ / (ψ + k(1 − ψ)),  p = 1 + 7C²,  k = 1 − 0.88C |
| Swell | e = (½ − ½ cos 2πψ)^{1 + 2C} |
| Speed | e = ½ + c·(S((v/v̄ − 1)(0.8 + 2.5C) + ½) − ½), v̄ the 2 s running mean speed |
| Pass | e = (exp(−4 d²/s²))^{0.6 + 1.6C}, d the distance to the nearest note |
| Height | e = ½ + c·(S((h − h̄)/σ_h · (0.35 + 0.6C) + ½) − ½) |
| Hold | e = 1 |
| Stream | e = S((R̂(τ − Spread/rate) − (0.04 + 0.5C)) / 0.16) |
| Drums | e = (drum envelope)^{0.4 + 2C} |
| Strike, Pluck | e = S(ψ/a) for ψ < a, else 2^{−(ψ − a)/τ}·S(20(1 − ψ));  a = 0.004 + 0.01s,  τ = 0.04 + 0.25s² (Strike), 0.1 + 0.4s² (Pluck), s = 1 − C |
| Piano | as Strike with 0.6·2^{−x/(0.03 + 0.08s²)} + 0.4·2^{−x/(0.3 + 0.5s²)},  x = ψ − a |
| Organ | e = S(100ψ)·S(50(u − ψ)),  u = 0.5 + 0.35s |
| Brass | e = 1.2·S(ψ/a) for ψ < a, else 0.85 + 0.35·2^{−(ψ − a)/0.06};  times S(20(u − ψ)),  a = 0.03 + 0.05s,  u = 0.55 + 0.3s |
| Bowed | e = S(ψ/a)·S((u − ψ)/0.15),  a = 0.15 + 0.3s,  u = 0.525 + a/2 |
| Pad | e = S(ψ/0.35)·S((0.8 − ψ)/0.35) |
| Reverse | e = (ψ/r)² for ψ < r, else S((r + 0.03 − ψ)/0.03),  r = 0.5 + 0.4s |
| Stream strike | e = Stream's e · (S(t/3 ms) then 2^{−(t − 3 ms)/(0.03 + 0.25s²) s}), t the time since the stream's last event |

S is smoothstep; *c* ramps from 0 to 1 over the first second (the running averages need data). Each 1.0.9 shape's
mean over its cycle is held at or under its kind's (Pulse at a sharp Contour, Swell, Hold, Stream), so they sound no
more notes at once. For Pulse, Swell and the shapes, ψ is the envelope's phase at Envelope rate ν (cycles a beat, times 4 beats a bar), plus the point's Spread offset. It
is phase-locked to the bar: dψ/dt = ν/bar + 2·err, err the wrapped difference from ν·(bar position), so after a tempo
change it eases back into step within about half a second.

Routes, with depth d = the shaping layer's Energy and *m* its point *j* mod *n*:
Moves **q**ⱼ += d·**q**ₘ; Adds eⱼ += d·eₘ; Multiplies eⱼ ← eⱼ·(1 − d + d·eₘ).

**Keys.** A key press is a kernel in time: a smoothstep rise over *a* = 2 ms + 1.2(1 − C)³ s, then an exponential
fall with time constant 0.12 + 3(1 − C)² s; a held key adds a sustained level (0.25 + 0.65(1 − C))·velocity that
breathes with the layer's envelope while it runs. Each key also pulls every point of its layer toward its note: the
offset approaches Σ kᵢ Δᵢ / (1 + Σ kᵢ) with a 0.15 s time constant (Δᵢ the way to note *i* on the surface).

### The rhythm

The stream is a sum of von Mises bumps over the bar position τ ∈ [0, 1):

```
R(τ) = (1/W) Σ_k w_k · b(n_k τ − φ_k),     b(z) = exp(5 (cos 2πz − 1)),    W = Σ w_k
```

with harmonics nₖ = 1, 2, 4 (always), 8, 16, 32 (the twos), 3, 6, 12, 24, 18 (the threes) and an off-beat at 4. Threes
crossfades the two families; Fine opens 8/3, 16/6/12, 32/24 in turn; Swing moves the off-beat's phase from ½ through
⅔ (triplet swing) to ¾ while the straight 8, 16, 32 give way to 12 and 24; Turn shifts the threes by up to ⅓ bar.
Form adds slow cosines (periods 3, 4, 5, 8, 16, 64 bars) to the threshold, the sixteenths' weight, the three-feel
and the selector.

**Linear's drawn pulses** (1.0.15). A Linear roll replaces the first eleven harmonics with nₖ drawn from the pattern
library: every hit of every line (every genre's but Gamelan's, each genre weighted equally) counted at its step's
fraction of its line, i/length in lowest terms, gives the odds of each denominator (per mille: 1: 111, 2: 91, 3: 8,
4: 194, 5: 4, 6: 6, 7: 6, 8: 308, 9: 6, 10: 4, 12: 7, 14: 1, 16: 241, 18: 1, 20: 2, 24: 0, 32: 10). Each drawn pulse
weighs the same (0.4), so a fraction drawn twice is twice as strong; Fine opens those of 7 and over (then 12, then 18);
Swing turns the straight 8ths and 16ths into the off-beat as above; Turn shifts the ones that are not powers of two;
Threes has no part. The draw is one byte in the patch (255 draws; Drums → Groove, **Pulse draw**). Since 1.2.0 the Pulses tabs set any pulse by hand (Off, or 1–10, 12, 14, 16, 18, 20, 24, 32 a bar), in any style; the patch keeps them (`rk_set`).

**Events** (Threshold engine) are local maxima of R above the threshold θ = 0.03 + 0.6(1 − Density)², refined by a
parabola through three ticks so they land on the right sample. An event's strength is (peak − θ)/(1 − θ).

**Select** scores each drum *d* for an event of strength *s*:
score = 1 − 1.6|s − (1 − Place)| + polarity·selector + (density − ½)·0.8 − Feedback·tired, with the kick taking the
strongest events (s > 0.8) as an anchor. **Count** distributes events by their order.

**Lock**: four phase oscillators θ_d with rates r_d (kick 2, snare 2 offset ½, hat 8, tom 3 a bar, varying with
Density, Fine and Threes) and small detunings δ_d:

```
dθ_d/dx = r_d (1 + δ_d) + K r_d sin 2π(r_d x − θ_d),    K = 0.4 Pull
```

Above its detuning a drum locks to its exact rate; below, it slips and catches. Each hit nudges the others.

### The patterns

**The corpus** (`tools/patterns/corpus.py`, `families.py` since 1.0.8, and the `bank_*.py` files since 1.0.11) holds
1,928 kit patterns, 1,840 of them different: 178 house and techno, 156 breakbeat, 166 drum'n'bass, 180 hip-hop, 166
funk, 165 Latin, 163 indie, 186 dub, 199 afrobeat, 157 gamelan and 212 iqa. Some are written out one by one (the named
breaks, the drummers' signatures, each form's bare structure); the rest come from 170 **families** (an era or sub-style each: James Brown funk, son montuno, motorik…),
each listing, for every part, the lines that style's players reach for, with how typical each is. Any line of a part
goes with any line of the others, so `expand` draws 7–20 distinct combinations from each (a fixed seed per family),
and a family's weight is shared among them: families, not entries, are weighted, so a genre's styles come up equally.
Each entry is four lines (kick, snare, hat, a fourth part, or none: that drum stays linear) of one
or two bars of 16ths, or one cycle of an odd meter (every line of an entry in the same meter, and none left linear), hits and ghosts, with a tempo range, a swing range, the level the swing works at and a weight.
They are skeletons in the manner of each genre and of the well-known breaks, not transcriptions.

**Training** (`tools/patterns/train.py`, run whenever the corpus changes) makes each role's library: its distinct
lines (a two-bar line whose bars are equal is one bar), grouped by meter (4/4 first, then each odd length: the
blocks `PAT_MB` records), within a meter ordered by busyness (hits + 0.4 ghosts a bar, in steps of half
a hit) and, within a step, as a chain of nearest neighbours by the Hamming distance over two bars (a ghost counting
half). It writes `dsp/patterns.c`: the lines as hit and ghost masks, and every corpus entry as indices into them.

**The decision tree** (params.c `roll_patterns`): a root entry of the genre by weight; then for each role *r* in
order, an entry *e* drawn with probability ∝ wₑ · exp(−Dₑ/4), Dₑ the summed distance of *e*'s earlier roles to the
ones already chosen (an entry of the root's family 25 times likelier, so a roll mostly keeps to one style), and
*e*'s line taken (with probability 0.15–0.2 a close variation instead: another line of the
genre's corpus within three hits, nearer likelier). This samples P(kick), P(snare | kick), P(hat | kick, snare),
P(fourth | kick, snare, hat) as the corpus implies them, smoothed so unseen but rule-keeping combinations appear.
Tempo comes from the root (Breakbeat outside drum'n'bass: 124–140), swing and its level from the hats' entry. Chokes,
rotations, loop lengths, ghosts and fills are rolled per genre. Since 1.0.11 the root's meter is every role's: an
entry in another meter has weight 0, and an odd meter is never twisted (no rotation, loop length, linear fourth part or
linear ghosts). The draw is a single pass (a weighted reservoir: each entry kept with its weight's share of the running
sum), as the genres now hold two hundred entries and the roll runs in the audio's interrupt.

**Playing them** (rhythm.c `pat_tick`, each control tick): step *n* of a bar sits at its 16th, bent by Swing: within
each pair (two 16ths, or two 8ths) the second moves to *f* = ½ + Swing/4 of the pair. A step whose place falls in the
tick's window (1.5 ticks back, as the stream's events land) is looked up at index (16·bar + *n* − Rotate) mod Length,
bit modulo the line's length. It sounds if R₀ ≥ θ/2 (a ghost: R₀ ≥ θ), R₀ the stream without swing at the step's
straight place (for an odd meter, at the 16th of its step in its own cycle, mod 16, so the cycle sounds the same each
time round; and its swing is at the 16ths), normalised: so Density, Fine and Form thin and vary a pattern as they do the stream. Its velocity is
(1 − 0.55·Accent + 0.55·Accent·s)·(0.42 for a ghost), s = (R₀ − gate)/(1 − gate). Every hit of the tick, the patterns'
and the linear layer's, is collected; then in the order kick, snare, tom, hat each drum that plays removes its Mute
target's hits (or every linear hit) of that tick; then the rest are queued to the drums.

### The drums

A drum's envelope after a hit: a linear rise from its current level over Attack, a hold, then a decay over Decay,

```
env(t) = ex + Curve · (lin − ex),   ex = 2^{−5.77 t/Decay}  (−35 dB at Decay),   lin = max(0, 1 − t/Decay)
```

so Curve blends exponential and straight. It is recomputed each tick from the current
parameters, so modulation reshapes a hit that is still ringing. The hit rides a sounding note on the drum layer
(Voice picks lowest … highest), raising that note's level by the envelope (its own gain, independent of the layer's
level staging) and, at full strength while the hit is within 18 dB of its peak (then fading with it; before 1.0.5,
in proportion to the hit's share of the note's level), tilting the partials (Bright, ±3 dB an octave at the note's energy, the fundamental at most 6 dB down; Dark brings in
the undertones,
settling over 300 … 9 ms) and pushing Wave (Snap, past Wave's own top, over 71 … 25 … 9 ms as Settle goes 0 … ½ … 1).
The kick's duck multiplies the other voices by 1 − 0.75·Duck·env², released over 150 ms. No drum ever changes a frequency.

### The voices

Each note *f* is a bank of oscillators at *k·f*, *k* = 1…16 (and up to 64 for low notes, from shared tail tables).
The level of partial *k* is one function, normalised to unit energy:

```
a_k ∝ k^{−p} · comb(k) · formant(k) · fuse(k f) · tone(k f) · pluck(k) · bloom(k),   then  × weight(f)
p = 1.6 − 1.2·Tilt − 0.8·max(0, Tilt − 0.75)               (k^−1.6 … k^−0.4 at 75 % … k^−0.2)
formant(k) = 2^{ A · 2^{−(log₂ k − c)² / (2·0.6²)} },   c = −2 + 5.585·FormantAt (octaves from the note),
             A = −36·(½ − Formant) dB under the middle, +18·(Formant − ½) dB over it (as log₂ of amplitude)
comb(k) = (½ + ½ cos(2π (k − 1) / stride))²,   stride = 1 + 3·Stride
fuse(F) = 1 − 0.645 · S((r − 0.6)/0.8) · S(log₂(F/800)/1.3) · (1 − S(log₂(F/8000))),   r = f / ERB(F),
          ERB(F) = 24.7·(4.37 F/1000 + 1);  half as much on the 2nd harmonic, none on the fundamental
tone(F) = 1 / (1 + (F / f_c)²)  (−12 dB/oct; 1.0.13, −24 before),   f_c = 250 · 2^{6·Tone} Hz
bloom(k) = (2^{−0.36·Bloom·(1 − loudness)})^{k − 1}
pluck(k) = q^{k − 1}:  Pluck q = 2^{−r t},  r = (1/1.5)·2^{6P} /s, t since the note's level last rose;
           Bow q glides (over 1.5·2^{−6(1 − B)} s) toward 1 − B·(1 − (level/peak)²), from 1 − B at the note's start
weight(f) = 2^{−(0.25 + 0.625W)·max(0, log₂(f/350)) + 0.75W·clamp(log₂(120/f)/1.2, 0, 1)}   (1.0.13: half 1.0.9's W terms)
depths(F) = q⁴ / (1 + q⁴),  q = F / 38 Hz       (every partial: 4th order under 38 Hz)
window(F) = h⁴/(1 + h⁴) · 1/(1 + m⁴),  h = F / 45 Hz,  m = F / 160 Hz   (the undertones only)
eq(F) = cut(F) · (1 + g_b/(1 + (F/100)²)) · (1 + g_m/(1 + (F/280 − 280/F)²)) · (1 + g_a·x²/(1 + x²)),  x = F/8000
```

(1.0.13) depths, window and the master EQ (Setup → EQ: g = 10^{dB/20} − 1; cut a 4th-order high-pass at the Low cut)
multiply each partial's level too. Whatever a note's fundamental loses to depths goes to its 2nd, 3rd and 4th harmonics
(their energy up by 1.5, 1 and 0.5 times the loss): the ear hears the pitch as deep from them (the missing fundamental).
All of it is worked out only when a note's pitch moves or the EQ changes, kept in the same byte a partial as the fusion,
so it costs no time a sample.

The bank's energy is set to one before fuse, tone, pluck, bloom and weight (the formant moves energy within the note;
it does not add any).

A note has 16 oscillators: its 13 harmonics (1–13 with Partials at Natural; 1.0.14, Genus and Wide map the 13 slots to
other harmonics, up to the 24th: k above is then the slot's harmonic, Bloom and Pluck step by it, a slot left empty
plays nothing, and the two bass tails play only with Natural), then its undertones an octave, two and three
below (½, ¼, ⅛ of its pitch: octaves, so always in tune), at 1.2·D, 1.2·D², 1.2·D³ of the fundamental before the
whole is set to unit energy (D = Depth). Every partial is a whole multiple of one phase per note that runs at an eighth
of its pitch, so the undertones stay locked to the note. No partial under 20 Hz is ever played, and since 1.0.13 the
depths above roll away what is under about 38 Hz.
Clarity then limits, for all of a layer's notes together, how many partials each octave (from 20 Hz: 20–40, 40–80,
…) may hold: 1, 2, 2, 3.5, 6, 13, 21, … at full (1.0.13: 80–640 Hz tighter, where one critical band holds several
semitones and crowded partials beat: mud; it was 1, 2, 3, 5, 8), 16 times that at half (1 + 15·(1 − Clarity)²), no limit at 0. Every
note's fundamental plays; from the lowest note up, each note's undertones and harmonics, nearest first, take the
room that is left. A note's place does not depend on whether it sounds, so nothing comes and goes as notes do: the low
notes keep the low octaves. (It lightens the load too: rolled, about a fifth fewer oscillators.) Partials 7, 11 and
13, which belong to no scale but the harmonic series, are held back (to 0.55, 0.4 and 0.4). Phases follow φₖ = π·D·k², D = Phase/8
(Schroeder's low-crest-factor phases at D = 1/16, Phase = 50 %); the undertones start in phase with the note. Wave
adds each harmonic's own 2nd and 3rd harmonics (0.5 sin 2x + 0.33 sin 3x; not the undertones': a 3rd of one is out of tune),
under Tone where they sound (at 2.5 times the partial's frequency), not where the partial does;
Detune doubles partials 1–3 with copies up to 14 cents away. No partial above 0.45·*f*ₛ is played.

**The oscillators** (1.0.7). A plain partial, a Detune copy, an undertone and the fundamental with Wave are each an
exact recursive sine, the magic circle x ← x − e·y, y ← y + e·x with e = 2 sin(ω/2): two multiplies and two adds a
sample, no table, its amplitude constant to rounding. It is seeded from the note's phase (x = sin(φ − ω), y = −cos(φ −
ω/2)) when a voice starts, when a partial returns, when Phase moves, when the pitch changes, and every 64 blocks
otherwise (staggered across voices), so the phase law and the undertones' lock hold. Wave on the fundamental comes from
the same state: c₂ sin 2θ + c₃ sin 3θ = x·(K₃x² + K₁x + K₂y + K₀). Wave on partials 2–13 reads a 4096-entry table, and
the two bass tails (harmonics 14–32 and 33–64) read theirs with interpolation. Each oscillator adds straight into its
layer's stereo with its own level line through the block: a ramp, or, while a drum hit sounds or the level rises
fast, a step, as before, so the hits keep their attack (a Percussion layer always ramps: 1.0.14); a hit landing inside the block bends the line where it lands.
Against a double-precision copy of every oscillator, the error is 70–110 dB under the voices (it was 46–59 dB with
tables throughout, a buzz on low notes). A note's Tone weights and each oscillator's e are kept until its pitch or
Tone moves.

The oscillator budget is 64 per layer. A partial under −42 dB of its note is not played (measured before Weight's
lift, so Weight never adds oscillators). When a layer needs more, the floor rises so the quietest partials fade first,
over a one-octave knee; whole notes are never cut. Since 1.0.9 an oscillator that stops (the floor, the cap, Clarity,
Detune going to 0) fades out over one block instead of stopping in a step (up to 8 a layer a block), and a Phase
change reaches each partial across a block (a slightly faster or slower 1.5 ms) instead of jumping: turning a knob
makes no clicks.

### The map

Each scale degree *n*/*d* is factored into exponents (e₃, e₅, e₇) of 3, 5 and 7 and placed at

```
x = e₃ + 0.5 e₅ + 0.45 e₇,     y = 0.866 e₅ − 0.78 e₇
```

(fifths along *x*, major thirds at 60°, natural sevenths at −60°; 11, 13 and higher primes of the harmonic series each
get a direction of their own). Each octave of a degree is offset by a small step at the golden angle, so registers
spread without breaking the lattice. (1.0.9) In Keys in a row and Spread the notes are the scale's 32 from the tonic,
in order, the 10th–18th raised ⌊s/2⌋ octaves and the 19th–32nd *s* octaves for Spread *s*, the spread lowered a step
while the 27th note would pass 5.3 kHz and any note over it dropped. (1.0.12) At 1–6 octaves the generators' notes
(n_gen) come first and, if they are under 27, the keys' own follow (contiguous in the scale, to 5.3 kHz; the series:
the upper partials' octaves): the generators, Balance, the layout, the drums' notes and the tuned reverb see only the
first n_gen, a key's own note sits on its octave twin's place (for the keys' pull), and Clarity gives it only the room
the patch's notes leave. The plane scales the lattice into [0.1, 0.9]²; the torus wraps it (fifths one
way, thirds the other); the sphere uses a Fibonacci layout with low pitches to the south.

*b*ᵢ is Balance's gain. Over long runs each motion gives a note a typical share of the energy by where it sits: its
distance from the motion's frame centre (five rings) and its place among the notes in pitch (four quarters). Those
shares, trained offline per motion from rolls of every curated style (`tools/balance/train.c`, a fixed table in
flash), are divided out: *b*ᵢ = √(10^(*t*ᵢ/10) / *E*ᵢ), with *E*ᵢ the trained share and *t*ᵢ the target in dB: 0
(Balanced); Dark −*B* · 4 dB an octave from the middle of the range; Bright *B* · (3 − 12 *z*²) dB with *z* the
distance from 55 % of the range in units of 45 % (clamped ±9 dB). The gains are then scaled to keep the layer's energy
and clamped to 0.35–2.8; they are worked out again only when the motion, the notes or Balance (in steps of 1 %) change.

A note's tonal weight is its harmonicity to the tonic (Tenney height: 1.15 − 0.1 log₂(*nd*), from 1 down to 0.45),
as 0.7 + 0.3 of it. (Before 1.0.5 a bass-voicing factor also turned the low notes over the tonic down to an eighth;
with it the lowest octave played at 40 % of its share. Clarity keeps the low octaves clear instead.)

**The surface in 3-D** (1.4.0, `surf_draw.h`). The places are the engine's own: on the sphere *x* is the longitude in
turns and *t* = (*y* − ½)/2 the latitude; on the torus *x* goes round the ring and *y* round the tube (radii 0.66 and
0.32). The view turns by a yaw *θ* and a tilt *φ* and divides by 1 + 0.18 *d* (*d* the depth, −1 near … 1 far): a near
eye. A point faces the eye when (*p* − *e*)·*n* < 0, the eye *e* at depth −1/0.18; the sphere's outline under that
perspective is a circle 1/√(1 − 0.18²) of its radius, the torus's outline is solved in closed form for each angle round
the ring (no search). The view eases toward layer 1's path (the sphere also tilts toward its latitude). The wireframe
walks each circle by rotation (no sine a step) and is placed once a frame into a small cache (1.5 KB of the pool), as
are the nodes and the points' trails (16 frames each), so each band of the screen only draws.

### Recall

`recall.h` (1.4.0). **Listening.** A key press (`keys_in`) and a MIDI note (from the audio interrupt, by a queue)
become a note: its code (octave × 12 + step in the scale; the raw rank in the harmonic series), its velocity in 32
steps, its onset in 1/192 of a beat after the last note (11 bits) and its length in 1/96 of a beat (10 bits): one
4-byte record. Marker records (code 63) carry the context: the scale's size, the metre and the place in the bar (at a
change, a restart, a gap of two bars, and every 256 notes so any point can be re-anchored), the tempo (a change of
over 1 BPM), sessions and gaps. The cleaning (doubles under 30 ms, a slip under 80 ms with a neighbour within 60 ms,
a soft brush under 25 ms) turns notes into no-ops rather than removing them.

**The flash.** A ring of 23 sectors (92 KiB) in the app's second data window; each sector a 16-byte header (magic,
sequence and its complement) and chunks of records, each chunk's header (its count and a CRC-16 of its records)
written before its records, so a save cut short by a power loss is found and closed at boot. A sector is erased only
when the ring wraps (once about every 950 notes). Saves wait for silence (above); the 16 KiB first window and the
update loader's record in each sector are never touched.

**The model.** Every 4-note fragment in the Memory window is counted (an FNV hash into 4,096 bytes). A fragment's
score is the Poisson upper tail of its count against the count expected from how common its notes are (Stirling's
approximation); its weight is a third of the best score of the fragments it is in, clamped to 0.05–1, times
0.6 + 0.4 of its recency. The player is a variable-order Markov continuation over the history itself (the Continuator,
the factor oracle): it matches the last *k* = 6 − round(4 *F*) notes it played (*F* the Freedom, 0–1) against the
history and picks a continuation by weight (a weighted reservoir over the matches), and with probability 0.03 + 0.57
*F* jumps to the start of another phrase. Matches are found by a resumable scan, 1,024 notes a main-loop pass, so a
full history never holds up the keys. A phrase is placed at the next bar plus its notes' places in their bars, up to
two beats ahead, and played from the audio interrupt like a key on both layers (`synth_recall_note`); nothing is
learned while it plays, so it cannot feed on itself.

### Effects

Fuzz: two cascaded gain stages into slightly asymmetric soft clippers with band-limiting between them, and a tone
blend from a 500 Hz low-pass to a 1.4 kHz high-pass. Filter: one resonant state-variable filter, its low, band and
high outputs crossfaded by Filter type. Delay: a bucket-brigade-style line whose write rate sets the time. Reverb: an
8-line feedback delay network at half the sample rate (mutually prime lengths of 34–99 ms scaled by Size, four of them
modulated), with allpass diffusion; its input through a 4-pole 9 kHz low-pass first (so nothing above 12 kHz folds
back into the tail), its lines' damping split at 1.5 kHz (the top's decay 1 − 0.75·Damp of the rest's), its lines
(and the delay's) 16-bit floating point (1.0.7: a 5-bit exponent and 10-bit mantissa packed into an int16 by one FPU
multiply, so the rounding falls with the tail, about 66 dB under each value, instead of a fixed −71 dBFS hiss); Tuned snaps each line to a whole number of periods of a scale note. Compressor:
a bus compressor with parallel mix; Pump ducks it on layer 1's onsets. Limiter: peak detection over eight 8-sample segments 64 samples
ahead, a 16-sample attack and ~280 ms release, ceiling −0.5 dBFS; then a soft clip. Before the limiter, a one-pole
30 Hz high-pass (1.0.13; it was a 3.5 Hz DC block): the effects' and the drums' subsonics out too.

### Licence and credits

MANIFOLD is MPL-2.0. It is built on fm1-base by Charles Vestal (MPL-2.0), which includes code by Leo Kuroshita
(Felucca), Chris Farrell and others; see fm1-base's LICENSING.md. A firmware built with fm1-base's own Bluetooth stack
also contains Apache-2.0 and BSD-2-Clause code (an SBC encoder, micro-ecc, JieLi radio tables): their licence texts
ship with the firmware.
