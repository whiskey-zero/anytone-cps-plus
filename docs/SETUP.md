# Build setup (Windows)

This fork targets the **Anytone AT-D878UV II, firmware 4.00**. The machine is now configured
and verified with:

- **Qt 6.12.0 MinGW 64-bit** at `C:\Qt\6.12.0\mingw_64`
- **MinGW 13.1.0** at `C:\Qt\Tools\mingw1310_64`
- **Ninja** at `C:\Qt\Tools\Ninja`
- **CMake 4.5.1** at `C:\Program Files\CMake\bin\cmake.exe`
- Qt SerialPort add-on (see below if it ever goes missing)

## Build

The simplest way — no PATH fiddling:

```powershell
powershell -ExecutionPolicy Bypass -File .\build.ps1
```

That configures with Ninja, builds the GUI plus headless tools, and runs the self-tests, including
`codeplug-diff --self-test`, `xml-roundtrip-test`, `optional-offsets-test`,
`offset-symmetry-test`, `nearby-repeaters-test` and `settings-test`.

GUI executable:

```
build\desktop\anytone-cps.exe
```

Headless tools in `build\tests\`:

```powershell
.\build\tests\codeplug-diff.exe --self-test
.\build\tests\codeplug-diff.exe old.atd new.atd
.\build\tests\serial-peek.exe COM3 4840000
.\build\tests\xml-roundtrip-test.exe fixtures\baseline\radio-read.atd
.\build\tests\offset-symmetry-test.exe 12   # optional seed count; default is 3
```

`windeployqt` runs automatically after the GUI links, so the DLLs are already copied next to the
executable.

## What went wrong originally (and how it was fixed)

1. The project's `CMakeLists.txt` was hard-coded to `C:/Qt/6.10.2/msvc2022_64`, but Qt 6.12.0
   **MinGW** was installed. It now uses a `QT_PREFIX` cache variable defaulting to
   `C:/Qt/6.12.0/mingw_64/lib/cmake`.
2. Qt SerialPort was not installed. It was added with the Qt Maintenance Tool:

   ```powershell
   & 'C:\Qt\MaintenanceTool.exe' install 'qt.qt6.6120.addons.qtserialport' `
       --confirm-command --accept-licenses --accept-obligations --default-answer
   ```

3. A stale `build/` directory had been configured with the Visual Studio 2026 generator.
   It was removed and recreated with `-G Ninja`. `build.ps1` does the right thing from scratch.

If you ever switch Qt versions or compilers, delete `build\` first and update `QT_PREFIX` in
`CMakeLists.txt` (or pass `-DQT_PREFIX=...`).

## Safety rules for radio I/O

- Always read the radio and save a `.atd` **plus a raw `.bin` dump** before any write.
- Never write a partially validated codeplug. The upstream changelog documents a case where a
  malformed talk-group index table froze a radio until the battery was removed.
- Prefer selective region writes (the GUI already does this) over full-image writes.
- Test new codeplugs against the community emulator before writing to hardware where possible.
