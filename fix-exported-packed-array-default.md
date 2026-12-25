# Exported packed arrays keep their values

Branch: [`fix/exported-packed-array-default`](https://github.com/lefx-gmbh/godot/tree/fix/exported-packed-array-default), on top of Godot `master`. It is in `fixes/master`, `fixes/4.8` and `fixes/4.7`.

## Problem

A script without `@tool` has an exported packed array, and its default value is an array literal:

```gdscript
@export var names: PackedStringArray = []     # The value is lost.
@export var names: PackedStringArray = ["a"]  # The value is lost.
@export var names: PackedStringArray          # Not affected.
```

You set a value in a scene or a resource. When you run the project from the editor, the value is correct. In the exported game, the variable has its default value again. There is no error message.

A normal save in the editor can also lose the value. The editor loads the file without the value. When you then save the scene or resource for any reason, the editor removes the value from your source file.

This affects all ten packed array types, on nodes and on resources.

## Cause and fix

In the editor, a script without `@tool` runs as a placeholder that stores the values. The placeholder compares each loaded value with the default value, and stores only a value that is different. The default value was a plain `Array`, as written in the literal. Godot has no operator to compare an `Array` with a packed array. The placeholder took the failed comparison for "equal" and dropped the value. The export converts text files to binary in the same way, so it wrote the files without the value.

The fix has these parts:

- The default value gets the type of the variable, as in a running game.
- The placeholder converts a plain array that is stored for a packed array. An older editor could write such a file, for example `names = ["a"]`. Without this part, the first part would lose these values.
- The comparison with a base scene converts the value in the same way. Otherwise, a plain array in a base scene would become an override in each scene that uses it.
- A variable without a type, or with the type `Variant`, accepts every type. The placeholder does not convert its values.
- The editor gives out a copy of a packed array default. Otherwise, an editor script that changes the array in place would change the default value of all nodes with that script.

Files: `modules/gdscript/gdscript_analyzer.cpp`, `modules/gdscript/gdscript.cpp`, `core/object/script_language.cpp`, `scene/property_utils.cpp`.

## Open pull requests for Godot

Two open pull requests are older than this fix: [#125727](https://github.com/godotengine/godot/pull/125727) by archetipico and [#121904](https://github.com/godotengine/godot/pull/121904) by sydist. Both convert the default value to the type of the variable, as the first part of this fix does. Both are smaller, and change one file.

- We applied each one to the unchanged Godot `master` and ran the same tests. Both keep the packed array values from the two Godot issues below.
- With both, a plain array from an older file is lost if the default value is an array literal. The unchanged Godot keeps it. This fix keeps it too.
- #121904 also corrects the default value in the inspector for `PackedStringArray(["a"])` and similar calls ([#106965](https://github.com/godotengine/godot/issues/106965)). This fix does not do that.

## What you must do

1. If your build has only this fix, for example from the branch `fix/exported-packed-array-default`, delete the folder `.godot/exported` in your project once. Godot keeps converted files there. It does not convert them again when only the editor changes, so the next export could still contain the old files. With `fixes/master`, `fixes/4.8` or `fixes/4.7`, this is not necessary, because these branches also have [another fix](fix-export-cache-outdated-files.md) for that.
2. Look for values that are already lost in your scenes and resources. The fix cannot bring them back. Take them from version control.

## Measured

A test project has 65 exported variables: all ten packed array types with four kinds of default value, and other types. It stores them in resources, scenes and inherited scenes. We exported it as a pack, and we also opened and saved every file in the editor. Then we compared each value in the running project. "Before" is the unchanged Godot `master`. The official 4.7.2 build gives the same numbers. "With the fix" is the same on `fixes/master`, `fixes/4.8` and `fixes/4.7`.

| Test | Before | With the fix |
| --- | ---: | ---: |
| Values lost, project not exported | 0 | 0 |
| Values lost, export with conversion to binary (default) | 161 | 0 |
| Values lost, export without conversion | 0 | 0 |
| Values lost, files opened and saved in the editor | 161 | 0 |
| Wrong overrides after a save, in scenes that use a scene with such values | 216 | 0 |

With either pull request, 35 values are lost in the export and 35 after a save, and there are 43 wrong overrides. These come only from old plain arrays, and from packed arrays that are stored for a plain `Array`. The unchanged build also loses 14 of the 35 values.

We rebuilt these Godot issues with the projects from the reports. Each one fails on the unchanged Godot `master` and on the official 4.7.2 build, and passes on `fixes/master`, `fixes/4.8` and `fixes/4.7`:

- [#124452](https://github.com/godotengine/godot/issues/124452): we followed the steps of the report. Three of the six values are lost in the exported pack before, and none with the fix.
- [#77133](https://github.com/godotengine/godot/issues/77133): a running project saves a resource, and the editor then loads and saves it. Before, the editor shows an empty array and removes the values from the file. The project in the report contains `@tool` as a workaround, so we removed that line. An editor script did the load and the save, not a person in the inspector.

## Limits

These cases are the same as in Godot:

- A variable without a type, or with the type `Variant`, can still lose a value when a scene loads. This occurs if Godot cannot compare the type of the value with the type of the default value. Example: `@export var x: Variant = ["a"]`, and the scene stores a `PackedStringArray`.
- A base scene can store a packed array for a typed array, for example after you changed the type of the variable. A running script does not accept such a value and uses the default value. A save then writes this default value as an override into the scenes that use the base scene. The game shows the same value with and without the override.
- With a `@tool` script, a scene still gets an override if its base scene stores a plain array for a packed array.

Not tested: scripts in C#, script languages from GDExtension, clicks in the visible inspector, and exports with export templates. We exported packs and ran them with the editor build, on Windows.

## Workaround without this fix

Remove `= []` from the variable, or write the type: `= PackedStringArray()`. Do this before you open and save the files in the editor. If a file contains a plain array for the variable, such as `names = ["a"]`, change it to `names = PackedStringArray("a")` first. As an alternative, set the project setting `editor/export/convert_text_resources_to_binary` to `false`. That helps only for the export, not for a save in the editor.

## Cost

We did not measure the cost. The conversion of values runs only in the editor and during the export. An exported game has no placeholders.

## Tests

`modules/gdscript/tests/gdscript_test_runner_suite.h`, the three cases with "Placeholder instances" or "Scenes do not override" in the name, and `tests/core/object/test_placeholder_script_instance.cpp`, the cases about a value of another type and about a packed array for a typed array.

To check it by hand:

1. Attach a script with `@export var names: PackedStringArray = []` to a node, without `@tool`. Save the scene and close it.
2. In a text editor, add the line `names = PackedStringArray("a", "b")` below the `script` line of the node in the `.tscn` file.
3. Open the scene in Godot, change something else and save it.

On an unchanged build, the line is gone from the file. With the fix, it stays.
