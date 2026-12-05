#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace thane
{
	struct Bar
	{
		bool  ok{ false };
		float cur{ 0 };
		float max{ 0 };
	};

	struct Held
	{
		bool        ok{ false };
		std::string name;
		std::string kind;
	};

	struct Effect
	{
		std::string name;
		float       left{ -1 };
		bool        bad{ false };
	};

	struct Follower
	{
		std::string name;
		float       health{ 1 };
	};

	struct Snapshot
	{
		Bar health, magicka, stamina;

		bool  levelOk{ false };
		int   level{ 0 };
		float xp{ 0 };
		float xpNext{ 0 };

		bool goldOk{ false };
		int  gold{ 0 };
		Bar  carry;

		Held right, left;

		bool        powerOk{ false };
		std::string powerName;
		std::string powerKind;
		float       cooldown{ 0 };

		bool flagsOk{ false };
		bool combat{ false }, sneaking{ false }, weaponDrawn{ false }, sprinting{ false }, swimming{ false }, mounted{ false };
		bool firstPerson{ false }, autoMove{ false }, alwaysRun{ false }, overencumbered{ false }, interior{ false };

		bool        formOk{ false };
		std::string form{ "normal" };
		std::string race;
		bool        vampire{ false };

		bool        placeOk{ false };
		std::string location, hold, cell;

		bool        timeOk{ false };
		float       hour{ 0 };
		int         day{ 0 }, month{ 0 }, year{ 0 }, weekday{ 0 };
		std::string monthName;
		float       timescale{ 0 };

		bool        weatherOk{ false };
		std::string weather;

		bool        horseOk{ false };
		std::string horseName;
		Bar         horseHealth, horseStamina;

		bool                effectsOk{ false };
		std::vector<Effect> effects;

		bool                             itemsOk{ false };
		std::array<Held, 8>              hotkeys{};
		std::array<int, 3>               potions{ 0, 0, 0 };
		int                              torches{ 0 };

		bool                  followersOk{ false };
		std::vector<Follower> followers;

		bool        questOk{ false };
		std::string questName, objective;

		bool        bountyOk{ false };
		int         bountyTotal{ 0 }, bountyHere{ 0 };
		std::string bountyHold;

		bool detectionOk{ false };
		int  detectionLevel{ 0 };
		bool detected{ false };

		bool                     paused{ false };
		std::vector<std::string> menus;
		std::vector<std::string> off;
	};
}
