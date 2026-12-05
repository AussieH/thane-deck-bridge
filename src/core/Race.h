#pragma once

#include <string_view>

namespace deck
{
	inline std::string_view RaceKey(std::string_view a_editorID) noexcept
	{
		constexpr std::string_view vampire = "Vampire";
		if (a_editorID.size() > vampire.size() && a_editorID.substr(a_editorID.size() - vampire.size()) == vampire) {
			a_editorID.remove_suffix(vampire.size());
		}
		struct Entry
		{
			std::string_view id, key;
		};
		constexpr Entry table[] = {
			{ "NordRace", "nord" }, { "ImperialRace", "imperial" }, { "BretonRace", "breton" }, { "RedguardRace", "redguard" },
			{ "HighElfRace", "altmer" }, { "WoodElfRace", "bosmer" }, { "DarkElfRace", "dunmer" }, { "OrcRace", "orc" },
			{ "KhajiitRace", "khajiit" }, { "ArgonianRace", "argonian" },
		};
		for (const auto& e : table) {
			if (a_editorID == e.id) {
				return e.key;
			}
		}
		return {};
	}
}
