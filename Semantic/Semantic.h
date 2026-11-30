#pragma once

#include "../Common/IT.h"
#include "../Common/LT.h"
#include "../Common/Error.h"

#include <vector>

namespace Semantic
{
    std::vector<Error::Entry> Analyze(LT::LexTable& lt, IT::IdTable& it);
}