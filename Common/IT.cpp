#include "IT.h"
#include "Error.h"
#include <limits>
#include <stdexcept>
#include <utility>

namespace IT
{
    static const std::size_t max_entries =
        (std::numeric_limits<std::size_t>::max)() / sizeof(Entry);

    static void Reserve(IdTable& it, std::size_t capacity)
    {
        if (capacity > max_entries)
            throw std::length_error("IT capacity");

        Entry* table = new Entry[capacity];
        for (std::size_t i = 0; i < it.size; ++i)
            table[i] = std::move(it.table[i]);

        delete[] it.table;
        it.table = table;
        it.capacity = capacity;
    }

    IdTable Create(std::size_t reserve_size)
    {
        IdTable it;
        if (reserve_size != 0)
            Reserve(it, reserve_size);
        return it;
    }

    void Add(IdTable& it, Entry entry)
    {
        if (it.size == it.capacity)
        {
            std::size_t capacity = 1;
            if (it.capacity > max_entries / 2)
                capacity = max_entries;
            else if (it.capacity != 0)
                capacity = it.capacity * 2;

            if (capacity == it.capacity)
                throw std::length_error("IT capacity");

            Reserve(it, capacity);
        }

        it.table[it.size] = std::move(entry);
        ++it.size;
    }

    void Free(IdTable& it)
    {
        delete[] it.table;
        it = IdTable{};
    }

    const Entry& GetEntry(const IdTable& idtable, int n)
    {
        if (n < 0 || static_cast<std::size_t>(n) >= idtable.size)
            throw ERROR_THROW(0);

        return idtable.table[n];
    }

    int IsId(const IdTable& idtable, const std::string& scope, const std::string& name)
    {
        for (std::size_t i = 0; i < idtable.size; ++i)
        {
            const Entry& entry = idtable.table[i];
            if (entry.scope == scope && entry.name == name)
                return static_cast<int>(i);
        }

        return TI_NULLIDX;
    }

    int FindId(const IdTable& idtable, const std::string& scope, const std::string& name)
    {
        std::string curr_scope = scope;
        while (true)
        {
            int idx = IsId(idtable, curr_scope, name);
            if (idx != TI_NULLIDX)
                return idx;

            if (curr_scope.empty())
                break;

            std::size_t pos = curr_scope.rfind('/');
            if (pos == std::string::npos)
                curr_scope.clear();
            else
                curr_scope.erase(pos);
        }

        return TI_NULLIDX;
    }

    int FindLiteral(const IdTable& idtable, ID_DATA_TYPE type, long long value)
    {
        for (std::size_t i = 0; i < idtable.size; ++i)
        {
            const Entry& entry = idtable.table[i];
            if (entry.id_data_type == type && entry.value == value && entry.id_type == ID_TYPE::LITERAL)
                return static_cast<int>(i);
        }
        return TI_NULLIDX;
    }

    int FindLiteral(const IdTable& idtable, const std::string& str)
    {
        for (std::size_t i = 0; i < idtable.size; ++i)
        {
            const Entry& entry = idtable.table[i];
            if (entry.id_data_type == ID_DATA_TYPE::STR && entry.str == str && entry.id_type == ID_TYPE::LITERAL)
                return static_cast<int>(i);
        }
        return TI_NULLIDX;
    }
}