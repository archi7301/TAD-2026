#include "stdadx.h"
#include "FST.h"

namespace FST
{
    static bool Match(char rule, char ch)
    {
        switch (rule)
        {
        case LETTER:   return ch >= 'a' && ch <= 'z';
        case DIGIT:    return ch >= '0' && ch <= '9';
        case STR_CHAR: return ch >= ' ' && ch <= '~' && ch != '\'';
        case NONZERO:  return ch >= '1' && ch <= '9';
        default:       return rule == ch;
        }
    }

    bool Run(const FST& fst, const std::string& text)
    {
        int state = 0;
        for (char ch : text)
        {
            std::size_t i = 0;
            while (i < fst.count)
            {
                const Edge& edge = fst.edges[i];
                if (edge.from == state && Match(edge.ch, ch))
                    break;
                ++i;
            }

            if (i == fst.count)
                return false;

            state = fst.edges[i].to;
        }

        return fst.final[state];
    }
}
