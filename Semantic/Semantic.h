#pragma once

#include <cstddef>

#include "../Common/IT.h"
#include "../Common/LT.h"
#include "../Common/Error.h"

namespace Semantic
{
    struct Result
    {
        Error::Entry* errors = nullptr;
        std::size_t count = 0;
    };

    Result Analyze(LT::LexTable& lt, IT::IdTable& it);
    void Free(Result& res);
}