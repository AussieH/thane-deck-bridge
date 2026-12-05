#include "Reader.h"

#include "../core/Race.h"
#include "../core/Timing.h"
#include "Events.h"
#include "Forms.h"
#include "SafeCall.h"

namespace thane
{
	namespace
	{
		constexpr std::array<const char*, static_cast<std::size_t>(Section::kTotal)> kNames{
			"vitals", "level", "gold", "carry", "hands", "power", "flags", "form", "place", "time", "weather", "horse",
			"effects", "items", "followers", "quest", "bounty", "detection"
		};

		struct Ctx
		{
			Reader*              reader;
			Snapshot*            snap;
			RE::PlayerCharacter* player;
		};

		const char* WeaponKind(const RE::TESObjectWEAP* a_weapon)
		{
			switch (a_weapon->GetWeaponType()) {
			case RE::WEAPON_TYPE::kHandToHandMelee:
				return "fists";
			case RE::WEAPON_TYPE::kOneHandSword:
				return "sword";
			case RE::WEAPON_TYPE::kOneHandDagger:
				return "dagger";
			case RE::WEAPON_TYPE::kOneHandAxe:
				return "waraxe";
			case RE::WEAPON_TYPE::kOneHandMace:
				return "mace";
			case RE::WEAPON_TYPE::kTwoHandSword:
				return "greatsword";
			case RE::WEAPON_TYPE::kTwoHandAxe:
				return "battleaxe";
			case RE::WEAPON_TYPE::kBow:
				return "bow";
			case RE::WEAPON_TYPE::kStaff:
				return "staff";
			case RE::WEAPON_TYPE::kCrossbow:
				return "crossbow";
			default:
				return "weapon";
			}
		}

		Held Describe(RE::TESForm* a_form)
		{
			Held h;
			h.ok = true;
			if (!a_form) {
				h.kind = "empty";
				return h;
			}
			h.name = NameOf(a_form);
			switch (a_form->GetFormType()) {
			case RE::FormType::Weapon:
				h.kind = WeaponKind(a_form->As<RE::TESObjectWEAP>());
				break;
			case RE::FormType::Spell:
				h.kind = "spell";
				break;
			case RE::FormType::Scroll:
				h.kind = "scroll";
				break;
			case RE::FormType::Light:
				h.kind = "torch";
				break;
			case RE::FormType::Armor:
				h.kind = "shield";
				break;
			case RE::FormType::Shout:
				h.kind = "shout";
				break;
			case RE::FormType::AlchemyItem:
				h.kind = "potion";
				break;
			case RE::FormType::Ammo:
				h.kind = "ammo";
				break;
			default:
				h.kind = "item";
			}
			return h;
		}


		std::string Untag(std::string_view a_text)
		{
			std::string out;
			bool        inTag = false;
			for (const char c : a_text) {
				if (c == '<') {
					inTag = true;
				} else if (c == '>') {
					inTag = false;
				} else if (!inTag) {
					if (c == ' ' && (out.empty() || out.back() == ' ')) {
						continue;
					}
					out += c;
				}
			}
			while (!out.empty() && out.back() == ' ') {
				out.pop_back();
			}
			return out;
		}


		void Vitals(void* a)
		{
			auto& c = *static_cast<Ctx*>(a);
			c.snap->health = BarOf(c.player, RE::ActorValue::kHealth);
			c.snap->magicka = BarOf(c.player, RE::ActorValue::kMagicka);
			c.snap->stamina = BarOf(c.player, RE::ActorValue::kStamina);
		}

		void Level(void* a)
		{
			auto& c = *static_cast<Ctx*>(a);
			c.snap->level = c.player->GetLevel();
			auto* skills = c.player->GetInfoRuntimeData().skills;
			if (skills && skills->data) {
				c.snap->xp = skills->data->xp;
				c.snap->xpNext = skills->data->levelThreshold;
			}
			c.snap->levelOk = true;
		}

		void Gold(void* a)
		{
			auto& c = *static_cast<Ctx*>(a);
			auto& k = c.reader->kept();
			k.gold = c.player->GetGoldAmount();
			k.goldOk = true;
		}

		void Carry(void* a)
		{
			auto& c = *static_cast<Ctx*>(a);
			auto* owner = c.player->AsActorValueOwner();
			if (!owner) {
				return;
			}
			c.snap->carry.cur = owner->GetActorValue(RE::ActorValue::kInventoryWeight);
			c.snap->carry.max = owner->GetActorValue(RE::ActorValue::kCarryWeight);
			c.snap->carry.ok = true;
		}

		void Hands(void* a)
		{
			auto& c = *static_cast<Ctx*>(a);
			c.snap->right = Describe(c.player->GetEquippedObject(false));
			c.snap->left = Describe(c.player->GetEquippedObject(true));
		}

		void Power(void* a)
		{
			auto& c = *static_cast<Ctx*>(a);
			RE::TESForm* power = c.player->GetActorRuntimeData().selectedPower;
			c.snap->powerName = NameOf(power);
			c.snap->powerKind = !power ? "none" : power->Is(RE::FormType::Shout) ? "shout" : "power";
			c.snap->cooldown = c.player->GetVoiceRecoveryTime();
			if (c.snap->cooldown < 0) {
				c.snap->cooldown = 0;
			}
			c.snap->powerOk = true;
		}

		void Flags(void* a)
		{
			auto& c = *static_cast<Ctx*>(a);
			auto& s = *c.snap;
			s.combat = c.player->IsInCombat();
			if (auto* st = c.player->AsActorState()) {
				s.sneaking = st->IsSneaking();
				s.weaponDrawn = st->IsWeaponDrawn();
				s.sprinting = st->IsSprinting();
				s.swimming = st->IsSwimming();
			}
			s.mounted = c.player->IsOnMount();
			if (auto* cam = RE::PlayerCamera::GetSingleton()) {
				s.firstPerson = cam->IsInFirstPerson();
			}
			if (auto* controls = RE::PlayerControls::GetSingleton()) {
				s.autoMove = controls->data.autoMove;
				s.alwaysRun = controls->data.running;
			}
			s.overencumbered = c.player->IsOverEncumbered();
			auto* cell = c.player->GetParentCell();
			s.interior = cell && cell->IsInteriorCell();
			s.flagsOk = true;
		}

		void Form(void* a)
		{
			auto& c = *static_cast<Ctx*>(a);
			auto* race = c.player->GetRace();
			if (!race) {
				return;
			}
			const auto& cache = c.reader->cache();
			c.snap->form = race == cache.werewolf ? "werewolf" : race == cache.vampireLord ? "vampireLord" : "normal";

			auto* own = race;
			if (race == cache.werewolf || race == cache.vampireLord) {
				own = c.player->GetRaceData().charGenRace;
			}
			for (const auto& [r, key] : cache.races) {
				if (r == own) {
					c.snap->race = std::string(key);
					break;
				}
			}
			c.snap->vampire = race->HasKeywordString("Vampire"sv) || race == cache.vampireLord;
			c.snap->formOk = true;
		}

		void Place(void* a)
		{
			auto& c = *static_cast<Ctx*>(a);
			auto& cache = c.reader->cache();
			auto* loc = c.player->GetCurrentLocation();
			if (loc != cache.lastLocation) {
				cache.lastLocation = loc;
				cache.location = NameOf(loc);
				cache.hold.clear();
				int depth = 0;
				for (auto* l = loc; l && depth < 8; l = l->parentLoc, ++depth) {
					if (l->HasKeywordString("LocTypeHold"sv)) {
						cache.hold = NameOf(l);
						break;
					}
				}
			}
			c.snap->location = cache.location;
			c.snap->hold = cache.hold;
			auto* cell = c.player->GetParentCell();
			c.snap->cell = cell && cell->IsInteriorCell() ? NameOf(cell) : std::string{};
			c.snap->placeOk = true;
		}

		void Time(void* a)
		{
			auto& c = *static_cast<Ctx*>(a);
			auto* cal = RE::Calendar::GetSingleton();
			if (!cal) {
				return;
			}
			auto& s = *c.snap;
			s.hour = cal->GetHour();
			s.day = static_cast<int>(cal->GetDay());
			s.month = static_cast<int>(cal->GetMonth());
			s.year = static_cast<int>(cal->GetYear());
			s.weekday = static_cast<int>(cal->GetDayOfWeek());
			s.monthName = cal->GetMonthName();
			s.timescale = cal->GetTimescale();
			s.timeOk = true;
		}

		void Weather(void* a)
		{
			auto& c = *static_cast<Ctx*>(a);
			auto* sky = RE::Sky::GetSingleton();
			auto* w = sky ? sky->currentWeather : nullptr;
			if (!w) {
				return;
			}
			using F = RE::TESWeather::WeatherDataFlag;
			const auto& f = w->data.flags;
			c.snap->weather = f.any(F::kSnow) ? "snow" : f.any(F::kRainy) ? "rain" : f.any(F::kCloudy) ? "cloudy" : "clear";
			c.snap->weatherOk = true;
		}

		void Horse(void* a)
		{
			auto& c = *static_cast<Ctx*>(a);
			if (!c.player->IsOnMount()) {
				return;
			}
			RE::NiPointer<RE::Actor> mount;
			if (!c.player->GetMount(mount) || !mount) {
				return;
			}
			c.snap->horseName = NameOf(mount.get());
			c.snap->horseHealth = BarOf(mount.get(), RE::ActorValue::kHealth);
			c.snap->horseStamina = BarOf(mount.get(), RE::ActorValue::kStamina);
			c.snap->horseOk = true;
		}

		void Effects(void* a)
		{
			auto& c = *static_cast<Ctx*>(a);
			auto& k = c.reader->kept();
			auto* target = c.player->AsMagicTarget();
			auto* list = target ? target->GetActiveEffectList() : nullptr;
			std::vector<Effect> out;
			if (list) {
				using AF = RE::ActiveEffect::Flag;
				using EF = RE::EffectSetting::EffectSettingData::Flag;
				int seen = 0;
				for (auto* ae : *list) {
					if (++seen > 64) {
						break;
					}
					if (!ae || ae->flags.any(AF::kInactive, AF::kDispelled)) {
						continue;
					}
					auto* base = ae->GetBaseObject();
					if (!base || base->data.flags.any(EF::kHideInUI)) {
						continue;
					}
					Effect e;
					e.name = NameOf(base);
					if (e.name.empty()) {
						continue;
					}
					e.left = ae->duration > 0 ? std::max(0.0f, ae->duration - ae->elapsedSeconds) : -1.0f;
					e.bad = base->IsDetrimental() || base->IsHostile();
					auto same = std::find_if(out.begin(), out.end(), [&](const Effect& o) { return o.name == e.name; });
					if (same == out.end()) {
						out.push_back(std::move(e));
					} else if (e.left > same->left) {
						same->left = e.left;
					}
				}
			}
			std::stable_sort(out.begin(), out.end(), [](const Effect& x, const Effect& y) {
				if ((x.left < 0) != (y.left < 0)) {
					return y.left < 0;
				}
				return x.left < y.left;
			});
			if (out.size() > 12) {
				out.resize(12);
			}
			k.effects = std::move(out);
			k.effectsOk = true;
		}

		void Items(void* a)
		{
			auto& c = *static_cast<Ctx*>(a);
			auto& k = c.reader->kept();
			std::array<Held, 8> hotkeys{};
			std::array<int, 3>  potions{ 0, 0, 0 };
			int                 torches = 0;

			if (auto* favs = RE::MagicFavorites::GetSingleton()) {
				const auto n = std::min<std::uint32_t>(8, favs->hotkeys.size());
				for (std::uint32_t i = 0; i < n; ++i) {
					if (auto* f = favs->hotkeys[i]) {
						hotkeys[i] = Describe(f);
					}
				}
			}
			auto* changes = c.player->GetInventoryChanges();
			if (changes && changes->entryList) {
				int seen = 0;
				for (auto* entry : *changes->entryList) {
					if (++seen > 2000) {
						break;
					}
					auto* obj = entry ? entry->object : nullptr;
					if (!obj) {
						continue;
					}
					if (entry->extraLists) {
						for (auto* xList : *entry->extraLists) {
							auto* hk = xList ? xList->GetByType<RE::ExtraHotkey>() : nullptr;
							if (!hk) {
								continue;
							}
							const auto slot = static_cast<std::int32_t>(static_cast<std::int8_t>(hk->hotkey.underlying()));
							if (slot >= 0 && slot < 8) {
								hotkeys[static_cast<std::size_t>(slot)] = Describe(obj);
							}
						}
					}
					const int count = entry->countDelta;
					if (count <= 0) {
						continue;
					}
					if (obj->Is(RE::FormType::AlchemyItem)) {
						const int kind = RestoreKind(obj->As<RE::AlchemyItem>());
						if (kind >= 0) {
							potions[static_cast<std::size_t>(kind)] += count;
						}
					} else if (obj->Is(RE::FormType::Light)) {
						auto* light = obj->As<RE::TESObjectLIGH>();
						if (light && light->CanBeCarried()) {
							torches += count;
						}
					}
				}
			}
			for (auto& h : hotkeys) {
				if (h.ok && h.kind == "empty") {
					h.ok = false;
				}
			}
			k.hotkeys = std::move(hotkeys);
			k.potions = potions;
			k.torches = torches;
			k.itemsOk = true;
		}

		void Followers(void* a)
		{
			auto& c = *static_cast<Ctx*>(a);
			auto& k = c.reader->kept();
			auto* lists = RE::ProcessLists::GetSingleton();
			std::vector<Follower> out;
			if (lists) {
				RE::NiPointer<RE::Actor> mount;
				c.player->GetMount(mount);
				int seen = 0;
				for (auto& handle : lists->highActorHandles) {
					if (++seen > 128 || out.size() >= 6) {
						break;
					}
					auto actor = handle.get();
					if (!actor || actor.get() == c.player || actor.get() == mount.get() || actor->IsDead() || !actor->IsPlayerTeammate()) {
						continue;
					}
					Follower f;
					f.name = NameOf(actor.get());
					const Bar h = BarOf(actor.get(), RE::ActorValue::kHealth);
					f.health = h.ok && h.max > 0 ? std::clamp(h.cur / h.max, 0.0f, 1.0f) : 1.0f;
					if (!f.name.empty()) {
						out.push_back(std::move(f));
					}
				}
			}
			k.followers = std::move(out);
			k.followersOk = true;
		}

		void Quest(void* a)
		{
			auto& c = *static_cast<Ctx*>(a);
			auto& k = c.reader->kept();
			auto& objectives = c.player->GetPlayerRuntimeData().objectives;
			k.questName.clear();
			k.objective.clear();
			const std::uint32_t n = objectives.size();
			const std::uint32_t start = n > 1024 ? n - 1024 : 0;
			for (std::uint32_t i = n; i > start; --i) {
				const auto& inst = objectives[i - 1];
				auto*       obj = inst.Objective;
				if (!obj || inst.InstanceState != RE::QUEST_OBJECTIVE_STATE::kDisplayed) {
					continue;
				}
				auto* quest = obj->ownerQuest;
				if (!quest || !quest->IsActive()) {
					continue;
				}
				k.questName = NameOf(quest);
				k.objective = Untag(obj->displayText.c_str());
				break;
			}
			k.questOk = true;
		}

		void Bounty(void* a)
		{
			auto& c = *static_cast<Ctx*>(a);
			auto& k = c.reader->kept();
			const auto& cache = c.reader->cache();

			std::string token = cache.hold;
			if (token.rfind("The ", 0) == 0) {
				token.erase(0, 4);
			}
			if (const auto space = token.find(' '); space != std::string::npos) {
				token.resize(space);
			}
			int total = 0, here = 0;
			for (auto* f : cache.crimeFactions) {
				if (!f) {
					continue;
				}
				const int gold = static_cast<int>(c.player->GetCrimeGoldValue(f));
				total += gold;
				if (!token.empty() && NameOf(f).find(token) != std::string::npos) {
					here = gold;
				}
			}
			k.bountyTotal = total;
			k.bountyHere = here;
			k.bountyHold = cache.hold;
			k.bountyOk = true;
		}

		void Detection(void* a)
		{
			auto& c = *static_cast<Ctx*>(a);
			auto& k = c.reader->kept();
			auto* lists = RE::ProcessLists::GetSingleton();
			int   best = -1, asked = 0;
			if (lists) {
				for (auto& handle : lists->highActorHandles) {
					if (asked >= 12) {
						break;
					}
					auto actor = handle.get();
					if (!actor || actor.get() == c.player || actor->IsDead() || actor->IsPlayerTeammate()) {
						continue;
					}
					++asked;
					best = std::max(best, static_cast<int>(actor->RequestDetectionLevel(c.player)));
				}
			}
			k.detectionLevel = std::clamp(best, 0, 100);
			k.detected = best > 0;
			k.detectionOk = true;
		}
	}

	const char* SectionName(Section a_section)
	{
		return kNames[static_cast<std::size_t>(a_section)];
	}

	void Reader::OnDataLoaded()
	{
		_cache = Cache{};
		if (auto* dh = RE::TESDataHandler::GetSingleton()) {
			for (auto* race : dh->GetFormArray<RE::TESRace>()) {
				if (!race) {
					continue;
				}
				const std::string_view id(race->GetFormEditorID());
				if (id == "WerewolfBeastRace"sv) {
					_cache.werewolf = race;
				} else if (id == "DLC1VampireBeastRace"sv) {
					_cache.vampireLord = race;
				} else if (const auto key = deck::RaceKey(id); !key.empty()) {
					_cache.races.emplace_back(race, key);
				}
			}
			for (auto* faction : dh->GetFormArray<RE::TESFaction>()) {
				if (faction && (faction->data.flags & RE::FACTION_DATA::kTrackCrime) != 0) {
					_cache.crimeFactions.push_back(faction);
				}
			}
		}
		logger::info("data loaded: {} crime factions, {} playable races, werewolf race {}, vampire lord race {}", _cache.crimeFactions.size(), _cache.races.size(),
			_cache.werewolf ? "found" : "not found", _cache.vampireLord ? "found" : "not found");
	}

	void Reader::OnGameLoaded()
	{
		_kept = Kept{};
		_cache.lastLocation = nullptr;
		_forceItems = true;
		_forceQuest = true;
	}

	bool Reader::Run(Section a_section, void (*a_fn)(void*), void* a_ctx, std::vector<deck::SectionTime>& a_times)
	{
		const auto i = static_cast<std::size_t>(a_section);
		if (_off[i]) {
			return false;
		}
		deck::Stopwatch sw;
		bool            ok = false;
		try {
			ok = SafeCall(a_fn, a_ctx);
		} catch (const std::exception& e) {
			logger::warn("section {}: {}", kNames[i], e.what());
		}
		a_times.push_back({ kNames[i], sw.Ms() });
		if (!ok) {
			_off[i] = true;
			logger::error("section {} failed and is off until the game restarts", kNames[i]);
		}
		return ok;
	}

	void Reader::Capture(std::uint64_t a_tick, Snapshot& a_snap, std::vector<deck::SectionTime>& a_times)
	{
		auto* player = RE::PlayerCharacter::GetSingleton();
		if (!player) {
			return;
		}
		Ctx ctx{ this, &a_snap, player };
		Run(Section::kVitals, Vitals, &ctx, a_times);
		Run(Section::kLevel, Level, &ctx, a_times);
		Run(Section::kCarry, Carry, &ctx, a_times);
		Run(Section::kHands, Hands, &ctx, a_times);
		Run(Section::kPower, Power, &ctx, a_times);
		Run(Section::kFlags, Flags, &ctx, a_times);
		Run(Section::kForm, Form, &ctx, a_times);
		Run(Section::kPlace, Place, &ctx, a_times);
		Run(Section::kTime, Time, &ctx, a_times);
		Run(Section::kWeather, Weather, &ctx, a_times);
		Run(Section::kHorse, Horse, &ctx, a_times);

		auto& events = Events::Get();
		const bool itemsDirty = events.TakeItemsDirty() || _forceItems;
		const bool questDirty = events.TakeQuestDirty() || _forceQuest;
		if (a_tick % 2 == 0) {
			Run(Section::kEffects, Effects, &ctx, a_times);
		} else {
			Run(Section::kGold, Gold, &ctx, a_times);
		}
		switch (a_tick % 5) {
		case 0:
			Run(Section::kItems, Items, &ctx, a_times);
			break;
		case 1:
			Run(Section::kFollowers, Followers, &ctx, a_times);
			break;
		case 2:
			Run(Section::kQuest, Quest, &ctx, a_times);
			break;
		case 3:
			Run(Section::kBounty, Bounty, &ctx, a_times);
			break;
		default:
			break;
		}
		if (itemsDirty && a_tick % 5 != 0) {
			Run(Section::kItems, Items, &ctx, a_times);
		}
		if (questDirty && a_tick % 5 != 2) {
			Run(Section::kQuest, Quest, &ctx, a_times);
		}
		_forceItems = false;
		_forceQuest = false;
		if (a_snap.sneaking && a_tick % 2 == 1) {
			Run(Section::kDetection, Detection, &ctx, a_times);
		} else if (!a_snap.sneaking) {
			_kept.detectionOk = false;
		}
		if (a_tick == 0) {
			Run(Section::kGold, Gold, &ctx, a_times);
			Run(Section::kFollowers, Followers, &ctx, a_times);
			Run(Section::kBounty, Bounty, &ctx, a_times);
		}

		const auto& k = _kept;
		a_snap.effectsOk = k.effectsOk;
		a_snap.effects = k.effects;
		a_snap.goldOk = k.goldOk;
		a_snap.gold = k.gold;
		a_snap.itemsOk = k.itemsOk;
		a_snap.hotkeys = k.hotkeys;
		a_snap.potions = k.potions;
		a_snap.torches = k.torches;
		a_snap.followersOk = k.followersOk;
		a_snap.followers = k.followers;
		a_snap.questOk = k.questOk;
		a_snap.questName = k.questName;
		a_snap.objective = k.objective;
		a_snap.bountyOk = k.bountyOk;
		a_snap.bountyTotal = k.bountyTotal;
		a_snap.bountyHere = k.bountyHere;
		a_snap.bountyHold = k.bountyHold;
		a_snap.detectionOk = k.detectionOk;
		a_snap.detectionLevel = k.detectionLevel;
		a_snap.detected = k.detected;
		for (std::size_t i = 0; i < _off.size(); ++i) {
			if (_off[i]) {
				a_snap.off.emplace_back(kNames[i]);
			}
		}
	}
}
