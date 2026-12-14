# sf2go

A synth engine pack for the OP-1 field (Open Field, level 9, OS 1.7.3) that plays SF2 files. It reads any `.sf2` in its folder, `sf2go`, and plays its presets. A file up to 16 MiB is read whole into one block, 256 KiB a frame from base 68 (in one frame before). A larger one (base 68 or newer) brings its pdta into the block, then only the samples of the presets the eight slots pick, into the rest of the block and a second 16 MiB block when the unit can give it, this slot's first, read again when a slot settles on a preset that is not in for 300 ms; what doesn't fit stays silent, and the page says so. Stereo, up to two zones a note (a stereo pair or a layer). Needs base 41 or later for its memory.

| Knob | Name | Shift | Name |
| --- | --- | --- | --- |
| blue | sound | blue | disk |
| ochre | bank | ochre | release |
| grey | tone | grey | bits |
| red | gain | red | copy |

Sound steps through the presets the file has in the bank, and bank steps through the banks the file has, with the kits (bank 128) last. Gain trims the sound by up to 12 dB either way. Tone is a one-pole lowpass, release scales the file's own release from about 8 times shorter to 8 times longer, bits holds and truncates samples down from 32 kHz, and copy mixes in a second reading of the sample a few cents sharp, which doubles the render cost. Disk picks a file, loaded when shift is let go, and kept with the sound. The page and the audio follow the values as set, so an LFO or MIDI never changes the instrument under a note.

The engine reads each zone's key and velocity range, sample, loop, root key and tuning, attenuation, pan and volume envelope, with preset generators added to instrument ones. Modulators, filters, effects sends and the modulation envelope are left out. The key comes from the note's pitch, so with glide a note picks its zone from where the glide starts.

Sounds: `default` and `kits`, both with glide off.

## Files

- `sf2go_font.h`: the SF2 parser, run on the frame thread after a file is read: a compact zone table, all fixed point.
- `sf2go_dsp.h`: the voice render, interpolation, loops, envelope, tone, bits and copy. No floats, no division.
- `sf2go_tables.h`: note edges, cents and attenuation tables, written by `make_tables.py`.
- `sf2go.cpp`: render glue, file list and loading, knobs and the painted T1 page.
- `fonts/PocketSongsGM.sf2`: the default file, CC0 by Vini (see `fonts/README.md`), put in the folder by the install page.
- `recipe.json`, `default.json` and `kits.json`.
- `test/`: `sf2go_test.cpp` parses and plays any SF2 file under sanitizers (pitch check, a demo WAV, 300 damaged copies); `shot.sh` paints the page on the host into `page.png` and the site's art.

## Host checks

```sh
clang++ -std=c++17 -O1 -g -fsanitize=undefined,address -fno-sanitize-recover=all test/sf2go_test.cpp -o test/sf2go_test
test/sf2go_test fonts/PocketSongsGM.sf2
```

## Credits

PocketSongsGM by Vini (CC0 1.0). Page colours from Catppuccin Mocha (MIT).
