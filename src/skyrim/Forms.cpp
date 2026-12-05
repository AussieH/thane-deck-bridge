#include "Forms.h"

namespace thane
{
	std::string NameOf(const RE::TESForm* a_form)
	{
		if (!a_form) {
			return {};
		}
		const char* n = a_form->GetName();
		return n ? std::string(n) : std::string{};
	}

	Bar BarOf(RE::Actor* a_actor, RE::ActorValue a_value)
	{
		Bar   b;
		auto* owner = a_actor ? a_actor->AsActorValueOwner() : nullptr;
		if (!owner) {
			return b;
		}
		b.cur = owner->GetActorValue(a_value);
		b.max = owner->GetPermanentActorValue(a_value) + a_actor->GetActorValueModifier(RE::ACTOR_VALUE_MODIFIER::kTemporary, a_value);
		if (b.max < b.cur) {
			b.max = b.cur;
		}
		b.ok = true;
		return b;
	}

	namespace
	{
		int KindOf(RE::ActorValue a_value)
		{
			switch (a_value) {
			case RE::ActorValue::kHealth:
				return 0;
			case RE::ActorValue::kMagicka:
				return 1;
			case RE::ActorValue::kStamina:
				return 2;
			default:
				return -1;
			}
		}

		bool Restores(RE::Effect* a_effect)
		{
			auto* base = a_effect ? a_effect->baseEffect : nullptr;

			return base && !base->IsDetrimental() && base->HasArchetype(RE::EffectSetting::Archetype::kValueModifier) &&
			       !base->data.flags.any(RE::EffectSetting::EffectSettingData::Flag::kRecover) && a_effect->effectItem.magnitude > 0;
		}
	}

	int RestoreKind(RE::AlchemyItem* a_potion)
	{
		if (!a_potion || a_potion->IsFood() || a_potion->IsPoison()) {
			return -1;
		}
		for (auto* eff : a_potion->effects) {
			if (Restores(eff)) {
				const int kind = KindOf(eff->baseEffect->data.primaryAV);
				if (kind >= 0) {
					return kind;
				}
			}
		}
		return -1;
	}

	float RestoreAmount(RE::AlchemyItem* a_potion, int a_kind)
	{
		float best = 0;
		if (!a_potion) {
			return best;
		}
		for (auto* eff : a_potion->effects) {
			if (Restores(eff) && KindOf(eff->baseEffect->data.primaryAV) == a_kind) {
				const float seconds = eff->effectItem.duration > 0 ? static_cast<float>(eff->effectItem.duration) : 1.0f;
				best = std::max(best, eff->effectItem.magnitude * seconds);
			}
		}
		return best;
	}
}
