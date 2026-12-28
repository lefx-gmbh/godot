# FBX files loaded at run time keep their external images

Branch: `fix/fbx-external-images`, on top of Godot `master`. The fix is in `fixes/master`, `fixes/4.8` and `fixes/4.7`.

## Problem

A script loads an FBX file with `FBXDocument`. The file names an image that is not embedded. Two cases lose the image:

- The FBX file is outside of `res://`, and the image is in a subfolder such as `textures`, or in the parent folder.
- The FBX file is in an exported game, and the image beside it was imported.

Each missing image also prints two errors and a warning. The first error does not name the file: `Resource file not found: res:// (expected type: Texture2D)`. In the editor, a missing image prints the same three messages.

## Cause and fix

The loader searches for the image in several folders. If the found file was not an imported resource, the loader read the first path again, not the found one. The search also sees only source files, and an exported game does not have the source files of imported images.

Now the loader uses the found path. If the search finds nothing, it keeps the path from the FBX file. It asks Godot if there is a resource at that path before it loads it, as the glTF loader does. A missing image prints only the warning, which names the file.

File: `modules/fbx/fbx_document.cpp`.

## Godot reports

We found no Godot issue for the lost images. [#97600](https://github.com/godotengine/godot/issues/97600) is open (28 December 2026) and shows the same three messages. Its topic is another one: the FBX file names a `.psd` file, but the folder has a `.png` file. This fix does not solve that. The loader still does not search for another file extension.

## What you must do

Nothing.

## Measured

We used small FBX files that we wrote by hand. "Before" is `fixes/master` and `fixes/4.7` without this fix. "With the fix" is the same two branches with it. Both gave the same results. For the exported game, we ran an exported `.pck` file with the editor program, not with an export template.

| Test | Before | With the fix |
| --- | --- | --- |
| Outside of `res://`, image in `textures` or in the parent folder | lost, 2 errors, 1 warning | loads, no message |
| Outside of `res://`, image beside the FBX file | loads, 1 error | loads, no message |
| Exported game, imported image beside the FBX file | lost, 2 errors, 1 warning | loads, no message |
| Exported game, imported image in `textures` | lost, 2 errors, 1 warning | lost, 1 warning |
| The image does not exist | 2 errors, 1 warning | 1 warning |
| Editor import, imported image beside the FBX file or in `textures` | loads | the same |
| Embedded image | loads | the same |

## Limits

- **In an exported game, an imported image in another folder than the FBX file names is still not found.** The search sees only source files.
- **A file that Godot cannot decode, such as `.psd`, now prints more errors if it is in a subfolder.** The loader now finds it and tries to decode it. Outside of `res://`, we got 8 errors and 1 warning. Before, it was 2 errors and 1 warning. Such a file beside the FBX file already printed the decoder errors.
- **In the editor, an image in a subfolder that is not imported is now extracted beside the FBX file.** An example is a folder with a `.gdignore` file. Before, the texture was missing.
- We did not test FBX files from Maya, 3ds Max or Blender for this fix. On 4.8, we ran only the unit tests.

## Tests

The unit test `[SceneTree][FBX] External images are found in subfolders and missing ones only print a warning` in `modules/fbx/tests/test_fbx_images.h` loads an FBX file with one missing image and one image in a subfolder.
