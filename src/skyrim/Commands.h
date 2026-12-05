#pragma once

#include "../core/Command.h"

namespace thane
{
	struct Result
	{
		bool        ok{ false };
		std::string msg;
	};

	Result RunCommand(const deck::Command& a_command);
}
