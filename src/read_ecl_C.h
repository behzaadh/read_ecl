#ifndef READ_ECL_C_H
#define READ_ECL_C_H

/**
 * @file
 * C interface, for example for MATLAB's loadlibrary.
 *
 * One file is loaded at a time. Call Create_Instance_C() first, then copy arrays
 * out with the functions below. The caller allocates all output buffers, so the
 * array sizes must be known in advance. If nothing is loaded, or the keyword or
 * row does not exist, the output is left unchanged.
 *
 * "Row" means one occurrence of a keyword in the file, such as one time step.
 * The interface is not thread-safe.
 */

#if defined(__cplusplus)
extern "C"
{
#endif

    /** Loads a file, replacing the one loaded before. */
    void Create_Instance_C(const char *filename);

    /**
     * Copies all rows of a numeric keyword to data[row][i].
     * Each data[row] needs room for as many values as the first row has; longer rows
     * are cut to that length, and shorter rows leave the remaining values unchanged.
     */
    void value2D(const char *key, double **data);

    /** Copies row @p col (zero-based) of a numeric keyword to data[i]. */
    void value1D(const char *key, int col, double *data);

    /**
     * Copies all rows of a character keyword to data[row][i], with the same row
     * lengths as value2D(). Strings are null-terminated and keep their trailing
     * spaces: each needs 9 bytes for type CHAR, or nn + 1 bytes for type C0nn.
     */
    void name2D(const char *key, char ***data);

    /** Copies row @p col (zero-based) of a character keyword to data[i]. See name2D() for string sizes. */
    void name1D(const char *key, int col, char **data);

#if defined(__cplusplus)
}
#endif

#endif // READ_ECL_C_H
