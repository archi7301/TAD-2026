#include "stdadx.h"
#include "In.h"

#include <filesystem>
#include <fstream>

namespace In
{
    enum State { Normal, String, Comment };

    static void FillCodeTable(bool code[])
    {
        for (int ch = 'a'; ch <= 'z'; ++ch)
            code[ch] = true;

        for (int ch = '0'; ch <= '9'; ++ch)
            code[ch] = true;

        const char symbols[] = "+-*<>=!~&|():,;'_ \t";
        for (int i = 0; symbols[i] != '\0'; ++i)
            code[static_cast<unsigned char>(symbols[i])] = true;
    }

    static bool IsCommentChar(unsigned char ch)
    {
        // В Windows-1251 буквы Ё и ё находятся отдельно от остальных.
        return (ch >= ' ' && ch <= '~') || ch == '\t' ||
            ch == 0xA8 || ch == 0xB8 || ch >= 0xC0;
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
        if (in.error_count < IN_MAX_ERRORS)
        {
            in.errors[in.error_count] = ERROR_THROW_IN(100, in.lines, col);
            ++in.error_count;
        }
    }

    IN GetIn(const wchar_t* path)
    {
        IN in{};
        in.original_text = ReadFile(path);
        in.text.reserve(in.original_text.size());
        const std::string& raw = in.original_text;

        bool code[256]{};
        FillCodeTable(code);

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
                if (!IsCommentChar(ch))
                    AddError(in, col);
                continue;
            }

            if (state == Normal && ch == '-' && i + 1 < raw.size() && raw[i + 1] == '-')
            {
                state = Comment;
                continue;
            }

            bool allowed = code[ch];
            if (state == String)
                allowed = ch >= ' ' && ch <= '~';

            if (!allowed)
            {
                AddError(in, col);
                continue;
            }

            in.text += raw[i];
            if (ch == '\'')
            {
                if (state == String)
                    state = Normal;
                else
                    state = String;
            }
        }

        return in;
    }
}