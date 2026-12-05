#pragma once

namespace thane
{
	class Events :
		public RE::BSTEventSink<RE::MenuOpenCloseEvent>,
		public RE::BSTEventSink<RE::TESDeathEvent>,
		public RE::BSTEventSink<RE::TESQuestStageEvent>
	{
	public:
		static Events& Get();

		void Register();

		void OnDataLoaded();
		void OnPreLoadGame();
		void OnGameLoaded();

		std::string_view         Phase() const;
		std::vector<std::string> Menus() const;
		bool                     AnyMenu() const;

		bool TakeItemsDirty() { return _itemsDirty.exchange(false); }
		bool TakeQuestDirty() { return _questDirty.exchange(false); }

		void SetOnChange(std::function<void()> a_fn) { _onChange = std::move(a_fn); }

		RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent* a_event, RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override;
		RE::BSEventNotifyControl ProcessEvent(const RE::TESDeathEvent* a_event, RE::BSTEventSource<RE::TESDeathEvent>*) override;
		RE::BSEventNotifyControl ProcessEvent(const RE::TESQuestStageEvent* a_event, RE::BSTEventSource<RE::TESQuestStageEvent>*) override;

	private:
		void Changed();
		void ClearMenus();

		mutable std::mutex       _lock;
		std::vector<std::string> _open;
		std::atomic<bool>        _gameLoaded{ false };
		std::atomic<bool>        _loading{ false };
		std::atomic<bool>        _dead{ false };
		std::atomic<bool>        _itemsDirty{ true };
		std::atomic<bool>        _questDirty{ true };
		bool                     _registered{ false };
		std::function<void()>    _onChange;
	};
}
