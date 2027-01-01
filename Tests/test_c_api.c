/* Tests the C interface. Compiled as C, so it also checks that the library links from C. */
#include "read_ecl_C.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static int failures = 0;

#define CHECK(condition)                                                    \
    do                                                                      \
    {                                                                       \
        if (!(condition))                                                   \
        {                                                                   \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); \
            ++failures;                                                     \
        }                                                                   \
    } while (0)

/* Sizes in the example files */
#define STEPS 8     /* PARAMS rows in 2D.S0001 */
#define VECTORS 196 /* values per PARAMS row */
#define NAMES 48    /* NAME values in 2D.INSPEC */

static double params[STEPS][VECTORS];
static char names[NAMES][9];

int main(void)
{
    double *rows[STEPS];
    char *strings[NAMES];
    char **nameRows[1];
    double row[VECTORS];
    double dimens[6] = {0};
    int i;

    for (i = 0; i < STEPS; ++i)
    {
        rows[i] = params[i];
    }
    for (i = 0; i < NAMES; ++i)
    {
        strings[i] = names[i];
    }
    nameRows[0] = strings;

    /* Nothing loaded yet: the output is left alone */
    row[0] = 42;
    value1D("PARAMS", 0, row);
    CHECK(row[0] == 42);

    Create_Instance_C("../Examples/2D.S0001");
    value2D("PARAMS", rows);
    CHECK(params[0][0] == 0);
    CHECK(fabs(params[2][0] - 2.52504777908325) < 1e-9);
    CHECK(fabs(params[7][1] - 0.0821355208754540) < 1e-9);

    value1D("PARAMS", 2, row);
    CHECK(memcmp(row, params[2], sizeof row) == 0);

    /* Missing keywords and rows: the output is left alone */
    row[0] = 42;
    value1D("NONE", 0, row);
    value1D("PARAMS", STEPS, row);
    value1D("PARAMS", -1, row);
    CHECK(row[0] == 42);
    value2D("NONE", rows);
    name1D("NONE", 0, strings);
    name2D("NONE", nameRows);
    CHECK(names[0][0] == '\0');

    /* A second file replaces the first */
    Create_Instance_C("../Examples/2D.INSPEC");
    name1D("NAME", 0, strings);
    CHECK(strcmp(names[0], "INTEHEAD") == 0);
    CHECK(strcmp(names[3], "PORV    ") == 0);
    memset(names, 0, sizeof names);
    name2D("NAME", nameRows);
    CHECK(strcmp(names[3], "PORV    ") == 0);

    Create_Instance_C("../Examples/2D.SMSPEC");
    value1D("DIMENS", 0, dimens);
    CHECK(dimens[0] == VECTORS && dimens[1] == 500 && dimens[5] == -1);

    puts(failures ? "FAILED" : "All C interface tests passed");
    return failures ? 1 : 0;
}
