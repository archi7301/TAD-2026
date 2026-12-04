#pragma once

#include "stdadx.h"
#include "Error.h"

#ifdef IN
#undef IN
#endif

#define IN_MAX_ERRORS 10

namespace In
{
    struct IN
    {
        std::string original_text;
        std::string text;
        int lines = 1;
        std::vector<Error::Entry> errors;
    };

    IN GetIn(const wchar_t* path);
}