# random fix

An [open-field](https://github.com/LaP0573/open-field) pack for the OP-1 Field (OS 1.7.3). A bug fix: SHIFT + DROP randomizes all 24 sounds of a dbox drum kit.

| Before | After SHIFT + DROP |
|---|---|
| ![A dbox sound before](docs/images/stock.png) | ![The same kit after a random](docs/images/randomized.png) |

*Captured in the op1emu emulator.*

## The bug

On a dbox kit, stock OS 1.7.3 randomizes the envelope, the effect and the LFO, but none of the 24 drum sounds.

The random job writes eight new engine values into the sound's `knobs`. A dbox kit keeps its sounds elsewhere, in `dbox_data`: 24 keys of eight values each. The new values are dropped.

## The fix

Every key gets its own eight random values, drawn with the firmware's own function, within the firmware's own limits for dbox.

- No option, no menu, no page.
- SHIFT + DRUM brings the saved preset back, as in stock.
- Sampled kits and synth sounds are left to the stock code.

## Install

1. Copy [`out/random-fix.pack`](out/random-fix.pack) into `packs/`, in disk mode.
2. Restart the unit.

If the unit does not start, hold `Help` at boot to disable all packs, then delete the file.

## State

**Version 1, 29 December 2026. Tried on an OP-1 Field.** In the [op1emu](https://github.com/atticusmas/op1emu) emulator:

- stock changes 0 of the 24 sounds, the pack changes all 24;
- the dbox page follows, and the new sounds are kept over a restart;
- it also runs next to base 88, and at the unit's own timing (`--timing unit`).

## How it works

The pack changes one place of the firmware, a call of eight bytes:

| Address | Role |
|---|---|
| `0x8d4e9a20` | In the random job (`0x8d4e9724`): the lookup of `lfo_active`, made once a run |

On a dbox kit, the pack fills `dbox_data` there with the firmware's random engine value (`0x8d5122c4`, engine type 10), then makes the lookup. The stock job goes on to check, apply and save the sound.

## Build

In an open-field checkout with the open-xy toolchain, copy `examples/random-fix/` into its `examples/`, then:

```bash
python3 -I tools/table_build.py --all \
    --profile examples/random-fix/profile.json
python3 -I tools/pack_build.py build3 \
    --recipe examples/random-fix/recipe.json \
    --profile profiles/op1f-1.7.3.json \
    --out out/random-fix.pack
```

Built with open-field commit `f30430a` and open-xy commit `f10f6bd`.

No firmware binary is in this repository.
