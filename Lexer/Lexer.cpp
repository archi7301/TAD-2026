#include "Lexer.h"
#include "FST.h"
#include "../Common/Bytecode.h"

#include <limits>
#include <stdexcept>
#include <string>
#include <utility>

namespace Lexer
{
    struct Token
    {
        std::string text;
        int line;
        int pos;
    };

    struct Cursor
    {
        std::size_t index{};
        int line{ 1 };
        int pos{ 1 };
    };

    struct Rule
    {
        const char* text;
        char lex;
        char attr = LT::ATTR_NONE;
    };

    static const Rule words[] = {
        { "summon", LEX_SUMMON },
        { "lore", LEX_LORE },
        { "spell", LEX_SPELL },
        { "ritual", LEX_RITUAL },
        { "open", LEX_OPEN },
        { "close", LEX_CLOSE },
        { "rune", LEX_RUNE },
        { "flux", LEX_FLUX },
        { "chant", LEX_CHANT },
        { "listen", LEX_LISTEN },
        { "when", LEX_WHEN },
        { "then", LEX_THEN },
        { "else", LEX_ELSE },
        { "cycle", LEX_CYCLE },
        { "until", LEX_UNTIL },
        { "octet", LEX_OCTET, LT::ATTR_OCTET },
        { "truth", LEX_TRUTH, LT::ATTR_TRUTH },
        { "yes", LEX_YES },
        { "no", LEX_NO },
        { "|", LEX_FUSE },
        { "&", LEX_MASK },
        { "~", LEX_FLIP },
        { ";", LEX_SEMICOLON },
        { ",", LEX_COMMA },
        { "(", LEX_LEFTHESIS },
        { ")", LEX_RIGHTHESIS },
        { ":", LEX_COLON },
        { "=", LEX_EQUALS },
        { "+", LEX_PLUS },
        { "-", LEX_MINUS },
        { "*", LEX_STAR },
        { "<", LEX_LEFT_ANGLE_BRACKET },
        { ">", LEX_RIGHT_ANGLE_BRACKET },
        { "->", LEX_RIGHT_ARROW },
        { "<-", LEX_LEFT_ARROW },
        { "~>", LEX_TILDE_ARROW },
        { "==", LEX_EQUAL },
        { "!=", LEX_NOT_EQUAL },
    };

    static const FST::Edge id_edges[] = {
        { 0, FST::LETTER, 1 },{ 1, FST::LETTER, 1 },
        { 1, FST::DIGIT, 1 },{ 1, '_', 1 }
    };
    static const bool id_end[] = { false, true };

    static const FST::Edge num_edges[] = {
        { 0, '0', 1 },{ 0, FST::NONZERO, 2 },{ 2, FST::DIGIT, 2 }
    };
    static const bool num_end[] = { false, true, true };

    static const FST::Edge str_edges[] = {
        { 0, '\'', 1 },{ 1, FST::STR_CHAR, 1 },{ 1, '\'', 2 }
    };
    static const bool str_end[] = { false, false, true };

    static Rule Find(const std::string& text)
    {
        // Ключевые слова проверяются до общего правила идентификатора.
        for (const Rule& rule : words)
        {
            if (text == rule.text)
                return rule;
        }

        if (FST::Run({ id_edges, sizeof(id_edges) / sizeof(id_edges[0]), id_end }, text))
            return { nullptr, LEX_ID };

        if (FST::Run({ num_edges, sizeof(num_edges) / sizeof(num_edges[0]), num_end }, text))
            return { nullptr, LEX_INT_LITERAL };

        if (FST::Run({ str_edges, sizeof(str_edges) / sizeof(str_edges[0]), str_end }, text))
            return { nullptr, LEX_STR_LITERAL };

        return { nullptr, 0 };
    }

    static int Check(const Token& tok)
    {
        const char first = tok.text.front();
        const std::size_t length = tok.text.size();

        if (first == '\'')
        {
            if (length < 2 || tok.text.back() != '\'')
                return 101;

            if (length - 2 > TBC_MAX_STRING_SIZE)
                return 104;
        }
        else if (first >= 'a' && first <= 'z' && length > IT::ID_MAXSIZE)
        {
            return 103;
        }

        return 0;
    }

    static void Advance(const std::string& text, Cursor& cur)
    {
        if (text[cur.index] == '\n')
        {
            cur.line++;
            cur.pos = 1;
        }
        else
            cur.pos++;

        cur.index++;
    }

    static void SkipSpace(const std::string& text, Cursor& cur)
    {
        while (cur.index < text.size())
        {
            const char ch = text[cur.index];
            if (ch == ' ' || ch == '\t' || ch == '\n')
                Advance(text, cur);
            else
                break;
        }
    }

    static bool WordChar(char ch)
    {
        return (ch >= 'a' && ch <= 'z') ||
            (ch >= '0' && ch <= '9') ||
            ch == '_';
    }

    static bool Pair(char first, char second)
    {
        return (first == '-' && second == '>') ||
            (first == '<' && second == '-') ||
            (first == '~' && second == '>') ||
            (first == '=' && second == '=') ||
            (first == '!' && second == '=');
    }

    static bool Next(const std::string& text, Cursor& cur, Token& tok)
    {
        SkipSpace(text, cur);
        if (cur.index == text.size())
            return false;

        const std::size_t start = cur.index;
        tok.line = cur.line;
        tok.pos = cur.pos;

        if (text[start] == '\'')
        {
            Advance(text, cur);

            // Незакрытая строка заканчивается перед переводом строки или на конце файла.
            while (cur.index < text.size() && text[cur.index] != '\'' && text[cur.index] != '\n')
                Advance(text, cur);

            if (cur.index < text.size() && text[cur.index] == '\'')
                Advance(text, cur);
        }
        else if (WordChar(text[start]))
        {
            while (cur.index < text.size() && WordChar(text[cur.index]))
                Advance(text, cur);
        }
        else
        {
            Advance(text, cur);
            if (cur.index < text.size() && Pair(text[start], text[cur.index]))
                Advance(text, cur);
        }

        tok.text.assign(text, start, cur.index - start);
        return true;
    }

    static int SaveId(LEX& lex, const Token& tok, char kind)
    {
        if (kind != LEX_ID && kind != LEX_STR_LITERAL && kind != LEX_INT_LITERAL)
            return LT::LT_TI_NULLIDX;

        IT::Entry entry{};
        int index = IT::TI_NULLIDX;

        if (kind == LEX_ID)
        {
            entry.name = tok.text;
        }
        else if (kind == LEX_STR_LITERAL)
        {
            entry.id_type = IT::ID_TYPE::LITERAL;
            entry.id_data_type = IT::ID_DATA_TYPE::STR;
            entry.str = tok.text.substr(1, tok.text.size() - 2);
            index = IT::FindLiteral(lex.idTable, entry.str);
        }
        else
        {
            entry.id_type = IT::ID_TYPE::LITERAL;
            // yes и no имеют тот же код лексемы, что и целые числа.
            if (tok.text == "yes" || tok.text == "no")
            {
                entry.id_data_type = IT::ID_DATA_TYPE::TRUTH;
                entry.value = (tok.text == "yes") ? 1 : 0;
            }
            else
            {
                entry.id_data_type = IT::ID_DATA_TYPE::OCTET;
                for (char ch : tok.text)
                {
                    entry.value = entry.value * 10 + (ch - '0');
                    if (entry.value > 255)
                    {
                        // 256 означает выход за диапазон для семантической проверки.
                        entry.value = 256;
                        break;
                    }
                }
            }
            index = IT::FindLiteral(lex.idTable, entry.id_data_type, entry.value);
        }

        if (index == IT::TI_NULLIDX)
        {
            index = static_cast<int>(lex.idTable.size);
            entry.idx_first_LE = static_cast<int>(lex.lexTable.size);
            IT::Add(lex.idTable, std::move(entry));
        }

        return index;
    }

    static void AddErr(LEX& lex, const Error::Entry& err)
    {
        if (lex.count == lex.capacity)
        {
            const std::size_t max = (std::numeric_limits<std::size_t>::max)() / sizeof(Error::Entry);
            if (lex.capacity == max)
                throw std::length_error("Lexer errors");

            std::size_t cap = 8;
            if (lex.capacity > max / 2)
                cap = max;
            else if (lex.capacity != 0)
                cap = lex.capacity * 2;

            Error::Entry* errors = new Error::Entry[cap];
            for (std::size_t i = 0; i < lex.count; ++i)
                errors[i] = lex.errors[i];

            delete[] lex.errors;
            lex.errors = errors;
            lex.capacity = cap;
        }

        lex.errors[lex.count++] = err;
    }

    void Free(LEX& lex)
    {
        LT::Free(lex.lexTable);
        IT::Free(lex.idTable);
        delete[] lex.errors;
        lex.errors = nullptr;
        lex.count = 0;
        lex.capacity = 0;
    }

    LEX Analyze(const In::IN& in)
    {
        LEX lex{};
        Cursor cur;
        Token tok;

        try
        {
            lex.idTable = IT::Create();
            lex.lexTable = LT::Create();

            while (Next(in.text, cur, tok))
            {
                int err = Check(tok);
                Rule rule{};
                if (err == 0)
                {
                    rule = Find(tok.text);
                    if (rule.lex == 0)
                        err = 102;
                }

                if (err != 0)
                {
                    AddErr(lex, Error::geterrorin(err, tok.line, tok.pos));
                    continue;
                }

                LT::Entry entry{};
                entry.lexema = rule.lex;
                entry.attr = rule.attr;
                entry.sn = tok.line;
                entry.pos = tok.pos;
                entry.idxTI = SaveId(lex, tok, entry.lexema);
                LT::Add(lex.lexTable, entry);
            }
        }
        catch (...)
        {
            Free(lex);
            throw;
        }

        return lex;
    }
}
