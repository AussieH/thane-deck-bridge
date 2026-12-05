#pragma once

#include "Snapshot.h"

#include <string>

namespace thane
{
	std::string StateBody(const Snapshot& a_snap);
	std::string IdleBody(bool a_paused, const std::vector<std::string>& a_menus);
}
