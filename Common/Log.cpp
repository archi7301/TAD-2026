#define _CRT_SECURE_NO_WARNINGS
#include "stdadx.h"
#include "Log.h"

#include <ctime>
#include <filesystem>
#include <iomanip>

namespace Log
{
    static void WriteSourceText(std::ofstream& file, const char* text, std::size_t length)
    {
        // Таблица для байтов Windows-1251 от 0x80 до 0xBF.
        static const unsigned short codes[] = {
            0x0402, 0x0403, 0x201A, 0x0453, 0x201E, 0x2026, 0x2020, 0x2021,
            0x20AC, 0x2030, 0x0409, 0x2039, 0x040A, 0x040C, 0x040B, 0x040F,
            0x0452, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014,
            0xFFFD, 0x2122, 0x0459, 0x203A, 0x045A, 0x045C, 0x045B, 0x045F,
            0x00A0, 0x040E, 0x045E, 0x0408, 0x00A4, 0x0490, 0x00A6, 0x00A7,
            0x0401, 0x00A9, 0x0404, 0x00AB, 0x00AC, 0x00AD, 0x00AE, 0x0407,
            0x00B0, 0x00B1, 0x0406, 0x0456, 0x0491, 0x00B5, 0x00B6, 0x00B7,
            0x0451, 0x2116, 0x0454, 0x00BB, 0x0458, 0x0405, 0x0455, 0x0457
        };

        char bytes[1024];
        std::size_t count = 0;
        for (std::size_t i = 0; i < length; ++i)
        {
            if (count > sizeof(bytes) - 3)
            {
                file.write(bytes, count);
                count = 0;
            }

            const unsigned char ch = static_cast<unsigned char>(text[i]);
            if (ch < 0x80)
            {
                bytes[count++] = text[i];
                continue;
            }

            unsigned int code;
            if (ch >= 0xC0)
                code = 0x0410 + ch - 0xC0;
            else
                code = codes[ch - 0x80];

            if (code >= 0x800)
            {
                bytes[count++] = static_cast<char>(0xE0 | (code >> 12));
                bytes[count++] = static_cast<char>(0x80 | ((code >> 6) & 0x3F));
            }
            else
                bytes[count++] = static_cast<char>(0xC0 | (code >> 6));

            bytes[count++] = static_cast<char>(0x80 | (code & 0x3F));
        }

        file.write(bytes, count);
    }

    static void WriteTime(std::ofstream& file)
    {
        const std::time_t now = std::time(nullptr);
#ifdef _MSC_VER
#pragma warning(suppress : 4996)
#endif
        const std::tm* time = std::localtime(&now);

        char text[32];
        file << "Дата и время запуска: ";
        if (time && std::strftime(text, sizeof(text), "%d.%m.%Y %H:%M:%S", time) != 0)
            file << text << '\n';
        else
            file << "неизвестно\n";
    }

    static void WritePath(std::ofstream& file, const char* label, const wchar_t* path)
    {
        const auto utf8 = std::filesystem::path(path).u8string();
        file << label << reinterpret_cast<const char*>(utf8.c_str()) << '\n';
    }

    static void WriteSeparator(std::ofstream& file)
    {
        if (!file.is_open())
            return;
        char line[LOG_LINE_WIDTH + 1];
        for (int i = 0; i < LOG_LINE_WIDTH; ++i)
            line[i] = '-';
        line[LOG_LINE_WIDTH] = '\0';
        file << line << '\n';
    }

    LOG Open(const wchar_t* path)
    {
        LOG log;
        log.file.open(std::filesystem::path(path));
        if (!log.file.is_open())
            throw ERROR_THROW(3);
        return log;
    }

    void Close(LOG& log)
    {
        if (log.file.is_open())
            log.file.close();
    }

    void WriteLine(LOG& log, const char* text)
    {
        if (!log.file.is_open())
            return;
        log.file << text << "\n";
    }

    void Flush(LOG& log)
    {
        if (!log.file.is_open())
            return;

        log.file.flush();
        if (!log.file)
            throw ERROR_THROW(3);
    }

    void WriteSection(LOG& log, const char* title)
    {
        WriteLine(log, title);
        WriteSeparator(log.file);
        WriteLine(log, "");
    }

    void WriteHeader(LOG& log, const Parm::PARM& parm)
    {
        if (!log.file.is_open())
            return;

        WriteLine(log, LOG_TITLE);
        WriteTime(log.file);
        WriteLine(log, "");
        WriteLine(log, "Параметры:");
        WritePath(log.file, "  Входной файл:      ", parm.in);
        WritePath(log.file, "  Выходной файл:     ", parm.out);
        WritePath(log.file, "  Файл протокола:    ", parm.log);
        WriteLine(log, parm.run ? "  Выполнение (-run): да" : "  Выполнение (-run): нет");
        WriteSeparator(log.file);
        WriteLine(log, "");
        Flush(log);
    }

    void WriteSource(LOG& log, const In::IN& in)
    {
        if (!log.file.is_open())
            return;

        WriteSection(log, LOG_SECT_SOURCE);
        const std::string& source = in.original_text;
        const int width = static_cast<int>(std::to_string(in.lines).size());

        std::size_t start = 0;
        for (int line = 1; ; ++line)
        {
            const std::size_t end = source.find('\n', start);
            const bool last = end == std::string::npos;
            std::size_t length = (last ? source.size() : end) - start;
            if (length != 0 && source[start + length - 1] == '\r')
                --length;

            if (last && length == 0 && line > 1)
                break;

            log.file << std::setw(width) << line << " | ";
            WriteSourceText(log.file, source.data() + start, length);
            log.file << '\n';

            if (last)
                break;

            start = end + 1;
        }

        WriteLine(log, "");
        Flush(log);
    }

    void WriteLexTable(LOG& log, const LT::LexTable& table)
    {
        if (!log.file.is_open())
            return;

        WriteSection(log, LOG_SECT_LEXEMS);

        int line = 0;
        for (std::size_t i = 0; i < table.size; ++i)
        {
            const LT::Entry& entry = table.table[i];
            if (entry.sn != line)
            {
                if (line != 0)
                    log.file << '\n';

                line = entry.sn;
                if (line < 10)
                    log.file << '0';

                log.file << line << ' ';
            }

            log.file << entry.lexema;
            if (entry.idxTI != LT::LT_TI_NULLIDX)
                log.file << '[' << entry.idxTI << ']';
        }

        if (line != 0)
            log.file << '\n';
    }

    static void WriteIdValue(std::ofstream& file, const IT::Entry& entry)
    {
        if (entry.id_type != IT::ID_TYPE::LITERAL)
        {
            file << entry.name;
            return;
        }

        switch (entry.id_data_type)
        {
        case IT::ID_DATA_TYPE::STR:   file << '\'' << entry.str << '\''; break;
        case IT::ID_DATA_TYPE::TRUTH: file << (entry.value == 1 ? "yes" : "no"); break;
        case IT::ID_DATA_TYPE::OCTET: file << entry.value; break;
        default:                     file << '-'; break;
        }
    }

    void WriteIdTable(LOG& log, const IT::IdTable& table)
    {
        if (!log.file.is_open())
            return;

        constexpr int scopeTitleWidth = 7;
        int scopeWidth = 12;
        for (std::size_t i = 0; i < table.size; ++i)
        {
            const IT::Entry& entry = table.table[i];
            int width = static_cast<int>(entry.scope.size());
            if (width > scopeWidth)
                scopeWidth = width;
        }

        WriteSection(log, LOG_SECT_IDS);
        log.file << "Индекс | Вид     | Тип   | Первая лексема | Область"
            << std::string(scopeWidth - scopeTitleWidth, ' ') << " | Имя / значение\n";
        auto flags = log.file.flags();
        log.file << std::left;

        for (std::size_t i = 0; i < table.size; ++i)
        {
            const IT::Entry& entry = table.table[i];

            const char* idTypeStr = "UNKNOWN";
            switch (entry.id_type)
            {
            case IT::ID_TYPE::FUNC:    idTypeStr = "FUNC"; break;
            case IT::ID_TYPE::PROC:    idTypeStr = "PROC"; break;
            case IT::ID_TYPE::PARAM:   idTypeStr = "PARAM"; break;
            case IT::ID_TYPE::RUNE:    idTypeStr = "RUNE"; break;
            case IT::ID_TYPE::FLUX:    idTypeStr = "FLUX"; break;
            case IT::ID_TYPE::LIB:     idTypeStr = "LIB"; break;
            case IT::ID_TYPE::LITERAL: idTypeStr = "LITERAL"; break;
            case IT::ID_TYPE::UNKNOWN: break;
            }

            const char* dataTypeStr = "NONE";
            switch (entry.id_data_type)
            {
            case IT::ID_DATA_TYPE::STR:   dataTypeStr = "STR"; break;
            case IT::ID_DATA_TYPE::TRUTH: dataTypeStr = "TRUTH"; break;
            case IT::ID_DATA_TYPE::OCTET: dataTypeStr = "OCTET"; break;
            case IT::ID_DATA_TYPE::NONE:  break;
            }

            log.file << std::setw(6) << i << " | "
                << std::setw(7) << idTypeStr << " | "
                << std::setw(5) << dataTypeStr << " | "
                << std::setw(14) << entry.idx_first_LE << " | "
                << std::setw(scopeWidth) << (entry.scope.empty() ? "-" : entry.scope.c_str()) << " | ";
            WriteIdValue(log.file, entry);
            log.file << '\n';
        }

        log.file.flags(flags);
    }

    void WriteError(LOG& log, const Error::Entry& e)
    {
        WriteLine(log, Error::ToString(e).c_str());
    }
}