#include "../Common/stdadx.h"
#include "GRB.h"
#include "../Common/LT.h"

#include <stdexcept>

namespace GRB
{
    namespace
    {
        using Sym = GRBALPHABET;

        constexpr Sym S = -'S', B = -'B', F = -'F', R = -'R';
        constexpr Sym P = -'P', PP = -'p', I = -'I', II = -'i';
        constexpr Sym V = -'V', A = -'A', O = -'O', L = -'L', LL = -'l', G = -'G';

        enum End { Func, Instr, Loop, Then, Else, Group, Arg, EndCount };
        enum Part { Expr, Term, Name, Tail, Cmp, CmpName, CmpTail, Pipe, PipeName, PipeTail, Parts };

        constexpr Sym EXPR_BASE = 128;
        constexpr short RULES = 14 + EndCount * Parts;
        constexpr char labels[] = "XUANTntHRJ";
        constexpr int end_err[] = { 201, 205, 206, 207, 207, 204, 208 };

        struct Data
        {
            short size;
            Rule rules[RULES];
        };

        // Набор правил выражения зависит от символа, который его завершает.
        Sym E(End end, Part part = Expr)
        {
            return static_cast<Sym>(-(EXPR_BASE + end * Parts + part));
        }

        Rule& NewRule(Data& gr, Sym left, int err)
        {
            if (gr.size == RULES)
                throw std::logic_error("GRB: too many rules");

            Rule& rule = gr.rules[gr.size++];
            rule.left = left;
            rule.error = err;
            return rule;
        }

        void Add(Rule& rule, Sym a, Sym b = 0, Sym c = 0,
            Sym d = 0, Sym e = 0, Sym f = 0)
        {
            if (rule.size == MAX_ALT)
                throw std::logic_error("GRB: too many alternatives");

            const Sym seq[MAX_CHAIN] = { a, b, c, d, e, f };
            Chain& chain = rule.chains[rule.size++];
            for (short i = 0; i < MAX_CHAIN && seq[i] != 0; ++i)
                chain.symbols[chain.size++] = seq[i];
        }

        void Blocks(Rule& r)
        {
            Add(r, LEX_SPELL, F, E(Func));
            Add(r, LEX_RITUAL, R, I);
        }

        void Stmts(Rule& r, Sym tail)
        {
            Add(r, LEX_RUNE, V, tail);
            Add(r, LEX_FLUX, V, tail);
            Add(r, LEX_ID, A, tail);
            Add(r, LEX_CHANT, O, tail);
            Add(r, LEX_LISTEN, LEX_ID, LEX_SEMICOLON, tail);
            Add(r, LEX_CYCLE, L, tail);
        }

        void Program(Data& gr)
        {
            const Sym id = LEX_ID, lp = LEX_LEFTHESIS, rp = LEX_RIGHTHESIS;
            const Sym type = LEX_OCTET, colon = LEX_COLON, eq = LEX_EQUALS;
            const Sym put = LEX_LEFT_ARROW, semi = LEX_SEMICOLON;

            Rule& start = NewRule(gr, S, 200);
            Add(start, LEX_SUMMON, LEX_LORE, semi, B);
            Blocks(start);
            Blocks(NewRule(gr, B, 200));

            Add(NewRule(gr, F, 201), id, lp, P, LEX_RIGHT_ARROW, type, eq);
            Add(NewRule(gr, R, 202), id, lp, P, eq, LEX_OPEN);
            Rule& params = NewRule(gr, P, 203);
            Add(params, rp);
            Add(params, id, colon, type, PP);
            Rule& more = NewRule(gr, PP, 203);
            Add(more, rp);
            Add(more, LEX_COMMA, P);

            Stmts(NewRule(gr, I, 205), II);
            Rule& proc = NewRule(gr, II, 205);
            Stmts(proc, II);
            Add(proc, LEX_CLOSE);
            Add(proc, LEX_CLOSE, B);

            Add(NewRule(gr, V, 205), id, colon, type, put, E(Instr));
            Rule& assign = NewRule(gr, A, 205);
            Add(assign, put, E(Instr));
            Add(assign, lp, G, semi);

            Stmts(NewRule(gr, L, 206), LL);
            Rule& loop = NewRule(gr, LL, 206);
            Stmts(loop, LL);
            Add(loop, LEX_UNTIL, E(Loop));
        }

        void Atom(Rule& r, Sym term, Sym name, Sym tail)
        {
            Add(r, LEX_INT_LITERAL, tail);
            Add(r, LEX_ID, name);
            Add(r, LEX_FLIP, term);
            Add(r, LEX_LEFTHESIS, E(Group), tail);
        }

        void ExprStart(Rule& r, End end)
        {
            Atom(r, E(end, Term), E(end, Name), E(end, Tail));
            Add(r, LEX_WHEN, E(Then), E(Else), E(end));
        }

        void Finish(Rule& r, End end)
        {
            switch (end)
            {
            case Func:  Add(r, LEX_SEMICOLON); Add(r, LEX_SEMICOLON, B); break;
            case Instr:
            case Loop:  Add(r, LEX_SEMICOLON); break;
            case Then:  Add(r, LEX_THEN); break;
            case Else:  Add(r, LEX_ELSE); break;
            case Group: Add(r, LEX_RIGHTHESIS); break;
            case Arg:   Add(r, LEX_RIGHTHESIS); Add(r, LEX_COMMA, G); break;
            default: break;
            }
        }

        void TailRules(Rule& r, End end, Part part)
        {
            const bool cmp = part == CmpName || part == CmpTail;
            const bool pipe = part == PipeName || part == PipeTail;
            const Sym ops[] = { LEX_STAR, LEX_PLUS, LEX_MINUS, LEX_MASK, LEX_FUSE };
            const Sym rel[] = { LEX_LEFT_ANGLE_BRACKET, LEX_RIGHT_ANGLE_BRACKET, LEX_EQUAL, LEX_NOT_EQUAL };

            if (!pipe)
            {
                const Sym next = E(end, cmp ? Cmp : Term);
                for (Sym op : ops)
                    Add(r, op, next);

                if (!cmp)
                    for (Sym op : rel)
                        Add(r, op, E(end, Cmp));
            }

            Add(r, LEX_TILDE_ARROW, E(end, Pipe));
            Finish(r, end);

            if (part == Name)
                Add(r, LEX_LEFTHESIS, G, E(end, Tail));
            else if (part == CmpName)
                Add(r, LEX_LEFTHESIS, G, E(end, CmpTail));
            else if (part == PipeName)
                Add(r, LEX_LEFTHESIS, G, E(end, PipeTail));
        }

        void ExprRules(Data& gr, End end)
        {
            ExprStart(NewRule(gr, E(end), 204), end);
            Atom(NewRule(gr, E(end, Term), 204), E(end, Term), E(end, Name), E(end, Tail));
            Atom(NewRule(gr, E(end, Cmp), 204), E(end, Cmp), E(end, CmpName), E(end, CmpTail));
            Add(NewRule(gr, E(end, Pipe), 204), LEX_ID, E(end, PipeName));

            const Part tails[] = { Name, Tail, CmpName, CmpTail, PipeName, PipeTail };
            for (Part part : tails)
                TailRules(NewRule(gr, E(end, part), end_err[end]), end, part);
        }

        Data Build()
        {
            Data gr{};
            Program(gr);
            for (int i = 0; i < EndCount; ++i)
                ExprRules(gr, static_cast<End>(i));

            Rule& output = NewRule(gr, O, 205);
            Add(output, LEX_STR_LITERAL, LEX_SEMICOLON);
            ExprStart(output, Instr);

            Rule& args = NewRule(gr, G, 208);
            Add(args, LEX_RIGHTHESIS);
            ExprStart(args, Arg);
            return gr;
        }

        void PrintSym(std::string& text, Sym sym)
        {
            if (sym > 0)
            {
                text += symbolChar(sym);
                return;
            }

            text += '<';
            text += symbolChar(sym);
            if (-sym >= EXPR_BASE)
                text += static_cast<char>('0' + (-sym - EXPR_BASE) / Parts);
            text += '>';
        }
    }

    Greibach getGreibach()
    {
        static const Data data = Build();
        return { data.size, S, '$', data.rules };
    }

    short findRule(const Greibach& gr, Sym sym)
    {
        for (short i = 0; i < gr.size; ++i)
            if (gr.rules[i].left == sym)
                return i;

        return -1;
    }

    short findChain(const Rule& rule, Sym tok, short from)
    {
        for (short i = from; i < rule.size; ++i)
            if (rule.chains[i].symbols[0] == tok)
                return i;

        return -1;
    }

    char symbolChar(Sym sym)
    {
        if (sym < 0 && -sym >= EXPR_BASE)
            return labels[(-sym - EXPR_BASE) % Parts];

        if (sym < 0)
            return static_cast<char>(-sym);
        return static_cast<char>(sym);
    }

    std::string ruleText(const Rule& rule, short alt)
    {
        const Chain& chain = rule.chains[alt];
        std::string text;
        PrintSym(text, rule.left);
        text += "->";
        for (short i = 0; i < chain.size; ++i)
            PrintSym(text, chain.symbols[i]);
        return text;
    }
}
