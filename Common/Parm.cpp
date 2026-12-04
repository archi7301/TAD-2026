#define _CRT_SECURE_NO_WARNINGS
#include "stdadx.h"
#include "Parm.h"
#include "Error.h"

#include <cwchar>
#include <cwctype>
#include <filesystem>

namespace Parm
{
    namespace fs = std::filesystem;

    static void MakeName(wchar_t* dest, const wchar_t* src, const wchar_t* ext)
    {
        const wchar_t* dot = nullptr;
        const wchar_t* end = src;

        for (; *end; ++end)
        {
            if (*end == L'\\' || *end == L'/')
                dot = nullptr;
            else if (*end == L'.')
                dot = end;
        }

        const std::size_t length = (dot ? dot : end) - src;
        if (length + std::wcslen(ext) >= PARM_MAX_SIZE)
            throw ERROR_THROW(6);

        std::wmemcpy(dest, src, length);
        std::wcscpy(dest + length, ext);
    }

    static bool StartsWith(const wchar_t* str, const wchar_t* key)
    {
        return std::wcsncmp(str, key, std::wcslen(key)) == 0;
    }

    static fs::path FullPath(const fs::path& path)
    {
        std::error_code error;
        fs::path full = fs::absolute(path, error);
        if (error)
            throw ERROR_THROW(7);

        full = fs::weakly_canonical(full, error);
        if (error)
            throw ERROR_THROW(7);

        return full;
    }

    static bool SameFile(const fs::path& left, const fs::path& right)
    {
        std::error_code error;
        if (fs::equivalent(left, right, error))
            return true;

        // Новые выходные файлы сравниваем по полному пути без учёта регистра.
        const std::wstring a = FullPath(left).wstring();
        const std::wstring b = FullPath(right).wstring();
        if (a.size() != b.size())
            return false;

        for (std::size_t i = 0; i < a.size(); ++i)
        {
            if (std::towlower(a[i]) != std::towlower(b[i]))
                return false;
        }
        return true;
    }

    PARM GetParm(int argc, wchar_t* argv[])
    {
        PARM parm{};

        for (int i = 1; i < argc; ++i)
        {
            const wchar_t* arg = argv[i];
            if (std::wcslen(arg) >= PARM_MAX_SIZE)
                throw ERROR_THROW(6);

            if (std::wcscmp(arg, PARM_RUN) == 0)
                parm.run = true;
            else if (StartsWith(arg, PARM_IN))
                std::wcscpy(parm.in, arg + std::wcslen(PARM_IN));
            else if (StartsWith(arg, PARM_OUT))
                std::wcscpy(parm.out, arg + std::wcslen(PARM_OUT));
            else if (StartsWith(arg, PARM_LOG))
                std::wcscpy(parm.log, arg + std::wcslen(PARM_LOG));
            else
                throw ERROR_THROW(5);
        }

        if (!parm.in[0])
            throw ERROR_THROW(1);

        if (!parm.out[0])
            MakeName(parm.out, parm.in, PARM_OUT_DEFAULT_EXT);

        if (!parm.log[0])
            MakeName(parm.log, parm.in, PARM_LOG_DEFAULT_EXT);

        const fs::path in(parm.in);
        const fs::path out(parm.out);
        const fs::path log(parm.log);
        if (SameFile(in, out) || SameFile(in, log) || SameFile(out, log))
            throw ERROR_THROW(7);

        return parm;
    }
}