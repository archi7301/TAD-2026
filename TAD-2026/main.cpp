#include "../Common/stdadx.h"
#include "../Common/Error.h"
#include "../Common/Parm.h"
#include "../Common/In.h"
#include "../Common/Log.h"
#include "../Lexer/Lexer.h"
#include "../Syntax/MFST.h"
#include "../Semantic/Semantic.h"
#include "../PolishNotation/PolishNotation.h"

static void PrintError(const Error::Entry& error)
{
    printf("%s\n", Error::ToString(error).c_str());
}

static int ReportErrors(Log::LOG& log, const std::vector<Error::Entry>& errors)
{
    Log::WriteSection(log, LOG_SECT_ERRORS);

    for (const Error::Entry& error : errors)
    {
        PrintError(error);
        Log::WriteError(log, error);
    }

    Log::Flush(log);
    return 1;
}

int wmain(int argc, wchar_t* argv[])
{
    SetConsoleCP(CP_UTF8);
    SetConsoleOutputCP(CP_UTF8);

    Log::LOG log;
    try
    {
        const Parm::PARM parm = Parm::GetParm(argc, argv);
        log = Log::Open(parm.log);
        Log::WriteHeader(log, parm);

        const In::IN in = In::GetIn(parm.in);
        Log::WriteSource(log, in);
        if (!in.errors.empty())
            return ReportErrors(log, in.errors);

        Lexer::LEX lex = Lexer::Analyze(in);
        if (!lex.errors.empty())
            return ReportErrors(log, lex.errors);

        const auto grammar = GRB::getGreibach();
        const auto syntax = MFST::parse(lex.lexTable, grammar, &std::cout);
        if (!syntax.accepted)
            throw syntax.errors[0].value_or(Error::geterror(200));

        const auto semanticErrors = Semantic::Analyze(lex.lexTable, lex.idTable);
        Log::WriteLexTable(log, lex.lexTable);
        Log::WriteIdTable(log, lex.idTable);

        std::ostringstream rules;
        MFST::writeRules(syntax, grammar, rules);
        Log::WriteSection(log, LOG_SECT_TREE);
        Log::WriteLine(log, rules.str().c_str());

        if (!semanticErrors.empty())
            return ReportErrors(log, semanticErrors);

        std::ostringstream rpn;

        const int failed = PN::Transform(lex.lexTable, lex.idTable, &rpn);
        if (failed >= 0)
        {
            const auto& token = lex.lexTable.table[failed];
            throw Error::geterrorin(204, token.sn, token.pos);
        }

        Log::WriteSection(log, LOG_SECT_RPN);
        Log::WriteLine(log, rpn.str().c_str());

        Log::Flush(log);
        return 0;
    }
    catch (const Error::Entry& error)
    {
        PrintError(error);
        if (error.id == 3)
            return 1;

        try
        {
            Log::WriteSection(log, LOG_SECT_ERRORS);
            Log::WriteError(log, error);
            Log::Flush(log);
        }
        catch (const Error::Entry& logError)
        {
            PrintError(logError);
        }

        return 1;
    }
}