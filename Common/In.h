#pragma once

#include <string>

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
        Error::Entry errors[IN_MAX_ERRORS];
        int error_count = 0;
    };

    IN GetIn(const wchar_t* path);
}