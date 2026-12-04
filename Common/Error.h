#pragma once

#include <string>

#define ERROR_THROW(id)          Error::geterror(id)
#define ERROR_THROW_IN(id, l, c) Error::geterrorin(id, l, c)

#define ERROR_ENTRY(id, m)       {id, m, {-1, -1}}
#define ERROR_MAXSIZE_MESSAGE    200

namespace Error
{
    struct Entry
    {
        int id;
        char message[ERROR_MAXSIZE_MESSAGE];

        struct Position
        {
            int line;
            int col;
        } inext;
    };

    Entry geterror(int id);
    Entry geterrorin(int id, int line = -1, int col = -1);
    std::string ToString(const Entry& e);
}