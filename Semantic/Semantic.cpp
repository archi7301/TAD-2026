#include "../Common/stdadx.h"
#include "Semantic.h"

#include <array>
#include <utility>

namespace Semantic
{
    struct Block
    {
        int id;
        std::size_t decl;
        std::size_t bodyBegin;
        std::size_t bodyEnd;
        std::vector<int> params;
    };

    struct LibEntry
    {
        const char* name;
        int idx = IT::TI_NULLIDX;
    };

    using Library = std::array<LibEntry, 4>;
    using ScopeStack = std::vector<std::vector<int>>;

    static IT::ID_DATA_TYPE read_type(const LT::Entry& token)
    {
        return token.attr == LT::ATTR_OCTET
            ? IT::ID_DATA_TYPE::OCTET
            : IT::ID_DATA_TYPE::TRUTH;
    }

    static const LibEntry* find_lib(const Library& lib, const std::string& name)
    {
        for (const auto& entry : lib)
        {
            if (name == entry.name)
                return &entry;
        }
        return nullptr;
    }

    static const Block* find_block(const std::vector<Block>& blocks, 
        const std::vector<IT::Entry>& ids, const std::string& name)
    {
        for (const auto& block : blocks)
        {
            if (ids[block.id].name == name)
                return &block;
        }
        return nullptr;
    }

    static int find_param(const Block& block, const std::vector<IT::Entry>& ids, const std::string& name)
    {
        for (int id : block.params)
        {
            if (ids[id].name == name)
                return id;
        }
        return IT::TI_NULLIDX;
    }

    static int find_visible_value(const ScopeStack& scopes, const std::vector<IT::Entry>& ids, const std::string& name)
    {
        for (auto itScope = scopes.rbegin(); itScope != scopes.rend(); ++itScope)
        {
            for (int id : *itScope)
            {
                if (ids[id].name == name)
                    return id;
            }
        }
        return IT::TI_NULLIDX;
    }

    static void analyze_decl(
        std::size_t& cursor,
        ScopeStack& scopes,
        LT::LexTable& lt,
        IT::IdTable& it,
        const std::vector<Block>& blocks,
        const Library& lib,
        std::vector<Error::Entry>& errors)
    {
		auto& tokens = lt.table;
		auto& ids = it.table;

		const std::size_t namePos = cursor + 1;
		const int id = tokens[namePos].idxTI;
		const std::string name = ids[id].name;

		const IT::ID_TYPE kind = tokens[cursor].lexema == LEX_RUNE
			? IT::ID_TYPE::RUNE
			: IT::ID_TYPE::FLUX;

		const IT::ID_DATA_TYPE type = read_type(tokens[cursor + 3]);

        bool isValid = true;
		if (find_lib(lib, name))
		{
			errors.push_back(Error::geterrorin(306, tokens[namePos].sn, tokens[namePos].pos));
			isValid = false;
		}

        else if (find_block(blocks, ids, name) != nullptr || find_visible_value(scopes, ids, name) != IT::TI_NULLIDX)
        {
            errors.push_back(Error::geterrorin(302, tokens[namePos].sn, tokens[namePos].pos));
            isValid = false;
        }

        cursor += 5;
		analyze_expr_to_semi(cursor, scopes, lt, it, blocks, lib, errors);

		if (isValid)
		{
			auto& entry = ids[id];
			entry.id_type = kind;
			entry.id_data_type = type;
			scopes.back().push_back(id);
		}

    }

    static void analyze_expr_to_semi(
        std::size_t& cursor,
        const ScopeStack& scopes,
        LT::LexTable& lt,
        IT::IdTable& it,
        const std::vector<Block>& blocks,
        const Library& lib,
        std::vector<Error::Entry>& errors)
    {

    }

    static void analyze_assignment(
        std::size_t& cursor,
        const ScopeStack& scopes,
        LT::LexTable& lt,
        IT::IdTable& it,
        const std::vector<Block>& blocks,
        const Library& lib,
        std::vector<Error::Entry>& errors)
    {
		auto& tokens = lt.table;
		auto& ids = it.table;

		auto& target = tokens[cursor];
		const int id = find_visible_value(scopes, ids, ids[target.idxTI].name);

		if (id == IT::TI_NULLIDX)
			errors.push_back(Error::geterrorin(303, target.sn, target.pos));
        else
        {
            target.idxTI = id;
            if (ids[id].id_type == IT::ID_TYPE::FLUX)
				errors.push_back(Error::geterrorin(311, target.sn, target.pos));

			cursor += 2;
			analyze_expr_to_semi(cursor, scopes, lt, it, blocks, lib, errors);
        }
    }

    static void analyze_proc_call(
        std::size_t& cursor,
        const ScopeStack& scopes,
        LT::LexTable& lt,
        IT::IdTable& it,
        const std::vector<Block>& blocks,
        const Library& lib,
        std::vector<Error::Entry>& errors)
    {

    }

    static void analyze_cycle(
        std::size_t& cursor,
        std::size_t end,
        ScopeStack& scopes,
        LT::LexTable& lt,
        IT::IdTable& it,
        const std::vector<Block>& blocks,
        const Library& lib,
        std::vector<Error::Entry>& errors);

    static void analyze_stmt(
        std::size_t& cursor,
        std::size_t bodyEnd,
        ScopeStack& scopes,
        LT::LexTable& lt,
        IT::IdTable& it,
        const std::vector<Block>& blocks,
        const Library& lib,
        std::vector<Error::Entry>& errors)
    {
        auto& tokens = lt.table;

        while (cursor < bodyEnd && tokens[cursor].lexema != LEX_UNTIL)
        {
            switch (tokens[cursor].lexema)
            {
                case LEX_RUNE:
                case LEX_FLUX:
                    analyze_decl(cursor, scopes, lt, it, blocks, lib, errors);
                    break;

                case LEX_CHANT:
                    ++cursor;
					analyze_expr_to_semi(cursor, scopes, lt, it, blocks, lib, errors);

                case LEX_ID:
                    if (tokens[cursor + 1].lexema == LEX_LEFT_ARROW)
						analyze_assignment(cursor, scopes, lt, it, blocks, lib, errors);
                    else
						analyze_proc_call(cursor, scopes, lt, it, blocks, lib, errors);

                case LEX_CYCLE:
					analyze_cycle(cursor, bodyEnd, scopes, lt, it, blocks, lib, errors);
					break;

				default:
					++cursor;
					break;

            }
        }
    }

    std::vector<Error::Entry> Analyze(LT::LexTable& lt, IT::IdTable& it)
    {
        std::vector<Error::Entry> errors;
        std::vector<Block> blocks;
        auto& tokens = lt.table;
        auto& ids = it.table;

        Library lib{ { { "day" },{ "month" },{ "hour" },{ "minute" } } };
        const bool hasLore = !tokens.empty() && tokens.front().lexema == LEX_SUMMON;

        if (hasLore)
        {
            for (auto& builtin : lib)
            {
                IT::Entry entry{};
                entry.name = builtin.name;
                entry.id_type = IT::ID_TYPE::LIB;
                entry.id_data_type = IT::ID_DATA_TYPE::OCTET;
                builtin.idx = static_cast<int>(ids.size());
                ids.push_back(std::move(entry));
            }
        }

        for (std::size_t i = 0; i < tokens.size(); ++i)
        {
            const bool isSpell = tokens[i].lexema == LEX_SPELL;
            if (!isSpell && tokens[i].lexema != LEX_RITUAL)
                continue;

            const auto& nameToken = tokens[i + 1];
            Block block{};
            block.id = nameToken.idxTI;
            block.decl = i;

            auto& decl = ids[block.id];
            if (find_lib(lib, decl.name))
                errors.push_back(Error::geterrorin(306, nameToken.sn, nameToken.pos));

            decl.id_type = isSpell ? IT::ID_TYPE::FUNC : IT::ID_TYPE::PROC;

            i += 3;
            while (tokens[i].lexema != LEX_RIGHTHESIS)
            {
                const auto& paramToken = tokens[i];
                auto& param = ids[paramToken.idxTI];

                if (find_lib(lib, param.name))
                    errors.push_back(Error::geterrorin(306, paramToken.sn, paramToken.pos));

                param.id_type = IT::ID_TYPE::PARAM;
                param.id_data_type = read_type(tokens[i + 2]);
                param.scope = decl.name;
                block.params.push_back(paramToken.idxTI);

                i += 3;
                if (tokens[i].lexema == LEX_COMMA)
                    ++i;
            }

            decl.id_data_type = isSpell ? read_type(tokens[i + 2]) : IT::ID_DATA_TYPE::NONE;
            i += isSpell ? 4 : 3;

            block.bodyBegin = i;
            const char end = isSpell ? LEX_SEMICOLON : LEX_CLOSE;
            while (tokens[i].lexema != end)
                ++i;

            block.bodyEnd = i;
            blocks.push_back(std::move(block));
        }

        for (const auto& block : blocks)
        {
            if (ids[block.id].id_type != IT::ID_TYPE::PROC)
            {
                ScopeStack scopes;
                scopes.push_back(block.params);
                size_t cursor = block.bodyBegin;

				analyze_stmt(cursor, block.bodyEnd, scopes, lt, it, blocks, lib, errors);
                continue;
            }
                
            if (ids[block.id].id_type != IT::ID_TYPE::FUNC)
                continue;

            for (std::size_t pos = block.bodyBegin; pos < block.bodyEnd; ++pos)
            {
                auto& token = tokens[pos];
                if (token.lexema != LEX_ID)
                    continue;

                const auto& name = ids[token.idxTI].name;
                const bool isCall = tokens[pos + 1].lexema == LEX_LEFTHESIS
                    || tokens[pos - 1].lexema == LEX_TILDE_ARROW;

                if (!isCall)
                {
                    const int param = find_param(block, ids, name);
                    if (param == IT::TI_NULLIDX)
                        errors.push_back(Error::geterrorin(303, token.sn, token.pos));
                    else
                        token.idxTI = param;
                    continue;
                }

                if (const auto* builtin = find_lib(lib, name))
                {
                    if (builtin->idx == IT::TI_NULLIDX)
                        errors.push_back(Error::geterrorin(305, token.sn, token.pos));
                    else
                        token.idxTI = builtin->idx;
                    continue;
                }

                const auto* target = find_block(blocks, ids, name);
                if (!target)
                    errors.push_back(Error::geterrorin(303, token.sn, token.pos));
                else if (target->decl > pos)
                    errors.push_back(Error::geterrorin(304, token.sn, token.pos));
                else if (ids[target->id].id_type == IT::ID_TYPE::PROC)
                    errors.push_back(Error::geterrorin(314, token.sn, token.pos));
                else
                    token.idxTI = target->id;
            }
        }

        return errors;
    }
}