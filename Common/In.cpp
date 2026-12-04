#include "stdadx.h"
#include "In.h"

#include <filesystem>
#include <fstream>

namespace In
{
    enum CharClass { Forbidden, Code, Printable, Cyrillic };
    enum State { Normal, String, Comment };

    static void FillTable(CharClass table[])
    {
        for (int ch = 0x20; ch <= 0x7E; ++ch)
            table[ch] = Printable;

        for (int ch = 'a'; ch <= 'z'; ++ch)
            table[ch] = Code;

        for (int ch = '0'; ch <= '9'; ++ch)
            table[ch] = Code;

        for (const char* ch = "+-*<>=!~&|():,;'_ \t"; *ch; ++ch)
            table[static_cast<unsigned char>(*ch)] = Code;

        // Кириллица Windows-1251 допускается в комментариях.
        table[0xA8] = Cyrillic;
        table[0xB8] = Cyrillic;
        for (int ch = 0xC0; ch <= 0xFF; ++ch)
            table[ch] = Cyrillic;
    }

    static std::string ReadFile(const wchar_t* path)
    {
        std::ifstream file(std::filesystem::path(path), std::ios::binary);
        if (!file)
            throw ERROR_THROW(2);

        std::string text;
        char buffer[4096];
        while (file)
        {
            file.read(buffer, sizeof(buffer));
            text.append(buffer, file.gcount());
        }

        if (file.bad() || !file.eof())
            throw ERROR_THROW(8);

        return text;
    }

    static void AddError(IN& in, int col)
    {
        if (in.errors.size() < IN_MAX_ERRORS)
            in.errors.push_back(ERROR_THROW_IN(100, in.lines, col));
    }

    IN GetIn(const wchar_t* path)
    {
        IN in;
        in.original_text = ReadFile(path);
        in.text.reserve(in.original_text.size());
        const std::string& raw = in.original_text;

        CharClass table[256]{};
        FillTable(table);

        State state = Normal;
        int col = 0;
        for (std::size_t i = 0; i < raw.size(); ++i)
        {
            const unsigned char ch = static_cast<unsigned char>(raw[i]);
            if (ch == '\r')
                continue;

            if (ch == '\n')
            {
                in.text += '\n';
                ++in.lines;
                col = 0;
                state = Normal;
                continue;
            }

            ++col;
            if (state == Comment)
            {
                if (table[ch] == Forbidden)
                    AddError(in, col);
                continue;
            }

            if (state == Normal && ch == '-' && i + 1 < raw.size() && raw[i + 1] == '-')
            {
                state = Comment;
                continue;
            }

            const bool allowed = state == String ? ch >= ' ' && ch <= '~' : table[ch] == Code;
            if (!allowed)
            {
                AddError(in, col);
                continue;
            }

            in.text += raw[i];
            if (ch == '\'')
                state = state == String ? Normal : String;
        }

        return in;
    }
}