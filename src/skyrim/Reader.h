#pragma once

#include "../core/Worker.h"
#include "Snapshot.h"

namespace thane
{
	enum class Section : std::size_t
	{
		kVitals,
		kLevel,
		kGold,
		kCarry,
		kHands,
		kPower,
		kFlags,
		kForm,
		kPlace,
		kTime,
		kWeather,
		kHorse,
		kEffects,
		kItems,
		kFollowers,
		kQuest,
		kBounty,
		kDetection,
		kTotal
	};

	const char* SectionName(Section a_section);

	class Reader
	{
	public:
		void OnDataLoaded();
		void OnGameLoaded();


		void Capture(std::uint64_t a_tick, Snapshot& a_snap, std::vector<deck::SectionTime>& a_times);


		struct Kept
		{
			bool                  effectsOk{ false };
			std::vector<Effect>   effects;
			bool                  goldOk{ false };
			int                   gold{ 0 };
			bool                  itemsOk{ false };
			std::array<Held, 8>   hotkeys{};
			std::array<int, 3>    potions{ 0, 0, 0 };
			int                   torches{ 0 };
			bool                  followersOk{ false };
			std::vector<Follower> followers;
			bool                  questOk{ false };
			std::string           questName, objective;
			bool                  bountyOk{ false };
			int                   bountyTotal{ 0 }, bountyHere{ 0 };
			std::string           bountyHold;
			bool                  detectionOk{ false };
			int                   detectionLevel{ 0 };
			bool                  detected{ false };
		};

		struct Cache
		{
			RE::TESRace*              werewolf{ nullptr };
			RE::TESRace*              vampireLord{ nullptr };
			std::vector<std::pair<RE::TESRace*, std::string_view>> races;
			std::vector<RE::TESFaction*> crimeFactions;
			RE::BGSLocation*          lastLocation{ nullptr };
			std::string               location, hold;
		};

		Kept&  kept() noexcept { return _kept; }
		Cache& cache() noexcept { return _cache; }

	private:
		bool Run(Section a_section, void (*a_fn)(void*), void* a_ctx, std::vector<deck::SectionTime>& a_times);

		Kept                                                      _kept;
		Cache                                                     _cache;
		std::array<bool, static_cast<std::size_t>(Section::kTotal)> _off{};
		bool                                                      _forceItems{ true };
		bool                                                      _forceQuest{ true };
	};
}
