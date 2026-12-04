#include "stdadx.h"
#include "LT.h"
#include "Error.h"

namespace LT
{
	LexTable Create(size_t reserve_size)
	{
		LexTable table;
		table.table.reserve(reserve_size);
		return table;
	}

	void Add(LexTable& lex_table, const Entry& entry)
	{
		lex_table.table.push_back(entry);
	}

	const Entry& GetEntry(const LexTable& lex_table, int n)
	{
		if (n < 0 || static_cast<std::size_t>(n) >= lex_table.table.size())
			throw ERROR_THROW(0);

		return lex_table.table[n];
	}
}
