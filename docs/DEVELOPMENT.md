# Development

This guide covers building and running the project from source. For user-facing information, see
the [README](../README.md).

## Dependencies

The app is C17 and uses nothing but Windows' own libraries, so all it needs is a compiler:

1. Install [MSYS2](https://www.msys2.org/) in its default location, `C:\msys64`
2. In an MSYS2 terminal, install the CLANG64 toolchain:

   ```bash
   pacman -S --needed mingw-w64-clang-x86_64-clang mingw-w64-clang-x86_64-clang-tools-extra
   ```

3. Copy `src/app/config.default.h` to `src/app/config.h`. Git ignores the copy, so change it as you like

CLANG64 has no clang-tidy, so `tidy.ps1` uses the first one on `PATH`, such as the one from the LLVM installer.

## Building and testing

The scripts run in Windows PowerShell 5.1 or PowerShell 7, from any folder:

```powershell
.\scripts\build.ps1            # builds bin\relwithdebinfo\YaST.exe
.\scripts\build.ps1 release    # small, and without a console window: the one to give to people
.\scripts\build.ps1 debug      # not optimised, and logs more
.\scripts\test.ps1             # builds and runs the tests; takes the same modes
.\scripts\format.ps1           # formats src\ and tests\ in place, or only checks them with --check
.\scripts\tidy.ps1 [file...]   # runs clang-tidy
```

If PowerShell refuses to run them, use `powershell -ExecutionPolicy Bypass -File scripts\build.ps1`.

`bin\release\YaST.exe` is all there is to a release: it contains its icon, its manifest and the flags. It isn't signed,
so SmartScreen may warn about it the first time it runs.

## Running

Football Manager 24 must be running with a save loaded. To work on the app without the game, uncomment
`#define MOCKS_MODE` in `src/app/config.h`: it then shows made-up players, and searches ignore the filters.

The app keeps `options.yaml`, `yast.log` and a `career-*.csv` for each career with favourites in `%LOCALAPPDATA%\YaST`.

## How it fits together

- `src/main.c` runs the message loop, and checks on the game and the options file every second.
- `src/platform` reads the game's memory and queues work from other threads on the main one. Only the main thread
  touches windows.
- `src/app/cache.c` reads every player, club and nation when a save is loaded or moves on.
- `src/app/favourites.c` keeps the favourites and their monthly snapshots, and describes the format of their files.
- `src/app/ui` has the windows. `native-window.c` is what they share: scrolling, sizing, shortcuts and themes.
  `canvas.c` does the drawing, except for the text in edits, which Windows draws. It also has both palettes and the text
  styles. Buttons, edits, drop-downs and the search results are real Windows controls, for the keyboard and screen
  readers. The rows of the best XI and squad depth, and the roles in player info, are only drawn, so they need the mouse.
- Positions and sizes are in units of 1/96 inch, whatever the screen's scale.
- The tests of the windows (such as `tests/player-search.c`) save pictures of them if they are given a directory:
  `bin\relwithdebinfo\player-search-test.exe C:\some\directory`.
- The version is in `src/app/version.h`.
- The icon is drawn once, in `assets/branding/yast.svg`. After changing it, run `assets/branding/generate.sh`, which
  needs `rsvg-convert` and `python3`, and commit the results.
- `src/app/helpers/icons.c` has the outlines of the other icons, taken from their SVG files.
