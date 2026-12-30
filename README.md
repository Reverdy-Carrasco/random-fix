# random fix

An [open-field](https://github.com/LaP0573/open-field) pack for the OP-1 Field (OS 1.7.3). It makes random (SHIFT + DROP) do its whole job:

- **dbox drums:** all 24 sounds change. Stock changes none of them.
- **Effects of packs:** random also draws among the effects of your installed packs, on synth and drum sounds.
- **No repeats:** two randoms in a row no longer give the same engine values.

| dbox before | dbox after | An effect of a pack, drawn by a random |
|---|---|---|
| ![A dbox sound before](docs/images/stock.png) | ![The same kit after a random](docs/images/randomized.png) | ![The page of veffeq with random settings](docs/images/pack-effect.png) |

*Captured in the op1emu emulator. The third picture shows the page of the pack veffeq.*

## Use

Hold SHIFT and press DROP on a synth or drum sound. There is no option, no menu, no page.

- Each effect has the same chance, the unit's own or a pack's. Its four knobs are set at random.
- As in stock, the new effect is sometimes switched off.
- fx train lies over a sound's effect. Random never draws it, and a sound that wears it keeps it.
- SHIFT + SYNTH or SHIFT + DRUM brings the saved preset back, as in stock.

## Install

The pack needs open-field's base pack (`base.pack`).

1. Copy [`out/random-fix.pack`](out/random-fix.pack) into `packs/`, in disk mode. Remove any older copy of random fix.
2. Restart the unit.

If the unit does not start, hold `Help` at boot to disable all packs, then delete the file.

## State

**Version 2, 29 December 2026. Validated on an OP-1 Field.** In the [op1emu](https://github.com/atticusmas/op1emu) emulator, with base 88:

- on dbox, stock changes 0 of the 24 sounds, the pack changes all 24;
- seven effects of packs drawn on synth and drum sounds, with their pages, and kept over a restart;
- over 45 randoms, stock repeated a synth sound's engine values 3 times in a row, the pack never;
- 41 randoms in quick succession, also at the unit's own timing (`--timing unit`).

## How it works

### The dbox sounds

The random job writes eight new engine values into the sound's `knobs`. A dbox kit keeps its sounds elsewhere, in `dbox_data`: 24 keys of eight values each. The pack fills `dbox_data` with the firmware's own random engine values, within the firmware's own limits for dbox.

### The repeats

The job seeds the random generator from a table whose seeds follow one another in the generator's own sequence. Two jobs in a row can so reach the same numbers. The pack mixes the seed's number into the generator.

### The effects

When the job hands its sound over, the pack draws among the unit's effects and the packs'. Once the sound is applied, it picks the drawn effect with the function the unit's own list uses, so the base starts it, shows its page and saves it.

### Places

The pack changes five calls of the firmware:

| Address | Role |
|---|---|
| `0x8d4e9a20` | In the random job (`0x8d4e9724`): the lookup of `lfo_active`, made once a run |
| `0x8d4e9d0a`, `0x8d4e9d14` | End of the random job: the drum or synth slot flagged for its apply |
| `0x8c0b2002`, `0x8c0b20a6` | On the key thread: the end of a drum or synth sound's apply |

## Build

In an open-field checkout with the open-xy toolchain, copy `examples/random-fix/` into its `examples/`, then:

```bash
python3 -I tools/table_build.py --all \
    --profile examples/random-fix/profile.json
python3 -I tools/pack_build.py card \
    --recipe examples/random-fix/recipe.json \
    --out examples/random-fix/random_fix_card.s
python3 -I tools/pack_build.py build3 \
    --recipe examples/random-fix/recipe.json \
    --profile profiles/op1f-1.7.3.json \
    --out out/random-fix.pack
```

Built with open-field commit `f30430a` and open-xy commit `f10f6bd`.

No firmware binary is in this repository.

## License

MIT, see [LICENSE](LICENSE). By Reverdy-Carrasco, on top of [open-field](https://github.com/LaP0573/open-field).
