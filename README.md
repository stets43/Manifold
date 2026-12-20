# MANIFOLD

**Generative just-intonation firmware for the M-VAVE FM-1.** Nothing is sequenced.

![The Perform page](docs/img/manual/perform.png)

MANIFOLD turns the FM-1 into a self-playing instrument. Two layers of moving points wander over a map of a
just-intonation scale (a Tonnetz: neighbours are fifths, thirds and sevenths), and every note they pass near sounds,
as loud as the points near it. The rhythm is one continuous function of the bar, the drums ride the synth's own notes,
and every partial is in tune with its note (its harmonics, and undertones below it). Four performance knobs steer it; the keys play into it.

- **Play it in the browser:** [stets43.github.io/Manifold/emu](https://stets43.github.io/Manifold/emu/), the whole
  firmware in WebAssembly on a drawn FM-1 (the build is in [`emu/`](emu/)).
- **Install:** the web installer on the [MANIFOLD site](https://stets43.github.io/Manifold/) (Chrome or Edge), or
  [`firmware/manifold-1.4.0.fwsc`](firmware/) with fm1-base's `tools/fm1_install.py`.
- **User guide:** [docs/MANUAL.md](docs/MANUAL.md), also [on the site](https://stets43.github.io/Manifold/manual/).
  It covers every page and setting, and ends with the mathematics of each generator for developers.

## What is in it

- **56 scales** in just intonation, in order by kind: pentatonics (Yo, Man Gong…), the 1-3-5-9 hexany and its kin
  (Golden Gate, Celtic minor…), modes, the harmonic series and the septimal, handpan and tongue-drum tunings, the maqam (Rast, Bayati, Saba, Sikah, Huzam)
  and gamelan tunings (slendro, pelog, selisir), over 1–7 octaves (up to 32 notes; the 27 keys
  as bass, middle and top, spread apart with OCT, or 27 notes of their own over a narrow patch). Temper moves them
  continuously to 12-tone equal temperament.
- **Thirteen motions** for the points: Orbit (Lissajous), Ladder, Swarm (Kuramoto), Lorenz, Motif, Drift, Billiard
  (Sinai), Gravity, Stride, Loops (coprime tape loops), Erode, Chords, and **Percussion**: the layer as one drum head
  made of the scale, struck by the drums, its partials resonances of a body whose Q runs from a thud to a tuned ring,
  with feedback AM (FBAM) on its snare and hat strikes: grit on the scale's own lattice. **Seventeen envelopes**: Pulse, Swell, Speed,
  Pass, Height, Hold, Stream, Drums, Strike, Pluck, Piano, Organ, Brass, Bowed, Pad, Reverse, Stream strike. Either layer can move, add to or gate the other instead of playing.
- **Voices** of 13 exact harmonics (the series, the ones that land on the scale, or a wide 5-limit set up to the 24th)
  and three undertones a note (an octave, two and three below: in tune), shaped by
  one continuous spectral function (tone, tilt, a formant that fattens or thins, stride, phase law, bloom, detune,
  width) and **fused** the way the ear hears a voice (the harmonics it would pick out turned down, so they colour the
  note instead of ringing out of it), with weight (the bass's heft against the treble), odd/even colour, pluck or bow,
  depth and per-octave clarity. Each layer's **Balance** spreads its loudness evenly over the notes'
  range, or toward the bass or the middle.
- **A rhythm without a grid**: a stream of smooth peaks with continuous swing, three-against-four, fineness, rotation
  and long form (Linear rolls draw its pulses, fractions of the bar, as often as the pattern library's hits fall on them), phrased in bars that answer each other (AB, AABA, ABAC…); a threshold or a coupled-oscillator engine; four drums that put envelopes and colour on notes the synth
  already plays, never changing pitch, either linear or playing patterns from a library trained on 1,928 house, techno,
  breakbeat, drum'n'bass, hip-hop, funk, Latin, indie, dub, afrobeat, gamelan and iqa patterns, odd meters included.
- **Infinite mode** (GLO): the instrument composes on its own, without end. A point walks each of three maps with no
  edge (Fast, Medium, Slow), driven by how much the music itself moves, and where it is moves what you choose on the
  **Targets** list (the sound, the envelopes, the motion, the drums' feel, the pulses, the drums in and out, the key,
  the tempo), each with its own amount and pace; the motion that shapes the notes over seconds shapes the form over
  hours. A seed is a piece, to play again or share; the keys steer it. The **Harmonograph** draws the walk.
- **Recall** (SEL, or PLAY + key 16): the instrument listens to everything you play, all the time, cleans it (doubled
  keys, slips, brushed keys), keeps what you return to (a Poisson test on every four-note fragment) and plays it back
  as a continuation in your own manner (a variable-order Markov model over your own history), in whatever scale and
  tempo is playing. Nothing to arm or record; about two hours of playing kept across power-off.
- **Song mode** (GLO): the bank plays itself as a song, in order, shuffled, by style or by flow, each patch for a few
  bars to 128 or its own phrases, joined on the bar line in one key and tempo (or each its own), its scenes walked, and
  drifting a little further each time round.
- **Fast edits** (EDIT): 36 macros on nine tabs (Drums, Kit, Sound, Colour, Envelope, Pitch, Motion, Space, Shape),
  each moving a group of settings across both voices or both layers at once, all the way to the end of their range
  and back to the patch exactly; and the surface in 3-D on the whole screen with the performance knobs. A **Live** view of the
  rhythm (the stream, the threshold, each drum's hits), each of the stream's **pulses** settable by hand (a 5 or a 7
  against the bar), and help for every page button held.
- **A 24-route modulation matrix** with six LFOs (free, or locked to the bar in musical lengths, 16 bars to a 16th), the knobs, the generators' own motion and more as sources, and the
  performance knobs as destinations; hold LFO and turn any knob to route an LFO there.
- **Effects**: fuzz, morphing filter, tempo delay, an 8-line reverb that can be tuned to the scale or frozen, bus
  compressor, look-ahead limiter, and a master EQ for the room (Setup → EQ: Low cut, Bass, Mud, Air).
- Rolls in sixteen styles (Drum Kit: a genre's roll with Percussion on a layer or both), sound categories, locks, undo, 64 patches in four banks with four scenes each, MIDI in and out over USB and
  Bluetooth (MPE out, in just intonation; MIDI clock in from the TRS jack, USB or Bluetooth), Bluetooth audio out to headphones and speakers, and USB audio both ways
  (record the FM-1 on a computer, or play the computer through it; class compliant, no driver).

## Releases

- **1.4.0** (2026-12-19): **Recall: your own playing, continued.** MANIFOLD now listens to everything you play on the
  keys and over MIDI, all the time, with nothing to arm. It cleans what it hears (a doubled key counts once, a quick slip
  to the neighbouring note becomes the note you meant, a brushed key is dropped), weighs every four-note fragment
  against chance so the phrases you return to stand out from the noodling, and plays a continuation of your playing,
  phrase after phrase, every stretch of it something you played, in the scale, root and tempo playing now. **PLAY +
  white key 16** starts it at the next bar (and the transport if stopped) and stops it; SEL → **Recall** (Freedom,
  Memory: 5 min, 30 min, the session or all, Quantize) and **Recall memory** (Learn, Keep history, Forget, Room). About
  21,900 notes (two hours of ordinary playing) kept in the flash across power-off, saved only when the sound has been
  stopped and quiet. It never learns from itself or from the keys playing the drums; its notes go out on MIDI; Recall is
  also an Infinite target (off by default). **The surface in 3-D**: the Perform page and EDIT → Surface draw the Plane,
  Torus or Sphere the notes sit on as a turning wireframe in the theme's colour, with each point's trail. **A new
  Perform page**: the surface larger, what is playing on the right, three rows of chips (the performance keys, what
  sounds with Recall, and Key lock, Clock, Locks, Drums MIDI only); the knob bars and the help line are gone (a knob
  shows its level in the header; the help is **Setup → Shortcuts**, a new tab listing every gesture and performance key).
  The screen redraws only what moves between full redraws, less than half the work while playing. **Drums**: the
  hits' timbre steps are ramped per sample, which removes the clicky attacks on some patches (breakbeat especially).
  Patches and settings carry over from 1.3.0 (Recall's settings start at their defaults).
- **1.3.0** (2026-12-16): **Infinite mode: the instrument composes.** **GLO is now two modes.** **Infinite mode** (first,
  on the Infinite tab) walks a point over each of three maps with no edge, Fast, Medium and Slow, driven by how much
  the music moves (a layer's lead point, the drums' events or the output level: speed only, the heading a seeded
  wander of its own, so it never falls into a loop), and where it is moves what the **Targets** list says: EDIT's 36
  macros, the drum function's **pulses** (one at a time, at most one every 16 bars; toward sparse the fastest drop out,
  and now and then a 5 or a 7 against the bar), each layer's **motion** (Percussion among them), the **drums in and
  out** (with a fill as they return; never a layer: both always play), the **tempo** and the **key** (by fifths, two
  steps at most), each with its own amount and pace. Out of the box the effects, Register, the tempo and the key stay
  yours. Reach sets how far it takes the sound from the patch; the keys steer it; a seed is a piece (ALGO the next,
  REC + GLO a new one); SAVE + key keeps a moment as a patch. Points never rises more than one above the patch's own
  (the CPU), the stepped macros (envelope type and length, register, points) move at most every 16 bars, and the
  **Harmonograph** tab draws the walk in the theme's colours. **Song mode** plays the active bank as a song: in order,
  shuffled, by style or by flow, each patch 4 to 128 bars or four of its phrases, changes on the bar line, in one key
  (same root, same mode, both, or near) and one tempo (glided or matched), its scenes walked, and **Drift** mutating it
  a little more each time round without limit; tap a key to leave a patch out, HOME + key to play it next. A chip on
  every page shows the mode; PLAY elsewhere ends it; a load or a roll pauses it. **Both voices on ENV** (REC/SAVE + ENV
  act on the voice shown). **Memory**: the screen's middle drawn in two bands frees 34 KB of the pool, the Bluetooth
  audio queue moves there, and the RAM code gains 11 KB. **CPU**: the mixer's clears and copies run from RAM. **Fixes**:
  LFO held + a knob on a long-named setting overran the header's text (a crash under the right names); the scale's
  first note is the **tonic** everywhere (was "the ding"). **Patches** load as they did; **settings** carry over (the song's
  and the walk's start at their defaults).
- **1.2.0** (2026-12-16): **Fast edits, a Live rhythm view, a screen you can read.** **EDIT is now the fast-edit
  page**: 36 macros on nine tabs (Drums, Kit, Sound, Colour, Envelope, Pitch, Motion, Space, Shape), each a group of
  settings across both voices or both layers; turned all the way, its main setting reaches the end of its range, the
  others in proportion, each from where the patch has it; back at 0, the patch to the bit. Envelope's Type steps both
  layers through their envelopes; Pitch has Register, the path's place and span, and Points. REC + EDIT rolls a tab's
  macros, SAVE + EDIT makes the sound their centre. The last tab, **Surface**, is the map on the whole screen with the
  performance knobs. **Both layers on ARP** (REC/SAVE + ARP act on the layer shown). **Drums**: a **Live** view first
  (the stream, the threshold, each drum's hits and the playhead, with the Groove knobs), the Patterns playhead moving,
  **Pulses** tabs to set each of the stream's 12 pulses by hand (Off, 1–10, 12, 14, 16, 18, 20, 24, 32 a bar, in any
  style; kept with the patch), the 30 tabs in three groups (a fast SELECT turn jumps between them), and settings that do
  nothing in the patch shown dim, with why. **Modulation**: the matrix as a list of routes, each LFO drawn with where it
  goes, a "~source" mark and a live tick on every setting a route moves, and **hold LFO + turn a knob** to route an LFO
  anywhere. **Screen**: larger text and taller rows; hold a page button for its gestures. **Fixes**: a short tap on a
  scene key stored instead of recalling; a drum key sent its own MIDI note besides the drum's. Renamed: Mutes →
  Chokes, Shape 9 → Follower, Space knob → Space knob does, Linear's Pulses → Pulse draw. **Patches**: every earlier
  patch loads and sounds as it did; a 1.2.0 patch adds its pulses set by hand, which 1.1.0 ignores. Settings carry over.
- **1.1.0** (2026-12-11): **The keys play the drums.** With drum keys on, the keybed is split into the four drums,
  the kick at the bottom, then the tom, the snare and the hat at the top, and each key plays its drum on its own
  note, at its velocity. On a Percussion layer it strikes the body there, whether the transport runs or not (before,
  key k played drum k mod 4 on whatever note the drum chose). **Where the keys go is the patch's own**: saved with
  it, back when it loads, and set by every roll. Both layers Percussion: the keys always play the drums (Setup →
  Keys shows Drums (Perc)). One Percussion layer: the keys play the synth layer. No Percussion: both layers. Keys
  play, or the drum-keys key, changes it for the patch in hand until the next roll or load. **Patches**: the format
  is 1.0.15's, both ways; an earlier patch takes what a roll would give it. Settings carry over.
- **1.0.15** (2026-12-10): **Percussion hits harder.** **FBAM** (Drums → FBAM): feedback amplitude modulation on a
  Percussion layer's snare and hat strikes, sample by sample, y = u (1 + b y[−1]): harmonics of the strike's own
  partials and their sums and differences, all on the scale's lattice, never noise. It follows the strike (its
  envelope, velocity and level), so it bites at the hit and fades with the ring; where a hit rides a note, only the
  hit goes through it. A Percussion layer is **6 dB louder**, and rolls put the **drums on the Percussion layer**
  (the other layer has none). Rolled Percussion sits on the **full thud** at the Motion knob's centre (Q 2, Body at the
  boom) and turns away from it either way, its Q, Sympathy, Body, Reach and Energy always on the knob. **Linear's
  pulses**: a Linear roll draws the rhythm's pulses, fractions of the bar from 1 to 1/32, as often as the pattern
  library's hits fall on them (every genre but Gamelan, each counted equally); Drums → Groove shows them as
  **Pulses**, and turning it draws another set. **Setup → Load**: the voice and partial caps are gone (every layer
  plays in full; the governor still steps in after an overrun).
  **Patches**: every earlier patch loads as it sounded (no FBAM, the fixed pulses, its drum layer); 1.0.14 and
  earlier show 1.0.15's patches as Empty. Settings carry over.
- **1.0.14** (2026-12-08): **Percussion**, a new Motion: the layer becomes one drum head made of the patch's own
  scale. The drums strike it, each on the note it already picks (Follow or Fixed), and the struck note rings with the
  notes that share its partials (**Sympathy**: from its octaves to the whole scale). Every partial is a resonance of
  the body: **Q** runs from a thud (in tune, but too short to be pitched: a drum) to a tuned ring, and **Body** sets
  where the low end's ring turns into a snap (150 Hz to 1.2 kHz), so a deep kick thumps while the snare and hats crack.
  No noise and no detuned copies: one oscillator a partial, every one on its note's harmonic. **Drum Kit**, a new
  style: each roll is one of eight genres (Afrobeat, Funk, Hip-hop, Dub, Breakbeat, House, Indie, Latin) through and
  through, with Percussion on a layer, on both a third of the time. **Partials** (Voice → Partials): **Natural** (1–13),
  **Genus** (the harmonics that land on the scale, up to the 24th: every note carries the scale's shape) or **Wide**
  (5-limit, up to the 24th). **Phrase** (Drums → Feel): the bars as AB, AAB, AAAB, ABAB, AABA or ABAC, the B bars
  answering with the patterns' nearest relatives, the C bars further, the fill on the phrase's last bar. **Rolls**:
  seventeen sound categories (half the rolls), each genre's consonant scales, the knobs' paths fitted round the sound,
  every octave count from 1 to 6 and Keys in a row more often. **Scales**: five new (Yo, Man Gong, Major 9th,
  Mixolydian hexatonic, Utonal pentatonic), four duplicates merged, the list ordered by kind, and **Blues** fixed (its
  seventh was 7/4, a fifth 49 cents flat over the 6/5; now 9/5). The **Groove** style is now called **Linear**.
  **Patches**: every earlier patch loads as it sounded (Natural partials, a one-bar phrase, the same scale); 1.0.13 and
  earlier show 1.0.14's patches as Empty.
- **1.0.13** (2026-12-04): **Revoiced for big speakers.** The low end is cleaner and the top more open, at no cost
  in processing: every partial under about 38 Hz rolls away, its energy moved to the note's 2nd–4th harmonics so the
  pitch is still heard as deep (the missing fundamental); the undertones (Depth) sound only from 45 to 160 Hz, where
  they give weight, not as rumble or mud; Weight's bass lift and treble cut are half as far (to +4.5 dB and −5.3 dB an
  octave); Clarity keeps 80–640 Hz less crowded; Tone falls 12 dB an octave over its corner instead of 24; the output's
  DC block is now a 30 Hz high-pass. **The drums sit back in the mix**: about 3 LU over the synth instead of 7–8, and
  the synth is no longer turned down for drums set to MIDI only. **A master EQ** (Setup → EQ, the last tab): Low cut
  (Off, 25, 30, 40, 60 Hz), Bass (−9 to +6 dB under 100 Hz), Mud (a cut of up to 9 dB about 280 Hz) and Air (−6 to +9 dB
  over 8 kHz), the instrument's, on every patch, flat by default. **Patches and settings**: 1.0.12's format, both
  ways; every patch sounds different through the new voicing, and the whole is about 2 dB quieter.
- **1.0.12** (2026-12-03): **MIDI clock in.** MANIFOLD follows a MIDI clock from the TRS jack, USB or Bluetooth:
  Start, Stop and Continue run it, the tempo comes from the clock, and the bar stays locked to the clock's count
  within a few milliseconds (Setup → General → Clock in; clock out never goes back to its source). **LFOs locked to
  the bar**: a synced LFO's rate is now a musical length, 16/1 to 1/16 with dotted and triplet values, each cycle on
  the downbeat. **The keys, rethought**: every key plays a note of its own (they could repeat the bottom or top
  octave); at 1–6 octaves the patch stays in its range while the keys keep 27 notes, so a deep patch can carry a
  melody; **Octaves 5 and 6** are back where the scale fits; OCT − / OCT + skip steps that change nothing and show what
  you get; MIDI notes outside the instrument's range are ignored. **New settings**: **Velocity** (Soft, Normal, Hard,
  Fixed) in place of Key octave; under Setup → Keys, **Drums: MIDI only** (silent here, still sent, the kick still
  ducks: drive a sampler), **Stopped: Moving** (the default: stopped, or with the sequence muted, the generators keep
  moving silently, so their modulation goes on under what you play) and **Key lock** (patches, scenes and rolls keep
  your scale and root). **Patches**: every earlier patch loads as it was; 1.0.11 opens 1.0.12's patches but misreads
  their Octaves and synced LFO rates.
- **1.0.11** (2026-12-02): **Four new styles: Dub, Afrobeat, Gamelan and Iqa**, each with its own sound, drum kit and
  over 150 trained patterns, and **every genre grown to 150 different patterns or more** (1,928 in all, from 678):
  the named breaks and drummers' signatures, the sub-styles each genre was missing. **Dub**: ska and rocksteady to one
  drop, rockers, steppers, nyabinghi, lovers rock, dancehall, UK steppers, dub techno and dubstep, the delay thrown
  long into the reverb. **Afrobeat**: West Africa's 12/8 bells (agbekor, adowa, djembe), highlife, Tony Allen's
  afrobeat, jùjú, soukous, mbalax, and kwaito, amapiano and gqom. **Gamelan**: the gong cycles of Java (lancaran,
  ketawang, ladrang, srepegan, sampak), Bali (gong kebyar, baleganjur, kecak) and Sunda (degung, jaipongan). **Iqa**:
  the rhythmic modes of the Arab world, Turkey, Persia and North Africa in their true meters (maqsum, baladi, saidi,
  sama'i, aksak and karşılama in 9/8, sama'i thaqil in 10/8, dawr hindi in 7/8, curcuna). **Odd meters**: a pattern
  can now be a cycle of its own length (5/8 to 7/4) that loops against the bar and comes round as itself, its accents
  steady each time; a roll keeps all four drums in one meter, and the knobs, routes and fills keep a line in its meter.
  **Eight new scales**: the maqam Rast, Bayati, Saba, Sikah and Huzam (their three-quarter tones as 11-limit ratios)
  and slendro, pelog and selisir. **Lighter on the CPU**: busy two-layer patches (Chords and Orbit on Indie, playing the
  keys) no longer run past 90 %: the delay's and the reverb's reads run on whichever core finishes its layer first,
  with no added latency and the sound bit for bit the same; the hot per-tick and per-hit code moved into fast RAM; and
  when the audio runs long, the governor now takes a voice from the layer actually running long and gives it back
  only when there is room; the Load page shows both layers' caps. **Fixed**: after a seed roll the Patterns page
  could show "Linear" until the next redraw. **Patches**: every earlier patch loads with its drum patterns, knob paths,
  routes and scale kept; a patch saved by 1.0.11 shows as Empty in 1.0.10 and earlier.
- **1.0.10** (2026-12-01): **Saved patches are kept again.** On the FM-1, 1.0.8 and 1.0.9 erased every patch they
  saved at the next power-on: the check that clears another firmware's leftovers from the patch slots did not know
  their patch formats. It now recognises every MANIFOLD patch, of any version, and a test runs it on each format.
  Patches already erased cannot be brought back; nothing else changes.
- **1.0.9** (2026-12-01): **A new voice, fused the way the ear hears.** Harmonics the ear would pick out one by one
  (the resolved ones, 800 Hz – 8 kHz) are turned down by up to 9 dB, note by note, so they colour the note instead of
  ringing out of it: high notes and chords no longer turn shrill, the low end comes forward, and nothing costs more to
  play. **Weight** (Voice → Voice, on Timbre): the treble down 1.5–9 dB an octave over 350 Hz and, toward the far end,
  the bass up to +9 dB: deep, heavy bass at one end, an even keyboard at the other. **The formant both ways**: Center
  and Band are now *Formant at* (2 octaves under the note … partial 12) and *Formant* (a cut of up to 18 dB … a lift of
  up to 9 dB): fatten or thin the bass, or colour the top. Tilt reaches brighter (k^−0.2). **Nine new envelopes**:
  Strike, Pluck, Piano, Organ, Brass, Bowed, Pad, Reverse and Stream strike, shapes over the same clock as Pulse and
  Swell that sound no more notes than the envelopes of their kind (no extra CPU); rolls keep each style's mix of
  characters and pick within each evenly. **Bow**: Pluck now goes both ways; left of the middle the upper partials come
  in slowly, stay while a note is held and leave as it falls. **Crisp rolls**: three in ten (Ambient and Cosmic about
  one in seven) give both layers a sharp Contour and a Pluck: quick attacks and short releases on the keys. **Wider
  scales**: past 4 octaves the scale's 32 notes sit in three registers, the keys' 9 bass, 9 middle and 9 top (and 5
  more for the motion); **OCT − / OCT +** now spread them apart (the top up to three octaves higher, the middle half
  as far, the root where it is) instead of shifting the keys (Setup → Key octave still does). **Six new scales**, the
  1-3-5-9 hexany's kin: Lydian hexad, Harmonic hexatonic, Hexany pentatonic, Hexany major 7, Dorian hexad and Wilson's
  Hexany 1-3-5-7. **No more knob clicks**: an oscillator that stops fades over a block and Phase glides, so Shape,
  Space, Timbre, Detune and Phase turn cleanly. **Lighter on the CPU**: Weight never adds oscillators (the floor is
  measured before its lift), and busy breakbeat and indie patches run lighter than in 1.0.8. **Patches**: every earlier
  patch loads with its scale, envelopes, Pluck, formant and Octaves kept, but plays through the new voice; a patch saved
  by 1.0.9 shows as Empty in 1.0.8 and earlier.
- **1.0.8** (2026-11-26): **Three new styles: Funk, Latin and Indie**, each with its own sound and over a hundred
  trained drum patterns. Funk covers six eras equally (James Brown, New Orleans second line, P-Funk, go-go,
  Minneapolis, modern funk and neo-soul); Latin seventeen styles equally (son montuno, salsa, mambo, cha-cha-chá,
  songo, rumba guaguancó, bembé in 6/8 with triplet swing, samba, bossa nova, baião, partido alto, samba-reggae,
  reggaeton, merengue, bachata, cumbia, tango and habanera); Indie seven (straight 8ths, motorik, dance-punk,
  post-punk, garage rock, dream pop and shoegaze, punk). **Every genre has its own sound**: House, Hip-hop, Breakbeat
  and Machine no longer share Groove's; each rolls its own voices, scales, motions, drive and room. **678 trained
  patterns** (from 102): House, Hip-hop and Breakbeat over a hundred each too, and a roll keeps its drum parts to one
  era or sub-style (76–95 % of parts). Wild borrows patterns from all six genres. **The bass stays in the middle**:
  each partial takes Width's stereo by its own frequency (centred under 110 Hz, as before above 330 Hz), so low notes
  and the drums on them no longer pan hard. **USB recording fixed**: under MANIFOLD's load its buffer ran dry several
  times a second (clicks and a gritty, distorted edge); it now holds a block more (5.8 ms later). The manual opens
  with a quick start and has USB audio corrected to 44.1 kHz. **Patches**: 1.0.5–1.0.7 patches load with exactly the
  drum patterns they had; a patch saved by 1.0.8 is new to 1.0.7 (shown as Empty there).
- **1.0.7** (2026-11-23): **Cleaner sound.** The oscillators are exact recursive sines (the magic circle) for the
  plain partials, the Detune copies, the undertones and the fundamental's Wave, each adding straight into the stereo
  with its own per-sample level line: the buzz and bit-reduced edge on low notes is gone (oscillator error 70–110 dB
  under the voices, from 46–59), with the drums' attacks as before. The delay's and the reverb's memories are 16-bit
  floats instead of 16-bit integers: their rounding falls with the tail instead of a hiss about 71 dB down that rang
  through every tail, and tails end in silence. **Lighter on the CPU**: a note's Tone weights and each oscillator's
  step kept until they move, the voice cap in one pass, the matrix's knob paths worked out in line, the output's
  safety check only when the block's energy calls for it. **Dry patches** now two rolls
  in five (from a quarter), in every style. The user guide opens with a **quick start** (rolls, the performance knobs,
  playing it as a synth, just and equal tuning) and documents **USB audio**. Patches move between 1.0.6 and 1.0.7 both
  ways.
- **1.0.6** (2026-11-19): **MIDI out** of what MANIFOLD plays, over USB and Bluetooth MIDI, only while something
  listens: the layers' notes (at most 24 new notes a second a layer), the keys, the drums (a General MIDI kit, or
  pitched), the knobs as CC 21–24 and the clock; **MPE** puts each note on its own channel at its exact just pitch.
  Latch and Panic leave no notes hanging. **Dry patches** (a quarter of the rolls): the fuzz, filter, delay and reverb
  start set to nothing and so are not run (turned up, they work as ever), and the Space knob becomes **Shape**: the
  drums' envelopes as a kit (the kick and tom bloom, the snare and hat stay tight), the layers' contour, the voices'
  pluck, width and spin, the duck and the compressor's attack, over a wide range with the drums' loudness held
  roughly steady (FX → Output → Space knob: Shape or Effects). The drums' levels ride Groove (±4 dB) and the layers'
  levels Motion (±3 dB, opposite) in every patch. **Drum notes, Follow … Fixed** (on Groove): from the drums riding
  the motion's notes to a kit at pitches after the 808's (kick 45–76 Hz, tom 90–185, snare 200–320, hat at the top),
  each with its own spectrum (body, crack, sizzle). The kit sits lower under the kick (snare −8 dB, tom −6, hat −13)
  and the hats are closed (20–60 ms). Any effect set to do nothing is not run, in every patch. Bluetooth audio: each
  of a device's audio inputs is asked for SBC in turn (one offering AAC first was refused); a device holding an old
  pairing is answered "key missing" as the spec has it, and a re-pairing it stops part way is given up after 8 s,
  the crash report saying why. Patches from 1.0.5 load; 1.0.5 cannot read patches saved by 1.0.6.
- **1.0.5** (2026-11-18): drum **patterns** beside linear drumming: a library trained on about 100 house, techno,
  breakbeat, drum'n'bass and hip-hop patterns, played without a grid (swing bends them, Density thins them, fills,
  ghosts, rotation, polymetric loop lengths, mutes), rolled by a decision tree over the corpus. New styles **House**
  (replacing Drum circle) and **Hip-hop** (replacing Tongue drum); **Breakbeat** rebuilt (mostly 124–140 BPM, a third
  drum'n'bass). Wider tempos in every style; Ambient, Cosmic and Wild down to sparse, slow, evolving; a deeper,
  richer matrix in every roll (no self-feedback routes); Machine modulates its own rhythm. **Keys pull the points**
  (Layer 1 → Keys): off, a key plays just its note. The keys play both layers by default. **Harder drums**: a hit's
  Bright and Snap act at full strength however loud the note is (no longer by the hit's share of it), Snap past Wave's
  top with a length Settle sets, and rolls give the kick's duck more depth. A drum's **Bright** tilts by the octave at the
  note's energy (brighter, not louder). Each layer's new **Colour** page: **Odd / even** (hollow ↔ even-rich) and
  **Pluck** (the upper partials fade first after a note rises); at their defaults the sound is as before. Each drum
  can pluck the note it hits and push its Odd / even; all of it rolled per style and on the Timbre and Groove knobs. **Undertones**: each note has
  harmonics 1–13 and its undertones an octave, two and three below (in tune), by the new **Depth**; nothing low is
  cut (nothing under 20 Hz is played). **Clarity** limits how many partials each octave holds across the notes, the
  low ones fewest, so the bass is deep and the chords stay clear (and it saves CPU). A drum's **Bright** goes both ways: Dark
  tilts its hit toward the undertones (a kick's or tom's fall, without a pitch sweep), Bright toward the top, at half
  the old range, the fundamental never more than 6 dB down; on the Timbre knob. Wave's harmonics now sit under Tone. **The reverb** no
  longer folds its top back into the tail (a 9 kHz input low-pass), its Damp really darkens the tail (now on the Space
  knob, rolled darker), and its tails decay as set (their 16-bit lines were truncated, which cut them short). **Reverb Size** moves without clicks (turned or modulated). Each layer's **Balance** (Layer → Notes): the motions
  visit some notes more than others, and a table trained per motion divides that out (Balanced: every note of the
  range about equally), or leans it toward the bass (Dark) or the middle (Bright); rolled per style, on the Timbre knob.
  The bass voicing rule is retired. Rolls span **4–6 octaves** (six most often, where the scale's notes allow). Older patches load with the
  patterns off; 1.0.4 cannot read patches saved by 1.0.5.
- **1.0.4** (2026-11-13): 64 patch slots in four banks (A–D) of 16. A tap on SAVE shows the Patches page (the
  banks, the active bank's slots); SAVE + key and HOME + key use the active bank; the settings are kept with
  SAVE + OCT+ or K4 on that page, no longer with a SAVE tap. 1.0's 16 slots become bank A. After 1.0.4, do not go
  back to an earlier version (it would miss some patches and the Bluetooth speakers).
- **1.0.3** (2026-11-12): FM-1s with the newer UC25HQ80 flash (JEDEC `B36014`, units sold since autumn 2026) are
  recognised alongside the Puya P25Q80 (`856014`). Before, those units kept nothing between power-ons (patches,
  settings, Bluetooth devices). Nothing else changed.
- **1.0.2** (2026-11-12): Bluetooth audio to speakers that set up the stream themselves after pairing (1.0 refused
  them); the set-up's steps on the crash report's log; the SBC encoder set up from each connection's agreement.
  The sound engine is unchanged.
- **1.0** (2026-11-10): first release.

## Building

MANIFOLD is an app on [fm1-base](https://github.com/charlesvestal/fm1-base). It needs a few changes to fm1-base
(a larger RAM code window, and the battery read in the key scan's pot slot); they are in [`patches/`](patches/).

```
git clone --recursive https://github.com/charlesvestal/fm1-base
cd fm1-base
git checkout 2d8ed74 && (cd bsp && git checkout 773b0b9)
git apply ../Manifold/patches/fm1-base.patch
(cd bsp && git apply ../../Manifold/patches/felucca-bsp.patch)

python3 tools/build.py ../Manifold --host              # the host simulator (any Linux or macOS)
../Manifold/build/host/manifold_host ../Manifold/tests/basic.txt ../Manifold/build/host

tools/get_toolchain.sh                                     # JieLi's clang for the FM-1
export JIELI_TOOLCHAIN=~/.jieli/toolchain AC79_SDK=/path/to/fw-AC79_AIoT_SDK
python3 tools/build.py ../Manifold --release 1.0.13    # -> build/manifold-1.0.13.fwsc
```

The device build needs three files from JieLi's AC79 SDK V1.2.1 (`cpu/wl82/tools/uboot.boot`, `cfg_tool.bin`,
`cfg/eq_cfg_hw.bin`; Apache-2.0), checked by SHA-256. `tests/basic.txt` runs 311 checks in the simulator and
`tests/midi.txt` MIDI out's (`tools/midi_check.py` checks its log: every note-on its note-off, the rate cap);
`tests/screens.txt` and `tests/guide.txt` make the screenshots. `tools/site.py` builds the website (the front page in
`site/`, the manual, fm1-base's web installer and the firmware).

## Layout

```
app.c, app.h, fm1.toml    the app: pages, performance keys, scenes, patches, MIDI, Bluetooth audio
midi_out.h                MIDI out: the layers' notes, keys, drums, knobs, clock; Standard and MPE
dsp/gen.c                 the thirteen motions, the seventeen envelopes, routes, keys, the drive
dsp/rhythm.c              the stream, events, drum choice, the Lock engine
dsp/drums.c               drum triggers, envelopes and character, on the synth's voices
dsp/voice.c               the oscillator banks, their spectral function, the Partials maps, Percussion
dsp/engine.c, scales.c    the surfaces, the Tonnetz layout, tuning, the scale library
dsp/mod.c                 LFOs, the matrix, the knobs' paths
dsp/fx.c                  effects; dsp/params.c parameters, rolls, styles; dsp/synth.c the top level
docs/MANUAL.md            the user guide;  site/  the website's front page
firmware/                 the release and the licence texts that ship with it
emu/                      the firmware compiled for the browser (tools/emcc-zig: no Emscripten needed)
```

## Licence

MANIFOLD is [MPL-2.0](LICENSE). It is built on fm1-base by Charles Vestal (MPL-2.0), which carries code by Leo
Kuroshita (Felucca), Chris Farrell and others (see fm1-base's LICENSING.md). The firmware uses fm1-base's own Bluetooth
stack, which includes Apache-2.0 and BSD-2-Clause code: their texts are in [`firmware/`](firmware/). The screen font is
Barlow Semi Condensed (SIL OFL 1.1). M-VAVE and FM-1 are trademarks of their owners; this project is not affiliated
with M-VAVE.
