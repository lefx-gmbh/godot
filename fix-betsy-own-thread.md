# Texture import does not hang on computers with few CPU cores

Branch: [`fix/betsy-own-thread`](https://github.com/lefx-gmbh/godot/tree/fix/betsy-own-thread), on top of Godot `master`. It is in `fixes/master`, `fixes/4.8` and `fixes/4.7`.

## Problem

You open a project for the first time, or you export it on a build server without a `.godot` folder. Godot imports all textures. Sometimes the import never ends. The editor does not respond, and there is no error message. `--headless` does not prevent this. We saw it with 4 CPUs per process. It does not occur on every run.

## Cause and fix

Betsy is Godot's texture compressor for the GPU. It has a command queue. A task in Godot's thread pool (`WorkerThreadPool`) emptied that queue. The import tasks run in the same pool. This can block in two ways:

- The Betsy task waits for commands and gives its thread back to the pool. The pool starts a texture import on that thread, on top of the Betsy task. The import waits for the queue. Only the Betsy task below it can empty the queue, and it cannot continue.
- An import starts Betsy while all other pool threads are busy. The Betsy task then never gets a thread. The import waits for it, and all other texture imports wait for that import.

A headless editor has no GPU device for Betsy, but each texture still goes through the queue before the CPU compresses it.

Betsy now has its own thread, outside the pool. No other task can run on that thread, and Betsy does not need a free pool thread. Files: `modules/betsy/image_compress_betsy.cpp`, `modules/betsy/image_compress_betsy.h` and `core/object/worker_thread_pool.cpp`.

The queue needs a function that lets a thread sleep until a command arrives. Godot `master` has it since pull request [#126599](https://github.com/godotengine/godot/pull/126599) by Skyth, which gives the rendering server its own thread. `fixes/4.8` and `fixes/4.7` carry the queue part of that pull request as a prerequisite, in its own commit. The rendering server does not change there.

## Measured

[#114121](https://github.com/godotengine/godot/issues/114121): a comment there (4.7-stable, 4 CPU threads) traces the freeze to `BetsyCompressor::init()`. The second test below builds that state. We did not have the project from the report. Other reports in that issue can have other causes.

**Tests.** We ran each of the two tests alone, three times per build:

| Build | Without the fix | With the fix |
| --- | --- | --- |
| Godot `master` at 1d0a6fe97e8 | both block, 3 of 3 | both pass, 3 of 3 |
| `fixes/4.7`, with the Betsy, queue and thread pool files of `4.7.2-stable` for "without" | both block, 3 of 3 | both pass, 3 of 3 |

**Hang rate.** We exported Godot's own test project headless, with a fresh copy for each run. Each process had 4 CPUs. The table shows how many runs hung:

| Build | Without the fix | With the fix |
| --- | ---: | ---: |
| `fixes/4.7` | 4 of 40 | 0 of 80 |
| `fixes/master` | not measured | 0 of 40 |
| Our own 4.7 build | 8 of 40 | 0 of 120 |
| Our own 4.8 build | 5 of 40 | 0 of 120 |
| Our own build of Godot `master` at 1d0a6fe97e8 | 5 of 60 | 0 of 120 |

Our own builds carry other changes too. They are not the public branches. We did not measure the hang rate on `fixes/4.8`. On our own builds, the 39 imported texture files are byte-identical with and without the fix.

## Limits

- We did not test with a real graphics card. With a software renderer, 30 runs without the fix and 30 runs with it had no hang. One of the 30 runs with the fix ended with an abort in the editor help code, which this fix does not change. [#124594](https://github.com/godotengine/godot/issues/124594) describes the same abort on `4.7.2-stable`. [Another fix](fix-editor-help-thread-race.md) now removes it.
- With the project setting `rendering/textures/vram_compression/cache_gpu_compressor` set to `false`, the first import still hangs on the branch `fix/betsy-own-thread`. This is a different fault. [Another fix](fix-betsy-free-device.md) removes it in `fixes/master`, `fixes/4.8` and `fixes/4.7`.
- A script language from a GDExtension can still have a problem in two cases. If it compresses a texture while it starts, it blocks. If it compresses a texture while it shuts down, the Betsy thread attaches to it once more. We know of no language that does this.
- The 2D and 3D physics servers can still use a pool task for their queue. We did not see a hang there, and we did not test it.

Three open Godot pull requests (state of 2026-12-24) work on the same pattern. [#125471](https://github.com/godotengine/godot/pull/125471) and [#125714](https://github.com/godotengine/godot/pull/125714) change the thread pool, which is the more general cause. [#126659](https://github.com/godotengine/godot/pull/126659) gives physics its own thread.

## Cost

One more thread after the first texture compression in the editor. It sleeps while there is nothing to compress. We did not measure the import time on its own.

## Tests

`modules/betsy/tests/test_betsy.h`, two test cases:

- `[Betsy] Compress from every worker thread at the same time`
- `[Betsy] Initialize from a worker thread while all others are busy`

Run each one alone, because a blocked test ends the process after 20 seconds. The second test needs a thread pool with two or more threads to show the fault.

    godot --headless --test --test-case="*Betsy*Compress*"
    godot --headless --test --test-case="*Betsy*Initialize*"

To check the import by hand, use a computer or a container with 4 CPUs. Delete the `.godot` folder of a project with many textures and run `godot --headless --import`. Repeat this at least 40 times, because most runs do not hang without the fix either.
