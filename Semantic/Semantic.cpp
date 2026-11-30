#include "../Common/stdadx.h"
#include "Semantic.h"

namespace Semantic {
    struct Spell {
        int id;
        std::size_t decl;
        std::size_t bodyBegin;
        std::size_t bodyEnd;
        std::vector<int> params;
    };

    static IT::ID_DATA_TYPE ReadType(const LT::Entry& token) {
        return token.attr == LT::ATTR_OCTET ? IT::ID_DATA_TYPE::OCTET : IT::ID_DATA_TYPE::TRUTH;
    }

    std::vector<Error::Entry> Analyze(LT::LexTable& lt, IT::IdTable& it) {
        std::vector<Error::Entry> errors;
        auto& tokens = lt.table;
        auto& ids = it.table;
        std::vector<Spell> spells;

        // Сбор заголовков spell и границ их тел
        for (std::size_t i = 0; i < tokens.size(); ++i) {
            if (tokens[i].lexema != LEX_SPELL) continue;

            const int funcId = tokens[i + 1].idxTI;
            Spell spell{};
            spell.id = funcId;
            spell.decl = i;

            auto& func = ids[funcId];
            func.id_type = IT::ID_TYPE::FUNC;

            // После spell, имени и '(' начинается список параметров.
            i += 3;
            while (tokens[i].lexema != LEX_RIGHTHESIS) 
            {
                const int paramId = tokens[i].idxTI;
                auto& param = ids[paramId];
                param.id_type = IT::ID_TYPE::PARAM;
                param.id_data_type = ReadType(tokens[i + 2]);
                param.scope = func.name;
                spell.params.push_back(paramId);

                i += 3;
                if (tokens[i].lexema == LEX_COMMA) ++i;
            }

            // От ')' до тела идут '->', тип результата и '='.
            func.id_data_type = ReadType(tokens[i + 2]);
            i += 4;

            spell.bodyBegin = i;
            while (tokens[i].lexema != LEX_SEMICOLON) ++i;
            spell.bodyEnd = i;

            spells.push_back(spell);
        }

        // Проверка тел функций после сбора всех заголовков
        for (const auto& spell : spells) 
        {
            for (std::size_t pos = spell.bodyBegin; pos < spell.bodyEnd; ++pos) 
            {
                auto& token = tokens[pos];
                if (token.lexema != LEX_ID) 
                    continue;

                const auto& name = ids[token.idxTI].name;

                // Разрешение вызовов функций: double(n) или n ~> double
                if (tokens[pos + 1].lexema == LEX_LEFTHESIS || tokens[pos - 1].lexema == LEX_TILDE_ARROW) 
                {
                    for (const auto& target : spells) 
                    {
                        if (ids[target.id].name != name) 
                            continue;

                        if (target.decl > pos)
                            errors.push_back(Error::geterrorin(304, token.sn, token.pos));
                        else
                            token.idxTI = target.id;
                        break;
                    }
                    continue;
                }

                // Разрешение параметров
                int decl = IT::TI_NULLIDX;
                for (int paramId : spell.params) 
                {
                    if (ids[paramId].name == name) 
                    {
                        decl = paramId;
                        break;
                    }
                }

                if (decl == IT::TI_NULLIDX)
                    errors.push_back(Error::geterrorin(303, token.sn, token.pos));
                else
                    token.idxTI = decl;
            }
        }

        return errors;
    }
}