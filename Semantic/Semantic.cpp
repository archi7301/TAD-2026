#include "../Common/stdadx.h"
#include "Semantic.h"

#include <array>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

namespace Semantic
{
    namespace
    {
        using Type = IT::ID_DATA_TYPE;
        using Kind = IT::ID_TYPE;

        struct Block
        {
            int id;
            std::size_t decl;
            std::size_t bodyBegin;
            std::vector<int> params;
        };

        struct LibEntry
        {
            const char* name;
            int id = IT::TI_NULLIDX;
        };

        struct Scope
        {
            std::string name;
            std::vector<int> ids;
        };

        using ScopeStack = std::vector<Scope>;

        struct Analysis
        {
            std::vector<LT::Entry>& tokens;
            std::vector<IT::Entry>& ids;
            std::vector<Error::Entry> errors;
            std::vector<Block> blocks;
            std::array<LibEntry, 4> library{ { { "day" },{ "month" },{ "hour" },{ "minute" } } };
        };

        enum class CallContext { Expression, Statement, Pipeline };

        static void report(Analysis& state, int code, const LT::Entry& token)
        {
            state.errors.push_back(Error::geterrorin(code, token.sn, token.pos));
        }

        static Type read_type(const LT::Entry& token)
        {
            return token.attr == LT::ATTR_OCTET ? Type::OCTET : Type::TRUTH;
        }

        static const LibEntry* find_lib(const Analysis& state, const std::string& name)
        {
            for (const auto& entry : state.library)
            {
                if (name == entry.name)
                    return &entry;
            }
            return nullptr;
        }

        static const Block* find_block(const Analysis& state, const std::string& name)
        {
            for (const auto& block : state.blocks)
            {
                if (state.ids[block.id].name == name)
                    return &block;
            }
            return nullptr;
        }

        static int find_visible_value(const Analysis& state, const ScopeStack& scopes,
            const std::string& name)
        {
            for (auto scope = scopes.rbegin(); scope != scopes.rend(); ++scope)
            {
                for (int id : scope->ids)
                {
                    if (state.ids[id].name == name)
                        return id;
                }
            }
            return IT::TI_NULLIDX;
        }

        static void register_library(Analysis& state)
        {
            if (state.tokens.empty() || state.tokens.front().lexema != LEX_SUMMON)
                return;

            for (auto& builtin : state.library)
            {
                IT::Entry entry{};
                entry.name = builtin.name;
                entry.id_type = Kind::LIB;
                entry.id_data_type = Type::OCTET;
                builtin.id = static_cast<int>(state.ids.size());
                state.ids.push_back(std::move(entry));
            }
        }

        static bool is_entry_point(const Analysis& state, const Block& block)
        {
            const auto& id = state.ids[block.id];
            return id.name == "main" && id.id_type == Kind::PROC && block.params.empty();
        }

        static void collect_blocks(Analysis& state)
        {
            auto& tokens = state.tokens;
            for (std::size_t i = 0; i < tokens.size(); ++i)
            {
                const bool spell = tokens[i].lexema == LEX_SPELL;
                if (!spell && tokens[i].lexema != LEX_RITUAL)
                    continue;

                const auto& nameToken = tokens[i + 1];
                Block block{ nameToken.idxTI, i, 0, {} };
                auto& decl = state.ids[block.id];
                decl.id_type = spell ? Kind::FUNC : Kind::PROC;

                i += 3;
                while (tokens[i].lexema != LEX_RIGHTHESIS)
                {
                    const auto& paramToken = tokens[i];
                    auto& param = state.ids[paramToken.idxTI];
                    bool duplicate = param.name == decl.name || find_block(state, param.name);
                    for (int id : block.params)
                    {
                        if (state.ids[id].name == param.name)
                            duplicate = true;
                    }

                    if (find_lib(state, param.name))
                        report(state, 306, paramToken);
                    else if (duplicate)
                        report(state, 302, paramToken);

                    param.id_type = Kind::PARAM;
                    param.id_data_type = read_type(tokens[i + 2]);
                    param.scope = decl.name;
                    block.params.push_back(paramToken.idxTI);

                    i += 3;
                    if (tokens[i].lexema == LEX_COMMA)
                        ++i;
                }

                if (find_lib(state, decl.name))
                    report(state, 306, nameToken);
                else if (const auto* previous = find_block(state, decl.name))
                {
                    // Повторную корректную точку входа проверяем отдельно.
                    if (!is_entry_point(state, block) || !is_entry_point(state, *previous))
                        report(state, 302, nameToken);
                }

                decl.id_data_type = spell ? read_type(tokens[i + 2]) : Type::NONE;
                block.bodyBegin = i + (spell ? 4 : 3);
                state.blocks.push_back(std::move(block));
            }
        }

        static void check_entry_point(Analysis& state)
        {
            bool found = false;
            for (const auto& block : state.blocks)
            {
                if (!is_entry_point(state, block))
                    continue;

                if (found)
                    report(state, 301, state.tokens[block.decl + 1]);
                found = true;
            }

            if (!found)
                state.errors.push_back(Error::geterror(300));
        }

        // Разрешение имён и проверка вызовов.

        static int resolve_value(Analysis& state, const ScopeStack& scopes, LT::Entry& token)
        {
            const int id = find_visible_value(state, scopes, state.ids[token.idxTI].name);
            if (id == IT::TI_NULLIDX)
                report(state, 303, token);
            else
                token.idxTI = id;
            return id;
        }

        static int resolve_call(Analysis& state, const ScopeStack& scopes,
            LT::Entry& token, std::size_t pos, CallContext context)
        {
            const auto& name = state.ids[token.idxTI].name;
            const bool statement = context == CallContext::Statement;
            const bool pipeline = context == CallContext::Pipeline;

            if (find_visible_value(state, scopes, name) != IT::TI_NULLIDX)
            {
                report(state, statement ? 205 : pipeline ? 316 : 204, token);
                return IT::TI_NULLIDX;
            }

            if (const auto* builtin = find_lib(state, name))
            {
                if (builtin->id == IT::TI_NULLIDX)
                    report(state, 305, token);
                else if (statement)
                    report(state, 205, token);
                else
                    return token.idxTI = builtin->id;
                return IT::TI_NULLIDX;
            }

            const auto* target = find_block(state, name);
            if (!target)
            {
                report(state, 303, token);
                return IT::TI_NULLIDX;
            }

            const bool procedure = state.ids[target->id].id_type == Kind::PROC;
            if (procedure && name == "main")
                report(state, 317, token);
            else if (target->decl > pos)
                report(state, 304, token);
            else if (procedure && !statement)
                report(state, 314, token);
            else if (!procedure && statement)
                report(state, 205, token);
            else
                return token.idxTI = target->id;

            return IT::TI_NULLIDX;
        }

        static Type expression_type(Analysis& state, const ScopeStack& scopes,
            std::size_t& pos);

        static Type call_type(Analysis& state, const ScopeStack& scopes, std::size_t& pos,
            CallContext context, Type input = Type::NONE)
        {
            const std::size_t namePos = pos++;
            auto& token = state.tokens[namePos];
            const int id = resolve_call(state, scopes, token, namePos, context);

            const bool pipeline = context == CallContext::Pipeline;
            std::vector<Type> args;
            if (pipeline)
                args.push_back(input);

            if (state.tokens[pos].lexema == LEX_LEFTHESIS)
            {
                ++pos;
                while (state.tokens[pos].lexema != LEX_RIGHTHESIS)
                {
                    args.push_back(expression_type(state, scopes, pos));
                    if (state.tokens[pos].lexema != LEX_COMMA)
                        break;
                    ++pos;
                }
                ++pos;
            }

            if (id == IT::TI_NULLIDX)
                return Type::NONE;

            const auto& callee = state.ids[id];
            const Block* block = callee.id_type == Kind::LIB ? nullptr : find_block(state, callee.name);
            const std::size_t expected = block ? block->params.size() : 0;
            if (args.size() != expected)
            {
                report(state, pipeline ? 316 : 309, token);
                return Type::NONE;
            }

            bool valid = true;
            for (std::size_t i = 0; i < args.size(); ++i)
            {
                if (args[i] == Type::NONE)
                {
                    valid = false;
                    continue;
                }

                if (args[i] != state.ids[block->params[i]].id_data_type)
                {
                    report(state, pipeline && i == 0 ? 316 : 309, token);
                    return Type::NONE;
                }
            }

            return valid ? callee.id_data_type : Type::NONE;
        }

        // Типы выражений. NONE подавляет ошибки, вызванные предыдущей диагностикой.

        static Type operand_type(Analysis& state, const ScopeStack& scopes, std::size_t& pos)
        {
            auto& token = state.tokens[pos];
            switch (token.lexema)
            {
            case LEX_FLIP:
            {
                ++pos;
                const Type operand = operand_type(state, scopes, pos);
                if (operand == Type::TRUTH)
                    report(state, 307, token);
                return operand == Type::OCTET ? Type::OCTET : Type::NONE;
            }
            case LEX_LEFTHESIS:
            {
                ++pos;
                const Type type = expression_type(state, scopes, pos);
                ++pos;
                return type;
            }
            case LEX_ID:
            {
                if (state.tokens[pos + 1].lexema == LEX_LEFTHESIS)
                    return call_type(state, scopes, pos, CallContext::Expression);

                ++pos;
                const int id = resolve_value(state, scopes, token);
                return id == IT::TI_NULLIDX ? Type::NONE : state.ids[id].id_data_type;
            }
            case LEX_INT_LITERAL:
            {
                ++pos;
                const auto& id = state.ids[token.idxTI];
                if (id.id_data_type == Type::OCTET && id.value > 255)
                {
                    report(state, 315, token);
                    return Type::NONE;
                }
                return id.id_data_type;
            }
            default:
                report(state, 204, token);
                ++pos;
                return Type::NONE;
            }
        }

        static int priority(char op)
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

        static Type binary_type(Analysis& state, const ScopeStack& scopes, std::size_t& pos, int minPriority)
        {
            Type left = operand_type(state, scopes, pos);
            for (;;)
            {
                const auto& op = state.tokens[pos];
                const int level = priority(op.lexema);
                if (level < minPriority)
                    break;

                ++pos;

                // При равном приоритете следующий оператор остаётся внешнему вызову.
                const Type right = binary_type(state, scopes, pos, level + 1);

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
                    report(state, 307, op);
                    left = Type::NONE;
                }
                else
                    left = level == 1 ? Type::TRUTH : Type::OCTET;
            }
            return left;
        }

        static void check_type(Analysis& state, Type actual, Type expected,
            int code, std::size_t pos)
        {
            if (actual != Type::NONE && actual != expected)
                report(state, code, state.tokens[pos]);
        }

        static Type expression_type(Analysis& state, const ScopeStack& scopes, std::size_t& pos)
        {
            if (state.tokens[pos].lexema == LEX_WHEN)
            {
                const std::size_t when = pos++;
                const Type condition = expression_type(state, scopes, pos);
                check_type(state, condition, Type::TRUTH, 312, when);

                ++pos; // then
                const Type first = expression_type(state, scopes, pos);
                const std::size_t otherwise = pos++;
                const Type second = expression_type(state, scopes, pos);

                if (first != Type::NONE)
                    check_type(state, second, first, 313, otherwise);
                return condition == Type::TRUTH && first == second ? first : Type::NONE;
            }

            Type type = binary_type(state, scopes, pos, 1);
            while (state.tokens[pos].lexema == LEX_TILDE_ARROW)
            {
                ++pos;
                type = call_type(state, scopes, pos, CallContext::Pipeline, type);
            }
            return type;
        }

        // Инструкции, области видимости и проверки типа в местах использования.

        static void analyze_decl(Analysis& state, ScopeStack& scopes, std::size_t& pos)
        {
            const std::size_t namePos = pos + 1;
            const auto& nameToken = state.tokens[namePos];
            auto& id = state.ids[nameToken.idxTI];
            const Kind kind = state.tokens[pos].lexema == LEX_RUNE ? Kind::RUNE : Kind::FLUX;
            const Type expected = read_type(state.tokens[pos + 3]);

            const auto* block = find_block(state, id.name);
            int error = 0;
            if (find_lib(state, id.name))
                error = 306;
            else if ((block && block->decl < namePos)
                || find_visible_value(state, scopes, id.name) != IT::TI_NULLIDX)
                error = 302;

            if (error)
                report(state, error, nameToken);

            pos += 5;
            const std::size_t begin = pos;
            const Type actual = expression_type(state, scopes, pos);
            check_type(state, actual, expected, 308, begin);
            ++pos;

            if (!error)
            {
                id.id_type = kind;
                id.id_data_type = expected;
                id.scope = scopes.back().name;
                scopes.back().ids.push_back(nameToken.idxTI);
            }
        }

        static void analyze_assignment(Analysis& state, const ScopeStack& scopes, std::size_t& pos)
        {
            auto& target = state.tokens[pos];
            const int id = resolve_value(state, scopes, target);
            if (id != IT::TI_NULLIDX && state.ids[id].id_type != Kind::FLUX)
                report(state, 311, target);

            pos += 2;
            const std::size_t begin = pos;
            const Type actual = expression_type(state, scopes, pos);
            if (id != IT::TI_NULLIDX && state.ids[id].id_type == Kind::FLUX)
                check_type(state, actual, state.ids[id].id_data_type, 308, begin);
            ++pos;
        }

        static void analyze_statements(Analysis& state, ScopeStack& scopes, std::size_t& pos)
        {
            for (;;)
            {
                switch (state.tokens[pos].lexema)
                {
                case LEX_RUNE:
                case LEX_FLUX:
                    analyze_decl(state, scopes, pos);
                    break;
                case LEX_LISTEN:
                {
                    auto& target = state.tokens[pos + 1];
                    const int id = resolve_value(state, scopes, target);

                    if (id != IT::TI_NULLIDX && state.ids[id].id_type != Kind::FLUX)
                        report(state, 311, target);

                    pos += 3;
                    break;
                }
                case LEX_CHANT:
                    ++pos;
                    if (state.tokens[pos].lexema == LEX_STR_LITERAL)
                        ++pos;
                    else
                        expression_type(state, scopes, pos);
                    ++pos;
                    break;
                case LEX_ID:
                    if (state.tokens[pos + 1].lexema == LEX_LEFT_ARROW)
                        analyze_assignment(state, scopes, pos);
                    else
                    {
                        call_type(state, scopes, pos, CallContext::Statement);
                        ++pos;
                    }
                    break;
                case LEX_CYCLE:
                {
                    const std::string scope = scopes.back().name + "/" + std::to_string(pos++);
                    scopes.push_back({ scope,{} });
                    analyze_statements(state, scopes, pos);
                    scopes.pop_back(); // Имена тела недоступны в until.

                    const std::size_t until = pos++;
                    const Type condition = expression_type(state, scopes, pos);
                    check_type(state, condition, Type::TRUTH, 312, until);
                    ++pos;
                    break;
                }
                default:
                    return; // close или until после успешного синтаксиса.
                }
            }
        }
    }

    std::vector<Error::Entry> Analyze(LT::LexTable& lt, IT::IdTable& it)
    {
        Analysis state{ lt.table, it.table,{},{} };
        register_library(state);
        collect_blocks(state);
        check_entry_point(state);

        for (const auto& block : state.blocks)
        {
            const auto& id = state.ids[block.id];
            ScopeStack scopes{ { id.name, block.params } };
            std::size_t pos = block.bodyBegin;

            if (id.id_type == Kind::PROC)
                analyze_statements(state, scopes, pos);
            else
            {
                const Type actual = expression_type(state, scopes, pos);
                check_type(state, actual, id.id_data_type, 310, block.bodyBegin);
            }
        }

        return std::move(state.errors);
    }
}