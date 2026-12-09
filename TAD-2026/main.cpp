#include "../Common/stdadx.h"
#include "../Common/Error.h"
#include "../Common/Parm.h"
#include "../Common/In.h"
#include "../Common/Log.h"
#include "../Common/Out.h"
#include "../Lexer/Lexer.h"
#include "../Syntax/MFST.h"
#include "../Semantic/Semantic.h"
#include "../PolishNotation/PolishNotation.h"
#include "../Generator/Generator.h"
#include "../VM/VM.h"

namespace
{
    struct Work
    {
        Lexer::LEX lex{};
        MFST::Result syn{};
        Semantic::Result sem{};
        Out::IMAGE img{};
    };

    void Free(Work& w)
    {
        Out::Free(w.img);
        Semantic::Free(w.sem);
        MFST::Free(w.syn);
        Lexer::Free(w.lex);
    }

    int Report(Log::LOG& log, const Error::Entry* errors, std::size_t count)
    {
        Log::WriteSection(log, LOG_SECT_ERRORS);
        for (std::size_t i = 0; i < count; ++i)
        {
            printf("%s\n", Error::ToString(errors[i]).c_str());
            Log::WriteError(log, errors[i]);
        }

        Log::Flush(log);
        return 1;
    }

    int Run(Log::LOG& log, Work& w, const Parm::PARM& parm)
    {
        Log::WriteHeader(log, parm);

        const In::IN in = In::GetIn(parm.in);
        Log::WriteSource(log, in);
        if (in.error_count != 0)
            return Report(log, in.errors, in.error_count);

        w.lex = Lexer::Analyze(in);
        if (w.lex.count != 0)
            return Report(log, w.lex.errors, w.lex.count);

        auto& lt = w.lex.lexTable;
        auto& it = w.lex.idTable;
        const auto gr = GRB::getGreibach();

        Log::WriteSection(log, "Трассировка синтаксического анализа");
        if (parm.run)
        {
            w.syn = MFST::parse(lt, gr, &log.file);
        }
        else
        {
            std::ostringstream trace;
            w.syn = MFST::parse(lt, gr, &trace);

            const auto text = trace.str();
            log.file << text;
            std::cout << text;
        }
        Log::WriteLine(log, "");

        if (!w.syn.accepted)
        {
            if (w.syn.error_count != 0)
                throw w.syn.errors[0];

            throw Error::geterror(200);
        }

        w.sem = Semantic::Analyze(lt, it);
        Log::WriteLexTable(log, lt);
        Log::WriteIdTable(log, it);
        MFST::Free(w.syn);

        if (w.sem.count != 0)
            return Report(log, w.sem.errors, w.sem.count);

        std::ostringstream pn;
        const int failed = PN::Transform(lt, it, &pn, !parm.run);
        if (failed >= 0)
        {
            if (static_cast<std::size_t>(failed) >= lt.size)
                throw Error::geterror(204);

            const auto& tok = lt.table[failed];
            throw Error::geterrorin(204, tok.sn, tok.pos);
        }

        Log::WriteSection(log, LOG_SECT_RPN);
        Log::WriteLine(log, pn.str().c_str());

        Log::WriteSection(log, "Таблица лексем после ПОЛИЗ");
        PN::WriteTable(log.file, lt);

        if (!Gen::Generate(lt, it, w.img))
        {
            const char* text = "Генератор не смог сформировать байт-код.";
            printf("%s\n", text);
            Log::WriteSection(log, LOG_SECT_ERRORS);
            Log::WriteLine(log, text);
            Log::Flush(log);
            return 1;
        }

        Out::Write(parm.out, w.img);
        Log::Flush(log);
        return 0;
    }
}

int wmain(int argc, wchar_t* argv[])
{
    SetConsoleCP(CP_UTF8);
    SetConsoleOutputCP(CP_UTF8);

    Log::LOG log;
    Work w{};
    try
    {
        const auto parm = Parm::GetParm(argc, argv);
        log = Log::Open(parm.log);
        const int status = Run(log, w, parm);
        Free(w);

        if (status == 0 && parm.run)
            VM::Run(parm.out);

        return status;
    }
    catch (const Error::Entry& err)
    {
        Free(w);
        if (err.id == 3)
        {
            printf("%s\n", Error::ToString(err).c_str());
            return 1;
        }

        try
        {
            return Report(log, &err, 1);
        }
        catch (const Error::Entry& log_err)
        {
            printf("%s\n", Error::ToString(log_err).c_str());
            return 1;
        }
    }
    catch (...)
    {
        Free(w);
        throw;
    }
}