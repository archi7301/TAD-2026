#include "PolishNotation.h"

#include <iostream>
#include <sstream>

namespace
{
    using LT::Entry;
    using IT::ID_TYPE;
    using IT::ID_DATA_TYPE;

    struct State
    {
        LT::LexTable& lt;
        const IT::IdTable& it;
        bool show;
        LT::LexTable out{};
        LT::LexTable ops{};
        std::size_t pos = 0;
    };

    char Tok(const State& s, std::size_t pos)
    {
        return pos < s.lt.size ? s.lt.table[pos].lexema : '\0';
    }

    bool Take(State& s, char code)
    {
        if (Tok(s, s.pos) != code)
            return false;

        ++s.pos;
        return true;
    }

    bool HasId(const State& s, int id)
    {
        return id >= 0 && static_cast<std::size_t>(id) < s.it.size;
    }

    int Prec(char op)
    {
        switch (op)
        {
        case LEX_FLIP: return 6;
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

    bool Expr(State& s);

    bool Call(State& s, bool pipe)
    {
        if (Tok(s, s.pos) != LEX_ID)
            return false;

        Entry tok = s.lt.table[s.pos++];
        if (!HasId(s, tok.idxTI))
            return false;

        const auto kind = s.it.table[tok.idxTI].id_type;
        if (kind != ID_TYPE::FUNC && kind != ID_TYPE::LIB && kind != ID_TYPE::PROC)
            return false;

        int argc = pipe ? 1 : 0;
        if (Take(s, LEX_LEFTHESIS))
        {
            if (!Take(s, LEX_RIGHTHESIS))
            {
                do
                {
                    if (!Expr(s))
                        return false;
                    ++argc;
                } while (Take(s, LEX_COMMA));

                if (!Take(s, LEX_RIGHTHESIS))
                    return false;
            }
        }
        else if (!pipe)
            return false;

        tok.lexema = PN::CALL;
        tok.pos = argc;
        LT::Add(s.out, tok);
        return true;
    }

    bool Atom(State& s)
    {
        const char code = Tok(s, s.pos);
        if (Take(s, LEX_LEFTHESIS))
            return Expr(s) && Take(s, LEX_RIGHTHESIS);

        if (code == LEX_ID && Tok(s, s.pos + 1) == LEX_LEFTHESIS)
            return Call(s, false);

        if (code != LEX_ID && code != LEX_INT_LITERAL)
            return false;

        const Entry& tok = s.lt.table[s.pos++];
        if (!HasId(s, tok.idxTI))
            return false;

        LT::Add(s.out, tok);
        return true;
    }

    void Pop(State& s)
    {
        LT::Add(s.out, s.ops.table[--s.ops.size]);
    }

    bool Infix(State& s)
    {
        // Вложенное выражение снимает только свои операторы.
        const std::size_t base = s.ops.size;
        for (;;)
        {
            while (Tok(s, s.pos) == LEX_FLIP)
                LT::Add(s.ops, s.lt.table[s.pos++]);

            if (!Atom(s))
                return false;

            const char op = Tok(s, s.pos);
            const int prec = Prec(op);
            if (prec == 0 || op == LEX_FLIP)
                break;

            while (s.ops.size > base && Prec(s.ops.table[s.ops.size - 1].lexema) >= prec)
                Pop(s);

            LT::Add(s.ops, s.lt.table[s.pos++]);
        }

        while (s.ops.size > base)
            Pop(s);

        return true;
    }

    void Patch(State& s, std::size_t jump)
    {
        // Смещение отсчитывается от следующей лексемы ОПЗ.
        s.out.table[jump].pos = static_cast<int>(s.out.size - jump - 1);
    }

    bool When(State& s)
    {
        if (!Expr(s) || !Take(s, LEX_THEN))
            return false;

        const std::size_t jz = s.out.size;
        LT::Add(s.out, { PN::JUMP_FALSE });
        if (!Expr(s) || !Take(s, LEX_ELSE))
            return false;

        const std::size_t jmp = s.out.size;
        LT::Add(s.out, { PN::JUMP });
        Patch(s, jz);

        if (!Expr(s))
            return false;

        Patch(s, jmp);
        return true;
    }

    bool Expr(State& s)
    {
        if (Take(s, LEX_WHEN))
            return When(s);

        if (!Infix(s))
            return false;

        while (Take(s, LEX_TILDE_ARROW))
        {
            if (!Call(s, true))
                return false;
        }
        return true;
    }

    bool PrintCmd(std::ostream& out, const Entry& tok)
    {
        switch (tok.lexema)
        {
        case PN::CALL:       out << '@' << tok.pos << '[' << tok.idxTI << ']'; break;
        case PN::JUMP_FALSE: out << "JZ(+" << tok.pos << ')'; break;
        case PN::JUMP:       out << "JMP(+" << tok.pos << ')'; break;
        default:             return false;
        }
        return true;
    }

    void PrintTok(std::ostream& out, const Entry& tok, const IT::IdTable& ids)
    {
        switch (tok.lexema)
        {
        case LEX_ID: out << ids.table[tok.idxTI].name; break;
        case LEX_INT_LITERAL:
        {
            const auto& id = ids.table[tok.idxTI];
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
        default:
            if (!PrintCmd(out, tok))
                out << tok.lexema;
            break;
        }
    }

    void Print(std::ostream& out, const Entry* tokens, std::size_t count,
        const IT::IdTable& ids)
    {
        for (std::size_t i = 0; i < count; ++i)
        {
            if (i != 0)
                out << ' ';
            PrintTok(out, tokens[i], ids);
        }
        out << '\n';
    }

    bool Convert(State& s, std::size_t start, std::ostream* log)
    {
        s.pos = start;
        s.out.size = 0;
        s.ops.size = 0;
        if (!Expr(s) || Tok(s, s.pos) != LEX_SEMICOLON || s.out.size > s.pos - start)
            return false;

        std::ostringstream text;
        text << "Исходное: ";
        Print(text, s.lt.table + start, s.pos - start, s.it);
        text << "ОПЗ:      ";
        Print(text, s.out.table, s.out.size, s.it);
        text << '\n';
        const std::string line = text.str();
        if (s.show)
            std::cout << line;
        if (log)
            *log << line;

        for (std::size_t i = 0; i < s.out.size; ++i)
            s.lt.table[start + i] = s.out.table[i];

        for (std::size_t i = start + s.out.size; i < s.pos; ++i)
            s.lt.table[i] = Entry{ PN::FILL };

        return true;
    }

    bool IsProc(const State& s, std::size_t pos)
    {
        if (pos == 0 || Tok(s, pos) != LEX_ID || Tok(s, pos + 1) != LEX_LEFTHESIS ||
            Tok(s, pos - 1) == LEX_RITUAL)
            return false;

        const int id = s.lt.table[pos].idxTI;
        return HasId(s, id) && s.it.table[id].id_type == ID_TYPE::PROC;
    }

    int Walk(State& s, std::ostream* log)
    {
        for (std::size_t i = 0; i < s.lt.size; ++i)
        {
            const char code = Tok(s, i);
            const char next = Tok(s, i + 1);
            if ((code == LEX_EQUALS && next != LEX_OPEN) || code == LEX_LEFT_ARROW ||
                code == LEX_UNTIL || (code == LEX_CHANT && next != LEX_STR_LITERAL))
                ++i;
            else if (!IsProc(s, i))
                continue;

            if (!Convert(s, i, log))
                return static_cast<int>(i);
            i = s.pos;
        }
        return -1;
    }

    void Free(State& s)
    {
        LT::Free(s.ops);
        LT::Free(s.out);
    }

    int Run(LT::LexTable& lt, const IT::IdTable& it, int one, std::ostream* log, bool show)
    {
        State s{ lt, it, show };
        try
        {
            int failed;
            if (one < 0)
                failed = Walk(s, log);
            else
                failed = Convert(s, static_cast<std::size_t>(one), log) ? -1 : one;

            Free(s);
            return failed;
        }
        catch (...)
        {
            Free(s);
            throw;
        }
    }
}

bool PolishNotation(int pos, LT::LexTable& lt, IT::IdTable& it)
{
    return pos >= 0 && Run(lt, it, pos, nullptr, true) == -1;
}

int PN::Transform(LT::LexTable& lt, IT::IdTable& it, std::ostream* log, bool show)
{
    return Run(lt, it, -1, log, show);
}

void PN::WriteTable(std::ostream& out, const LT::LexTable& lt)
{
    int line = 0;
    for (std::size_t i = 0; i < lt.size; ++i)
    {
        const auto& tok = lt.table[i];
        if (tok.lexema == PN::FILL)
            continue;

        if (tok.sn != 0 && tok.sn != line)
        {
            if (line != 0)
                out << '\n';

            line = tok.sn;
            if (line < 10)
                out << '0';
            out << line;
        }

        out << ' ';
        if (PrintCmd(out, tok))
            continue;

        out << tok.lexema;
        if (tok.idxTI != LT::LT_TI_NULLIDX)
            out << '[' << tok.idxTI << ']';
    }

    if (line != 0)
        out << '\n';
}