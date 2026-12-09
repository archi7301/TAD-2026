#include "stdadx.h"
#include "LT.h"
#include "Error.h"

#include <limits>
#include <stdexcept>

namespace LT
{
    static const std::size_t max_entries =
        (std::numeric_limits<std::size_t>::max)() / sizeof(Entry);

    static void Reserve(LexTable& lt, std::size_t capacity)
    {
        if (capacity > max_entries)
            throw std::length_error("LT capacity");

        Entry* table = new Entry[capacity];
        for (std::size_t i = 0; i < lt.size; ++i)
            table[i] = lt.table[i];

        delete[] lt.table;
        lt.table = table;
        lt.capacity = capacity;
    }

    LexTable Create(std::size_t reserve_size)
    {
        LexTable lt;
        if (reserve_size != 0)
            Reserve(lt, reserve_size);
        return lt;
    }

    void Add(LexTable& lt, const Entry& entry)
    {
        if (lt.size == lt.capacity)
        {
            // Ссылка entry может указывать на запись из старого массива.
            const Entry copy = entry;
            std::size_t capacity = 1;
            if (lt.capacity > max_entries / 2)
                capacity = max_entries;
            else if (lt.capacity != 0)
                capacity = lt.capacity * 2;

            if (capacity == lt.capacity)
                throw std::length_error("LT capacity");

            Reserve(lt, capacity);
            lt.table[lt.size] = copy;
        }
        else
            lt.table[lt.size] = entry;

        ++lt.size;
    }

    void Free(LexTable& lt)
    {
        delete[] lt.table;
        lt = LexTable{};
    }

    const Entry& GetEntry(const LexTable& lt, int n)
    {
        if (n < 0 || static_cast<std::size_t>(n) >= lt.size)
            throw ERROR_THROW(0);

        return lt.table[n];
    }
}
