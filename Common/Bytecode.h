#pragma once

// TBC1: сигнатура, точка входа, размер констант, размер кода.
// После 16-байтового заголовка идут константы и команды.
#define TBC_SIGNATURE         "TBC1"
#define TBC_SIGNATURE_SIZE    4
#define TBC_HEADER_SIZE       16
#define TBC_MAX_STRING_SIZE   255

namespace TBC
{
    // Числа u32 записываются младшим байтом вперёд.
    // Точка входа и адреса переходов и вызовов отсчитываются от начала области команд.
    enum Opcode
    {
        PUSH_OCTET = 0x01, // u8
        ADD = 0x02,
        MUL = 0x03,
        PRINT_OCTET = 0x04,
        HALT = 0x05,
        PRINT_STRING = 0x06, // u32: смещение в области констант
        STORE = 0x07, // u32: ячейка текущего кадра
        LOAD = 0x08, // u32: ячейка текущего кадра
        READ_OCTET = 0x09, // u32: ячейка текущего кадра
        READ_TRUTH = 0x0A, // u32: ячейка текущего кадра
        PRINT_TRUTH = 0x0B,
        SUB = 0x0C,
        BIT_AND = 0x0D,
        BIT_OR = 0x0E,
        BIT_NOT = 0x0F,
        CMP_LT = 0x10,
        CMP_GT = 0x11,
        CMP_EQ = 0x12,
        CMP_NE = 0x13,
        JZ = 0x14, // u32: адрес, снимает условие со стека
        JMP = 0x15, // u32: адрес
        CALL = 0x16, // u32: адрес, u32: число аргументов
        RET = 0x17,
        RET_VALUE = 0x18,
        CALL_LORE = 0x19  // u8: номер функции из Lore
    };

    enum Lore
    {
        LORE_DAY = 0,
        LORE_MONTH = 1,
        LORE_HOUR = 2,
        LORE_MINUTE = 3
    };
}