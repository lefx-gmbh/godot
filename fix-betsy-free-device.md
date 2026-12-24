# The first import does not hang with `cache_gpu_compressor` turned off

Branch: [`fix/betsy-free-device`](https://github.com/lefx-gmbh/godot/tree/fix/betsy-free-device), on top of `fix/betsy-own-thread`, which it needs. It is in `fixes/master`, `fixes/4.8` and `fixes/4.7`.

## Problem

You set the project setting `rendering/textures/vram_compression/cache_gpu_compressor` to `false`. Then you open the project for the first time, or you import it on a build server without a `.godot` folder. The import never ends, and there is no error message. In our test project this occurred on every run. The default, `true`, is not affected.

## Cause and fix

Betsy is Godot's texture compressor for the GPU. With the setting turned off, each call freed the compressor when it was done. Two things were wrong:

- The pointer to the compressor stayed after the compressor was gone. The next call used freed memory.
- Imports run in parallel. One call could free the compressor while others still used it. Two calls could also free it at the same time.

Godot now counts the calls that use the compressor. The last one frees it and resets the pointer. The mutex that already protects the creation of the compressor also protects the count. With the default setting, only the count is new. File: `modules/betsy/image_compress_betsy.cpp`.

This fix goes on top of [the fix that gives Betsy its own thread](fix-betsy-own-thread.md). That fix removes a different hang, which can occur with both values of the setting.

## Measured

We found no Godot issue that describes this fault (state of 2026-12-24).

"Without the fix" in both tables is the same branch without this fix. It has the thread fix.

**Test.** We ran the new test alone, three times per build:

| Build | Without the fix | With the fix |
| --- | --- | --- |
| `fix/betsy-free-device` | aborts, 3 of 3 | passes, 3 of 3 |
| `fixes/4.7` | aborts, 3 of 3 | passes, 3 of 3 |
| `fixes/master`, `fixes/4.8` | not measured | passes, 3 of 3 |

**Import.** We imported Godot's own test project headless with the setting turned off, with a fresh copy for each run. Each process had 4 CPUs. The table shows how many runs hung:

| Build | Without the fix | With the fix |
| --- | ---: | ---: |
| `fixes/4.7` | 5 of 5 | 0 of 20 |
| Our own 4.7 build | 5 of 5 | 0 of 20 |
| Our own 4.8 build | 5 of 5 | 0 of 20 |
| Our own build of Godot `master` | 5 of 5 | 0 of 20 |

Our own builds carry other changes too. They are not the public branches. We did not measure the import on `fixes/master` and `fixes/4.8`. On our own build of Godot `master` we also ran the import with a software renderer: 5 of 5 runs hung without the fix, and 0 of 20 with it. On our own builds, the 39 texture files of the headless imports are byte-identical with the setting on and off.

## Limits

- We did not test with a real graphics card, and not on macOS. On Windows we ran only the automated tests.
- We did not test a change of the setting during an import.
- With the setting turned off, the compressor lives as long as calls overlap, not only for one call.

## Cost

With the default setting, each call takes the mutex once more to change the count. We did not measure this. With the setting turned off, each group of overlapping calls creates the compressor again. In our own build of Godot `master`, 200 compressions one after the other took 83 ms each with the setting off and 0.7 ms each with it on. The first import of the test project took about the same time with both values.

## Tests

`modules/betsy/tests/test_betsy.h`, one new test case: `[Betsy] Compress from every worker thread without a cached compressor`. Run it alone, because without the fix it ends the process:

    godot --headless --test --test-case="*Betsy?*without a cached*"

To check the import by hand, set `rendering/textures/vram_compression/cache_gpu_compressor` to `false` in a project with several textures. Delete its `.godot` folder and run `godot --headless --import`.
