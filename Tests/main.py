# Compares the example files with reference values exported from MATLAB (*.mtx)
import sys
import time

import read_ecl4py


def matches(data, key, reference, convert=float):
    """In the reference file, line i holds value i of every row."""
    with open("Examples/" + reference) as f:
        expected = [[convert(x) for x in line.split()] for line in f if line.strip()]

    rows = [list(row) for row in data[key]]
    if convert is str:
        actual = [[x.replace(" ", "") for x in values] for values in zip(*rows)]
        ok = actual == expected
    else:
        actual = [list(values) for values in zip(*rows)]
        ok = [len(v) for v in actual] == [len(v) for v in expected] and all(
            abs(a - e) < 1e-9 for av, ev in zip(actual, expected) for a, e in zip(av, ev))

    print("Successfully read" if ok else "FAILED to read", key)
    return ok


start_time = time.perf_counter()
INIT = read_ecl4py.READ_ECL("Examples/2D.INIT")
INSPEC = read_ecl4py.READ_ECL("Examples/2D.INSPEC")
RSSPEC = read_ecl4py.READ_ECL("Examples/2D.RSSPEC")
S0001 = read_ecl4py.READ_ECL("Examples/2D.S0001")
X0000 = read_ecl4py.READ_ECL("Examples/2D.X0000")
SMSPEC = read_ecl4py.READ_ECL("Examples/2D.SMSPEC")
EGRID = read_ecl4py.READ_ECL("Examples/SPE9.EGRID")
print("Elapsed time:", time.perf_counter() - start_time, "[s]")

# The reference stores true as 1, the Eclipse file as -1
logihead = {"LOGIHEAD": [[x != 0 for x in row] for row in INIT.Data.DATA["LOGIHEAD"]]}

results = [
    matches(S0001.Data.DATA, "PARAMS", "PARAMS.mtx"),
    matches(X0000.Data.DATA, "SWAT", "SWAT.mtx"),
    matches(X0000.Data.DATA, "IWEL", "IWEL.mtx"),
    matches(INIT.Data.DATA, "DX", "DX.mtx"),
    matches(logihead, "LOGIHEAD", "LOGIHEAD.mtx"),
    matches(SMSPEC.Data.DATA, "DIMENS", "DIMENS.mtx"),
    matches(INSPEC.Data.HEADER, "NAME", "NAMES.mtx", str),
    matches(RSSPEC.Data.HEADER, "TYPE", "TYPE.mtx", str),
]
sys.exit(0 if all(results) else 1)
