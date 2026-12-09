#pragma once

#include <string>

using GRBALPHABET = short;

namespace GRB
{
    constexpr short MAX_CHAIN = 6;
    constexpr short MAX_ALT = 13;

    struct Chain
    {
        short size;
        GRBALPHABET symbols[MAX_CHAIN];
    };

    struct Rule
    {
        GRBALPHABET left;
        int error;
        short size;
        Chain chains[MAX_ALT];
    };

    struct Greibach
    {
        short size;
        GRBALPHABET start;
        GRBALPHABET end;
        const Rule* rules;
    };

    Greibach getGreibach();
    short findRule(const Greibach& gr, GRBALPHABET sym);
    short findChain(const Rule& rule, GRBALPHABET tok, short from);
    char symbolChar(GRBALPHABET sym);
    std::string ruleText(const Rule& rule, short alt);
}