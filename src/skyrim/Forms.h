#pragma once

#include "Snapshot.h"

namespace thane
{
	std::string NameOf(const RE::TESForm* a_form);

	Bar BarOf(RE::Actor* a_actor, RE::ActorValue a_value);

	int   RestoreKind(RE::AlchemyItem* a_potion);
	float RestoreAmount(RE::AlchemyItem* a_potion, int a_kind);

	template <class Fn>
	void EachCarried(RE::PlayerCharacter* a_player, int a_limit, Fn&& a_fn)
	{
		auto* changes = a_player ? a_player->GetInventoryChanges() : nullptr;
		if (!changes || !changes->entryList) {
			return;
		}
		int seen = 0;
		for (auto* entry : *changes->entryList) {
			if (++seen > a_limit) {
				break;
			}
			if (entry && entry->object) {
				a_fn(entry);
			}
		}
	}
}
