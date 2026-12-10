# Test coverage

Measured on macOS with Apple Clang and LLVM on December 10, 2026.
CTest ran both Qt Test suites. All 12 scenarios passed: seven for the model,
service, and SQLite, and five for the user interface.

| Metric | Covered | Total | Coverage |
| --- | ---: | ---: | ---: |
| Lines | 1279 | 1383 | 92.48% |
| Branches | 275 | 372 | 73.92% |
| Functions | 148 | 159 | 93.08% |
| Regions | 914 | 1043 | 87.63% |

| File | Line coverage | Branch coverage |
| --- | ---: | ---: |
| `src/forms.cpp` | 85.32% | 51.00% |
| `src/window.cpp` | 95.98% | 89.34% |
| `src/model.cpp` | 89.25% | 73.96% |
| `src/service.cpp` | 97.20% | 75.00% |
| `src/store.cpp` | 91.53% | 82.61% |

The report measures the app code under `src` linked into the test executables.
It excludes `main.cpp`, the tests, generated code, and Qt libraries.

Run `sh scripts/coverage.sh` from the project folder. The full HTML report is
in `build-coverage/report/index.html`, and the text summary is in
`build-coverage/report/summary.txt`.
