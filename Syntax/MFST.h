#pragma once

#include "GRB.h"
#include "../Common/Error.h"
#include "../Common/LT.h"

#include <cstddef>
#include <iosfwd>

namespace MFST
{
    constexpr std::size_t MAX_ERRORS = 3;

    struct AppliedRule
    {
        std::size_t position;
        short rule;
        short chain;
    };

    struct Result
    {
        bool accepted = false;
        AppliedRule* rules = nullptr;
        std::size_t count = 0;
        Error::Entry errors[MAX_ERRORS]{};
        std::size_t error_count = 0;
    };

    Result parse(const LT::LexTable& lt, const GRB::Greibach& gr,
        std::ostream* trace = nullptr);
    void writeRules(const Result& res, const GRB::Greibach& gr, std::ostream& out);
    void Free(Result& res);
}
