# Student Project Desk

This is a desktop app for student projects. It uses C++17, Qt Widgets and SQLite. You can add students, make teams, assign tasks and record the results.

## Build and run

Run these commands from the folder that contains `CMakeLists.txt`.
You need CMake 3.21 or later, a C++17 compiler, and Qt 6.5 or later with Widgets, Sql, Test, and the QSQLITE driver.

### macOS

Install Xcode Command Line Tools and Homebrew. Then run:

```sh
brew install cmake qtbase
cmake -S . -B build -DCMAKE_PREFIX_PATH="$(brew --prefix qtbase)"
cmake --build build --parallel
ctest --test-dir build --output-on-failure
open build/StudentProjectDesk.app
```

To open the app with sample data:

```sh
open -n build/StudentProjectDesk.app --args --sample
```

### Windows

Install Visual Studio 2022 with the **Desktop development with C++** workload and CMake. In the Qt installer, select the **MSVC 2022 64-bit** kit. Open Developer PowerShell for VS 2022 and replace the example Qt path with your installation path.

```powershell
$qt = "C:/Qt/6.8.3/msvc2022_64"
$env:Path = "$qt/bin;$env:Path"
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DCMAKE_PREFIX_PATH="$qt"
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
.\build\Release\StudentProjectDesk.exe
```

To open the app with sample data:

```powershell
.\build\Release\StudentProjectDesk.exe --sample
```

The commands above use Qt from the current PowerShell session. To prepare the built app for another Windows PC, deploy the Qt DLLs and plugins with [windeployqt](https://doc.qt.io/qt-6/windows-deployment.html).

### Linux

Example for Debian 13. Install the Qt development files and the SQLite driver:

```sh
sudo apt update
sudo apt install build-essential cmake qt6-base-dev libqt6sql6-sqlite
cmake -S . -B build
cmake --build build --parallel
ctest --test-dir build --output-on-failure
./build/StudentProjectDesk
```

To open the app with sample data:

```sh
./build/StudentProjectDesk --sample
```

Use a desktop session to open the window. If your Linux distribution ships an older Qt, such as Qt 6.4 in Ubuntu 24.04, install Qt 6.5 or later separately. Add `-DCMAKE_PREFIX_PATH="/path/to/Qt/kit"` to the first CMake command.

### App data

The normal app saves data in `projects.sqlite3` in the folder from `QStandardPaths::AppLocalDataLocation`. Use `--database <file>` to choose another file. Changes made with `--sample` stay in memory until you close the app.

## Build the documentation

Install Doxygen and Graphviz and make sure `doxygen` and `dot` are on your PATH. Run the configure command for your platform again, then run:

```sh
cmake --build build --target docs
```

Open `build/docs/html/index.html` in a browser.

If you edit the [Graphviz diagram source](docs/class-diagram.dot), update the SVG used by the documentation:

```sh
dot -Gbgcolor=white -Tsvg docs/class-diagram.dot -o docs/class-diagram.svg
```


## Coverage on macOS

```sh
sh scripts/coverage.sh
open build-coverage/report/index.html
```

The text summary is in `build-coverage/report/summary.txt`. The [latest coverage report](docs/coverage.md) is also in this repository. The script uses Apple Clang and LLVM from Xcode Command Line Tools.

## Project files

- `src/model.*` - students, projects, tasks and their rules
- `src/service.*` - actions that change or read project data
- `src/store.*` - storage interface, SQLite store and memory store
- `src/window.*` and `src/forms.cpp` - windows and forms
- `tests` - checks for the model, storage and user interface
- `docs/architecture.md` - project overview for Doxygen

Build output, local databases and reports stay on your machine.
