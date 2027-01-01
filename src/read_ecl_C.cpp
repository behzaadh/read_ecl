#include "read_ecl_C.h"
#include "read_ecl.h"

#include <algorithm>
#include <cstring>

namespace
{

    // Finds the rows of a keyword in the loaded file, or nullptr
    template <typename Map>
    const typename Map::mapped_type *findRows(Map SLB_DATA::*member, const char *key)
    {
        const auto instance = READ_ECL::getInstance();
        if (!instance)
        {
            return nullptr;
        }
        // The static instance keeps the data alive after the local pointer is gone
        const Map &map = instance->Data.*member;
        const auto it = map.find(key);
        return it == map.end() ? nullptr : &it->second;
    }

    void copyValue(double &to, double from) { to = from; }
    void copyValue(char *to, const std::string &from) { std::strcpy(to, from.c_str()); }

    template <typename Rows, typename Out>
    void copyAll(const Rows *rows, Out **data)
    {
        if (!rows)
        {
            return;
        }
        for (std::size_t i = 0; i < rows->size(); ++i)
        {
            const std::size_t cols = std::min((*rows)[0].size(), (*rows)[i].size());
            for (std::size_t j = 0; j < cols; ++j)
            {
                copyValue(data[i][j], (*rows)[i][j]);
            }
        }
    }

    template <typename Rows, typename Out>
    void copyRow(const Rows *rows, int col, Out *data)
    {
        if (!rows || col < 0 || static_cast<std::size_t>(col) >= rows->size())
        {
            return;
        }
        const auto &row = (*rows)[col];
        for (std::size_t i = 0; i < row.size(); ++i)
        {
            copyValue(data[i], row[i]);
        }
    }

} // namespace

void Create_Instance_C(const char *filename)
{
    READ_ECL::CreateInstance(filename);
}

void value2D(const char *key, double **data)
{
    copyAll(findRows(&SLB_DATA::DATA, key), data);
}

void value1D(const char *key, int col, double *data)
{
    copyRow(findRows(&SLB_DATA::DATA, key), col, data);
}

void name2D(const char *key, char ***data)
{
    copyAll(findRows(&SLB_DATA::HEADER, key), data);
}

void name1D(const char *key, int col, char **data)
{
    copyRow(findRows(&SLB_DATA::HEADER, key), col, data);
}
