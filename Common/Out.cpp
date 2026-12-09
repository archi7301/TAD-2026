#include "stdadx.h"
#include "Out.h"
#include "Error.h"

#include <cstring>
#include <filesystem>
#include <fstream>

namespace Out
{
    static void ReserveFor(Buffer& buffer, std::size_t extra)
    {
        if (extra > UINT32_MAX - buffer.size)
            throw ERROR_THROW(4);

        const std::size_t needed = buffer.size + extra;
        if (needed <= buffer.capacity)
            return;

        std::size_t capacity = buffer.capacity;
        if (capacity == 0)
            capacity = 64;

        // Удваиваем буфер, пока хватает размера поля в заголовке TBC1.
        while (capacity < needed)
        {
            if (capacity > UINT32_MAX / 2)
                capacity = UINT32_MAX;
            else
                capacity *= 2;
        }

        unsigned char* data = new unsigned char[capacity];
        if (buffer.size != 0)
            std::memcpy(data, buffer.data, buffer.size);

        delete[] buffer.data;
        buffer.data = data;
        buffer.capacity = capacity;
    }

    void AppendByte(Buffer& buffer, unsigned char byte)
    {
        ReserveFor(buffer, 1);
        buffer.data[buffer.size] = byte;
        ++buffer.size;
    }

    void AppendBytes(Buffer& buffer, const unsigned char* bytes, std::size_t count)
    {
        if (count == 0)
            return;

        ReserveFor(buffer, count);
        std::memcpy(buffer.data + buffer.size, bytes, count);
        buffer.size += count;
    }

    static void PutUint32LE(unsigned char* dest, std::uint32_t value)
    {
        for (int i = 0; i < 4; ++i)
        {
            dest[i] = static_cast<unsigned char>(value % 256);
            value /= 256;
        }
    }

    std::uint32_t AddString(IMAGE& image, const std::string& str)
    {
        const std::size_t length = str.size();
        if (length > TBC_MAX_STRING_SIZE)
            throw ERROR_THROW(104);

        Buffer& buffer = image.consts;
        const std::size_t offset = buffer.size;
        ReserveFor(buffer, 1 + length);
        buffer.data[offset] = static_cast<unsigned char>(length);
        std::memcpy(buffer.data + offset + 1, str.data(), length);
        buffer.size += 1 + length;
        return static_cast<std::uint32_t>(offset);
    }

    void Write(const wchar_t* path, const IMAGE& image)
    {
        if (image.consts.size > UINT32_MAX || image.code.size > UINT32_MAX)
            throw ERROR_THROW(4);

        unsigned char header[TBC_HEADER_SIZE];
        std::memcpy(header, TBC_SIGNATURE, TBC_SIGNATURE_SIZE);
        PutUint32LE(header + 4, image.entry);
        PutUint32LE(header + 8, static_cast<std::uint32_t>(image.consts.size));
        PutUint32LE(header + 12, static_cast<std::uint32_t>(image.code.size));

        const std::filesystem::path output(path);
        std::ofstream file(output, std::ios::binary);
        if (!file)
            throw ERROR_THROW(4);

        file.write(reinterpret_cast<const char*>(header), sizeof(header));
        if (image.consts.size != 0)
            file.write(reinterpret_cast<const char*>(image.consts.data), image.consts.size);
        if (image.code.size != 0)
            file.write(reinterpret_cast<const char*>(image.code.data), image.code.size);

        file.close();
        if (!file)
        {
            std::error_code error;
            std::filesystem::remove(output, error);
            throw ERROR_THROW(4);
        }
    }

    void Free(IMAGE& image)
    {
        delete[] image.consts.data;
        delete[] image.code.data;
        image = IMAGE{};
    }
}