# The export does not reuse outdated files

Branch: [`fix/export-cache-outdated-files`](https://github.com/lefx-gmbh/godot/tree/fix/export-cache-outdated-files), on top of Godot `master`. It is in `fixes/master`, `fixes/4.8` and `fixes/4.7`.

## Problem

Godot converts scenes and resources for the export, and keeps the converted files in `.godot/exported`. The next export takes them again if the source file is the same. In two cases, the exported game silently contains old files:

- An export plugin customizes scenes, and its configuration changes. The plugin reports this with another value from `_get_customization_configuration_hash()`. Godot does not call `_customize_scene()` again for scenes that did not change. Plugins that customize resources are not affected.
- You change to another version of the editor, and it converts files differently. For example, a bug in the conversion is fixed. The export still takes the files of the old version.

## Cause and fix

Each configuration of the export plugins has its own folder in `.godot/exported`. The name of the folder is a hash. Godot computed a hash for the plugins that customize scenes, but never used it. The list `file_cache` in the folder holds the time and the MD5 of each source file, but nothing about the editor.

The fix has these parts:

- The hash of the scene plugins is now part of the folder name. It stays separate from the hash of the resource plugins. Otherwise, a plugin that first customizes only scenes and then only resources would get the same folder and the old files.
- Each line of `file_cache` also holds the version and the commit of the editor. An editor ignores the lines of another build, and converts these files again.
- If the list has lines of another build, the export deletes the list before it converts the first file. The new list is written only at the end. Without this part, an aborted export would leave the old list next to new files, and the other editor would export the wrong files. If Godot cannot delete the list, the export continues with a warning.

The editor build is not part of the folder name. The folder is also the path of the file in the exported pack. With a new folder for each build, a patch pack would contain every converted file again.

File: `editor/export/editor_export_platform.cpp`.

## Open pull request for Godot

One open pull request is older than this fix: [#121569](https://github.com/godotengine/godot/pull/121569) by TsFreddie. It is for the same Godot issue, and also makes the configuration of the scene plugins a part of the folder name. We read its code, but did not build it. These are the differences:

- The pull request puts the scene plugins and the resource plugins into one hash. A plugin that first customizes only scenes and then only resources, with the same configuration hash, gets the same folder. This fix keeps two hashes, and the plugin gets another folder.
- The pull request does not change what `file_cache` holds. It does not notice another editor build.

## What you must do

Nothing. The first export with this fix converts all files again. You do not have to delete `.godot/exported`, except in the cases under "Limits".

If you make patch packs and an export plugin customizes scenes, read the second limit first.

## Measured

A test project has scenes, resources and an export plugin. We exported it several times as a pack, and compared what the packs contain. "Before" is this fork without the fix. Its export code is the same as in Godot `master`. "With the fix" is the same on `fixes/master`, `fixes/4.8` and `fixes/4.7`.

For the other editor build, we used a copy of the editor with another commit in its version. Then we replaced a converted file, as if that build had converted it differently.

| Test | Before | With the fix |
| --- | --- | --- |
| New configuration of a plugin that customizes scenes | old file | new file |
| New configuration of a plugin that customizes resources | new file | new file |
| Export with another editor build | old file | new file |
| Export with the first editor build again | old file | new file |
| Second export without a change | no file converted | no file converted |

With the fix, we also stopped an export of one build in the middle, and then exported with the other build. The pack has the right files.

We rebuilt this Godot issue:

- [#72711](https://github.com/godotengine/godot/issues/72711): we used the plugin from the report, exported twice, and changed only the hash. The plugin in our test reads the value from a text file and not from Git, and writes it into the scene. On the official 4.7.2 build and on this fork without the fix, the second pack has the old value. On `fixes/master`, `fixes/4.8` and `fixes/4.7`, it has the new value.

## Limits

- An older editor without this fix does not delete the list. If you export with both editors in the same project, and an export of the older editor is aborted, this fix does not notice it. The next export can then contain files of the older editor.
- If an export plugin customizes scenes, the project gets a new cache folder once. The paths in the pack change with it. The next patch pack thus contains the converted scenes and resources again.
- Godot does not delete old folders in `.godot/exported`. A plugin that customizes scenes now adds a folder for each new configuration.
- The project setting `editor/export/convert_text_resources_to_binary` is still not part of the folder name or of the list. If an export plugin customizes files and you change the setting, the next export can contain text files instead of binary files, or the other way round.
- Two local builds from the same commit count as the same editor, even if their code is different.

These cases are the same as in Godot:

- If you change the script of an export plugin, its configuration hash must change too ([#79996](https://github.com/godotengine/godot/issues/79996)). For scenes, a new hash had no effect before. With this fix, it has.
- The export does not notice a change in a file that a scene or a resource uses, such as a shader. The report about the shader baker ([#124119](https://github.com/godotengine/godot/issues/124119)) is one such case. This fix does not solve it.
- An export plugin can customize an imported file, such as a texture. If you change only the import settings of that file, the export can still take the old version.

If one of these cases applies, delete the folder `.godot/exported` before the export.

Not tested: exports with export templates, and clicks in the export window. We exported packs from the command line and ran them with the editor build, on Windows.

## Workaround without this fix

Delete the folder `.godot/exported` after each change of the plugin configuration and after each change of the editor version.

## Cost

We did not measure the cost. The first export after a change of the editor version takes longer, because it converts all files again.

## Tests

The fix has no automated test in the engine, because the test needs several complete exports. To check it by hand:

1. Write an export plugin that customizes scenes. Return a fixed number from `_get_customization_configuration_hash()`, and print the path in `_customize_scene()`.
2. Export the project twice. The second export does not print the paths, because it reuses the converted scenes.
3. Change the number, and export again.

On an unchanged build, the third export does not print the paths. With the fix, it prints all of them.
