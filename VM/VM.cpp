#define _CRT_SECURE_NO_WARNINGS
#include "VM.h"
#include "../Common/Bytecode.h"
#include "../Common/Error.h"

#include <cstdint>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <new>
#include <string>

namespace VM
{
    using Byte = unsigned char;
    using std::size_t;
    using std::uint32_t;

    static const size_t MAX_FRAMES = 4096;

    struct Image
    {
        Byte* data;
        Byte* marks;
        size_t strings;
        size_t code;
        size_t entry;
    };

    struct Buf
    {
        Byte* data;
        size_t size;
        size_t cap;
    };

    struct Frame
    {
        size_t ret;
        size_t base;
        size_t top;
    };

    struct State
    {
        Buf stack;
        Buf vars;
        Frame* frames;
        size_t depth;
        size_t cap;
    };

    static uint32_t Read32(const Byte* p)
    {
        uint32_t n = 0;
        for (int i = 3; i >= 0; --i)
            n = n * 256 + p[i];
        return n;
    }

    static void Load(const wchar_t* path, Image& img)
    {
        std::ifstream file(std::filesystem::path(path), std::ios::binary);
        Byte head[TBC_HEADER_SIZE];
        if (!file.read(reinterpret_cast<char*>(head), sizeof(head)))
            throw ERROR_THROW(400);

        if (std::memcmp(head, TBC_SIGNATURE, TBC_SIGNATURE_SIZE) != 0)
            throw ERROR_THROW(400);

        img.entry = Read32(head + 4);
        img.strings = Read32(head + 8);
        img.code = Read32(head + 12);
        const std::uint64_t size = std::uint64_t(img.strings) + img.code;

        file.seekg(0, std::ios::end);
        const std::streamoff length = file.tellg();
        if (length < TBC_HEADER_SIZE || img.code == 0 || size > SIZE_MAX ||
            size != static_cast<std::uint64_t>(length - TBC_HEADER_SIZE))
            throw ERROR_THROW(400);

        file.seekg(TBC_HEADER_SIZE);
        img.data = new Byte[static_cast<size_t>(size)];
        if (!file.read(reinterpret_cast<char*>(img.data), static_cast<std::streamsize>(size)))
            throw ERROR_THROW(400);
    }

    static size_t OpSize(Byte op)
    {
        switch (op)
        {
        case TBC::PUSH_OCTET:
        case TBC::CALL_LORE:
            return 2;

        case TBC::PRINT_STRING:
        case TBC::STORE:
        case TBC::LOAD:
        case TBC::READ_OCTET:
        case TBC::READ_TRUTH:
        case TBC::JZ:
        case TBC::JMP:
            return 5;

        case TBC::CALL:
            return 9;

        default:
            if (op < TBC::PUSH_OCTET || op > TBC::CALL_LORE)
                throw ERROR_THROW(401);
            return 1;
        }
    }

    static void Check(Image& img)
    {
        img.marks = new Byte[img.strings + img.code]{};
        Byte* start = img.marks + img.strings;
        const Byte* code = img.data + img.strings;

        for (size_t i = 0; i < img.strings;)
        {
            const size_t n = 1u + img.data[i];
            if (n > img.strings - i)
                throw ERROR_THROW(400);
            img.marks[i] = 1;
            i += n;
        }

        // Отмечаем начала команд, чтобы переход не попал в операнд.
        for (size_t i = 0; i < img.code;)
        {
            const size_t n = OpSize(code[i]);
            if (n > img.code - i)
                throw ERROR_THROW(400);
            start[i] = 1;
            i += n;
        }

        if (img.entry >= img.code || !start[img.entry])
            throw ERROR_THROW(403);

        for (size_t i = 0; i < img.code; i += OpSize(code[i]))
        {
            const Byte op = code[i];
            if (op == TBC::JZ || op == TBC::JMP || op == TBC::CALL)
            {
                const size_t addr = Read32(code + i + 1);
                if (addr >= img.code || !start[addr])
                    throw ERROR_THROW(403);
            }
            else if (op == TBC::PRINT_STRING)
            {
                const size_t off = Read32(code + i + 1);
                if (off >= img.strings || !img.marks[off])
                    throw ERROR_THROW(400);
            }
            else if (op == TBC::CALL_LORE && code[i + 1] > TBC::LORE_MINUTE)
                throw ERROR_THROW(400);
        }

        delete[] img.marks;
        img.marks = nullptr;
    }

    static void Reserve(Buf& buf, size_t n)
    {
        if (n <= buf.cap)
            return;

        size_t cap = 64;
        if (buf.cap != 0 && buf.cap <= SIZE_MAX / 2)
            cap = buf.cap * 2;
        if (cap < n)
            cap = n;

        Byte* data = new Byte[cap];
        if (buf.size != 0)
            std::memcpy(data, buf.data, buf.size);

        delete[] buf.data;
        buf.data = data;
        buf.cap = cap;
    }

    static void Push(Buf& buf, Byte value)
    {
        if (buf.size == SIZE_MAX)
            throw ERROR_THROW(402);

        Reserve(buf, buf.size + 1);
        buf.data[buf.size++] = value;
    }

    static Byte Pop(State& s, const Frame& f)
    {
        if (s.stack.size == f.top)
            throw ERROR_THROW(404);
        return s.stack.data[--s.stack.size];
    }

    static void Call(State& s, size_t ret, size_t argc)
    {
        if (argc > s.stack.size - s.frames[s.depth - 1].top)
            throw ERROR_THROW(404);
        if (s.depth == MAX_FRAMES || argc > SIZE_MAX - s.vars.size)
            throw ERROR_THROW(402);

        if (s.depth == s.cap)
        {
            Frame* frames = new Frame[s.cap * 2];
            std::memcpy(frames, s.frames, s.depth * sizeof(Frame));
            delete[] s.frames;
            s.frames = frames;
            s.cap *= 2;
        }

        // Аргументы становятся первыми ячейками кадра в прежнем порядке.
        const size_t top = s.stack.size - argc;
        const size_t base = s.vars.size;
        if (argc != 0)
        {
            Reserve(s.vars, base + argc);
            std::memcpy(s.vars.data + base, s.stack.data + top, argc);
        }
        s.vars.size = base + argc;
        s.stack.size = top;
        s.frames[s.depth++] = { ret, base, top };
    }

    static Byte Read(Byte op)
    {
        std::string text;
        if (!(std::cin >> text))
            throw ERROR_THROW(405);

        if (op == TBC::READ_TRUTH)
        {
            if (text == "yes")
                return 1;
            if (text == "no")
                return 0;
            throw ERROR_THROW(405);
        }

        int n = 0;
        for (char ch : text)
        {
            if (ch < '0' || ch > '9')
                throw ERROR_THROW(405);
            n = n * 10 + ch - '0';
            if (n > 255)
                throw ERROR_THROW(405);
        }
        return static_cast<Byte>(n);
    }

    static Byte Lore(Byte id)
    {
        const std::time_t now = std::time(nullptr);
#ifdef _MSC_VER
#pragma warning(suppress : 4996)
#endif
        const std::tm* t = std::localtime(&now);
        if (!t)
            throw ERROR_THROW(406);

        switch (id)
        {
        case TBC::LORE_DAY:   return static_cast<Byte>(t->tm_mday);
        case TBC::LORE_MONTH: return static_cast<Byte>(t->tm_mon + 1);
        case TBC::LORE_HOUR:  return static_cast<Byte>(t->tm_hour);
        default:             return static_cast<Byte>(t->tm_min);
        }
    }

    static Byte Calc(Byte op, int a, int b)
    {
        switch (op)
        {
        case TBC::ADD:     return static_cast<Byte>(a + b);
        case TBC::SUB:     return static_cast<Byte>(a - b);
        case TBC::MUL:     return static_cast<Byte>(a * b);
        case TBC::BIT_AND: return static_cast<Byte>(a & b);
        case TBC::BIT_OR:  return static_cast<Byte>(a | b);
        case TBC::CMP_LT:  return a < b;
        case TBC::CMP_GT:  return a > b;
        case TBC::CMP_EQ:  return a == b;
        default:           return a != b;
        }
    }

    static void Exec(const Image& img, State& s)
    {
        const Byte* code = img.data + img.strings;
        size_t pc = img.entry;
        s.cap = 16;
        s.frames = new Frame[s.cap];
        s.frames[0] = {};
        s.depth = 1;

        while (pc < img.code)
        {
            const Frame f = s.frames[s.depth - 1];
            const Byte op = code[pc++];
            switch (op)
            {
            case TBC::PUSH_OCTET:
                Push(s.stack, code[pc++]);
                break;

            case TBC::ADD:
            case TBC::SUB:
            case TBC::MUL:
            case TBC::BIT_AND:
            case TBC::BIT_OR:
            case TBC::CMP_LT:
            case TBC::CMP_GT:
            case TBC::CMP_EQ:
            case TBC::CMP_NE:
            {
                const int b = Pop(s, f);
                const int a = Pop(s, f);
                Push(s.stack, Calc(op, a, b));
                break;
            }

            case TBC::BIT_NOT:
                Push(s.stack, static_cast<Byte>(~Pop(s, f)));
                break;

            case TBC::LOAD:
            case TBC::STORE:
            case TBC::READ_OCTET:
            case TBC::READ_TRUTH:
            {
                const size_t slot = Read32(code + pc);
                pc += 4;
                const size_t count = s.vars.size - f.base;
                if (op == TBC::STORE && slot == count)
                    Push(s.vars, Pop(s, f));
                else
                {
                    if (slot >= count)
                        throw ERROR_THROW(404);

                    Byte& var = s.vars.data[f.base + slot];
                    if (op == TBC::LOAD)
                        Push(s.stack, var);
                    else if (op == TBC::STORE)
                        var = Pop(s, f);
                    else
                        var = Read(op);
                }
                break;
            }

            case TBC::PRINT_OCTET:
                std::cout << static_cast<int>(Pop(s, f)) << '\n';
                break;

            case TBC::PRINT_TRUTH:
            {
                const Byte n = Pop(s, f);
                if (n > 1)
                    throw ERROR_THROW(404);
                if (n == 1)
                    std::cout << "yes\n";
                else
                    std::cout << "no\n";
                break;
            }

            case TBC::PRINT_STRING:
            {
                const Byte* str = img.data + Read32(code + pc);
                pc += 4;
                std::cout.write(reinterpret_cast<const char*>(str + 1), str[0]);
                std::cout.put('\n');
                break;
            }

            case TBC::JMP:
                pc = Read32(code + pc);
                break;

            case TBC::JZ:
            {
                const size_t addr = Read32(code + pc);
                pc += 4;
                const Byte n = Pop(s, f);
                if (n > 1)
                    throw ERROR_THROW(404);
                if (n == 0)
                    pc = addr;
                break;
            }

            case TBC::CALL:
            {
                const size_t addr = Read32(code + pc);
                const size_t argc = Read32(code + pc + 4);
                Call(s, pc + 8, argc);
                pc = addr;
                break;
            }

            case TBC::RET:
            case TBC::RET_VALUE:
            {
                size_t count = 0;
                if (op == TBC::RET_VALUE)
                    count = 1;
                if (s.depth == 1 || s.stack.size - f.top != count)
                    throw ERROR_THROW(404);
                s.vars.size = f.base;
                --s.depth;
                pc = f.ret;
                break;
            }

            case TBC::CALL_LORE:
                Push(s.stack, Lore(code[pc++]));
                break;

            case TBC::HALT:
                if (s.depth != 1 || s.stack.size != 0)
                    throw ERROR_THROW(404);
                if (!std::cout.flush())
                    throw ERROR_THROW(406);
                return;
            }

            if (!std::cout)
                throw ERROR_THROW(406);
        }

        throw ERROR_THROW(400);
    }

    static void Free(Image& img, State& s)
    {
        delete[] img.data;
        delete[] img.marks;
        delete[] s.stack.data;
        delete[] s.vars.data;
        delete[] s.frames;
    }

    void Run(const wchar_t* path)
    {
        Image img{};
        State s{};
        try
        {
            Load(path, img);
            Check(img);
            Exec(img, s);
        }
        catch (const std::bad_alloc&)
        {
            Free(img, s);
            throw ERROR_THROW(402);
        }
        catch (...)
        {
            Free(img, s);
            throw;
        }

        Free(img, s);
    }
}
