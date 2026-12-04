#pragma once

// Формат байт-кода (.tbc, little-endian): заголовок (16 байт) + константы + код
#define TBC_SIGNATURE         "TBC1"
#define TBC_SIGNATURE_SIZE    4
#define TBC_HEADER_SIZE       16
#define TBC_MAX_STRING_SIZE   255
