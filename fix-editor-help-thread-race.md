# The editor does not abort while it generates script documentation

Branch: [`fix/editor-help-thread-race`](https://github.com/lefx-gmbh/godot/tree/fix/editor-help-thread-race), on top of Godot `master`. It is in `fixes/master`, `fixes/4.8` and `fixes/4.7`.

## Problem

You open a project that has no cache of its script documentation, for example for the first time. Shortly after that, the editor ends with `std::system_error: Invalid argument`. On Windows it can end with an illegal instruction instead. This is rare, and it does not occur on every computer.

## Cause and fix

The editor loads all scripts on one thread, `loader_thread`. After the last script, that thread started a second one, `worker_thread`. The second thread waited for the first one to end and then added the script documentation. The main thread uses the same two thread objects, and no lock protects them. Four things could go wrong:

- `worker_thread` waits for `loader_thread` before the main thread has finished starting it. The editor aborts.
- The main thread waits for `worker_thread` while `loader_thread` is starting it, for example because you select a node. The editor aborts.
- The main thread asks for the documentation just before that start and does not wait. It then reads the documentation while `worker_thread` changes it.
- A GDExtension reload during the load uses `worker_thread` first. The second start fails, and the script documentation never counts as loaded.

`loader_thread` now ends with a deferred call, and the main thread adds the script documentation itself. Only the main thread starts these threads. At exit, the editor waits for `loader_thread` before it deletes the documentation. If the deferred call runs after that, it returns at once and does not use the documentation. Files: `editor/doc/editor_help.cpp` and `editor/doc/editor_help.h`.

The fix needs pull request [#126531](https://github.com/godotengine/godot/pull/126531) by Stuart Carnie, with David Snopek as co-author. It stops the documentation threads at exit. Godot `master` has it. `fixes/4.8` and `fixes/4.7` carry it as a prerequisite, in its own commit.

## Measured

[#124594](https://github.com/godotengine/godot/issues/124594) shows the abort on the main thread. [#123273](https://github.com/godotengine/godot/issues/123273) shows it on `worker_thread`. Both issues are closed as not planned.

We did not have the projects from these reports, and the abort is too rare to wait for it. We added test delays to the engine, so that the short overlap occurs on every run. With the delays, Godot aborts at the two waits that the reports show. In our runs on Linux, the message is the one from #124594. This shows that the fault exists and that the fix removes it. It does not show how often it occurs without the delays.

We opened a small project in the editor on Linux, with a software renderer and 4 CPUs per process:

| Forced case | `fixes/master` without the fix | `fixes/master` | `fixes/4.7` without the fix and its prerequisite | `fixes/4.7` |
| --- | --- | --- | --- | --- |
| Slow start of `loader_thread` (#123273) | 3 of 3 abort | 5 of 5 pass | 3 of 3 abort | 5 of 5 pass |
| Slow start of `worker_thread` (#124594) | 3 of 3 abort | 5 of 5 pass | 3 of 3 abort | 5 of 5 pass |
| Slow handover between the two threads | 3 of 3 read the documentation while it changes | 5 of 5 pass | 3 of 3 read the documentation while it changes | 5 of 5 pass |
| GDExtension reload during the load | 3 of 3 lose the script documentation | 5 of 5 pass | 3 of 3 lose the script documentation | 5 of 5 pass |
| No delay | not measured | 5 of 5 pass | not measured | 5 of 5 pass |
| Quit while scripts load | 3 of 3 exit cleanly | 5 of 5 exit cleanly | not measured | 5 of 5 exit cleanly |
| Quit during the handover | 3 of 3 exit cleanly | 5 of 5 exit cleanly | not measured | 5 of 5 exit cleanly |
| Quit, and the deferred call runs after the documentation is deleted | does not apply | 5 of 5 exit cleanly | does not apply | 5 of 5 exit cleanly |

The affected files of `fixes/master` and `fixes/4.7` without the fix are the same as in Godot `master` at 1d0a6fe97e8 and in `4.7.2-stable`. We did not run the forced cases on `fixes/4.8`. With the fix, `loader_thread` starts no thread, so the second case has nothing to delay any more.

## Limits

- While `loader_thread` runs, it and the main thread both write one internal list without a lock. [#124603](https://github.com/godotengine/godot/issues/124603) describes this. This fix does not change it.
- The GDScript language server can ask for the documentation from its own thread, if its setting `use_thread` is on. A shader that loads on another thread can change the documentation from there. This fix does not change either case.
- We did not test a C# project or macOS. On Windows we ran only the automated tests.

## Cost

The last step now runs on the main thread, once per generation of the script documentation. In our own build of Godot `master` it took 31 to 41 ms for 3000 generated GDScript classes with 10 properties and 10 methods each.

## Tests

There is no automated test. The test runner has no editor, and the overlap needs a delay inside the engine.

To force the first case by hand, change `Thread::start()` in `core/os/thread.cpp`. Create the system thread in a local variable, sleep for 2 seconds, and only then move it into `thread`. Do this only for the call in `EditorHelp::regenerate_script_doc_cache()`. Then open a project with a script and without a `.godot` folder. Without the fix, the editor aborts.
