# open-field-packs

Free synths and effects for the OP-1 field, built on [Open Field](https://github.com/LaP0573/open-field) (OS 1.7.3). Each pack's manual and download is on **[the packs site](https://op1.shibe.moe/)**.

My goal is to create stock-adjacent expansion packs that feel like they could have shipped with the stock firmware, and explore creative sounds and effects for the OP-1 field.

## Synths

| Pack | Version | Page | Description |
| --- | --- | --- | --- |
| [hypersaw](packs/hypersaw/README.md) | v3 | <img src="packs/hypersaw/page.png" width="240" alt="The hypersaw T1 page: a lumberjack sawing a log with a chainsaw"> | *Seven blades. This ain't your regular chainsaw.*<br>Supersaw synth with sub, noise, a filter and 12 presets.<br>[Download](https://github.com/shiibe/open-field-packs/raw/main/site/public/packs/hypersaw.pack) |
| [sf2go](packs/sf2go/README.md) | v2 | <img src="packs/sf2go/page.png" width="240" alt="The sf2go T1 page: a little 90s desktop with overlapping windows and a purple gorilla"> | *Please insert disk.*<br>Synth that plays the sound banks behind 90s games and sound cards.<br>[Download](https://github.com/shiibe/open-field-packs/raw/main/site/public/packs/sf2go.pack) and its [PocketSongsGM.sf2](https://github.com/shiibe/open-field-packs/raw/main/packs/sf2go/fonts/PocketSongsGM.sf2) for `user/pf/sf2go` |
| [soda](packs/soda/README.md) | v3 | <img src="packs/soda/page.png" width="240" alt="The soda T1 page: a vending machine in an alley at night with a lucky cat on top"> | *Every can is ¥300. The maneki-neko is not for sale.*<br>Synth that goes from chiptune square to glass bell.<br>[Download](https://github.com/shiibe/open-field-packs/raw/main/site/public/packs/soda.pack) |
| [sunken](packs/sunken/README.md) | v1 | <img src="packs/sunken/page.png" width="240" alt="The sunken T1 page: a grand piano in the ballroom of a sunken liner, with angelfish dancing under the chandelier"> | *The band went down with the ship. The piano kept playing.*<br>Lofi piano from the bottom of the sea.<br>[Download](https://github.com/shiibe/open-field-packs/raw/main/site/public/packs/sunken.pack) and its [sunken.bin](https://github.com/shiibe/open-field-packs/raw/main/packs/sunken/sunken.bin) for `user/pf/sunken` |

## Effects

| Pack | Version | Page | Description |
| --- | --- | --- | --- |
| [flamingo](packs/flamingo/README.md) | v4 | <img src="packs/flamingo/page.png" width="240" alt="The flamingo T3 page: a flamingo on one leg in a pond, its neck waving"> | *Pink, poised and a little out of phase.*<br>Flanger that struts, dunks and sings.<br>[Download](https://github.com/shiibe/open-field-packs/raw/main/site/public/packs/flamingo.pack) |
| [footage](packs/footage/README.md) | v4 | <img src="packs/footage/page.png" width="240" alt="The footage T3 page: bigfoot walking below the mountains on a camcorder tape"> | *October 20th 1987, 3:04 a.m. Nobody knows who filmed it.*<br>Chorus that sounds like a worn VHS tape.<br>[Download](https://github.com/shiibe/open-field-packs/raw/main/site/public/packs/footage.pack) |
| [laundromat](packs/laundromat/README.md) | v4 | <img src="packs/laundromat/page.png" width="240" alt="The laundromat T3 page: eight washers in a row with sleepy faces"> | *Wash, rinse, repeat. And repeat. And repeat.*<br>Delay that washes out into reverb.<br>[Download](https://github.com/shiibe/open-field-packs/raw/main/site/public/packs/laundromat.pack) |
| [pump](packs/pump/README.md) | v3 | <img src="packs/pump/page.png" width="240" alt="The pump T3 page: a sump pump in its pit"> | *The basement floods on every kick. Good thing there's a pump.*<br>Tempo-synced volume pump.<br>[Download](https://github.com/shiibe/open-field-packs/raw/main/site/public/packs/pump.pack) |
| [smash](packs/smash/README.md) | v4 | <img src="packs/smash/page.png" width="240" alt="The smash T3 page: a burger on a diner's flat-top under the cook's spatula, with four stove dials below"> | *One burger, smashed flat and stacked high. Order up!*<br>Three-band compressor that squashes and lifts.<br>[Download](https://github.com/shiibe/open-field-packs/raw/main/site/public/packs/smash.pack) |

## Sequencers

| Pack | Version | Page | Description |
| --- | --- | --- | --- |
| [roll](packs/roll/README.md) | v7 | <img src="packs/roll/page.png" width="240" alt="The roll sequencer page: a piano roll grid of pastel notes with the cursor and the knobs' values"> | *Knead a melody? Roll one out.*<br>Piano roll sequencer.<br>[Download](https://github.com/amos-joseph/open-field-packs/raw/main/site/public/packs/roll.pack) |

## Install

1. Check the catalog on the [Open Field install page](https://lap0573.github.io/open-field/) first. If the pack is listed there, install it from there and you're done.
2. Otherwise, download the pack from its link above.
3. Open the [Open Field install page](https://lap0573.github.io/open-field/) and plug your OP-1 field in with USB. Click **connect**.
4. Click **+**, pick the file you downloaded and send it.
5. Press **T1** on your OP-1 field to say yes.

Using custom firmware is not supported by TE. Use at your own risk.

## Building from source

### Layout

- `packs/<name>/`: one pack each: its recipe, sources, presets and host tests.
- `open-field/`: a local clone of Open Field with its Blackfin toolchain (not committed). The build uses its tools and headers.
- `build.sh`: builds packs into `out/`.
- `site/`: the download page, in Astro and Tailwind. Each pack's card and manual is a file in `site/src/content/packs/`; the version and size come from the pack's recipe and built file. `site/make_art.py` draws the page art and tiles. A push to `main` builds it and deploys it to GitHub Pages (`.github/workflows/site.yml`).
- `site/public/`: the site's static files: page art, tiles, the font and the built packs. `build.sh` copies each built pack into `site/public/packs/`.

Generated files (`*_card.s`, `*_pictures.s`, `*.svg.make`) are not committed; `build.sh` writes them on every build.

To work on the site (needs [Bun](https://bun.sh)):

```bash
cd site && bun install && bun dev
```

### Setup

Clone Open Field into this folder and fetch the toolchain (see `open-field/docs/build.md`):

```bash
git clone https://github.com/LaP0573/open-field open-field
```

```bash
git clone https://github.com/etcetc000/open-xy open-field/open-xy && git -C open-field/open-xy checkout f10f6bd
```

```bash
python3 open-field/open-xy/sdk.py toolchain fetch
```

### Build

```bash
./build.sh
```

```bash
./build.sh hypersaw
```

Packs land in `out/`. Send one to the unit from the Open Field install page: boot normally, connect USB, click **connect**, then **+** and pick the `.pack`, send, and press **T1** on the unit to confirm. On Windows or Linux you can instead copy it into `packs/` in disk mode and reboot; on macOS Finder doesn't mount the drive.

### Testing

A passing build is not a test on the unit. For each change, say what was built, what ran on host checks, and what was tried on an OP-1 field. Unit logs are in `logs/` in disk mode (base 34 and later) or via the install page's **save logs**; keep them outside this repository.

If a pack stops the unit from starting, hold **help** while powering on and remove the pack in disk mode (on macOS that needs an MTP app or another computer).

### Listing a pack on the Open Field install page

The install page lists packs from Open Field's catalog and installs them over USB with a confirmation on T1 (`open-field/docs/catalog.md`). For each release:

1. Test the build on a unit, then `./build.sh <name>`, and commit and push `site/public/packs/<name>.pack` and `thumbs/<name>.png` (a transparent 5:4 PNG under 100 KB).
2. Add the pack's categories and catalog description to `FACTS` in `catalog/make_entry.py`, then write the entry from the pushed commit:

```bash
python3 -I catalog/make_entry.py <name>
```

3. Check it with Open Field's own tool (copy it in, check, take it out again):

```bash
cp catalog/<name>.json open-field/catalog/packs/ && (cd open-field && python3 -I tools/catalog_check.py --files ../site/public/packs); rm open-field/catalog/packs/<name>.json
```

4. Open a pull request to LaP0573/open-field that adds only `catalog/packs/<name>.json`, saying what it does, what was tested on a unit and where the source is. A new version is a pull request that updates `commit`, `sha256`, `bytes` and `version`.


## License

MIT, see [LICENSE](LICENSE). The site's font, Allo, is under its own license in `site/public/fonts/OFL.txt`.
