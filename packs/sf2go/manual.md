# sf2go

Drop any .sf2 into its folder, pick it from the Disks window and play its instruments bank by bank. It comes with PocketSongsGM by Vini, a free General MIDI set with 128 instruments and a drum kit that sounds like a SNES or a cheap keyboard. Bits crunches it down like an old sampler, and copy doubles each note a little out of tune.

![The sf2go page on the unit](page.png)

## Where to find it

`T1`

It's a synth engine: pick a synth, press **T1** and choose **sf2go**.

## Knobs

- `blue` **sound**: the instrument. Runs through every sound in the bank.
- `ochre` **bank**: picks a bank from the Banks window. Kits are last.
- `grey` **tone**: dull at the bottom, as bright as the file at the top.
- `orange` **gain**: turns the sound up or down, up to 12 dB, since SF2 files vary a lot in loudness.

## With shift

hold `shift`

- `blue` **disk**: picks an SF2 file from the folder. It loads when you let go of shift.
- `ochre` **release**: shortens or stretches the file's own release.
- `grey` **bits**: crunches it down, from an old 32 kHz sampler to 8-bit and lower.
- `orange` **copy**: adds a second copy a little out of tune, for a wider sound.

## Add your own SF2 files

1. Turn the unit off, then hold `COM` while you turn it on.
2. Press `3` for the dev menu, then `2` for drive mode, and connect it to your computer with USB.
3. Open the unit's drive. Windows shows it as a drive; on a Mac, use an MTP app like OpenMTP.
4. Copy your .sf2 files into user/pf/sf2go.
5. Disconnect and restart the unit.
6. On sf2go's page, hold `shift` and turn `blue` to pick the file. It loads when you let go of `shift`.

> Disks up to 16MB load whole. Bigger ones (base 68 or newer) load only the sounds your slots use: about 32MB of samples at once, or 16MB when other packs took the memory first.

## Good to know

- Turn portamento down on drum kits: with glide, a note can play the drum of the key before it.
