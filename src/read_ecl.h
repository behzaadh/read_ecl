#ifndef READ_ECL_H
#define READ_ECL_H

#include <cstddef>
#include <map>
#include <memory>
#include <string>
#include <vector>

using BYTE = unsigned char;
using Int1D = std::vector<int>;
using Double1D = std::vector<double>;
using Double2D = std::vector<std::vector<double>>;
using String2D = std::vector<std::vector<std::string>>;

/**
 * @brief Everything read from one file, indexed by keyword.
 *
 * Keywords are stored without spaces ("SWAT", not "SWAT    "). Each keyword maps
 * to a list of rows. What happens when a keyword occurs again depends on the file:
 *
 * - Files with steps (UNRST, recognized by SEQNUM, and RSSPEC): every occurrence is
 *   a row. If the file has local grid refinements (LGRs), the global grid and each
 *   LGR have their own rows, so the row number is not the step number.
 * - INSPEC files: all occurrences are joined into one row, because these files split
 *   one list over several arrays.
 * - Other files: every occurrence is a row, so DATA["PARAMS"][3][0] is the first
 *   value of the fourth PARAMS. Exception: while a keyword still has a single row,
 *   an occurrence of a different length is appended to that row.
 */
struct SLB_DATA
{
    std::map<std::string, Double2D> DATA;   ///< INTE, REAL, DOUB and LOGI arrays, all as double (LOGI: 0 is false)
    std::map<std::string, String2D> HEADER; ///< CHAR and C0nn arrays, padded with spaces as in the file
};

/**
 * @class READ_ECL
 * @brief Reads an unformatted (binary, big-endian) Eclipse output file.
 *
 * The whole file is read by the constructor; the results are in #Data.
 *
 * Errors are reported on stderr, not thrown. If the file cannot be opened, #Data
 * is empty. If the file is truncated or corrupt, #Data holds the arrays that
 * precede the damage.
 */
class READ_ECL
{
public:
    /// Reads @p filename into #Data.
    READ_ECL(const std::string &filename);

    /// Returns a copy of all rows of a numeric keyword; empty if the keyword is missing.
    Double2D value(const std::string &key);

    /// Returns a copy of row @p col (zero-based); empty if the keyword or row is missing.
    std::vector<double> value(const std::string &key, int col);

    /// Returns a copy of all rows of a character keyword; empty if the keyword is missing.
    String2D name(const std::string &key);

    /// Returns a copy of row @p col (zero-based); empty if the keyword or row is missing.
    std::vector<std::string> name(const std::string &key, int col);

    /// Prints a numeric keyword to stdout, one line per row.
    void printVector(const std::string &key);

    /// The file contents. Prefer this over value() and name() to avoid copies.
    SLB_DATA Data;

    /// Reads @p filename into the shared instance used by the C interface,
    /// replacing the file that was loaded before.
    static void CreateInstance(const std::string &filename);

    /// Returns the shared instance, or nullptr before the first CreateInstance().
    static std::shared_ptr<READ_ECL> getInstance();

private:
    static std::shared_ptr<READ_ECL> _instance;
};

#endif // READ_ECL_H
