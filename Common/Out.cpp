#include "stdadx.h"
#include "Out.h"
#include "Error.h"

#include <cstring>
#include <filesystem>
#include <fstream>

namespace Out
{
    static void PutUint32LE(unsigned char* dest, std::uint32_t value)
    {
        // В .tbc младший байт записывается первым.
        for (int i = 0; i < 4; ++i)
            dest[i] = static_cast<unsigned char>(value >> (8 * i));
    }

    std::uint32_t AddString(IMAGE& image, const std::string& str)
    {
        if (str.size() > TBC_MAX_STRING_SIZE)
            throw ERROR_THROW(104);

        const std::size_t offset = image.consts.size();
        if (offset > UINT32_MAX - 1 - str.size())
            throw ERROR_THROW(4);

        image.consts.resize(offset + 1 + str.size());
        image.consts[offset] = static_cast<unsigned char>(str.size());
        std::memcpy(image.consts.data() + offset + 1, str.data(), str.size());

        return static_cast<std::uint32_t>(offset);
    }

    void Write(const wchar_t* path, const IMAGE& image)
    {
        if (image.consts.size() > UINT32_MAX || image.code.size() > UINT32_MAX)
            throw ERROR_THROW(4);

        unsigned char header[TBC_HEADER_SIZE];
        std::memcpy(header, TBC_SIGNATURE, TBC_SIGNATURE_SIZE);
        PutUint32LE(header + 4, image.entry);
        PutUint32LE(header + 8, static_cast<std::uint32_t>(image.consts.size()));
        PutUint32LE(header + 12, static_cast<std::uint32_t>(image.code.size()));

        const std::filesystem::path output(path);
        std::ofstream file(output, std::ios::binary);
        if (!file)
            throw ERROR_THROW(4);

        file.write(reinterpret_cast<const char*>(header), sizeof(header));
        if (!image.consts.empty())
            file.write(reinterpret_cast<const char*>(image.consts.data()), image.consts.size());
        if (!image.code.empty())
            file.write(reinterpret_cast<const char*>(image.code.data()), image.code.size());

        file.close();
        if (!file)
        {
            std::error_code error;
            std::filesystem::remove(output, error);
            throw ERROR_THROW(4);
        }
    }
}