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
        const std::size_t length = std::wcslen(src);
        std::size_t base = length;

        for (std::size_t i = 0; i < length; ++i)
        {
            if (src[i] == L'/' || src[i] == L'\\')
                base = length;
            else if (src[i] == L'.')
                base = i;
        }

        if (base + std::wcslen(ext) >= PARM_MAX_SIZE)
            throw ERROR_THROW(6);

        std::wmemcpy(dest, src, base);
        std::wcscpy(dest + base, ext);
    }

    static bool ReadPath(const wchar_t* arg, const wchar_t* key, wchar_t* dest)
    {
        const std::size_t length = std::wcslen(key);
        if (std::wcsncmp(arg, key, length) != 0)
            return false;

        std::wcscpy(dest, arg + length);
        return true;
    }

    static std::wstring FullPath(const fs::path& path)
    {
        std::error_code error;
        fs::path full = fs::absolute(path, error);
        if (error)
            throw ERROR_THROW(7);

        full = fs::weakly_canonical(full, error);
        if (error)
            throw ERROR_THROW(7);

        return full.wstring();
    }

    static bool SameFile(const fs::path& left, const fs::path& right)
    {
        std::error_code error;
        if (fs::equivalent(left, right, error))
            return true;

        // Сравниваем полные пути, даже если выходной файл ещё не создан.
        const std::wstring a = FullPath(left);
        const std::wstring b = FullPath(right);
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
            {
                parm.run = true;
                continue;
            }

            if (ReadPath(arg, PARM_IN, parm.in) ||
                ReadPath(arg, PARM_OUT, parm.out) ||
                ReadPath(arg, PARM_LOG, parm.log))
                continue;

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
