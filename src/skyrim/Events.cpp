#include "Events.h"

namespace thane
{
	namespace
	{

		constexpr std::array<std::pair<std::string_view, std::string_view>, 19> kMenus{ {
			{ "InventoryMenu"sv, "inventory"sv },
			{ "MagicMenu"sv, "magic"sv },
			{ "MapMenu"sv, "map"sv },
			{ "Journal Menu"sv, "journal"sv },
			{ "StatsMenu"sv, "skills"sv },
			{ "FavoritesMenu"sv, "favorites"sv },
			{ "TweenMenu"sv, "tween"sv },
			{ "ContainerMenu"sv, "container"sv },
			{ "BarterMenu"sv, "barter"sv },
			{ "GiftMenu"sv, "gift"sv },
			{ "Dialogue Menu"sv, "dialogue"sv },
			{ "Lockpicking Menu"sv, "lockpicking"sv },
			{ "Book Menu"sv, "book"sv },
			{ "Crafting Menu"sv, "crafting"sv },
			{ "Sleep/Wait Menu"sv, "wait"sv },
			{ "Training Menu"sv, "training"sv },
			{ "LevelUp Menu"sv, "levelUp"sv },
			{ "MessageBoxMenu"sv, "message"sv },
			{ "Console"sv, "console"sv },
		} };

		std::string_view ShortName(std::string_view a_menu)
		{
			for (const auto& [game, mine] : kMenus) {
				if (game == a_menu) {
					return mine;
				}
			}
			return {};
		}

		bool ChangesItems(std::string_view a_short)
		{
			return a_short == "inventory"sv || a_short == "magic"sv || a_short == "favorites"sv || a_short == "container"sv ||
			       a_short == "barter"sv || a_short == "gift"sv || a_short == "crafting"sv;
		}
	}

	Events& Events::Get()
	{
		static Events instance;
		return instance;
	}

	void Events::Register()
	{
		if (_registered) {
			return;
		}
		_registered = true;
		if (auto* ui = RE::UI::GetSingleton()) {
			ui->AddEventSink<RE::MenuOpenCloseEvent>(this);
		} else {
			logger::warn("no UI singleton: menus are not reported"sv);
		}
		if (auto* holder = RE::ScriptEventSourceHolder::GetSingleton()) {
			holder->AddEventSink<RE::TESDeathEvent>(this);
			holder->AddEventSink<RE::TESQuestStageEvent>(this);
		} else {
			logger::warn("no script event source: deaths and quest stages are not reported"sv);
		}
	}

	void Events::OnDataLoaded()
	{
		Register();
		_gameLoaded = false;
		Changed();
	}

	void Events::OnPreLoadGame()
	{
		_loading = true;
		_dead = false;
		ClearMenus();
		Changed();
	}

	void Events::OnGameLoaded()
	{
		_gameLoaded = true;
		_dead = false;
		_itemsDirty = true;
		_questDirty = true;
		Changed();
	}

	std::string_view Events::Phase() const
	{
		if (!_gameLoaded) {
			return _loading ? "loading"sv : "menu"sv;
		}
		if (_loading) {
			return "loading"sv;
		}
		if (_dead) {
			return "dead"sv;
		}
		return "ingame"sv;
	}

	std::vector<std::string> Events::Menus() const
	{
		std::scoped_lock l(_lock);
		return _open;
	}

	bool Events::AnyMenu() const
	{
		std::scoped_lock l(_lock);
		return !_open.empty();
	}


	void Events::ClearMenus()
	{
		std::scoped_lock l(_lock);
		_open.clear();
	}

	void Events::Changed()
	{
		if (_onChange) {
			_onChange();
		}
	}

	RE::BSEventNotifyControl Events::ProcessEvent(const RE::MenuOpenCloseEvent* a_event, RE::BSTEventSource<RE::MenuOpenCloseEvent>*)
	{
		if (!a_event) {
			return RE::BSEventNotifyControl::kContinue;
		}
		const std::string_view name(a_event->menuName.c_str());
		if (name == "Loading Menu"sv) {
			_loading = a_event->opening;
			Changed();
			return RE::BSEventNotifyControl::kContinue;
		}
		if (name == "Main Menu"sv && a_event->opening) {
			_gameLoaded = false;
			_dead = false;
			ClearMenus();
			Changed();
			return RE::BSEventNotifyControl::kContinue;
		}
		const auto mine = ShortName(name);
		if (mine.empty()) {
			return RE::BSEventNotifyControl::kContinue;
		}
		{
			std::scoped_lock l(_lock);
			auto             it = std::find(_open.begin(), _open.end(), mine);
			if (a_event->opening && it == _open.end()) {
				_open.emplace_back(mine);
			} else if (!a_event->opening && it != _open.end()) {
				_open.erase(it);
			}
		}
		if (!a_event->opening && ChangesItems(mine)) {
			_itemsDirty = true;
		}
		if (!a_event->opening && mine == "journal"sv) {
			_questDirty = true;
		}
		Changed();
		return RE::BSEventNotifyControl::kContinue;
	}

	RE::BSEventNotifyControl Events::ProcessEvent(const RE::TESDeathEvent* a_event, RE::BSTEventSource<RE::TESDeathEvent>*)
	{
		auto* player = RE::PlayerCharacter::GetSingleton();
		if (a_event && a_event->dead && player && a_event->actorDying.get() == player) {
			_dead = true;
			Changed();
		}
		return RE::BSEventNotifyControl::kContinue;
	}

	RE::BSEventNotifyControl Events::ProcessEvent(const RE::TESQuestStageEvent*, RE::BSTEventSource<RE::TESQuestStageEvent>*)
	{
		_questDirty = true;
		return RE::BSEventNotifyControl::kContinue;
	}
}
