# MANIFOLD 1.0.14 with screen mirroring (custom build)

This branch is MANIFOLD 1.0.14 with **screen mirroring** added: the FM-1's screen and panel shown live on a computer,
and the panel playable from there. It was made on request and is not part of the regular releases (those stay on
`main`). Everything else is exactly 1.0.14: the same sound, the same patches and settings, the same manual. (1.0.14
added the Percussion motion, the Drum Kit style, Partials and phrases: see the README's release notes.)

## What is here

| File | What it is |
|---|---|
| [`firmware/manifold-1.0.14-mirror.fwsc`](firmware/manifold-1.0.14-mirror.fwsc) | the firmware (sha256 in [`firmware/SHA256SUMS`](firmware/SHA256SUMS)) |
| [`mirror/index.html`](mirror/index.html) | the viewer: a single page for Chrome or Edge, nothing to install |
| [`docs/MANUAL.md`](docs/MANUAL.md) | the user guide (1.0.14's) |

## Install

With [fm1-base](https://github.com/charlesvestal/fm1-base) checked out, the FM-1 on USB and switched on:

```
python3 tools/fm1_install.py manifold-1.0.14-mirror.fwsc
```

From the regular 1.0.14, the 1.0.13 mirror build or any earlier MANIFOLD, patches and settings are kept (earlier
patches load as they sounded; 1.0.13 and earlier show 1.0.14's patches as Empty). To go back, install the regular
1.0.14 from the [MANIFOLD site](https://stets43.github.io/Manifold/) the usual way. The build reports itself as 1.0.14,
so keep the file's name to tell the two apart. (The earlier mirror builds are in this branch's history: 1.0.13 at
commit b383d29, 1.0.12 at 7f3a6a7.)

## Use the mirror

1. Connect the FM-1 to the computer with a USB data cable.
2. Download [`mirror/index.html`](mirror/index.html) and open it in **Chrome or Edge** (the page uses Web MIDI).
   If the browser will not offer MIDI to a file opened from disk, serve the folder locally instead, for example
   `python3 -m http.server` in it and open `http://localhost:8000`.
3. Press **Connect** and pick the FM-1. The screen appears and follows the FM-1 live.
4. **Control** lets you play the panel from the page: click buttons and keys (they stay held while the mouse button
   is), scroll over a knob to turn it.
5. **Size and look**: ×2, ×3, ×4, **Fit** (as large as the window allows) and **Full screen** (Esc to leave).
   **Look: Smooth** (the default) redraws the screen at your display's full resolution on the computer's graphics card
   (Lanczos-3, which recovers the true edges of the anti-aliased text and lines); **Sharp** shows the FM-1's pixels
   exactly. The page shows each frame only once it has all of it, so the picture never tears. All of this happens on
   the computer: the FM-1 sends the same as before. On a computer that draws in software, Smooth switches itself to a
   lighter blend. **Save PNG** saves the picture at the size it is drawn.

Close the page (or other apps using the FM-1's MIDI port) before using the web installer or another MIDI editor.

**Notes**

- The mirror runs over the FM-1's USB connection to the computer. With it connected there, bring **MIDI clock in**
  through the **TRS jack** (or Bluetooth): Setup → General → Clock in follows whichever clock arrives first.
- MIDI over USB (notes, the knobs, clock out) keeps working alongside the mirror; the mirror's frames always go last,
  so they never delay the music.
- On a slow or busy link the page may skip frames; it catches up with the whole picture on its own.
- The mirror's work happens only while a viewer is connected. If the screen or keys ever feel sluggish with the page
  open, close it and tell us.

## Also in this build

**The patch you are playing blinks.** While you hold SAVE or HOME, or have the Patches page open, the key of the patch
you last loaded or saved blinks (the other stored slots stay lit), so you can see where SAVE would put it back. After a
roll nothing blinks: that sound is not stored anywhere yet. It shows only when that patch's bank is the one shown.

## What changed from 1.0.14 (for developers)

The mirror needs about 5.5 KB of main RAM and 9.8 KB of the pool, more than the regular build has free. To make room without
changing anything you can hear or see:

- **Undo** swaps the patch with the one before the roll in place, without a third copy (3.7 KB).
- **Patches from the withdrawn 1.0.5 test build (MNPB)** are converted in place, 32 bytes in, each field moved down
  front to back (every field's new place is at or before its old one: checked at compile time) (3.7 KB).
- **Buffers moved from main RAM into the pool** (the same memory, zeroed at boot the same way): the mix buffers, the
  scene buffer, the command queue, MIDI out's voice tables (5.4 KB). (Through 1.0.13 a reverb buffer too; 1.0.14 freed
  enough main RAM that it is back there, as on `main`, which gives the pool its margin.)
- **A full redraw** (`APP_REDRAW`, asked for by the mirror after a dropped frame) also paints the 4-pixel strip under
  the header, so the viewer always gets every row back.
- `fm1.toml`: `mirror = true`. Build with fm1-base's lower pool margin, which it provides for builds like this:

```
FM1B_POOL_SPARE=1024 python3 tools/build.py ../Manifold --release 1.0.14
```

Result (1.0.14): main RAM 70,480 of 71,168 bytes, the pool 343,016 of 344,064. Checked on the host: the audio
bit-identical to the regular 1.0.14 (64 patches over all 16 styles; for 1.0.13, 60; for 1.0.12, 75) and MIDI clock following identical; undo and redo give back exactly the right
patches; the in-place MNPB reader byte-identical to 1.0.12's on a saved patch and 16 random ones; a redraw repaints
every pixel on all 15 pages (`tests/mirror.txt`); and the mirror's recorded stream, decoded by fm1-base's own
decoder, equals the device's screen pixel for pixel (and on a link 16 times slower, after it catches up).
