#pragma once

#define PARM_IN  L"-in:"
#define PARM_OUT L"-out:"
#define PARM_LOG L"-log:"
#define PARM_RUN L"-run"

#define PARM_MAX_SIZE 260
#define PARM_OUT_DEFAULT_EXT L".tbc"
#define PARM_LOG_DEFAULT_EXT L".log"

namespace Parm
{
	struct PARM
	{
		wchar_t in[PARM_MAX_SIZE];
		wchar_t out[PARM_MAX_SIZE];
		wchar_t log[PARM_MAX_SIZE];
		bool run;
	};

	// Бросает Error::Entry с кодами 1, 5, 6 при ошибках разбора
	PARM GetParm(int argc, wchar_t* argv[]);
}