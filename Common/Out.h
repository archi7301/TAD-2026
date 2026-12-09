#pragma once

#include "Bytecode.h"
#include <cstddef>
#include <cstdint>
#include <string>

namespace Out
{
    struct Buffer
    {
        unsigned char* data = nullptr;
        std::size_t size = 0;
        std::size_t capacity = 0;
    };

    struct IMAGE
    {
        std::uint32_t entry = 0;
        Buffer consts;
        Buffer code;
    };

    void AppendByte(Buffer& buffer, unsigned char byte);
    void AppendBytes(Buffer& buffer, const unsigned char* bytes, std::size_t count);
    std::uint32_t AddString(IMAGE& image, const std::string& str);
    void Write(const wchar_t* path, const IMAGE& image);
    void Free(IMAGE& image);
}
