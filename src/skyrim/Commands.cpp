#include "Commands.h"

#include "Events.h"
#include "Forms.h"

namespace thane
{
	namespace
	{
		Result DrinkPotion(RE::PlayerCharacter* a_player, int a_kind)
		{
			static constexpr std::array<RE::ActorValue, 3> kValues{ RE::ActorValue::kHealth, RE::ActorValue::kMagicka, RE::ActorValue::kStamina };
			const Bar   bar = BarOf(a_player, kValues[static_cast<std::size_t>(a_kind)]);
			const float missing = bar.ok ? std::max(0.0f, bar.max - bar.cur) : 0.0f;

			RE::AlchemyItem* weakestEnough = nullptr;
			float            weakestAmount = 0;
			RE::AlchemyItem* strongest = nullptr;
			float            strongestAmount = 0;
			EachCarried(a_player, 2000, [&](RE::InventoryEntryData* a_entry) {
				if (a_entry->countDelta <= 0 || !a_entry->object->Is(RE::FormType::AlchemyItem)) {
					return;
				}
				auto* potion = a_entry->object->As<RE::AlchemyItem>();
				if (RestoreKind(potion) != a_kind) {
					return;
				}
				const float amount = RestoreAmount(potion, a_kind);
				if (amount >= missing && (!weakestEnough || amount < weakestAmount)) {
					weakestEnough = potion;
					weakestAmount = amount;
				}
				if (!strongest || amount > strongestAmount) {
					strongest = potion;
					strongestAmount = amount;
				}
			});
			RE::AlchemyItem* pick = weakestEnough ? weakestEnough : strongest;
			if (!pick) {
				return { false, "none left" };
			}
			auto* mgr = RE::ActorEquipManager::GetSingleton();
			if (!mgr) {
				return { false, "cannot drink now" };
			}
			mgr->EquipObject(a_player, pick, nullptr, 1, nullptr, false, false, true, false);
			return { true, "drank " + NameOf(pick) };
		}

		Result Torch(RE::PlayerCharacter* a_player)
		{
			auto* mgr = RE::ActorEquipManager::GetSingleton();
			if (!mgr) {
				return { false, "cannot equip now" };
			}
			auto* left = a_player->GetEquippedObject(true);
			if (left && left->Is(RE::FormType::Light)) {
				mgr->UnequipObject(a_player, left->As<RE::TESObjectLIGH>(), nullptr, 1, nullptr, false, false, true, false);
				return { true, "put away" };
			}
			RE::TESObjectLIGH* torch = nullptr;
			EachCarried(a_player, 2000, [&](RE::InventoryEntryData* a_entry) {
				if (torch || a_entry->countDelta <= 0 || !a_entry->object->Is(RE::FormType::Light)) {
					return;
				}
				auto* light = a_entry->object->As<RE::TESObjectLIGH>();
				if (light && light->CanBeCarried()) {
					torch = light;
				}
			});
			if (!torch) {
				return { false, "no torch" };
			}
			mgr->EquipObject(a_player, torch, nullptr, 1, nullptr, false, false, true, false);
			return { true, "torch out" };
		}
	}

	Result RunCommand(const deck::Command& a_command)
	{
		auto& events = Events::Get();
		if (a_command.cmd == "ping") {
			return { true, std::string(events.Phase()) };
		}
		if (events.Phase() != "ingame"sv) {
			return { false, events.Phase() == "dead"sv ? "you died" : "not in game" };
		}
		if (events.AnyMenu()) {
			return { false, "close the menu" };
		}
		auto* player = RE::PlayerCharacter::GetSingleton();
		if (!player || player->IsDead()) {
			return { false, "you died" };
		}
		if (a_command.cmd == "potion") {
			const int kind = a_command.arg == "health" ? 0 : a_command.arg == "magicka" ? 1 : a_command.arg == "stamina" ? 2 : -1;
			if (kind < 0) {
				return { false, "unknown potion" };
			}
			return DrinkPotion(player, kind);
		}
		if (a_command.cmd == "torch") {
			return Torch(player);
		}
		return { false, "unknown command" };
	}
}
