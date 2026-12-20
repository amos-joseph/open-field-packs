# roll

A piano roll for your synth or drum: move a cursor around a grid, step notes in with shift and the keys, and choose notes or whole bars to change, move and transpose them. Shape the chosen notes' gates and velocities, draw gate and velocity lanes across the loop, and record live with REC. Each pattern is a .mid file that saves itself, and each tape remembers its files.

![The roll page on the unit](page.png)

## Where to find it

It's a sequencer: on a synth or drum, open the sequencer list and pick **roll**. Play and stop on its page play roll on its own, so you can try a pattern without the tape. To record roll to tape, run the tape from the tape screen: roll plays along there.

## Pages

`T3` and `T4` step through roll's pages: loop, roll, shape, auto and files. The row along the top shows where you are. Hold `help` on any page for its controls.

![Help held on the roll page: each knob's controls over it, the keys along the top](shots/help.png)

## Roll page knobs

- `blue` **time**: moves the cursor left and right. Click: adds a note, or removes the one there.
- `ochre` **pitch**: moves the cursor up and down. Click: jumps to the next note.
- `grey` **length**: how long the next note is. Hold T1 for the chosen notes. Click: makes the view follow the playhead.
- `orange` **velocity**: how hard the next note plays. Hold T1 for the chosen notes. Click: what T1 chooses: one note, a box, the bar, the row or all.

## Roll page with shift

hold `shift`

- `blue` **scroll**: moves the view left and right. Click: jumps to the playhead.
- `ochre` **zoom**: right zooms in, left out, from 1 to 8 bars. Click: jumps to the note before.
- `grey` **grid**: how far the cursor steps, from 1/64 to 1/4.
- `orange` **gate**: how much of the next note sounds, in twelfths. Hold T1 for the chosen notes.

## Shape page

![The shape page: preset cards, and the chosen notes split into the pieces a blue click makes](shots/shape.png)

Works on the notes chosen with `T1`.

- `blue` **shape**: picks a preset: stutter, choke, swell, fade, accent, gallop, staccato or build. Shift: the split size, 1/64 to 1/4 or none. Click: splits the chosen notes at the split size (a whole note at 1/16 becomes 16), then puts it on. Build makes its own notes, closer and closer together and getting louder, like a roll before a drop.
- `ochre` **gate**: makes every chosen gate shorter or longer.
- `grey` **gate ramp**: gates from short to long across the chosen notes, or long to short. Shift: the curve, eased in, straight or eased out. Click: full gates.
- `orange` **vel ramp**: velocities up or down across the chosen notes. Click: evens them out. With shift: varies them a little.

## Auto page

![The auto page: the notes small on top, the gate and velocity lanes under them](shots/auto.png)

Two lanes across the loop, gate and velocity, with a point every 1/16. They scale what plays and leave the notes as they are.

- `blue` **at**: moves along the loop. With shift: draws the point as it goes.
- `ochre` **lane**: gate or velocity.
- `grey` **point**: sets the point. Click: clears it. With shift: clears the lane.
- `orange` **ramp from**: sets the point and draws a ramp to it from the last one.

## Loop page

![The loop page: the notes where they sound, and the loop's bars, quantize and swing](shots/loop.png)

- `blue` **bars**: how long the loop is. Click: doubles it, notes and all. With shift: moves where the loop starts; the notes either side of it stay and don't play.
- `ochre` **quantize**: how close notes sit to the grid. Click: snaps every note onto it for good.
- `grey` **swing**: 50% to 75%.
- `orange` **swing on**: 1/16 or 1/8. Click: prints one take.

## Files page

![The files page: the tabs, the .mid files with the open one marked, and what the chosen file holds](shots/files.png)

- `blue`: open, new, copy or delete.
- `ochre`: picks the file. Click: does it.

## Keys

- `shift` + `keys`: on the roll page, steps the note in at the cursor. Keys played together make a chord.
- `play`: plays the loop on its own, from the top, when the tape is stopped. While the tape runs, it controls the tape as usual.
- `stop`: stops roll playing on its own. While the tape runs, it controls the tape as usual.
- `rec`: with the tape stopped, counts in a bar, then plays the loop and records the keys you play. While anything plays, turns recording on or off.
- `shift` + `rec`: turns the click on or off.
- `T1`: chooses what the orange click set: the note at the cursor, a box, the bar, the pitch's row or every note. Again lets them go. With shift, lets everything go. Hold it to grab them: time and pitch move them, length, velocity and gate change them.
- `T2`: undo. With shift, redo.
- `T3`: the page before.
- `T4`: the page after.
- `lift`: lifts the chosen notes out, or the bar. With shift, the whole pattern.
- `drop`: drops them at the cursor, as many times as you like. Lift and drop right back to copy.
- `split`: splits the note at the cursor. With shift, joins it to the next one.
- `shift` + `<`: moves the cursor a bar back.
- `shift` + `>`: moves the cursor a bar on.
- `help`: hold it for the page's controls.

> Lift, drop, split and stepping notes in work on the roll page. `T1`, `T2`, `rec`, `play` and `stop` work on every page.

## Add and remove notes

1. Turn `blue` and `ochre` to move the cursor to a step and a pitch.
2. Click `blue` to add a note there. Click it on a note to remove it.
3. Or hold `shift` and play a key: the note goes in at the cursor and the cursor steps on. Keys played together make a chord.

> `grey`, `orange` and `shift` + `orange` set the length, velocity and gate of the next note you add.

## Choose notes

1. Click `orange` until the top right shows what `T1` takes: `T1: one`, `box`, `bar`, `row` or `all`.
2. Put the cursor on a note (or in a bar, or on a pitch) and press `T1`. Chosen notes are outlined and the top right says how many.
3. Move and press `T1` again to add more.

> Press `T1` on notes that are all chosen to let them go. `shift` + `T1` lets everything go.

### Choose a box

1. Click `orange` until the top right shows `T1: box`.
2. Put the cursor on one corner and press `T1`.
3. Move the cursor to the other corner. The box follows it.
4. Press `T1` again. Every note starting inside the box is chosen.

## Move and change chosen notes

1. Hold `T1` down.
2. Turn `blue` to move them in time and `ochre` to move them in pitch. Hold `shift` too to move them an octave. The top right says grab.
3. Turn `grey` to change their length, `orange` their velocity, and `shift` + `orange` their gate.
4. Let go of `T1`. They stay chosen.

> The whole grab is one undo: press `T2` to put them back.

## Gate

1. Hold `shift` and turn `orange`. The length readout shows how much of the note sounds, like 3/16 50%.
2. Notes draw as long as they sound, inside their step.

> The gate is a share of the note, so it works the same on a 1/16 or a whole bar.

## Shape notes

1. Choose notes with `T1` on the roll page.
2. Press `T4` for the shape page. Each chosen note shows as a block: its height is the velocity, its fill the gate.
3. Turn `blue` to pick a shape. Outlines show what it will do. Shift + turn `blue` to set the split size (none keeps the notes whole), and shift + turn `grey` to ease the ramps in or out. Click `blue` to put it on.
4. Turn `ochre`, `grey` and `orange` to change every gate, ramp the gates or ramp the velocities.

> Each change is one undo. With no notes chosen, the page says so.

### Velocity

1. Choose notes with `T1`, then go to the shape page.
2. Click `orange` to give them all the first note's velocity.
3. Or hold `shift` and click `orange` to spread their velocities a little.

## Draw lanes

1. Go to the auto page.
2. Turn `ochre` to pick the gate or velocity lane.
3. Turn `blue` to move along the loop and `grey` to set a point.
4. Move on and turn `orange` to set a point with a ramp from the last one. Or hold `shift` and turn `blue` to draw the same point along.

> A lane at 50% halves the gate or velocity of whatever plays there. Click `grey` to clear a point, or `shift` + click to clear the lane.

## Copy and paste

1. Choose notes with `T1`, or let them all go to take the cursor's whole bar.
2. Press `lift`. They're cut out and the top right says lifted.
3. Move the cursor and press `drop`. Chosen notes land with the first one on the cursor's step, at their own pitches. A bar replaces the bar the cursor is in.

> To copy, press `drop` right after `lift` to put them back, then move and `drop` again. `shift` + `lift` takes the whole pattern.

### Split and join

1. Put the cursor inside a note and press `split` to cut it in two there.
2. Press `shift` + `split` to join a note to the next one.

## Loop length

1. Go to the loop page.
2. Turn `blue` to set how many bars the loop is.
3. Or click `blue` to double the loop, notes and all.

> On the roll page, the strip along the bottom shows 16 bars and moves with the view. Arrows at its ends mean there's more.

## Quantize and swing

1. Go to the loop page. The grid shows the notes where they sound.
2. Turn `ochre` for how close notes sit to the grid, `grey` for swing, and `orange` for swing on 1/16 or 1/8.
3. Click `ochre` to snap every note onto the grid for good.

## Play without the tape

1. With the tape stopped, press `play`. Roll plays the loop from the top on its own.
2. Press `stop` to stop it.

> While the tape runs, `play` and `stop` control the tape as usual, and roll plays along.

## Record

1. With the tape stopped, press `rec`. Roll counts in a bar, then loops and records what you play.
2. Play keys. Notes land at the playhead, onto the grid.
3. Press `rec` again to stop recording, or `stop` to stop playing too.

> While the tape runs, `rec` turns recording on or off. `shift` + `rec` turns the click on or off. Each take is one undo.

## Files

1. Go to the files page. The open file is marked.
2. Turn `blue` to pick a tab: open, new, copy or delete.
3. Turn `ochre` to pick a file. The right side shows what's in it.
4. Click `ochre` to do it. Open, new and copy take you to the roll page. Delete asks first: turn `ochre` to yes and click it.

> The open file saves itself a moment after each edit, and this tape opens it from then on. Copy makes a new file from the chosen one and opens it. The files are in the roll folder in disk mode, so you can copy .mid files to and from a computer.

## Record roll to tape

1. Go to the tape screen and record as usual. Roll plays along while the tape runs.
2. For exactly one pass: go to the loop page and click `orange`. The next time the tape starts, roll plays the loop once, then goes quiet.

## Undo

1. Press `T2` to undo. Press `shift` + `T2` to redo.

> Opening a file starts its undo afresh.

## Good to know

- When the tape starts, the loop starts where the tape is, counting bars from the tape's start.
- A pattern holds up to 1,000 notes. A .mid file with more loads its first 1,000.
- A tape remembers its files by name. If one is renamed or deleted on a computer, roll says it's missing and starts empty.
- A file roll can't read is left alone: roll says so and starts empty.
- A tape copied on the unit gets its own copies of the files.
- A tape moved to a computer or another unit needs its .mid files copied along.
- Edits made while disk mode is open are saved when it closes, so turning the unit off before then loses them. When disk mode closes, roll reloads its files in case a computer changed them.
- A tape made with roll 4 moves its patterns into new .mid files the first time it opens.
