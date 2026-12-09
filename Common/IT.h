#pragma once

#include <cstddef>
#include <string>

namespace IT // таблица идентификаторов (ТИ)
{
    constexpr std::size_t ID_MAXSIZE = 16;   // максимальная длина идентификатора
    constexpr int    TI_NULLIDX = -1;   // нет элемента ТИ

    enum class ID_DATA_TYPE { NONE, OCTET, TRUTH, STR };
    enum class ID_TYPE { FUNC, PROC, PARAM, RUNE, FLUX, LIB, LITERAL, UNKNOWN };

    struct Entry // строка ТИ
    {
        std::string  name;
        std::string  scope;
        std::string  str;                                // значение строкового литерала
        int          idx_first_LE = TI_NULLIDX;          // индекс первой лексемы в ТЛ
        long long    value = 0;                          // значение (octet, yes = 1, no = 0)
        ID_DATA_TYPE id_data_type = ID_DATA_TYPE::NONE;  // тип данных
        ID_TYPE      id_type = ID_TYPE::UNKNOWN;         // вид идентификатора
    };

    struct IdTable // экземпляр ТИ
    {
        Entry* table = nullptr;
        std::size_t size = 0;
        std::size_t capacity = 0;
    };

    IdTable Create(std::size_t reserve_size = 256);
    void Add(IdTable& idtable, Entry entry);
    void Free(IdTable& idtable);
    const Entry& GetEntry(const IdTable& idtable, int n);

    int IsId(const IdTable& idtable, const std::string& scope, const std::string& name);    // поиск в текущей области
    int FindId(const IdTable& idtable, const std::string& scope, const std::string& name);
    int FindLiteral(const IdTable& idtable, ID_DATA_TYPE type, long long value);
    int FindLiteral(const IdTable& idtable, const std::string& str);
}