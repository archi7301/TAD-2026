#pragma once

#include "../Common/IT.h"
#include "../Common/LT.h"

#include <iosfwd>

bool PolishNotation(int pos, LT::LexTable& lt, IT::IdTable& it);

namespace PN
{
    constexpr char FILL = '#';
    constexpr char CALL = '@';
    constexpr char JUMP_FALSE = '[';
    constexpr char JUMP = ']';

    // Возвращает -1 при успехе или индекс начала ошибочного выражения.
    int Transform(LT::LexTable& lt, IT::IdTable& it, std::ostream* log = nullptr, bool show = true);
    void WriteTable(std::ostream& out, const LT::LexTable& lt);
}
