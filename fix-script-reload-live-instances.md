# A script reload keeps live objects valid

Branch: [`fix/script-reload-live-instances`](https://github.com/lefx-gmbh/godot/tree/fix/script-reload-live-instances), on top of Godot `master`. It is in `fixes/master`, `fixes/4.8` and `fixes/4.7`.

## Problem

Godot can reload a changed script while objects of that script exist. This occurs mostly with `@tool` scripts in the editor. In these cases, the editor crashes or shows wrong values:

- The scene of a `@tool` script is open, and the script gets a new variable. In 4.7, the variable is null on the open node, and code that uses it can crash the editor. In 4.8 and `master`, the variable ignores its default value: `@export var speed := 5.0` is 0.0. If you then save the scene, the 0.0 goes into the file.
- A variable gets another type, for example `String` becomes `int`. In 4.7, the new code reads the old value as the new type. An `int` then shows a random large number, and an array crashes. In 4.8 and `master`, static variables still have this problem. If an `Array` becomes an `Array[int]`, a normal variable there loses all its elements.
- A base script is open in the script editor and changes on disk, for example in another text editor or through version control, while an object of a derived `@tool` script exists. The editor crashes when it gets the focus again. A save in the script editor can cause the same crash.
- You save a version with an error, and then correct it. For some errors, the corrected version crashes.

## Cause and fix

Compiled GDScript reads a variable by its position in the object. If the variable has a type, the code does not check the type again. After a reload, the positions and the types in each live object must match the new code. Godot did not make sure of that in all cases.

The fix has these parts:

- A new variable gets its default value if that is a constant, such as `5.0`. Otherwise, it gets the empty value of its type. The same applies if the old value does not match the new type. An `int` becomes a `float` if the variable is a `float` now.
- If the element type of an array or a dictionary changes, for example from `Array` to `Array[int]`, the elements are kept if all of them fit.
- A static variable keeps its old value only if the value matches the type.
- All live objects get the new positions before Godot compiles the first function. An error in a function can no longer leave them with the old positions.
- If an open script changes on disk, the script editor also reloads the scripts that inherit from it.
- When Godot reloads several scripts, a base script now always comes before its derived scripts. The old sort order was wrong if unrelated scripts were loaded too.
- An old value can hold the last reference to an object, and script code runs when that object is freed. This now occurs after the reload is complete.

Files: `modules/gdscript/gdscript.cpp`, `modules/gdscript/gdscript.h`, `modules/gdscript/gdscript_compiler.cpp`, `editor/script/script_editor_plugin.cpp`, and `modules/gdscript/gdscript_function.h` in 4.7.

## Open pull request for Godot

One open pull request is older than this fix: [#123040](https://github.com/godotengine/godot/pull/123040) by VewDev. It is for the Godot issue below, and is a draft. We read its code on 26 December 2026, but did not build it. These are the differences:

- The pull request is about new variables. It adds a function that returns the default value of the script, or else the empty value of the type. In the version that we read, no other code calls this function yet.
- It does not change the other cases on this page: element types, static variables, versions with an error, and derived scripts.

## What you must do

Look for wrong values in scenes that you saved after such a reload, for example a 0.0 in place of the default value. The fix cannot correct them. Take them from version control, or reset the property in the inspector.

## Measured

We used two sets of small test projects, all without a window. The first set has 50 cases: new variables, changed types, versions with an error, and static variables. The second set has 26 cases with a base script and a derived script in the editor. Eight of these are the known limits below, so the table counts the other 18.

"4.8" and "`master`" before the fix are this fork without the fix. Its reload code is the same as in Godot.

| Test | Crash | Wrong value | Right |
| --- | ---: | ---: | ---: |
| 50 cases, official 4.7.2 | 11 | 31 | 8 |
| 50 cases, 4.8 without the fix | 9 | 23 | 18 |
| 50 cases, `master` without the fix | 9 | 23 | 18 |
| 50 cases, with the fix | 0 | 0 | 50 |
| 18 derived script cases, official 4.7.2 | 14 | 2 | 2 |
| 18 derived script cases, 4.8 without the fix | 12 | 4 | 2 |
| 18 derived script cases, `master` without the fix | 12 | 4 | 2 |
| 18 derived script cases, with the fix | 0 | 0 | 18 |

"With the fix" is the same on `fixes/master`, `fixes/4.8` and `fixes/4.7`. Some cases read wrong memory without the fix, so a case can change between "Crash" and "Wrong value" from one build to another.

We rebuilt this Godot issue from its text:

- [#119057](https://github.com/godotengine/godot/issues/119057): a script gets a new `Dictionary` and a new `Array` while an object exists. On the official 4.7.2 build, both are null on that object, and the call from the report crashes. In 4.8 and `master`, Godot has a newer reload code, and the exact script from the report does not fail. We added `var speed := 5.0` to it. There, `speed` is 0.0 on the object. On `fixes/master`, `fixes/4.8` and `fixes/4.7`, all values are right.

The wrong sort order is described in [#13353](https://github.com/godotengine/godot/issues/13353). That issue is closed because a question to its author got no answer. It has no project, so we did not rebuild it. In our tests, the wrong order crashes the editor after a save.

## Limits

These eight cases of the second set still crash, as in Godot:

- The derived class is an inner class of another file (two cases: the file changes on disk, or you save it in the editor).
- The base class is an inner class of another file.
- The derived script has an error when the base script changes.
- The derived script no longer fits the new base script, for example because a function has other parameters.
- You use "Soft Reload Tool Script" on the base script.
- You use "Run" in the script editor with changes that are not saved.
- A script calls `reload()` on the base script itself.

These limits apply to the values:

- If one element does not fit the new element type, the whole array or dictionary is empty after the reload. A freed object does not fit.
- The default value of an array or a dictionary, such as `[1, 2]`, is not used for live objects. The variable is empty there. If it is exported and you save the scene before you open it again, the empty value goes into the file.
- A default value that is not a constant, such as a function call, is not used for live objects either.

New objects get all default values as before.

Not tested: an editor with a visible window, exported games, other platforms than Windows, and scripts in C#.

## Workaround without this fix

Close the scenes that use a `@tool` script before you change its variables or its base script. If other objects of the script exist, for example in an editor plugin, restart the editor after the change. Do not save an open scene before that.

This follows from the cause. We did not test it.

## Cost

We did not measure the cost. The changed code runs only when a script is compiled or reloaded, not when a function is called.

## Tests

`modules/gdscript/tests/gdscript_test_runner_suite.h`, the six cases with "Reload" in the name. The change in the script editor has no automated test in the engine.

To check it by hand:

1. Attach a `@tool` script with `extends Node` to a node. Save the scene, and keep the scene and the script open.
2. In another text editor, add the line `@export var speed := 5.0` to the script and save it.
3. Go back to Godot and look at `speed` in the inspector.

On an unchanged 4.8 or `master` build, the value is 0.0, and a save writes it into the scene. In 4.7.2, it is null. With the fix, it is 5.0. We did these steps with an editor script, not by hand.
