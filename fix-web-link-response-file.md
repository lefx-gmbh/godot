# Web: export templates build from a long path on Windows

Branch: [`fix/web-link-response-file`](https://github.com/lefx-gmbh/godot/tree/fix/web-link-response-file), on top of Godot `master`. It is in `fixes/master`, `fixes/4.8` and `fixes/4.7`.

## Problem

You build a web export template or the web editor on Windows, and the Godot source code is in a folder with a long path. All files compile. Then the last step, the link, fails:

    The command line is too long.
    scons: *** [bin\godot.web.template_release.wasm32.nothreads.js] Error 1

Windows prints the first line in its own language. On our computer, it was in German.

This changes only how you build Godot. Exported games do not change.

## Cause and fix

SCons, the build tool of Godot, starts the link through `cmd.exe`. `cmd.exe` accepts a command of at most 8191 characters. The link command holds the full path of each JavaScript library of Godot. For the release template of `master`, there are 15 full paths in it. Each additional character in the path of your folder then makes the command 15 characters longer.

The command now goes into a temporary file, and the compiler reads that file. Godot already does this for the step before, which makes the static libraries.

The compiler reads this file with other rules than `cmd.exe`. A backslash or an apostrophe has a special meaning there. The fix writes the paths with forward slashes and double quotes, so a folder name with a space or an apostrophe also works.

File: `platform/web/detect.py`.

## Open or closed pull requests for Godot

We searched on 26 December 2026 and found no issue and no pull request for this problem. [#96407](https://github.com/godotengine/godot/pull/96407) is related and is merged. It uses such a file for the static libraries.

## What you must do

Nothing. If you moved the source code to a shorter path because of this problem, you can move it back.

## Measured

We built on Windows 11 with SCons 4.11.1, with Emscripten 6.0.12 for `master` and 4.8, and with Emscripten 4.0.20 for 4.7. "Before" is the same code with the old `platform/web/detect.py`. For `master`, that is the unchanged Godot `master`. The command length is the length that SCons prints before the fix.

Release template with `threads=no`:

| Version | Path length | Command length | Before | With the fix |
| --- | ---: | ---: | --- | --- |
| `master` | 56 | 7203 | links | links |
| `master`, path with spaces and an apostrophe | 71 | 7458 | links | links |
| `master` | 110 | 8013 | links | not run |
| `master` | 111 | 8028 | fails | not run |
| `master` | 175 | 8988 | fails | links |
| `master`, path with spaces and an apostrophe | 175 | 9018 | fails | links |
| `fixes/master` | 175 | not measured | not run | links |
| `fixes/4.8` | 175 | 8988 | fails | links |
| `fixes/4.7` | 175 | 8679 | fails | links |

Other builds, all from a path of 175 characters:

| Version | Build | Command length | Before | With the fix |
| --- | --- | ---: | --- | --- |
| `master` | release template, `threads=yes` | 8451 | fails | links |
| `master` | `target=editor` | 8586 | fails | links |
| `master` | release template, `dlink_enabled=yes threads=no` | 5582 | links | links |
| `master` | release template, `dlink_enabled=yes threads=yes` | 5055 | links | links |
| `fixes/4.8` | release template, `dlink_enabled=yes threads=no` | 5582 | links | links |
| `fixes/4.7` | release template, `dlink_enabled=yes threads=no` | 5540 | links | links |

Builds with `dlink_enabled=yes` did not have the problem at this length. They have two link commands, and the table gives the longer one. We tested them because the fix changes their link step too.

The fix does not change the result. In each case where both builds link, the `.wasm` and `.js` files are the same, byte for byte. For the release template of `master` with `threads=no`, they are also the same for the short and the long path.

We exported a small 3D project and ran it in Chrome, with six of the templates from paths of 175 characters:

- `threads=no`: `master`, `master` from the path with spaces and an apostrophe, 4.8, and 4.7.
- `dlink_enabled=yes threads=no`: `master` and 4.7.

All six show the scene, with no error in the console.

## Limits

- The path length at which the old build fails depends on the version and the options. The 111 characters above apply to `master` with the release template and `threads=no`.
- The fix is only for the link of the web platform. Other tools can have their own limits for long paths. On our computer, long paths are on in Windows (`LongPathsEnabled`) and in Git (`core.longpaths`).
- On Linux, the release templates of all three branches build with this fix, with and without threads. We did not test long paths there.
- Not tested: a web build on macOS with this fix, `use_closure_compiler=yes`, debug templates, and paths longer than 175 characters.

## Workaround without this fix

- Put the source code in a folder with a short path. In our test, 110 characters were short enough for the release template of `master` with `threads=no`.
- If you cannot move it, give the folder a drive letter, for example `subst V: D:\your\long\path\godot`. Then build from `V:\`. We tested this with the path of 175 characters, and the link works. `subst V: /D` removes the drive letter.

## Cost

The link takes about the same time. We ran builds in which only the last steps were left. Two runs took 80 and 82 seconds before, and two runs took 79 and 86 seconds with the fix.

## Tests

No automated test, because the check needs a complete web build. To check it by hand on Windows:

1. Put the source code in a folder with a path of about 175 characters.
2. Set up Emscripten and run `scons platform=web target=template_release threads=no`.

On an unchanged build, the last step fails with "The command line is too long." With the fix, the build makes the `.zip` file in `bin`.
