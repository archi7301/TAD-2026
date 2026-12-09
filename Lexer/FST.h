#pragma once

#include <cstddef>
#include <string>

namespace FST
{
    constexpr char LETTER = '\x01';
    constexpr char DIGIT = '\x02';
    constexpr char STR_CHAR = '\x03';
    constexpr char NONZERO = '\x04';

    struct Edge
    {
        int from;
        char ch;
        int to;
    };

    struct FST
    {
        const Edge* edges;
        std::size_t count;
        const bool* final;
    };

    bool Run(const FST& fst, const std::string& text);
}
