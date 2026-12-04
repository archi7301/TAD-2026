#pragma once

#include "../Common/IT.h"
#include "../Common/LT.h"

#include <iosfwd>

bool PolishNotation(int lexPos, LT::LexTable& lexTable, IT::IdTable& idTable);

namespace PN
{
    constexpr char FILL = '#';
    constexpr char CALL = '@';
    constexpr char JUMP_FALSE = '[';
    constexpr char JUMP = ']';

    // Возвращает -1 при успехе или индекс начала ошибочного выражения.
    int Transform(LT::LexTable& lexTable, IT::IdTable& idTable, std::ostream* log = nullptr);
}
