#include "PolishNotation.h"

#include <algorithm>
#include <iostream>
#include <sstream>

namespace
{
    using LT::Entry;
    using IT::ID_TYPE;
    using IT::ID_DATA_TYPE;

    struct Parser
    {
        const std::vector<Entry>& tokens;
        const std::vector<IT::Entry>& ids;
        std::vector<Entry>& out;
        std::size_t pos;
    };

    char peek(const std::vector<Entry>& tokens, std::size_t pos)
    {
        return pos < tokens.size() ? tokens[pos].lexema : '\0';
    }

    bool take(Parser& p, char code)
    {
        if (peek(p.tokens, p.pos) != code)
            return false;
        ++p.pos;
        return true;
    }

    bool has_id(const Parser& p, const Entry& token)
    {
        return token.idxTI >= 0 && static_cast<std::size_t>(token.idxTI) < p.ids.size();
    }

    int priority(char code)
    {
        switch (code)
        {
        case LEX_STAR: return 5;
        case LEX_PLUS:
        case LEX_MINUS: return 4;
        case LEX_MASK: return 3;
        case LEX_FUSE: return 2;
        case LEX_LEFT_ANGLE_BRACKET:
        case LEX_RIGHT_ANGLE_BRACKET:
        case LEX_EQUAL:
        case LEX_NOT_EQUAL: return 1;
        default: return 0;
        }
    }

    bool expression(Parser& p);

    bool call(Parser& p, bool pipeline)
    {
        if (peek(p.tokens, p.pos) != LEX_ID)
            return false;

        Entry token = p.tokens[p.pos++];
        if (!has_id(p, token))
            return false;

        const auto kind = p.ids[token.idxTI].id_type;
        if (kind != ID_TYPE::FUNC && kind != ID_TYPE::LIB && kind != ID_TYPE::PROC)
            return false;

        int argc = pipeline ? 1 : 0;
        if (take(p, LEX_LEFTHESIS))
        {
            if (!take(p, LEX_RIGHTHESIS))
            {
                do
                {
                    if (!expression(p))
                        return false;
                    ++argc;
                } while (take(p, LEX_COMMA));

                if (!take(p, LEX_RIGHTHESIS))
                    return false;
            }
        }
        else if (!pipeline)
        {
            return false;
        }

        token.lexema = PN::CALL;
        token.pos = argc;
        p.out.push_back(token);
        return true;
    }

    bool operand(Parser& p)
    {
        switch (peek(p.tokens, p.pos))
        {
        case LEX_LEFTHESIS:
            ++p.pos;
            return expression(p) && take(p, LEX_RIGHTHESIS);

        case LEX_FLIP:
        {
            const Entry& op = p.tokens[p.pos++];
            if (!operand(p))
                return false;
            p.out.push_back(op);
            return true;
        }

        case LEX_ID:
            if (peek(p.tokens, p.pos + 1) == LEX_LEFTHESIS)
                return call(p, false);
            [[fallthrough]];

        case LEX_INT_LITERAL:
            if (!has_id(p, p.tokens[p.pos]))
                return false;
            p.out.push_back(p.tokens[p.pos++]);
            return true;

        default:
            return false;
        }
    }

    bool binary(Parser& p, int minPriority)
    {
        if (!operand(p))
            return false;

        for (;;)
        {
            const int level = priority(peek(p.tokens, p.pos));
            if (level < minPriority)
                return true;

            const Entry& op = p.tokens[p.pos++];
            if (!binary(p, level + 1))
                return false;
            p.out.push_back(op);
        }
    }

    bool expression(Parser& p)
    {
        if (take(p, LEX_WHEN))
        {
            if (!expression(p) || !take(p, LEX_THEN))
                return false;

            const auto onFalse = p.out.size();
            p.out.push_back({ PN::JUMP_FALSE });
            if (!expression(p) || !take(p, LEX_ELSE))
                return false;

            const auto onEnd = p.out.size();
            p.out.push_back({ PN::JUMP });
            // Смещение считается от позиции сразу после команды перехода.
            p.out[onFalse].pos = static_cast<int>(p.out.size() - onFalse - 1);

            if (!expression(p))
                return false;

            p.out[onEnd].pos = static_cast<int>(p.out.size() - onEnd - 1);
            return true;
        }

        if (!binary(p, 1))
            return false;

        while (take(p, LEX_TILDE_ARROW))
        {
            if (!call(p, true))
                return false;
        }
        return true;
    }

    void print_token(std::ostream& out, const Entry& token, const IT::IdTable& ids)
    {
        switch (token.lexema)
        {
        case LEX_ID: out << ids.table[token.idxTI].name; break;
        case LEX_INT_LITERAL:
        {
            const auto& id = ids.table[token.idxTI];
            if (id.id_data_type == ID_DATA_TYPE::TRUTH)
                out << (id.value ? "yes" : "no");
            else
                out << id.value;
            break;
        }
        case LEX_FLIP: out << '~'; break;
        case LEX_TILDE_ARROW: out << "~>"; break;
        case LEX_EQUAL: out << "=="; break;
        case LEX_NOT_EQUAL: out << "!="; break;
        case LEX_WHEN: out << "when"; break;
        case LEX_THEN: out << "then"; break;
        case LEX_ELSE: out << "else"; break;
        case PN::CALL: out << '@' << token.pos << '[' << token.idxTI << ']'; break;
        case PN::JUMP_FALSE: out << "JZ(+" << token.pos << ')'; break;
        case PN::JUMP: out << "JMP(+" << token.pos << ')'; break;
        default: out << token.lexema; break;
        }
    }

    void print(std::ostream& out, const Entry* tokens, std::size_t count,
        const IT::IdTable& ids)
    {
        for (std::size_t i = 0; i < count; ++i)
        {
            if (i != 0)
                out << ' ';
            print_token(out, tokens[i], ids);
        }
        out << '\n';
    }

    bool convert(std::size_t& pos, LT::LexTable& lt, const IT::IdTable& it,
        std::vector<Entry>& out, std::ostream* log)
    {
        out.clear();
        Parser p{ lt.table, it.table, out, pos };
        if (!expression(p) || peek(p.tokens, p.pos) != LEX_SEMICOLON ||
            out.size() > p.pos - pos)
            return false;

        std::ostringstream text;
        text << "Исходное: ";
        print(text, lt.table.data() + pos, p.pos - pos, it);
        text << "ОПЗ:      ";
        print(text, out.data(), out.size(), it);
        text << '\n';
        const auto result = text.str();
        std::cout << result;
        if (log)
            *log << result;

        std::copy(out.begin(), out.end(), lt.table.begin() + pos);
        std::fill(lt.table.begin() + pos + out.size(), lt.table.begin() + p.pos,
            Entry{ PN::FILL });
        pos = p.pos;
        return true;
    }
}

bool PolishNotation(int lexPos, LT::LexTable& lexTable, IT::IdTable& idTable)
{
    if (lexPos < 0)
        return false;

    std::size_t pos = static_cast<std::size_t>(lexPos);
    std::vector<LT::Entry> out;
    return convert(pos, lexTable, idTable, out, nullptr);
}

int PN::Transform(LT::LexTable& lexTable, IT::IdTable& idTable, std::ostream* log)
{
    auto& tokens = lexTable.table;
    std::vector<LT::Entry> out;

    for (std::size_t pos = 0; pos < tokens.size(); ++pos)
    {
        const char code = tokens[pos].lexema;
        const char next = peek(tokens, pos + 1);

        if ((code == LEX_EQUALS && next != LEX_OPEN) ||
            code == LEX_LEFT_ARROW || code == LEX_UNTIL ||
            (code == LEX_CHANT && next != LEX_STR_LITERAL))
        {
            ++pos;
        }
        else if (code != LEX_ID || next != LEX_LEFTHESIS || pos == 0 ||
            tokens[pos - 1].lexema == LEX_RITUAL ||
            tokens[pos].idxTI < 0 ||
            idTable.table[tokens[pos].idxTI].id_type != ID_TYPE::PROC)
        {
            continue;
        }

        if (!convert(pos, lexTable, idTable, out, log))
            return static_cast<int>(pos);
    }

    return -1;
}