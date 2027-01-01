# read_ecl
Read binary output data files (such as restart files) from Schlumberger's reservoir simulators, such as Eclipse, Intersect, and Visage.

Got inspired from [this project](https://se.mathworks.com/matlabcentral/fileexchange/47607-read_ecl-m).

It reads unformatted (binary) files such as `.INIT`, `.EGRID`, `.X0000`, `.S0001`, `.SMSPEC`, `.INSPEC` and `.RSSPEC`. Formatted (text) files are not supported.

## Build and test
You need CMake 3.10 or newer and a C++17 compiler.

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

`ctest --test-dir` needs CMake 3.20; with older versions, run `ctest` inside `build`.

| Option | Default | Effect |
| --- | --- | --- |
| `BUILD_SHARED_LIBS` | `OFF` | Build a shared library (DLL) instead of a static one. On Windows, the DLL must be on the `PATH` to run the tests. |
| `BUILD_PY_LIBS` | `OFF` | Build the Python module, see [below](#python) |

## C++
```cpp
#include "read_ecl.h"

READ_ECL restart("2D.X0000");

// Numbers are in DATA, strings in HEADER
const std::vector<double> &swat = restart.Data.DATA.at("SWAT")[0];
const std::vector<std::string> &wells = restart.Data.HEADER.at("ZWEL")[0];
```

- Keywords have no trailing spaces: use `"SWAT"`, not `"SWAT    "`. The strings in `HEADER` do keep them.
- Each keyword has a list of rows. What happens when a keyword occurs again depends on the file:
  - **Files with steps (`.UNRST`, `.RSSPEC`):** every occurrence is a row. If the file has local grid refinements (LGRs), the global grid and each LGR have their own rows, so the row number is not the step number.
  - **`.INSPEC`:** all occurrences are joined into one row, because these files split one list over several arrays.
  - **Other files:** every occurrence is a row. In a summary file, `DATA["PARAMS"][3]` is the fourth time step. Exception: if the second occurrence has a different length than the first, it is appended to the first row.
- All numbers are stored as `double`. For logical values, 0 is false and anything else is true.
- `value()` and `name()` return copies, and an empty result if the keyword or row does not exist.
- Errors are printed to stderr, not thrown. If a file cannot be opened, `Data` is empty. If it is truncated or corrupt, `Data` holds the arrays before the damage.

## C and MATLAB
[read_ecl_C.h](src/read_ecl_C.h) has a C interface. It holds one file at a time, and copies data to buffers that you allocate:

```c
#include "read_ecl_C.h"

double dimens[6];
Create_Instance_C("2D.SMSPEC");
value1D("DIMENS", 0, dimens);
```

The interface cannot report array sizes, so you have to know them in advance. A buffer that is too small is overrun. Strings need 9 bytes each (8 characters and the terminating null).

## Python
Place [pybind11](https://github.com/pybind/pybind11) in `3rdParty/pybind11` and configure with `-DBUILD_PY_LIBS=ON`. This builds the module `read_ecl4py` (`.pyd` on Windows, `.so` on Linux), which must be next to your script or on `PYTHONPATH`.

```python
import read_ecl4py

restart = read_ecl4py.READ_ECL("2D.X0000")
swat = restart.Data.DATA["SWAT"][0]
```

## Performance
Reading the seven files in [Examples](Examples), 3.4 MB in total, takes about 11 ms with MinGW 13.1 (release build, files already in the disk cache). `2D.RSSPEC`, with 488 report steps, takes 7.6 ms of that.
