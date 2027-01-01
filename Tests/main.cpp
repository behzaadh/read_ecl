// Compares the example files with reference values exported from MATLAB (*.mtx)
#include "read_ecl.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iostream>
#include <string>

namespace
{

    const std::string EXAMPLES = "../Examples/";

    bool same(double expected, double actual)
    {
        return std::fabs(expected - actual) < 1.0e-9;
    }

    bool same(const std::string &expected, std::string actual)
    {
        actual.erase(std::remove(actual.begin(), actual.end(), ' '), actual.end());
        return expected == actual;
    }

    // In the reference file, line i holds value i of every row. Returns false on any difference.
    template <typename Map>
    bool matches(const Map &data, const std::string &key, const std::string &reference)
    {
        const auto it = data.find(key);
        if (it == data.end() || it->second.empty() || it->second[0].empty())
        {
            std::cerr << key << ": not found in the Eclipse file\n";
            return false;
        }
        std::ifstream file(EXAMPLES + reference);
        if (!file.is_open())
        {
            std::cerr << key << ": unable to open " << reference << '\n';
            return false;
        }

        const auto &rows = it->second;
        typename Map::mapped_type::value_type::value_type expected;
        for (std::size_t i = 0; i < rows[0].size(); ++i)
        {
            for (std::size_t j = 0; j < rows.size(); ++j)
            {
                if (!(file >> expected))
                {
                    std::cerr << key << ": " << reference << " has too few values\n";
                    return false;
                }
                if (!same(expected, rows[j].at(i)))
                {
                    std::cerr << key << ": row " << j << ", value " << i << " is " << rows[j][i]
                              << ", expected " << expected << '\n';
                    return false;
                }
            }
        }
        if (file >> expected)
        {
            std::cerr << key << ": " << reference << " has too many values\n";
            return false;
        }
        std::cout << "Successfully read " << key << '\n';
        return true;
    }

} // namespace

int main()
{
    const auto begin = std::chrono::steady_clock::now();
    const READ_ECL INIT(EXAMPLES + "2D.INIT");
    const READ_ECL INSPEC(EXAMPLES + "2D.INSPEC");
    const READ_ECL RSSPEC(EXAMPLES + "2D.RSSPEC");
    const READ_ECL S0001(EXAMPLES + "2D.S0001");
    const READ_ECL SMSPEC(EXAMPLES + "2D.SMSPEC");
    const READ_ECL X0000(EXAMPLES + "2D.X0000");
    const READ_ECL EGRID(EXAMPLES + "SPE9.EGRID");
    const auto end = std::chrono::steady_clock::now();
    std::cout << "Time elapsed = "
              << std::chrono::duration_cast<std::chrono::milliseconds>(end - begin).count() << " [ms]\n";

    bool ok = true;
    ok &= matches(S0001.Data.DATA, "PARAMS", "PARAMS.mtx");
    ok &= matches(X0000.Data.DATA, "SWAT", "SWAT.mtx");
    ok &= matches(X0000.Data.DATA, "IWEL", "IWEL.mtx");
    ok &= matches(INIT.Data.DATA, "DX", "DX.mtx");
    ok &= matches(SMSPEC.Data.DATA, "DIMENS", "DIMENS.mtx");
    ok &= matches(INSPEC.Data.HEADER, "NAME", "NAMES.mtx");
    ok &= matches(RSSPEC.Data.HEADER, "TYPE", "TYPE.mtx");

    // The reference stores true as 1, the Eclipse file as -1
    READ_ECL logihead = INIT;
    for (auto &row : logihead.Data.DATA["LOGIHEAD"])
    {
        for (double &v : row)
        {
            v = v != 0;
        }
    }
    ok &= matches(logihead.Data.DATA, "LOGIHEAD", "LOGIHEAD.mtx");

    // SPE9 is a 24 x 25 x 15 grid: 8 corner depths per cell, 6 values per pillar
    const auto &grid = EGRID.Data.DATA;
    if (!grid.count("ZCORN") || grid.at("ZCORN")[0].size() != 8u * 24 * 25 * 15 || !grid.count("COORD") || grid.at("COORD")[0].size() != 6u * 25 * 26)
    {
        std::cerr << "SPE9.EGRID: wrong ZCORN or COORD size\n";
        ok = false;
    }

    return ok ? 0 : 1;
}
