#include "VM.h"
#include "Bytecode.h"
#include "Error.h"

#include <cstddef>
#include <filesystem>
#include <fstream>
#include <iostream>

struct Test
{
    int error;
    unsigned char code[5];
    std::size_t size;
    bool bad_output;
};

bool Check(const std::filesystem::path& path, const Test& test)
{
    const unsigned char header[TBC_HEADER_SIZE] = {
        'T', 'B', 'C', '1',
        0, 0, 0, 0,
        0, 0, 0, 0,
        static_cast<unsigned char>(test.size), 0, 0, 0
    };

    {
        std::ofstream file(path, std::ios::binary);
        file.write(reinterpret_cast<const char*>(header), sizeof(header));
        file.write(reinterpret_cast<const char*>(test.code), test.size);
        file.close();
        if (!file)
            return false;
    }

    int actual = -1;
    if (test.bad_output)
        std::cout.setstate(std::ios::badbit);

    try
    {
        VM::Run(path.wstring().c_str());
    }
    catch (const Error::Entry& error)
    {
        actual = error.id;
    }

    std::cout.clear();
    std::cout << (actual == test.error ? "PASS" : "FAIL")
              << " VM " << test.error << ", actual " << actual << '\n';
    return actual == test.error;
}

int main()
{
    const Test tests[] = {
        {400, {TBC::PUSH_OCTET}, 1, false},
        {401, {0xff}, 1, false},
        {403, {TBC::JMP, 1, 0, 0, 0}, 5, false},
        {404, {TBC::PRINT_OCTET}, 1, false},
        {406, {TBC::HALT}, 1, true}
    };

    const std::filesystem::path folder = "vm-check-output";
    std::error_code error;
    if (!std::filesystem::create_directory(folder, error))
    {
        std::cerr << "Use a working directory without vm-check-output.\n";
        return 2;
    }

    int errors = 0;
    for (const Test& test : tests)
    {
        const auto path = folder / (std::to_string(test.error) + ".tbc");
        if (!Check(path, test))
            ++errors;
    }

    return errors == 0 ? 0 : 1;
}
