# Student Project Desk

This is a desktop app for student projects. It uses C++17, Qt Widgets and SQLite. You can add students, make teams, assign tasks and record the results.

## Run on macOS

Start the app from the project folder. Use sample data to try the app:

```sh
open -n build/StudentProjectDesk.app --args --sample
```

Open the normal app to save your work in SQLite:

```sh
open build/StudentProjectDesk.app
```

Use `--database /path/to/projects.sqlite3` to choose another file. By default the app stores the database in the folder from `QStandardPaths::AppLocalDataLocation`. Changes to sample data stay in memory until you close the app.

## Build and test

You need CMake 3.21 or later, a C++17 compiler and Qt 6.5 or later with Widgets, Sql, Test and the QSQLITE driver. Instal Doxygen and Graphviz to build the docs with diagrams.

### macOS with Homebrew Qt

```sh
cmake -S . -B build -DCMAKE_PREFIX_PATH="$(brew --prefix qtbase)"
cmake --build build
ctest --test-dir build --output-on-failure
cmake --build build --target docs
open build/docs/html/index.html
```

### Windows with MSVC

Open Developer PowerShell for VS. Change the Qt path to match your local setup.

```powershell
cmake -S . -B build -DCMAKE_PREFIX_PATH="C:/Qt/6.x.x/msvc2022_64"
cmake --build build --config Release
$env:Path = "C:\Qt\6.x.x\msvc2022_64\bin;$env:Path"
ctest --test-dir build -C Release --output-on-failure
cmake --build build --target docs
.\build\Release\StudentProjectDesk.exe --sample
```

## Coverage on macOS

```sh
sh scripts/coverage.sh
open build-coverage/report/index.html
```

The text summary is in `build-coverage/report/summary.txt`. The script uses Apple Clang and LLVM from Xcode Command Line Tools.

## Project files

- `src/model.*` - students, projects, tasks and their rules
- `src/service.*` - actions that change or read project data
- `src/store.*` - storage interface, SQLite store and memory store
- `src/window.*` and `src/forms.cpp` - windows and forms
- `tests` - checks for the model, storage and user interface
- `docs/architecture.md` - project overview for Doxygen

Build output, local databases and reports stay on your machine.
