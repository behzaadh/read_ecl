#include "read_ecl.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <utility>

/*
 * File layout: a sequence of Fortran records, each enclosed by its length in
 * bytes (4-byte integer) before and after. All numbers are big-endian.
 *
 *   header record   | 16 | keyword (8 chars) | count (int) | type (4 chars) | 16 |
 *   data records    | n  | n bytes of values | n |     repeated until count is reached
 */

namespace
{

    constexpr std::size_t MARKER_SIZE = 4;  // record length before/after each record
    constexpr std::size_t HEADER_SIZE = 16; // keyword + count + type

    std::uint32_t decodeUInt(const BYTE *p)
    {
        return (std::uint32_t(p[0]) << 24) | (std::uint32_t(p[1]) << 16) | (std::uint32_t(p[2]) << 8) | std::uint32_t(p[3]);
    }

    std::int32_t decodeInt(const BYTE *p)
    {
        return static_cast<std::int32_t>(decodeUInt(p));
    }

    float decodeReal(const BYTE *p)
    {
        const std::uint32_t bits = decodeUInt(p);
        float value;
        std::memcpy(&value, &bits, sizeof value);
        return value;
    }

    double decodeDouble(const BYTE *p)
    {
        const std::uint64_t bits = (std::uint64_t(decodeUInt(p)) << 32) | decodeUInt(p + 4);
        double value;
        std::memcpy(&value, &bits, sizeof value);
        return value;
    }

    std::vector<BYTE> readFile(const std::string &filename)
    {
        std::ifstream file(filename, std::ios::binary | std::ios::ate);
        if (!file.is_open())
        {
            std::cerr << "failed to open " << filename << '\n';
            return {};
        }

        const std::streamoff size = file.tellg();
        if (size <= 0)
        {
            return {};
        }

        std::vector<BYTE> bytes(static_cast<std::size_t>(size));
        file.seekg(0, std::ios::beg);
        file.read(reinterpret_cast<char *>(bytes.data()), size);
        bytes.resize(static_cast<std::size_t>(file.gcount()));
        return bytes;
    }

    // Steps through the records of a file, checking every length against the file size
    class RecordReader
    {
    public:
        explicit RecordReader(const std::vector<BYTE> &bytes) : _bytes(bytes) {}

        std::size_t remaining() const { return _bytes.size() - _pos; }

        // Returns the next record's contents, sets its size and moves past it
        const BYTE *next(std::size_t &size)
        {
            if (remaining() < 2 * MARKER_SIZE)
            {
                throw std::runtime_error("unexpected end of file");
            }
            const BYTE *record = _bytes.data() + _pos;
            size = decodeUInt(record);
            if (size > remaining() - 2 * MARKER_SIZE)
            {
                throw std::runtime_error("unexpected end of file");
            }
            if (decodeUInt(record + MARKER_SIZE + size) != size)
            {
                throw std::runtime_error("mismatched record markers");
            }
            _pos += size + 2 * MARKER_SIZE;
            return record + MARKER_SIZE;
        }

    private:
        const std::vector<BYTE> &_bytes;
        std::size_t _pos = 0;
    };

    // Bytes per value for a type such as INTE or CHAR; 0 if the type holds no values
    std::size_t elementSize(const BYTE *type)
    {
        switch (type[0])
        {
        case 'I':
        case 'L':
        case 'R':
            return 4;
        case 'D':
            return 8;
        case 'C':
            // CHAR is 8 characters, C0nn is nn characters
            if (type[1] == '0' && type[2] >= '0' && type[2] <= '9' && type[3] >= '0' && type[3] <= '9')
            {
                return (type[2] - '0') * 10 + (type[3] - '0');
            }
            return 8;
        default:
            return 0;
        }
    }

    // Reads the data records of one array, passing each value's address to append
    template <typename T, typename Append>
    std::vector<T> readValues(RecordReader &reader, std::size_t count, std::size_t width, Append append)
    {
        std::vector<T> values;
        // A corrupt count must not cause a huge allocation
        values.reserve(width ? std::min(count, reader.remaining() / width) : 0);

        while (values.size() < count)
        {
            std::size_t size = 0;
            const BYTE *record = reader.next(size);
            if (width == 0 || size == 0 || size % width != 0 || size / width > count - values.size())
            {
                throw std::runtime_error("unexpected record length");
            }
            for (const BYTE *p = record; p != record + size; p += width)
            {
                append(values, p);
            }
        }
        return values;
    }

    // What to do with a keyword that occurs again
    enum class Repeat
    {
        NewRow,             // the file has steps, and joining would mix them
        Join,               // the file splits one list over several arrays
        JoinIfLengthDiffers // other files
    };

    // Decides from the arrays read so far. The keywords used here precede the first repeated array.
    Repeat repeatRule(const SLB_DATA &data)
    {
        // SEQNUM starts each step of a multi-step restart file
        if (data.DATA.count("SEQNUM"))
        {
            return Repeat::NewRow;
        }
        // ITIME starts with the step number in a restart index (RSSPEC). In an
        // init index (INSPEC) it is -1, or there is no ITIME.
        const auto itime = data.DATA.find("ITIME");
        if (itime != data.DATA.end() && !itime->second[0].empty() && itime->second[0][0] >= 0)
        {
            return Repeat::NewRow;
        }
        // Only index files have POINTER
        return data.DATA.count("POINTER") ? Repeat::Join : Repeat::JoinIfLengthDiffers;
    }

    // Adds one occurrence of a keyword; see SLB_DATA for the rule
    template <typename T>
    void store(std::map<std::string, std::vector<std::vector<T>>> &data, const std::string &keyword,
               std::vector<T> &&values, Repeat repeat)
    {
        auto &rows = data[keyword];
        const bool join = repeat == Repeat::Join || (repeat == Repeat::JoinIfLengthDiffers && rows.size() == 1 && rows[0].size() != values.size());
        if (join && !rows.empty())
        {
            rows[0].insert(rows[0].end(), values.begin(), values.end());
        }
        else
        {
            rows.push_back(std::move(values));
        }
    }

    void readArray(RecordReader &reader, SLB_DATA &data)
    {
        std::size_t size = 0;
        const BYTE *header = reader.next(size);
        if (size != HEADER_SIZE)
        {
            throw std::runtime_error("not an unformatted Eclipse file, or corrupt header");
        }

        std::string keyword(reinterpret_cast<const char *>(header), 8);
        keyword.erase(std::remove(keyword.begin(), keyword.end(), ' '), keyword.end());

        const std::int32_t signedCount = decodeInt(header + 8);
        if (signedCount < 0)
        {
            throw std::runtime_error("negative array size for " + keyword);
        }
        const std::size_t count = static_cast<std::size_t>(signedCount);
        const BYTE *type = header + 12;
        const std::size_t width = elementSize(type);

        const Repeat repeat = repeatRule(data);

        using Doubles = std::vector<double>;
        using Strings = std::vector<std::string>;

        switch (type[0])
        {
        case 'L': // Logical is stored as an integer
        case 'I':
            store(data.DATA, keyword, readValues<double>(reader, count, width, [](Doubles &v, const BYTE *p)
                                                         { v.push_back(decodeInt(p)); }),
                  repeat);
            break;
        case 'R':
            store(data.DATA, keyword, readValues<double>(reader, count, width, [](Doubles &v, const BYTE *p)
                                                         { v.push_back(decodeReal(p)); }),
                  repeat);
            break;
        case 'D':
            store(data.DATA, keyword, readValues<double>(reader, count, width, [](Doubles &v, const BYTE *p)
                                                         { v.push_back(decodeDouble(p)); }),
                  repeat);
            break;
        case 'C':
            store(data.HEADER, keyword, readValues<std::string>(reader, count, width, [width](Strings &v, const BYTE *p)
                                                                { v.emplace_back(reinterpret_cast<const char *>(p), width); }),
                  repeat);
            break;
        default: // MESS has no values
            if (count > 0)
            {
                throw std::runtime_error("unknown data type for " + keyword);
            }
            break;
        }
    }

    template <typename T>
    const std::vector<std::vector<T>> *findRows(const std::map<std::string, std::vector<std::vector<T>>> &data,
                                                const std::string &key)
    {
        const auto it = data.find(key);
        if (it == data.end())
        {
            std::cerr << "Could not find " << key << '\n';
            return nullptr;
        }
        return &it->second;
    }

    template <typename T>
    std::vector<T> copyRow(const std::map<std::string, std::vector<std::vector<T>>> &data,
                           const std::string &key, int col)
    {
        const auto *rows = findRows(data, key);
        if (!rows)
        {
            return {};
        }
        if (col < 0 || static_cast<std::size_t>(col) >= rows->size())
        {
            std::cerr << "Index " << col << " is out of range for " << key << '\n';
            return {};
        }
        return (*rows)[col];
    }

} // namespace

std::shared_ptr<READ_ECL> READ_ECL::_instance;

READ_ECL::READ_ECL(const std::string &filename)
{
    const std::vector<BYTE> bytes = readFile(filename);
    RecordReader reader(bytes);
    try
    {
        while (reader.remaining() > 0)
        {
            readArray(reader, Data);
        }
    }
    catch (const std::runtime_error &error)
    {
        std::cerr << filename << ": " << error.what() << "; the rest of the file is ignored\n";
    }
}

Double2D READ_ECL::value(const std::string &key)
{
    const Double2D *rows = findRows(Data.DATA, key);
    return rows ? *rows : Double2D();
}

std::vector<double> READ_ECL::value(const std::string &key, int col)
{
    return copyRow(Data.DATA, key, col);
}

String2D READ_ECL::name(const std::string &key)
{
    const String2D *rows = findRows(Data.HEADER, key);
    return rows ? *rows : String2D();
}

std::vector<std::string> READ_ECL::name(const std::string &key, int col)
{
    return copyRow(Data.HEADER, key, col);
}

void READ_ECL::printVector(const std::string &key)
{
    const Double2D *rows = findRows(Data.DATA, key);
    if (!rows)
    {
        return;
    }
    for (const auto &row : *rows)
    {
        for (double v : row)
        {
            std::cout << v << " ";
        }
        std::cout << '\n';
    }
    std::cout.flush();
}

void READ_ECL::CreateInstance(const std::string &filename)
{
    _instance = std::make_shared<READ_ECL>(filename);
}

std::shared_ptr<READ_ECL> READ_ECL::getInstance()
{
    return _instance;
}
