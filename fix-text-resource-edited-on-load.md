# Saving a scene does not write loaded `.tres` files again

Branch: [`fix/text-resource-edited-on-load`](https://github.com/lefx-gmbh/godot/tree/fix/text-resource-edited-on-load), on top of Godot `master`. It is in `fixes/master`, `fixes/4.8` and `fixes/4.7`.

## Problem

A scene uses a `.tres` file that has another resource inside, for example a mesh with its material. You open the scene and save it. Godot also writes the `.tres` file, although you did not change it. This occurs once after each load of the file.

- If Godot would write the file in another way, version control shows a change. We saw this with a file written by hand: the save removed a comment and a property with the default value, and added a UID.
- If the file is read-only, for example because version control locks it, the save prints "Safe save failed" and leaves a `.tmp` file next to it. The file itself does not change.

## Cause and fix

When you save a scene, Godot also saves the resources that are marked as edited. The loader for text files sets the properties of the inner resources in the same way as an edit does, so they got this mark. The loader for binary files (`.res`) clears the mark after loading. The loader for text files now does the same.

If an inner resource is still in memory and has an unsaved edit, a new load of the file does not replace it, and it keeps its mark.

File: `scene/resources/resource_format_text.cpp`.

## Open pull request for Godot

[#124237](https://github.com/godotengine/godot/pull/124237) by ALiwoto is open (27 December 2026). It has the same change in the loader. It also clears the mark when the editor loads a file again because it changed on disk. We left that part out, because it makes the lost edit in "Limits" occur one save earlier.

We found no Godot issue for this problem.

## What you must do

Nothing.

## Measured

One scene uses four files: a `.tres` with an inner material, the same written by hand, a `.tres` without an inner resource, and a `.res`. We opened the scene in the editor and saved it, with several saves, a file scan and a reload of the scene. "Before" is the official 4.7.2 build, and Godot `master` with only a fix for the renderers. "With the fix" is `fix/text-resource-edited-on-load`, `fixes/master`, `fixes/4.8` and `fixes/4.7`.

| Test | Before | With the fix |
| --- | --- | --- |
| First save after the scene opens | both `.tres` files with an inner material are written | no file is written |
| First save after a reload of the scene | the same two files are written again | no file is written |
| The first `.tres` file is read-only | "Safe save failed", a `.tmp` file stays | no error, no `.tmp` file |
| Edit the outer or the inner resource, then save | the file is written with the edit | the same |

## Limits

- **A file that changes on disk while the editor is open is still written once**, at the next scene save. This also occurs for a `.tres` file without an inner resource.
- **An edit can be lost after such a change on disk.** This is another fault in Godot. We saw it on the official 4.7.2 build too, and this fix does not change it. The steps: a `.tres` file changes on disk and the editor loads it again, you save, you edit the inner resource, you save again. The last save writes the file without your edit, and there is no message. To avoid this, restart the editor after the file changed on disk. If you edit before the first save, the edit is not lost.

## Tests

The unit test `[Resource] Edited state after loading a text resource` in `tests/core/io/test_resource.cpp` checks the mark after a load, and that an unsaved edit keeps it.
