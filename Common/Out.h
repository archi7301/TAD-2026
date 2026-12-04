#pragma once

#include "stdadx.h"
#include "Error.h"
#include "Bytecode.h"

namespace Out
{
	struct IMAGE
	{
		std::uint32_t entry = 0;
		std::vector<unsigned char> consts;
		std::vector<unsigned char> code;
	};

	// Добавляет строку в область констант и возвращает её смещение
	std::uint32_t AddString(IMAGE& image, const std::string& str);

	// Записывает образ в файл байт-кода (при ошибке бросает код 4)
	void Write(const wchar_t* path, const IMAGE& image);
}
