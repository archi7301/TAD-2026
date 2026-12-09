#pragma once

#include <cstddef>

#include "../Common/In.h"
#include "../Common/LT.h"
#include "../Common/IT.h"
#include "../Common/Error.h"

namespace Lexer
{
    struct LEX
    {
        LT::LexTable lexTable;
        IT::IdTable idTable;
        Error::Entry* errors = nullptr;
        std::size_t count = 0;
        std::size_t capacity = 0;
    };

    LEX Analyze(const In::IN& in);
    void Free(LEX& lex);
}
