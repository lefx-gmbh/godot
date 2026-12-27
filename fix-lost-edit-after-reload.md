# Edits are saved after a resource file changed on disk

Branch: [`fix/lost-edit-after-reload`](https://github.com/lefx-gmbh/godot/tree/fix/lost-edit-after-reload), on top of Godot `master`. It is in `fixes/master`, `fixes/4.8` and `fixes/4.7`.

## Problem

A scene uses a `.tres` or `.res` file that has another resource inside, for example a mesh with its material. The file changes on disk while the editor is open, for example through a text editor or version control. Godot loads it again. You save the scene, edit the inner resource, and save again. The second save does not write your edit, and there is no message. The editor still shows the edit, but it is gone after the editor closes.

If you edit before the first save, that edit is saved, but the next one is lost.

## Cause and fix

When you save a scene, Godot looks for edited resources in its list of loaded resources. After a change on disk, the editor loads the file without this list. So the new inner resources know their path, but they are not in the list.

A save of the file should put them into the list. But the function for this, `Resource::set_path()`, stopped early when the resource already had the same path. So the inner resources stayed out of the list, and Godot did not find later edits. Now the function stops early only if the list already has this resource at this path.

File: `core/io/resource.cpp`.

## Godot reports

- [#92845](https://github.com/godotengine/godot/issues/92845) is this problem. It is open (27 December 2026).
- [#70273](https://github.com/godotengine/godot/issues/70273) is about the same reload, but it is another problem: the inner resources lose their paths, with an error message. It is open too, but its project does not show the problem on the official 4.7.2 build. This fix makes no claim about it.
- The pull request [#110046](https://github.com/godotengine/godot/pull/110046) by Rindbee is open. It makes `set_path()` faster, but the function still stops early for the same path. So it does not fix this problem.
- The pull request [#124237](https://github.com/godotengine/godot/pull/124237) by ALiwoto is open. One part of it clears the edited mark after a reload. Without the write described in "Limits", the edit is lost one save earlier. We left that part out.

## What you must do

Nothing.

## Measured

We ran six sequences of changes on disk, edits, undo and saves in the editor, each with a `.tres` and a `.res` file. After each save, the file must have the values that the editor shows. "Before" is the official 4.7.2 build, and Godot `master` with only a fix for the renderers. Both gave the same results. "With the fix" is `fix/lost-edit-after-reload`, `fixes/master`, `fixes/4.8` and `fixes/4.7`.

| Test, for `.tres` and `.res` | Before | With the fix |
| --- | --- | --- |
| Change on disk, save, edit, save | the edit is lost | saved |
| Change on disk, edit, save, edit, save | the second edit is lost | saved |
| Change on disk, save, edit, save, undo, save | the edit is lost | the edit and the undo are saved |
| Change on disk, save, edit, save, then all of it again | both edits are lost | saved |
| Change on disk, save, edit, second change on disk, save, edit, save | the last edit is lost | saved |
| Edit, change on disk, save, undo, save | the file has the right values | the same |

We also ran the project from #92845. We changed the file on disk, then changed the inner value and saved the scene, three times. Before, the second save did not write the value. With the fix, every save writes it.

## Limits

- **The file is still written once after a change on disk**, at the next scene save. This write puts the inner resources into the list.
- **Another case can still remove a resource from the list.** If a resource has a path but is not in the list, and it then gets a different path, Godot removes the resource that is in the list at the old path. This fault is older, and we did not change it.
- We did not test resources with C# scripts.

## Tests

The unit test `[Resource] Taking over a path with a resource that was loaded without the cache` in `tests/core/io/test_resource.cpp` checks that the new resource is in the list after it takes over the path.
