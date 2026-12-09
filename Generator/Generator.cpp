#include "Generator.h"
#include "../PolishNotation/PolishNotation.h"


namespace Gen
{
    namespace
    {
        using Type = IT::ID_DATA_TYPE;
        using Kind = IT::ID_TYPE;

        constexpr std::uint32_t NO_ADDR = UINT32_MAX;

        struct Place
        {
            int slot = -1;
            std::uint32_t addr = NO_ADDR;
        };

        struct State
        {
            const LT::LexTable& lt;
            const IT::IdTable& it;
            Out::IMAGE& img;
            Place* places = nullptr;
            std::uint32_t* off = nullptr;
            Type* types = nullptr;
            std::size_t sp = 0;
            std::uint32_t* loops = nullptr;
        };

        void Init(State& s)
        {
            std::size_t len = 0, longest = 0;
            std::size_t depth = 0, deepest = 0;
            for (std::size_t i = 0; i < s.lt.size; ++i)
            {
                const char code = s.lt.table[i].lexema;
                if (code == LEX_SEMICOLON)
                    len = 0;
                else if (++len > longest)
                    longest = len;

                if (code == LEX_CYCLE)
                {
                    if (++depth > deepest)
                        deepest = depth;
                }
                else if (code == LEX_UNTIL && depth != 0)
                    --depth;
            }

            s.places = new Place[s.it.size];
            s.off = new std::uint32_t[longest + 1];
            s.types = new Type[longest];
            s.loops = new std::uint32_t[deepest];
        }

        void Free(State& s)
        {
            delete[] s.places;
            delete[] s.off;
            delete[] s.types;
            delete[] s.loops;
        }

        void Put32(unsigned char* code, std::uint32_t value)
        {
            for (int i = 0; i < 4; ++i)
            {
                code[i] = static_cast<unsigned char>(value % 256);
                value /= 256;
            }
        }

        void Num(State& s, std::uint32_t value)
        {
            unsigned char bytes[4];
            Put32(bytes, value);
            Out::AppendBytes(s.img.code, bytes, sizeof(bytes));
        }

        void Emit(State& s, TBC::Opcode op)
        {
            Out::AppendByte(s.img.code, static_cast<unsigned char>(op));
        }

        void Emit(State& s, TBC::Opcode op, std::uint32_t operand)
        {
            Emit(s, op);
            Num(s, operand);
        }

        Type Bin(char code, TBC::Opcode& op)
        {
            switch (code)
            {
            case LEX_PLUS:  op = TBC::ADD;     return Type::OCTET;
            case LEX_MINUS: op = TBC::SUB;     return Type::OCTET;
            case LEX_STAR:  op = TBC::MUL;     return Type::OCTET;
            case LEX_MASK:  op = TBC::BIT_AND; return Type::OCTET;
            case LEX_FUSE:  op = TBC::BIT_OR;  return Type::OCTET;
            case LEX_LEFT_ANGLE_BRACKET:  op = TBC::CMP_LT; return Type::TRUTH;
            case LEX_RIGHT_ANGLE_BRACKET: op = TBC::CMP_GT; return Type::TRUTH;
            case LEX_EQUAL:               op = TBC::CMP_EQ; return Type::TRUTH;
            case LEX_NOT_EQUAL:           op = TBC::CMP_NE; return Type::TRUTH;
            default: return Type::NONE;
            }
        }

        bool Call(State& s, const LT::Entry& tok)
        {
            const IT::Entry& id = s.it.table[tok.idxTI];
            const std::size_t argc = static_cast<std::size_t>(tok.pos);
            if (argc > s.sp)
                return false;

            if (id.id_type == Kind::LIB)
            {
                const char* names[] = { "day", "month", "hour", "minute" };
                unsigned char number = 0;
                while (number < sizeof(names) / sizeof(names[0]) && id.name != names[number])
                    ++number;

                if (number == sizeof(names) / sizeof(names[0]) || argc != 0)
                    return false;

                Emit(s, TBC::CALL_LORE);
                Out::AppendByte(s.img.code, number);
            }
            else
            {
                const std::uint32_t addr = s.places[tok.idxTI].addr;
                if (addr == NO_ADDR)
                    return false;

                Emit(s, TBC::CALL, addr);
                Num(s, static_cast<std::uint32_t>(argc));
            }

            s.sp -= argc;
            if (id.id_data_type != Type::NONE)
                s.types[s.sp++] = id.id_data_type;

            return true;
        }

        bool Expr(State& s, std::size_t& pos, Type& type)
        {
            const std::size_t start = pos;
            std::size_t end = start;
            while (end < s.lt.size && s.lt.table[end].lexema != LEX_SEMICOLON)
                ++end;

            if (end == s.lt.size || end == start)
                return false;

            s.sp = 0;

            for (; pos < end; ++pos)
            {
                const LT::Entry& tok = s.lt.table[pos];
                s.off[pos - start] = static_cast<std::uint32_t>(s.img.code.size);

                switch (tok.lexema)
                {
                case LEX_INT_LITERAL:
                    Emit(s, TBC::PUSH_OCTET);
                    Out::AppendByte(s.img.code, static_cast<unsigned char>(s.it.table[tok.idxTI].value));
                    s.types[s.sp++] = s.it.table[tok.idxTI].id_data_type;
                    break;

                case LEX_ID:
                {
                    const int slot = s.places[tok.idxTI].slot;
                    if (slot < 0)
                        return false;

                    Emit(s, TBC::LOAD, static_cast<std::uint32_t>(slot));
                    s.types[s.sp++] = s.it.table[tok.idxTI].id_data_type;
                    break;
                }

                case PN::CALL:
                    if (!Call(s, tok))
                        return false;
                    break;

                case PN::JUMP_FALSE:
                case PN::JUMP:
                    if (s.sp == 0)
                        return false;

                    // При линейном обходе ПОЛИЗ JMP убирает тип ветки then.
                    --s.sp;
                    if (tok.lexema == PN::JUMP_FALSE)
                        Emit(s, TBC::JZ, 0);
                    else
                        Emit(s, TBC::JMP, 0);
                    break;

                case LEX_FLIP:
                    if (s.sp == 0)
                        return false;
                    Emit(s, TBC::BIT_NOT);
                    break;

                case PN::FILL:
                    break;

                default:
                {
                    TBC::Opcode op = TBC::ADD;
                    const Type result = Bin(tok.lexema, op);
                    if (result == Type::NONE || s.sp < 2)
                        return false;

                    --s.sp;
                    s.types[s.sp - 1] = result;
                    Emit(s, op);
                    break;
                }
                }
            }

            s.off[end - start] = static_cast<std::uint32_t>(s.img.code.size);

            // Переводим смещения ПОЛИЗ в адреса байтов.
            for (std::size_t i = start; i < end; ++i)
            {
                const LT::Entry& tok = s.lt.table[i];
                if (tok.lexema != PN::JUMP_FALSE && tok.lexema != PN::JUMP)
                    continue;

                if (tok.pos < 0 || static_cast<std::size_t>(tok.pos) > end - i - 1)
                    return false;

                const std::size_t target = i + 1 + tok.pos;
                Put32(s.img.code.data + s.off[i - start] + 1,
                    s.off[target - start]);
            }

            if (s.sp > 1)
                return false;

            type = Type::NONE;
            if (s.sp != 0)
                type = s.types[s.sp - 1];

            return true;
        }

        bool Body(State& s, std::size_t& pos, int next_slot)
        {
            std::size_t depth = 0;
            while (pos < s.lt.size)
            {
                const LT::Entry& tok = s.lt.table[pos];
                Type type = Type::NONE;

                switch (tok.lexema)
                {
                case LEX_RUNE:
                case LEX_FLUX:
                {
                    const int id = s.lt.table[pos + 1].idxTI;
                    pos += 5;
                    if (!Expr(s, pos, type) || type != s.it.table[id].id_data_type)
                        return false;

                    s.places[id].slot = next_slot++;
                    Emit(s, TBC::STORE, static_cast<std::uint32_t>(s.places[id].slot));
                    break;
                }

                case LEX_LISTEN:
                {
                    const int id = s.lt.table[pos + 1].idxTI;
                    const int slot = s.places[id].slot;
                    if (slot < 0)
                        return false;

                    if (s.it.table[id].id_data_type == Type::TRUTH)
                        Emit(s, TBC::READ_TRUTH, static_cast<std::uint32_t>(slot));
                    else
                        Emit(s, TBC::READ_OCTET, static_cast<std::uint32_t>(slot));

                    pos += 2;
                    break;
                }

                case LEX_CHANT:
                    ++pos;
                    if (s.lt.table[pos].lexema == LEX_STR_LITERAL)
                    {
                        const IT::Entry& literal = s.it.table[s.lt.table[pos].idxTI];
                        const std::uint32_t offset = Out::AddString(s.img, literal.str);
                        Emit(s, TBC::PRINT_STRING, offset);
                        ++pos;
                        break;
                    }

                    if (!Expr(s, pos, type) || type == Type::NONE)
                        return false;

                    if (type == Type::TRUTH)
                        Emit(s, TBC::PRINT_TRUTH);
                    else
                        Emit(s, TBC::PRINT_OCTET);
                    break;

                case LEX_CYCLE:
                    s.loops[depth++] = static_cast<std::uint32_t>(s.img.code.size);
                    ++pos;
                    continue;

                case LEX_UNTIL:
                    ++pos;
                    if (depth == 0 || !Expr(s, pos, type) || type != Type::TRUTH)
                        return false;

                    Emit(s, TBC::JZ, s.loops[--depth]);
                    break;

                case LEX_CLOSE:
                    ++pos;
                    return depth == 0;

                default:
                    if (tok.lexema == LEX_ID && s.lt.table[pos + 1].lexema == LEX_LEFT_ARROW)
                    {
                        const int slot = s.places[tok.idxTI].slot;
                        pos += 2;
                        if (slot < 0 || !Expr(s, pos, type) || type != s.it.table[tok.idxTI].id_data_type)
                            return false;

                        Emit(s, TBC::STORE, static_cast<std::uint32_t>(slot));
                    }
                    else if (!Expr(s, pos, type) || type != Type::NONE)
                        return false;
                    break;
                }

                if (s.lt.table[pos].lexema != LEX_SEMICOLON)
                    return false;
                ++pos;
            }

            return false;
        }

        bool Run(State& s)
        {
            std::size_t pos = 0;
            bool found = false;

            if (s.lt.size != 0 && s.lt.table[pos].lexema == LEX_SUMMON)
                pos += 3;

            while (pos < s.lt.size)
            {
                const bool spell = s.lt.table[pos].lexema == LEX_SPELL;
                if (!spell && s.lt.table[pos].lexema != LEX_RITUAL)
                    return false;

                const int id = s.lt.table[pos + 1].idxTI;
                const bool main = !spell && s.it.table[id].name == "main";
                s.places[id].addr = static_cast<std::uint32_t>(s.img.code.size);
                if (main)
                {
                    s.img.entry = s.places[id].addr;
                    found = true;
                }

                pos += 3;
                int next_slot = 0;
                while (s.lt.table[pos].lexema != LEX_RIGHTHESIS)
                {
                    s.places[s.lt.table[pos].idxTI].slot = next_slot++;
                    pos += 3;
                    if (s.lt.table[pos].lexema == LEX_COMMA)
                        ++pos;
                }

                if (spell)
                {
                    pos += 4;
                    Type type = Type::NONE;
                    if (!Expr(s, pos, type) || type != s.it.table[id].id_data_type)
                        return false;

                    Emit(s, TBC::RET_VALUE);
                    ++pos;
                }
                else
                {
                    pos += 3;
                    if (!Body(s, pos, next_slot))
                        return false;

                    if (main)
                        Emit(s, TBC::HALT);
                    else
                        Emit(s, TBC::RET);
                }
            }

            return found;
        }
    }

    bool Generate(const LT::LexTable& lt, const IT::IdTable& it, Out::IMAGE& img)
    {
        Out::IMAGE tmp{};
        State s{ lt, it, tmp };
        bool ok;
        try
        {
            Init(s);
            ok = Run(s);
        }
        catch (...)
        {
            Free(s);
            Out::Free(tmp);
            throw;
        }

        Free(s);
        if (!ok)
        {
            Out::Free(tmp);
            return false;
        }

        Out::Free(img);
        img = tmp;
        return true;
    }
}