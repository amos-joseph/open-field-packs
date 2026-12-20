# roll

A piano roll sequencer pack for the OP-1 field (Open Field, level 7, OS 1.7.3). It shows up in the sequencer list of the synth and the drum. It plays its pattern while the tape (or a MIDI clock) runs. Each pattern is a .mid file in roll's folder, and the tape keeps the file's name for each instrument.

T3 and T4 step round five pages: loop, roll, shape, auto and files (T3 from the roll goes to loop, T4 to shape). A row along the top names them, the current one grey. Holding help shows the page's controls over it. T1, T2, REC, PLAY and STOP work on every page; lift, drop, scissors and stepping notes in work on the roll page and say "on the roll page" elsewhere. Each highlight is coloured like the knob that moves it. Knobs over a long range (the cursor, length, velocity, scrolling, bars, the lanes' place, the file list) move one a detent turned slowly and up to four cranked; the others one a detent.

## Roll

A grid two bars wide (zoom 1, 2, 4 or 8) and two octaves tall (from a C), with a cursor:

| Knob | Name | Turn | Click | With shift | Shift click |
| --- | --- | --- | --- | --- | --- |
| blue | time | the cursor in time, a grid step at a time | adds a note at the cursor, or removes the one there | scrolls a bar at a time | the cursor to the playhead (stopped: to the top) |
| ochre | pitch | the cursor up and down | the cursor to the next note | zoom: right in, left out | the cursor to the note before |
| grey | length | the next note added, onto the grid (hold T1: the chosen notes) | follow: the view pages along with the playhead | grid: 1/64 to 1/4 | |
| orange | velocity | the next note added (hold T1: the chosen notes) | what T1 chooses: one, box, bar, row, all | gate: the next note's, in twelfths (hold T1: the chosen notes') | |

Notes draw at their gate: the bright part is what sounds, its height the velocity. The length readout shows the gate when it isn't full ("3/16 50%"). Faint lines along the bottom of the grid show the auto lanes. A strip along the bottom shows 16 bars, moving with the view, with arrows when there's more either side.

T1 chooses what the orange click set, shown in orange in the top right: one note (the one under the cursor, or on empty space all let go), a box (T1 at one corner, then at the other: every note starting inside, the box drawn as the cursor moves), the cursor's bar, every note on the cursor's pitch, or every note. T1 on notes that are all chosen lets them go; shift + T1 lets everything go. Hold T1 and turn blue to move the chosen notes in time, ochre in pitch (with shift an octave at a time), grey to change their length, orange their velocity and shift + orange their gate. Let go of T1 to put them down; they stay chosen. A grab is one undo step.

A key alone only plays. Shift + a key drops that note at the cursor and moves the cursor on by the note's length; keys played together (within 60 ms) make a chord. Notes from a MIDI keyboard do the same.

While the tape runs, REC turns recording on and off. Keys land at the playhead on the grid, as long as they were held, and keep how far from the step they were played. With the tape stopped, REC counts in a bar and records round the loop on the unit's own clock, with a click (shift + REC: on or off). PLAY plays the loop on roll's own clock, and STOP stops it; while the tape runs, both are the tape's. A take is one undo step.

| Key | Press | With shift |
| --- | --- | --- |
| Lift | lifts the chosen notes out, or with none chosen the cursor's bar | lifts the whole pattern |
| Drop | drops chosen notes with the first at the cursor, or a bar over the cursor's bar | |
| Scissors | splits the note under the cursor at the cursor | joins it with the next note on its pitch |
| Left, right | the keyboard's octave, as usual | the cursor a bar back or on |
| T2 | undo (twelve steps for each instrument; a run of turns undoes in one go) | redo |

## Shape

Works on the chosen notes, in time order. Preset cards across the top, each with what it does to eight even notes (build: to one long note); below, the pieces a blue click makes, each a block as tall as its velocity and filled as far as its note sounds, with blue outlines for what the click gives.

| Knob | Turn | Click | Shift click |
| --- | --- | --- | --- |
| blue | the preset: stutter, choke, swell, fade, accent, gallop, staccato, build (shift: the split size, 1/64 to 1/4 or none) | splits the chosen notes at the split size (a whole note at 1/16 becomes 16), then puts it on; build plays each note's quarters as notes a quarter, an eighth, a sixteenth and a 32nd of it long, getting louder | |
| ochre | every chosen gate shorter or longer | | |
| grey | a gate ramp from the first chosen note to the last (shift: the curve of every ramp and preset, eased in, straight or eased out) | full gates | |
| orange | a velocity ramp | every chosen note takes the first one's velocity | each nudged a little apart |

With nothing chosen it says "choose notes first". Each change is one undo step.

## Auto

Two lanes, gate and velocity, one point every 1/16 across the loop, each from 0 to 12 twelfths or none. They scale what plays (a gate of 50% halves how long every note there sounds) and leave the notes alone.

| Knob | Turn | Click | Shift |
| --- | --- | --- | --- |
| blue | along the loop | | draws the cursor's point as it goes |
| ochre | the lane | | |
| grey | the point | clears it | click: clears the lane |
| orange | the point, with a ramp to it from the last point | | |

## Loop

The notes where they sound, up to 8 bars across, so they move as quantize and swing change. The loop plays its bars from its first bar (bar 1 unless moved); the notes either side of it stay where they are and don't play, and REC, double, print and the lanes work on the loop. The view starts at the loop's first bar.

| Knob | Turn | Click |
| --- | --- | --- |
| blue | bars, 1 to 999 (shift: the loop's first bar; the knob reads `8 from 3`) | doubles the loop, notes and lanes |
| ochre | quantize, from 100% (on the grid) to 0% (as played) | snaps every note onto the grid |
| grey | swing, 50% to 75% | |
| orange | swing on 1/16 or 1/8 | prints one take: the next tape start plays the loop once, then rests |

## Files

Blue turns the tabs (open, new, copy, delete), ochre the list of `.mid` files in roll's folder (the open one marked), and an ochre click does it. The right side shows what the chosen file holds. Open makes the file this tape's pattern; new opens an empty `synth 01.mid` (or `drum`, the next free number); copy writes the chosen file under a new name and opens it; delete asks no or yes on ochre, and deleting the open file leaves the roll empty. Nothing is written or deleted while the disk mode is open.

The open file is written a second after the last edit, and before another opens. The tape keeps `"name.mid"` under `roll_synth` and `roll_drum`. A tape copied on the unit gets copies of its files under new names. A missing file: roll says so and starts empty. A file it can't read: the same, and edits go to a new file, the old one left alone. If a file can't be written, roll says "not saved" and keeps the edits. After the disk mode closes, roll reloads files a computer changed. A tape from roll 4 (its pattern in the tape) moves the pattern into a new file.

A file is type 0 at 96 PPQ. Roll's extras ride in a sequencer-specific meta event (`FF 7F`, manufacturer `7D`, then `roll`): quantize, swing and its grid, each note's gate, 1/64 start and played timing, and the lanes. Other apps ignore it and read the notes at their written lengths. A file another app changed (the notes no longer match the extras' hash) loads its notes onto the nearest 64th at a full gate. Every track and channel loads, up to 1,000 notes and 999 bars, from files up to 256 KB.

## Playing

The tape plays roll along with it, as the unit's own sequencers do. When the tape starts, the pattern starts where the tape is, counting bars from the tape's first frame (`op1f_tape_now`, base 71); on an older base it starts from its top. The player walks a list of the notes in time order, which the page publishes after each edit, so a 1,000-note pattern costs the clock no more than a short one. When the unit is busy and skips clock pulses, roll plays them a little late (up to a quarter of a beat) and keeps its place; a gap of more than 100 ms and more than an eighth ends what sounds.

Both patterns, the play lists, the undo history and the file buffer live in about 800 KB of working memory, asked for in the recipe; the page says it's waiting until the base has cleared it.

## Files

- `roll_core.h`: the portable part: notes, lanes, the play list and player, the undo history, the edits, the shapes, roll 4's tape text, and the .mid reader and writer.
- `roll.cpp`: the sequencer's glue (clock, keys, stop, the knobs' speed: `../knob.h`), the click (a sound stage on the unit's output), the files and the tape's names, and the pages, painted each frame.
- `recipe.json`. `roll_card.s` is generated by `build.sh`.
- `test/roll_test.cpp`: host checks of the core: timing, gates and lanes, undo, clips, edits, shapes, roll 4's text, and .mid round trips up to 1,000 notes.
- `test/page_test.cpp` runs the pages against a stand-in header in `test/shim`: the memory wait, the page ring, step entry, select mode, autosave and the tape's names, zoom and grid, the gate, shape, auto, loop and print, the files page, the disk mode, missing, unreadable and copied files, roll 4's patterns, a full pattern, recording, REC, PLAY and STOP, the click, the clock, MIDI keys, bar moves and the strip, and help on every page.
- `test/shot.sh`: draws `page.png` and `shots/` (each page, and help held) with the base's font, for the manual.

## Host checks (any 64-bit machine)

```bash
cd test && clang++ -std=c++17 -O1 -fsanitize=undefined,address roll_test.cpp -o roll_test && ./roll_test
clang++ -std=c++17 -O1 -fsanitize=undefined,address -Ishim page_test.cpp -o page_test && ./page_test
```

## Build the pack

From the repository root (see its README for setup):

```bash
./build.sh roll
```
