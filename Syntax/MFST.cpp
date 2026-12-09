#include "../Common/stdadx.h"
#include "MFST.h"

#include <cstdlib>
#include <limits>
#include <new>
#include <ostream>

namespace MFST
{
    namespace
    {
        constexpr int ERR_PROGRAM = 200;
        constexpr std::size_t WIDTH = 25;

        struct Node
        {
            GRBALPHABET sym;
            int err;
            std::size_t prev;
        };

        struct Save
        {
            std::size_t pos;
            std::size_t top;
            std::size_t used;
            std::size_t count;
            short alt;
        };

        struct Diag
        {
            std::size_t pos;
            int code;
        };

        struct State
        {
            const LT::LexTable& lt;
            const GRB::Greibach& gr;
            std::ostream* trace;
            Node* stack = nullptr;
            Save* saves = nullptr;
            AppliedRule* rules = nullptr;
            std::size_t stack_cap = 0, save_cap = 0, rule_cap = 0;
            std::size_t top = 0, used = 1, saved = 0, count = 0;
            std::size_t pos = 0, step = 0, errors = 0;
            short alt = 0;
            Diag diag[MAX_ERRORS]{};
        };

        enum Status { Next, Ok, Fail };

        void* Grow(void* data, std::size_t& cap, std::size_t size)
        {
            const std::size_t max = (std::numeric_limits<std::size_t>::max)() / size;
            if (cap == max)
                throw std::bad_alloc();

            std::size_t next = 32;
            if (cap > max / 2)
                next = max;
            else if (cap != 0)
                next = cap * 2;

            void* ptr = std::realloc(data, next * size);
            if (!ptr)
                throw std::bad_alloc();

            cap = next;
            return ptr;
        }

        void Push(State& s, GRBALPHABET sym, int err)
        {
            if (s.used >= s.stack_cap)
                s.stack = static_cast<Node*>(Grow(s.stack, s.stack_cap, sizeof(Node)));

            s.stack[s.used] = { sym, err, s.top };
            s.top = s.used++;
        }

        GRBALPHABET Tok(const State& s, std::size_t pos)
        {
            if (pos < s.lt.size)
                return s.lt.table[pos].lexema;
            return s.gr.end;
        }

        void Col(std::ostream& out, const char* text, std::size_t width)
        {
            out << text;
            std::size_t len = 0;
            for (std::size_t i = 0; text[i] != '\0'; ++i)
            {
                const unsigned char ch = static_cast<unsigned char>(text[i]);
                if ((ch & 0xc0) != 0x80)
                    ++len;
            }

            for (; len < width; ++len)
                out.put(' ');
            out << " : ";
        }

        void Row(std::ostream& out, const char* step, const char* rule,
            const char* tape, const char* stack)
        {
            Col(out, step, 6);
            Col(out, rule, 40);
            Col(out, tape, 30);
            out << stack << '\n';
        }

        void Trace(const State& s, const char* rule = "")
        {
            if (!s.trace)
                return;

            char tape[WIDTH + 1]{}, stack[WIDTH + 1]{};
            std::size_t tn = 0, sn = 0;
            while (tn < WIDTH && s.pos + tn <= s.lt.size)
            {
                tape[tn] = GRB::symbolChar(Tok(s, s.pos + tn));
                ++tn;
            }

            std::size_t p = s.top;
            while (p != 0 && sn < WIDTH)
            {
                stack[sn++] = GRB::symbolChar(s.stack[p].sym);
                p = s.stack[p].prev;
            }

            Row(*s.trace, std::to_string(s.step).c_str(), rule, tape, stack);
        }

        void SaveErr(State& s, int code)
        {
            std::size_t i = 0;
            while (i < s.errors && s.diag[i].pos > s.pos)
                ++i;

            if (i == MAX_ERRORS || (i < s.errors && s.diag[i].pos == s.pos))
                return;

            if (s.errors < MAX_ERRORS)
                ++s.errors;
            for (std::size_t j = s.errors - 1; j > i; --j)
                s.diag[j] = s.diag[j - 1];

            s.diag[i] = { s.pos, code };
        }

        Status Restore(State& s)
        {
            if (s.saved == 0)
                return Fail;

            const Save& old = s.saves[--s.saved];
            s.pos = old.pos;
            s.top = old.top;
            s.used = old.used;
            s.count = old.count;
            s.alt = old.alt;
            Trace(s, "RESSTATE");
            return Next;
        }

        Status Step(State& s)
        {
            const std::size_t end = s.lt.size + 1;
            if (s.pos == end && s.top == 0)
                return Ok;

            if (s.pos == end || s.top == 0)
            {
                Trace(s, "Несогласованный конец разбора");
                SaveErr(s, ERR_PROGRAM);
                return Restore(s);
            }

            const GRBALPHABET tok = Tok(s, s.pos);
            const Node top = s.stack[s.top];
            if (top.sym > 0)
            {
                if (top.sym != tok)
                {
                    Trace(s, "TS_NOK/NS_NORULECHAIN");
                    SaveErr(s, top.err);
                    return Restore(s);
                }

                Trace(s);
                s.top = top.prev;
                ++s.pos;
                s.alt = 0;
                return Next;
            }

            const short num = GRB::findRule(s.gr, top.sym);
            if (num < 0)
            {
                Trace(s, "NS_ERROR");
                SaveErr(s, ERR_PROGRAM);
                return Fail;
            }

            const GRB::Rule& rule = s.gr.rules[num];
            const short alt = GRB::findChain(rule, tok, s.alt);
            if (alt < 0)
            {
                Trace(s, "NS_NORULECHAIN");
                SaveErr(s, rule.error);
                return Restore(s);
            }

            if (s.trace)
                Trace(s, GRB::ruleText(rule, alt).c_str());

            const short next = GRB::findChain(rule, tok, static_cast<short>(alt + 1));
            if (next >= 0)
            {
                if (s.saved == s.save_cap)
                    s.saves = static_cast<Save*>(Grow(s.saves, s.save_cap, sizeof(Save)));

                // Ветки разделяют уже записанные узлы стека.
                s.saves[s.saved++] = { s.pos, s.top, s.used, s.count, next };
                if (s.trace)
                    Trace(s, ("SAVESTATE: " + std::to_string(s.saved)).c_str());
            }

            if (s.count == s.rule_cap)
                s.rules = static_cast<AppliedRule*>(Grow(s.rules, s.rule_cap, sizeof(AppliedRule)));
            s.rules[s.count++] = { s.pos, num, alt };
            s.top = top.prev;

            const GRB::Chain& chain = rule.chains[alt];
            for (short i = chain.size; i > 0; --i)
                Push(s, chain.symbols[i - 1], rule.error);

            Trace(s);
            s.alt = 0;
            return Next;
        }

        Result Run(State& s)
        {
            Push(s, s.gr.end, ERR_PROGRAM);
            Push(s, s.gr.start, ERR_PROGRAM);

            if (s.trace)
                Row(*s.trace, "Шаг", "Правило", "Входная лента", "Стек");

            Status status = Step(s);
            while (status == Next)
            {
                ++s.step;
                status = Step(s);
            }

            Result res;
            res.accepted = status == Ok;
            Trace(s, res.accepted ? "LENTA_END" : "Разбор прерван");
            if (s.trace)
            {
                *s.trace << std::string(100, '-') << '\n';
                if (res.accepted)
                    *s.trace << "Синтаксический анализ выполнен без ошибок. Лексем: " << s.lt.size << '\n';
                else
                    *s.trace << "Синтаксический анализ завершён с ошибкой.\n";
            }

            if (res.accepted)
            {
                res.rules = s.rules;
                res.count = s.count;
                s.rules = nullptr;
                return res;
            }

            res.error_count = s.errors;
            for (std::size_t i = 0; i < s.errors; ++i)
            {
                const Diag& d = s.diag[i];
                int line = 1, col = 1;
                if (s.lt.size != 0)
                {
                    const LT::Entry& tok = s.lt.table[d.pos < s.lt.size ? d.pos : s.lt.size - 1];
                    line = tok.sn;
                    col = tok.pos;
                }
                res.errors[i] = Error::geterrorin(d.code, line, col);
            }

            return res;
        }

        void Clean(State& s)
        {
            std::free(s.stack);
            std::free(s.saves);
            std::free(s.rules);
        }
    }

    Result parse(const LT::LexTable& lt, const GRB::Greibach& gr, std::ostream* trace)
    {
        State s{ lt, gr, trace };
        try
        {
            Result res = Run(s);
            Clean(s);
            return res;
        }
        catch (...)
        {
            Clean(s);
            throw;
        }
    }

    void writeRules(const Result& res, const GRB::Greibach& gr, std::ostream& out)
    {
        for (std::size_t i = 0; i < res.count; ++i)
        {
            const AppliedRule& step = res.rules[i];
            out << step.position << ": " << GRB::ruleText(gr.rules[step.rule], step.chain) << '\n';
        }
    }

    void Free(Result& res)
    {
        std::free(res.rules);
        res.rules = nullptr;
        res.count = 0;
    }
}