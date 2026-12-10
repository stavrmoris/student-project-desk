# Student Project Desk

The app keeps students, projects, teams, tasks and results. In normal use it saves data to a local SQLite database. With `--sample` it uses sample records in memory.

## How a change works

1. The user enters data in a Qt Widgets form.
2. `desk::ProjectService` finds the records and applies the change to a copy of the app state.
3. `desk::Project` and `desk::Task` check the team, the dates and the status change.
4. `desk::ProjectStore` saves the new state. The service uses the new state after the save succeeds.

## Strategy pattern

The Strategy pattern puts different ways to do a job behind one interface. The client can work with any of them through that interface.

`ProjectService` calls `load` and `save` through a `ProjectStore` reference. `SqliteStore` keeps the data on disk. `MemoryStore` keeps it in memory. The app picks the store at startup. The service calls stay the same because C++ uses virtual functions to select the right implementation.

## Class diagram

![Class diagram of the user interface, model, and data stores](class-diagram.svg)

A filled diamond means ownership. A triangle means inheritance. A dashed arrow shows a dependency or a reference by ID.

## Project rules

- A student can join more than one project. They can join each project only once.
- A task owner must be on the project team. The deadline must be within the project dates.
- A new task needs an owner before work can start. When it is done, add a result, a date and an optional link.
- A project can close after its tasks are done and its result is saved. It needs at least one task.
- Progress is the share of tasks that are done. If there are no tasks, the window says so.

## Storage

A project owns its tasks and its list of team members. A team member points to a student by ID. SQLite holds these links in the `students`, `projects`, `members` and `tasks` tables. The `metadata` table keeps the next ID and the version of the saved state.

The app saves all records in one transaction. This is simple for small student projects and keeps the same IDs. Foreign keys check the links. The version check stops a second window from saving an old copy over new data. If a save fails, the transaction rolls back.

## Tests

`desk_tests` checks project rules, reopening a database, rollback and version conflicts. `window_tests` uses the forms to create a student, finish a task and close a project. Run both with `ctest --test-dir build --output-on-failure`.

## Coverage

Run `sh scripts/coverage.sh` to build the app and measure test coverage. The HTML report is in `build-coverage/report/index.html`. The text summary is in `build-coverage/report/summary.txt`.

The report includes the project code linked to the test programs. It skips `main.cpp`, test code, generated files and Qt libraries.
