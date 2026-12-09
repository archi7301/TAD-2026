#pragma once

#include <fstream>

#include "Error.h"
#include "Parm.h"
#include "In.h"
#include "LT.h"
#include "IT.h"

#define LOG_TITLE         "Протокол трансляции TAD-2026"
#define LOG_LINE_WIDTH    60

#define LOG_SECT_SOURCE   "Исходный текст"
#define LOG_SECT_LEXEMS   "Таблица лексем"
#define LOG_SECT_IDS      "Таблица идентификаторов"
#define LOG_SECT_TREE     "Дерево разбора"
#define LOG_SECT_RPN      "Выражения в обратной польской записи"
#define LOG_SECT_BYTECODE "Листинг байт-кода"
#define LOG_SECT_ERRORS   "Диагностические сообщения"

namespace Log
{
    struct LOG
    {
        std::ofstream file;
    };

    LOG Open(const wchar_t* path);
    void Close(LOG& log);

    void WriteHeader(LOG& log, const Parm::PARM& parm);
    void WriteSection(LOG& log, const char* title);
    void WriteLine(LOG& log, const char* text);
    void WriteSource(LOG& log, const In::IN& in);
    void WriteError(LOG& log, const Error::Entry& e);
    void WriteLexTable(LOG& log, const LT::LexTable& table);
    void WriteIdTable(LOG& log, const IT::IdTable& table);

    void Flush(LOG& log);
}
