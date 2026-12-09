#include "../Common/stdadx.h"
#include "Semantic.h"

#include <limits>
#include <stdexcept>
#include <string>
#include <utility>

namespace Semantic
{
    namespace
    {
        using Type = IT::ID_DATA_TYPE;
        using Kind = IT::ID_TYPE;

        struct Block
        {
            int id;
            std::size_t decl, body, argc;
        };

        struct Lib
        {
            const char* name;
            int id = IT::TI_NULLIDX;
        };

        struct State
        {
            LT::LexTable& lt;
            IT::IdTable& it;
            Result res{};
            std::size_t cap = 0;
            Block* blocks = nullptr;
            int* names = nullptr;
            std::size_t blocks_n = 0, names_n = 0;
            Lib lib[4]{ { "day" },{ "month" },{ "hour" },{ "minute" } };
        };

        enum Call { ExprCall, StmtCall, PipeCall };

        void AddErr(State& s, const Error::Entry& err)
        {
            if (s.res.count == s.cap)
            {
                const std::size_t max = (std::numeric_limits<std::size_t>::max)() / sizeof(Error::Entry);
                if (s.cap == max)
                    throw std::length_error("Semantic errors");

                std::size_t cap = 8;
                if (s.cap > max / 2)
                    cap = max;
                else if (s.cap != 0)
                    cap = s.cap * 2;

                Error::Entry* buf = new Error::Entry[cap];
                for (std::size_t i = 0; i < s.res.count; ++i)
                    buf[i] = s.res.errors[i];

                delete[] s.res.errors;
                s.res.errors = buf;
                s.cap = cap;
            }

            s.res.errors[s.res.count++] = err;
        }

        void Report(State& s, int code, const LT::Entry& tok)
        {
            AddErr(s, Error::geterrorin(code, tok.sn, tok.pos));
        }

        int Param(const State& s, const Block& block, std::size_t i)
        {
            // В заголовке за именем параметра идут двоеточие, тип и запятая.
            return s.lt.table[block.decl + 3 + 4 * i].idxTI;
        }

        Type ReadType(const LT::Entry& tok)
        {
            return tok.attr == LT::ATTR_OCTET ? Type::OCTET : Type::TRUTH;
        }

        const Lib* FindLib(const State& s, const std::string& name)
        {
            for (const Lib& item : s.lib)
                if (name == item.name)
                    return &item;

            return nullptr;
        }

        const Block* FindBlock(const State& s, const std::string& name)
        {
            for (std::size_t i = 0; i < s.blocks_n; ++i)
                if (s.it.table[s.blocks[i].id].name == name)
                    return &s.blocks[i];

            return nullptr;
        }

        int FindName(const State& s, const std::string& name)
        {
            for (std::size_t i = 0; i < s.names_n; ++i)
            {
                const int id = s.names[i];
                if (s.it.table[id].name == name)
                    return id;
            }

            return IT::TI_NULLIDX;
        }

        void LoadLib(State& s)
        {
            if (s.lt.size == 0 || s.lt.table[0].lexema != LEX_SUMMON)
                return;

            for (auto& builtin : s.lib)
            {
                IT::Entry entry{};
                entry.name = builtin.name;
                entry.id_type = Kind::LIB;
                entry.id_data_type = Type::OCTET;
                builtin.id = static_cast<int>(s.it.size);
                IT::Add(s.it, std::move(entry));
            }
        }

        bool IsMain(const State& s, const Block& block)
        {
            const auto& id = s.it.table[block.id];
            return id.name == "main" && id.id_type == Kind::PROC && block.argc == 0;
        }

        void ReadBlocks(State& s)
        {
            auto* lt = s.lt.table;
            for (std::size_t i = 0; i < s.lt.size; ++i)
            {
                const bool spell = lt[i].lexema == LEX_SPELL;
                if (!spell && lt[i].lexema != LEX_RITUAL)
                    continue;

                const auto& name = lt[i + 1];
                Block block{ name.idxTI, i, 0, 0 };
                auto& decl = s.it.table[block.id];
                decl.id_type = spell ? Kind::FUNC : Kind::PROC;

                i += 3;
                while (lt[i].lexema != LEX_RIGHTHESIS)
                {
                    const auto& param_tok = lt[i];
                    auto& param = s.it.table[param_tok.idxTI];
                    bool duplicate = param.name == decl.name || FindBlock(s, param.name);
                    for (std::size_t j = 0; j < block.argc; ++j)
                    {
                        if (s.it.table[Param(s, block, j)].name == param.name)
                            duplicate = true;
                    }

                    if (FindLib(s, param.name))
                        Report(s, 306, param_tok);
                    else if (duplicate)
                        Report(s, 302, param_tok);

                    param.id_type = Kind::PARAM;
                    param.id_data_type = ReadType(lt[i + 2]);
                    param.scope = decl.name;
                    ++block.argc;

                    i += 3;
                    if (lt[i].lexema == LEX_COMMA)
                        ++i;
                }

                if (FindLib(s, decl.name))
                    Report(s, 306, name);
                else if (const auto* previous = FindBlock(s, decl.name))
                {
                    // Повторную корректную точку входа проверяем отдельно.
                    if (!IsMain(s, block) || !IsMain(s, *previous))
                        Report(s, 302, name);
                }

                decl.id_data_type = spell ? ReadType(lt[i + 2]) : Type::NONE;
                block.body = i + (spell ? 4 : 3);
                s.blocks[s.blocks_n++] = block;
            }
        }

        void CheckMain(State& s)
        {
            bool found = false;
            for (std::size_t i = 0; i < s.blocks_n; ++i)
            {
                const Block& block = s.blocks[i];
                if (!IsMain(s, block))
                    continue;

                if (found)
                    Report(s, 301, s.lt.table[block.decl + 1]);
                found = true;
            }

            if (!found)
                AddErr(s, Error::geterror(300));
        }

        int Bind(State& s, LT::Entry& tok)
        {
            const int id = FindName(s, s.it.table[tok.idxTI].name);
            if (id == IT::TI_NULLIDX)
                Report(s, 303, tok);
            else
                tok.idxTI = id;
            return id;
        }

        int BindCall(State& s, LT::Entry& tok, std::size_t pos, Call context, const Block*& target)
        {
            const auto& name = s.it.table[tok.idxTI].name;
            const bool statement = context == StmtCall;
            const bool pipeline = context == PipeCall;

            if (FindName(s, name) != IT::TI_NULLIDX)
            {
                int err = 204;
                if (statement)
                    err = 205;
                else if (pipeline)
                    err = 316;
                Report(s, err, tok);
                return IT::TI_NULLIDX;
            }

            if (const auto* builtin = FindLib(s, name))
            {
                if (builtin->id == IT::TI_NULLIDX)
                    Report(s, 305, tok);
                else if (statement)
                    Report(s, 205, tok);
                else
                    return tok.idxTI = builtin->id;
                return IT::TI_NULLIDX;
            }

            target = FindBlock(s, name);
            if (!target)
            {
                Report(s, 303, tok);
                return IT::TI_NULLIDX;
            }

            const bool procedure = s.it.table[target->id].id_type == Kind::PROC;
            if (procedure && name == "main")
                Report(s, 317, tok);
            else if (target->decl > pos)
                Report(s, 304, tok);
            else if (procedure && !statement)
                Report(s, 314, tok);
            else if (!procedure && statement)
                Report(s, 205, tok);
            else
                return tok.idxTI = target->id;

            return IT::TI_NULLIDX;
        }

        Type Expr(State& s, std::size_t& pos);

        Type CallType(State& s, std::size_t& pos,
            Call context, Type input = Type::NONE)
        {
            const std::size_t name_pos = pos++;
            auto& tok = s.lt.table[name_pos];
            const Block* block = nullptr;
            const int id = BindCall(s, tok, name_pos, context, block);
            const bool pipeline = context == PipeCall;
            const std::size_t expected = block ? block->argc : 0;
            std::size_t count = 0;
            int err = 0;
            bool valid = true;

            auto arg = [&](Type type)
                {
                    if (type == Type::NONE)
                        valid = false;
                    else if (count < expected && err == 0 &&
                        type != s.it.table[Param(s, *block, count)].id_data_type)
                        err = pipeline && count == 0 ? 316 : 309;

                    ++count;
                };

            if (pipeline)
                arg(input);

            if (s.lt.table[pos].lexema == LEX_LEFTHESIS)
            {
                ++pos;
                while (s.lt.table[pos].lexema != LEX_RIGHTHESIS)
                {
                    arg(Expr(s, pos));
                    if (s.lt.table[pos].lexema != LEX_COMMA)
                        break;
                    ++pos;
                }
                ++pos;
            }

            if (id == IT::TI_NULLIDX)
                return Type::NONE;

            // Ошибку вызова выдаём после ошибок внутри аргументов.
            if (count != expected)
                err = pipeline ? 316 : 309;

            if (err != 0)
                Report(s, err, tok);
            else if (valid)
                return s.it.table[id].id_data_type;

            return Type::NONE;
        }

        // Типы выражений. NONE подавляет ошибки, вызванные предыдущей диагностикой.

        Type Atom(State& s, std::size_t& pos)
        {
            auto& tok = s.lt.table[pos];
            switch (tok.lexema)
            {
            case LEX_FLIP:
            {
                ++pos;
                const Type operand = Atom(s, pos);
                if (operand == Type::TRUTH)
                    Report(s, 307, tok);
                return operand == Type::OCTET ? Type::OCTET : Type::NONE;
            }
            case LEX_LEFTHESIS:
            {
                ++pos;
                const Type type = Expr(s, pos);
                ++pos;
                return type;
            }
            case LEX_ID:
            {
                if (s.lt.table[pos + 1].lexema == LEX_LEFTHESIS)
                    return CallType(s, pos, ExprCall);

                ++pos;
                const int id = Bind(s, tok);
                return id == IT::TI_NULLIDX ? Type::NONE : s.it.table[id].id_data_type;
            }
            case LEX_INT_LITERAL:
            {
                ++pos;
                const auto& id = s.it.table[tok.idxTI];
                if (id.id_data_type == Type::OCTET && id.value > 255)
                {
                    Report(s, 315, tok);
                    return Type::NONE;
                }
                return id.id_data_type;
            }
            default:
                Report(s, 204, tok);
                ++pos;
                return Type::NONE;
            }
        }

        int Prec(char op)
        {
            switch (op)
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

        Type Binary(State& s, std::size_t& pos, int min_prec)
        {
            Type left = Atom(s, pos);
            for (;;)
            {
                const auto& op = s.lt.table[pos];
                const int level = Prec(op.lexema);
                if (level < min_prec)
                    break;

                ++pos;

                // При равном приоритете следующий оператор остаётся внешнему вызову.
                const Type right = Binary(s, pos, level + 1);

                if (left == Type::NONE || right == Type::NONE)
                {
                    left = Type::NONE;
                    continue;
                }

                const bool equality = op.lexema == LEX_EQUAL || op.lexema == LEX_NOT_EQUAL;
                const bool valid = equality ? left == right
                    : left == Type::OCTET && right == Type::OCTET;
                if (!valid)
                {
                    Report(s, 307, op);
                    left = Type::NONE;
                }
                else
                    left = level == 1 ? Type::TRUTH : Type::OCTET;
            }
            return left;
        }

        void CheckType(State& s, Type actual, Type expected,
            int code, std::size_t pos)
        {
            if (actual != Type::NONE && actual != expected)
                Report(s, code, s.lt.table[pos]);
        }

        Type Expr(State& s, std::size_t& pos)
        {
            if (s.lt.table[pos].lexema == LEX_WHEN)
            {
                const std::size_t when = pos++;
                const Type condition = Expr(s, pos);
                CheckType(s, condition, Type::TRUTH, 312, when);

                ++pos; // then
                const Type first = Expr(s, pos);
                const std::size_t otherwise = pos++;
                const Type second = Expr(s, pos);

                if (first != Type::NONE)
                    CheckType(s, second, first, 313, otherwise);
                return condition == Type::TRUTH && first == second ? first : Type::NONE;
            }

            Type type = Binary(s, pos, 1);
            while (s.lt.table[pos].lexema == LEX_TILDE_ARROW)
            {
                ++pos;
                type = CallType(s, pos, PipeCall, type);
            }
            return type;
        }

        void Decl(State& s, const std::string& scope, std::size_t& pos)
        {
            const std::size_t name_pos = pos + 1;
            const auto& name = s.lt.table[name_pos];
            auto& id = s.it.table[name.idxTI];
            const Kind kind = s.lt.table[pos].lexema == LEX_RUNE ? Kind::RUNE : Kind::FLUX;
            const Type expected = ReadType(s.lt.table[pos + 3]);

            const auto* block = FindBlock(s, id.name);
            int error = 0;
            if (FindLib(s, id.name))
                error = 306;
            else if ((block && block->decl < name_pos)
                || FindName(s, id.name) != IT::TI_NULLIDX)
                error = 302;

            if (error)
                Report(s, error, name);

            pos += 5;
            const std::size_t begin = pos;
            const Type actual = Expr(s, pos);
            CheckType(s, actual, expected, 308, begin);
            ++pos;

            if (!error)
            {
                id.id_type = kind;
                id.id_data_type = expected;
                id.scope = scope;
                s.names[s.names_n++] = name.idxTI;
            }
        }

        int BindFlux(State& s, LT::Entry& tok)
        {
            const int id = Bind(s, tok);
            if (id != IT::TI_NULLIDX && s.it.table[id].id_type != Kind::FLUX)
            {
                Report(s, 311, tok);
                return IT::TI_NULLIDX;
            }

            return id;
        }

        void Assign(State& s, std::size_t& pos)
        {
            const int id = BindFlux(s, s.lt.table[pos]);
            pos += 2;
            const std::size_t begin = pos;
            const Type type = Expr(s, pos);
            ++pos;
            if (id != IT::TI_NULLIDX)
                CheckType(s, type, s.it.table[id].id_data_type, 308, begin);
        }

        void Body(State& s, const std::string& scope, std::size_t& pos)
        {
            for (;;)
            {
                switch (s.lt.table[pos].lexema)
                {
                case LEX_RUNE:
                case LEX_FLUX:
                    Decl(s, scope, pos);
                    break;
                case LEX_LISTEN:
                    BindFlux(s, s.lt.table[pos + 1]);
                    pos += 3;
                    break;
                case LEX_CHANT:
                    ++pos;
                    if (s.lt.table[pos].lexema == LEX_STR_LITERAL)
                        ++pos;
                    else
                        Expr(s, pos);
                    ++pos;
                    break;
                case LEX_ID:
                    if (s.lt.table[pos + 1].lexema == LEX_LEFT_ARROW)
                        Assign(s, pos);
                    else
                    {
                        CallType(s, pos, StmtCall);
                        ++pos;
                    }
                    break;
                case LEX_CYCLE:
                {
                    const std::string inner = scope + "/" + std::to_string(pos++);
                    const std::size_t mark = s.names_n;
                    Body(s, inner, pos);
                    s.names_n = mark; // Имена тела недоступны в until.

                    const std::size_t until = pos++;
                    const Type condition = Expr(s, pos);
                    CheckType(s, condition, Type::TRUTH, 312, until);
                    ++pos;
                    break;
                }
                default:
                    return; // close или until после успешного синтаксиса.
                }
            }
        }
    }

    Result Analyze(LT::LexTable& lt, IT::IdTable& it)
    {
        State s{ lt, it };
        std::size_t blocks = 0;
        for (std::size_t i = 0; i < lt.size; ++i)
            if (lt.table[i].lexema == LEX_SPELL || lt.table[i].lexema == LEX_RITUAL)
                ++blocks;

        try
        {
            LoadLib(s);
            s.blocks = new Block[blocks];
            s.names = new int[it.size];
            ReadBlocks(s);
            CheckMain(s);

            for (std::size_t i = 0; i < s.blocks_n; ++i)
            {
                const Block& block = s.blocks[i];
                const IT::Entry& id = it.table[block.id];
                std::size_t pos = block.body;

                s.names_n = block.argc;
                for (std::size_t j = 0; j < block.argc; ++j)
                    s.names[j] = Param(s, block, j);

                if (id.id_type == Kind::PROC)
                    Body(s, id.name, pos);
                else
                    CheckType(s, Expr(s, pos), id.id_data_type, 310, block.body);
            }
        }
        catch (...)
        {
            delete[] s.blocks;
            delete[] s.names;
            Free(s.res);
            throw;
        }

        delete[] s.blocks;
        delete[] s.names;
        return s.res;
    }

    void Free(Result& res)
    {
        delete[] res.errors;
        res = {};
    }
}