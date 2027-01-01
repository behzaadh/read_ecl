// Tests the parser on small files written here, including damaged ones
#include "read_ecl.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace
{
    int failures = 0;

#define CHECK(condition)                                                            \
    do                                                                              \
    {                                                                               \
        if (!(condition))                                                           \
        {                                                                           \
            std::cerr << __FILE__ << ":" << __LINE__ << ": " << #condition << '\n'; \
            ++failures;                                                             \
        }                                                                           \
    } while (false)

    // Big-endian encoding
    std::string raw(std::uint32_t v)
    {
        return {char(v >> 24), char(v >> 16), char(v >> 8), char(v)};
    }

    std::string integer(std::int32_t v) { return raw(static_cast<std::uint32_t>(v)); }

    std::string real(float v)
    {
        std::uint32_t bits;
        std::memcpy(&bits, &v, sizeof bits);
        return raw(bits);
    }

    std::string dbl(double v)
    {
        std::uint64_t bits;
        std::memcpy(&bits, &v, sizeof bits);
        return raw(std::uint32_t(bits >> 32)) + raw(std::uint32_t(bits));
    }

    std::string record(const std::string &content)
    {
        return integer(std::int32_t(content.size())) + content + integer(std::int32_t(content.size()));
    }

    std::string header(const std::string &keyword, int count, const std::string &type)
    {
        return record(keyword + integer(count) + type);
    }

    std::string ints(const std::string &keyword, const std::vector<int> &values)
    {
        std::string content;
        for (int v : values)
        {
            content += integer(v);
        }
        return header(keyword, int(values.size()), "INTE") + (values.empty() ? "" : record(content));
    }

    READ_ECL parse(const std::string &bytes)
    {
        const char *filename = "test_parser.tmp";
        std::ofstream(filename, std::ios::binary) << bytes;
        READ_ECL result(filename);
        std::remove(filename);
        return result;
    }

    using Row = std::vector<double>;

    void testTypes()
    {
        READ_ECL f = parse(header("INTS    ", 3, "INTE") + record(integer(1) + integer(-2) + integer(INT32_MIN)) + header("REALS   ", 2, "REAL") + record(real(1.5f) + real(-0.25f)) + header("DOUBLES ", 2, "DOUB") + record(dbl(3.141592653589793) + dbl(-1e300)) + header("LOGICALS", 2, "LOGI") + record(integer(-1) + integer(0)) + header("CHARS   ", 2, "CHAR") + record("WOPR    "
                                                                                                                                                                                                                                                                                                                                                                                "A B     ") +
                           header("LONG    ", 2, "C010") + record("ABCDEFGHIJ"
                                                                  "KLM       "));
        CHECK(f.value("INTS", 0) == (Row{1, -2, -2147483648.0}));
        CHECK(f.value("REALS", 0) == (Row{1.5, -0.25}));
        CHECK(f.value("DOUBLES", 0) == (Row{3.141592653589793, -1e300}));
        CHECK(f.value("LOGICALS", 0) == (Row{-1, 0}));
        CHECK(f.name("CHARS", 0) == (std::vector<std::string>{"WOPR    ", "A B     "}));
        CHECK(f.name("LONG", 0) == (std::vector<std::string>{"ABCDEFGHIJ", "KLM       "}));
    }

    void testArraySplitOverRecords()
    {
        // Eclipse writes at most 1000 numbers per record
        std::string first, second;
        for (int i = 0; i < 1000; ++i)
        {
            first += integer(i);
        }
        second = integer(1000) + integer(1001);
        READ_ECL f = parse(header("BIG     ", 1002, "INTE") + record(first) + record(second) + ints("NEXT    ", {7}));
        const Row big = f.value("BIG", 0);
        CHECK(big.size() == 1002);
        CHECK(big.size() == 1002 && big[999] == 999 && big[1001] == 1001);
        CHECK(f.value("NEXT", 0) == Row{7});
    }

    void testEmptyArrays()
    {
        READ_ECL f = parse(ints("EMPTY   ", {}) + header("STARTSOL", 0, "MESS") + ints("NEXT    ", {7}));
        CHECK(f.Data.DATA.count("EMPTY") == 1);
        CHECK(f.value("EMPTY", 0).empty());
        CHECK(f.Data.DATA.count("STARTSOL") == 0);
        CHECK(f.value("NEXT", 0) == Row{7});
    }

    void testRepeatedKeywords()
    {
        // Equal lengths give one row per occurrence, also for a later odd one
        READ_ECL rows = parse(ints("A       ", {1, 2}) + ints("A       ", {3, 4}) + ints("A       ", {5}));
        CHECK(rows.value("A") == (Double2D{{1, 2}, {3, 4}, {5}}));

        // A different length directly after the first is appended to it
        READ_ECL merged = parse(ints("A       ", {1, 2}) + ints("A       ", {3}));
        CHECK(merged.value("A") == (Double2D{{1, 2, 3}}));
    }

    std::string chars(const std::string &keyword, const std::string &content)
    {
        return header(keyword, int(content.size() / 8), "CHAR") + (content.empty() ? "" : record(content));
    }

    // One block of an index file
    std::string indexBlock(const std::string &names, const std::vector<int> &pointers)
    {
        return chars("NAME    ", names) + ints("POINTER ", pointers);
    }

    void testInspecBlocksAreJoined()
    {
        const String2D names{{"PORV    ", "DEPTH   ", "TAB     ", "CON     ", "SWL     ", "SWCR    ", "SWU     ", "SOWCR   "}};
        const Double2D pointers{{1, 2, 3, 4, 5, 6, 7, 8}};
        // The second block is as long as the first, and the third as long as both together
        const std::string blocks = indexBlock("PORV    DEPTH   ", {1, 2}) + indexBlock("TAB     CON     ", {3, 4}) + indexBlock("SWL     SWCR    SWU     SOWCR   ", {5, 6, 7, 8});

        READ_ECL withoutTime = parse(blocks);
        CHECK(withoutTime.name("NAME") == names);
        CHECK(withoutTime.value("POINTER") == pointers);

        // Some INSPEC files have ITIME, with step number -1
        READ_ECL withTime = parse(ints("ITIME   ", {-1, 1, 1, 1990}) + blocks);
        CHECK(withTime.name("NAME") == names);
        CHECK(withTime.value("POINTER") == pointers);
    }

    void testRsspecStepsAreNotJoined()
    {
        // Starts with empty arrays, as some RSSPEC files do. The number of arrays differs per step.
        READ_ECL f = parse(indexBlock("", {}) + ints("ITIME   ", {0, 1, 1, 1990}) + indexBlock("SWAT    ", {1}) + ints("ITIME   ", {1, 1, 2, 1990}) + indexBlock("SWAT    SGAS    ", {2, 3}));
        CHECK(f.value("ITIME").size() == 2);
        CHECK(f.name("NAME") == (String2D{{}, {"SWAT    "}, {"SWAT    ", "SGAS    "}}));
        CHECK(f.value("POINTER") == (Double2D{{}, {1}, {2, 3}}));
    }

    void testRestartStepsAreNotJoined()
    {
        // No wells in the first step, then one well, then two
        READ_ECL f = parse(ints("SEQNUM  ", {1}) + ints("IWEL    ", {}) + chars("ZWEL    ", "") + ints("SEQNUM  ", {2}) + ints("IWEL    ", {10}) + chars("ZWEL    ", "P1      ") + ints("SEQNUM  ", {3}) + ints("IWEL    ", {20, 21}) + chars("ZWEL    ", "P1      P2      "));
        CHECK(f.value("SEQNUM") == (Double2D{{1}, {2}, {3}}));
        CHECK(f.value("IWEL") == (Double2D{{}, {10}, {20, 21}}));
        CHECK(f.name("ZWEL") == (String2D{{}, {"P1      "}, {"P1      ", "P2      "}}));
    }

    void testRestartGridsAreNotJoined()
    {
        // A global grid of three cells and a refinement of two, in two steps
        READ_ECL f = parse(ints("SEQNUM  ", {1}) + ints("PRESSURE", {1, 2, 3}) + ints("PRESSURE", {4, 5}) + ints("SEQNUM  ", {2}) + ints("PRESSURE", {6, 7, 8}) + ints("PRESSURE", {9, 10}));
        CHECK(f.value("PRESSURE") == (Double2D{{1, 2, 3}, {4, 5}, {6, 7, 8}, {9, 10}}));
    }

    void testMissingKeysAndRows()
    {
        READ_ECL f = parse(ints("A       ", {1}) + header("B       ", 1, "CHAR") + record("TEXT    "));
        CHECK(f.value("NONE").empty());
        CHECK(f.value("NONE", 0).empty());
        CHECK(f.value("A", 1).empty());
        CHECK(f.value("A", -1).empty());
        CHECK(f.name("NONE").empty());
        CHECK(f.name("B", 1).empty());
        CHECK(f.name("B", -1).empty());
    }

    void testDamagedFiles()
    {
        const std::string good = ints("GOOD    ", {1, 2});
        const std::string next = ints("BAD     ", {3, 4});

        // Cut at every possible byte: the array before the cut must survive, the partial one must not
        for (std::size_t length = 0; length < next.size(); ++length)
        {
            READ_ECL f = parse(good + next.substr(0, length));
            CHECK(f.Data.DATA.size() == 1);
            CHECK(f.value("GOOD", 0) == (Row{1, 2}));
        }

        const std::vector<std::string> damaged = {
            "this is a text file, not an Eclipse file",
            header("BAD     ", -1, "INTE"),                                        // negative count
            header("BAD     ", INT32_MAX, "DOUB") + record(dbl(1)),                // count beyond the file
            header("BAD     ", 1, "INTE") + record(integer(1) + integer(2)),       // more values than count
            header("BAD     ", 2, "DOUB") + record(integer(1)),                    // partial value
            header("BAD     ", 1, "INTE") + record(""),                            // empty record
            header("BAD     ", 1, "XXXX") + record(integer(1)),                    // unknown type
            header("BAD     ", 1, "INTE") + integer(4) + integer(1) + integer(8),  // markers differ
            header("BAD     ", 1, "INTE") + integer(-4) + integer(1) + integer(-4) // negative record length
        };
        for (const std::string &bytes : damaged)
        {
            READ_ECL f = parse(good + bytes);
            CHECK(f.Data.DATA.size() == 1);
            CHECK(f.Data.HEADER.empty());
            CHECK(f.value("GOOD", 0) == (Row{1, 2}));
        }
    }

    void testEmptyAndMissingFiles()
    {
        CHECK(parse("").Data.DATA.empty());
        CHECK(READ_ECL("no such file").Data.DATA.empty());
    }

} // namespace

int main()
{
    testTypes();
    testArraySplitOverRecords();
    testEmptyArrays();
    testRepeatedKeywords();
    testInspecBlocksAreJoined();
    testRsspecStepsAreNotJoined();
    testRestartStepsAreNotJoined();
    testRestartGridsAreNotJoined();
    testMissingKeysAndRows();
    testDamagedFiles();
    testEmptyAndMissingFiles();
    std::cout << (failures ? "FAILED" : "All parser tests passed") << std::endl;
    return failures ? 1 : 0;
}
