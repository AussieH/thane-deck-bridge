#include "StateJson.h"

#include "../core/Json.h"

namespace thane
{
	namespace
	{
		void WriteBar(deck::JsonWriter& w, const char* a_key, const Bar& a_bar)
		{
			if (!a_bar.ok) {
				return;
			}
			w.Key(a_key).BeginObject();
			w.Key("cur").Number(a_bar.cur, 1);
			w.Key("max").Number(a_bar.max, 1);
			w.EndObject();
		}

		void WriteHeld(deck::JsonWriter& w, const char* a_key, const Held& a_held)
		{
			if (!a_held.ok) {
				return;
			}
			w.Key(a_key).BeginObject();
			w.Key("name").String(a_held.name);
			w.Key("kind").String(a_held.kind);
			w.EndObject();
		}

		void WriteMenus(deck::JsonWriter& w, bool a_paused, const std::vector<std::string>& a_menus)
		{
			w.Key("paused").Bool(a_paused);
			w.Key("menus").BeginArray();
			for (const auto& m : a_menus) {
				w.String(m);
			}
			w.EndArray();
		}


		std::string Strip(std::string a_json)
		{
			if (a_json.size() >= 2) {
				return a_json.substr(1, a_json.size() - 2);
			}
			return {};
		}
	}

	std::string StateBody(const Snapshot& s)
	{
		deck::JsonWriter w;
		w.BeginObject();
		WriteMenus(w, s.paused, s.menus);

		if (s.health.ok || s.magicka.ok || s.stamina.ok) {
			w.Key("vitals").BeginObject();
			WriteBar(w, "health", s.health);
			WriteBar(w, "magicka", s.magicka);
			WriteBar(w, "stamina", s.stamina);
			w.EndObject();
		}
		if (s.levelOk) {
			w.Key("level").Integer(s.level);
			w.Key("xp").BeginObject().Key("cur").Number(s.xp, 1).Key("next").Number(s.xpNext, 1).EndObject();
		}
		if (s.goldOk) {
			w.Key("gold").Integer(s.gold);
		}
		WriteBar(w, "carry", s.carry);
		if (s.right.ok || s.left.ok) {
			w.Key("hands").BeginObject();
			WriteHeld(w, "right", s.right);
			WriteHeld(w, "left", s.left);
			w.EndObject();
		}
		if (s.powerOk) {
			w.Key("power").BeginObject();
			w.Key("name").String(s.powerName);
			w.Key("kind").String(s.powerKind);
			w.Key("cooldown").Number(s.cooldown, 1);
			w.EndObject();
		}
		if (s.flagsOk) {
			w.Key("flags").BeginObject();
			w.Key("combat").Bool(s.combat);
			w.Key("sneaking").Bool(s.sneaking);
			w.Key("weaponDrawn").Bool(s.weaponDrawn);
			w.Key("sprinting").Bool(s.sprinting);
			w.Key("swimming").Bool(s.swimming);
			w.Key("mounted").Bool(s.mounted);
			w.Key("firstPerson").Bool(s.firstPerson);
			w.Key("autoMove").Bool(s.autoMove);
			w.Key("alwaysRun").Bool(s.alwaysRun);
			w.Key("overencumbered").Bool(s.overencumbered);
			w.Key("interior").Bool(s.interior);
			w.EndObject();
		}
		if (s.formOk) {
			w.Key("form").String(s.form);
			w.Key("vampire").Bool(s.vampire);
			if (!s.race.empty()) {
				w.Key("race").String(s.race);
			}
		}
		if (s.placeOk) {
			w.Key("place").BeginObject();
			w.Key("location").String(s.location);
			w.Key("hold").String(s.hold);
			w.Key("cell").String(s.cell);
			w.EndObject();
		}
		if (s.timeOk) {
			w.Key("time").BeginObject();
			w.Key("hour").Number(s.hour, 3);
			w.Key("day").Integer(s.day);
			w.Key("month").Integer(s.month);
			w.Key("monthName").String(s.monthName);
			w.Key("year").Integer(s.year);
			w.Key("weekday").Integer(s.weekday);
			w.Key("timescale").Number(s.timescale, 1);
			w.EndObject();
		}
		if (s.weatherOk) {
			w.Key("weather").BeginObject().Key("kind").String(s.weather).EndObject();
		}
		if (s.horseOk) {
			w.Key("horse").BeginObject();
			w.Key("name").String(s.horseName);
			WriteBar(w, "health", s.horseHealth);
			WriteBar(w, "stamina", s.horseStamina);
			w.EndObject();
		}
		if (s.effectsOk) {
			w.Key("effects").BeginArray();
			for (const auto& e : s.effects) {
				w.BeginObject();
				w.Key("name").String(e.name);
				if (e.left >= 0) {
					w.Key("left").Number(e.left, 0);
				} else {
					w.Key("left").Null();
				}
				w.Key("bad").Bool(e.bad);
				w.EndObject();
			}
			w.EndArray();
		}
		if (s.itemsOk) {
			w.Key("hotkeys").BeginArray();
			for (std::size_t i = 0; i < s.hotkeys.size(); ++i) {
				if (!s.hotkeys[i].ok) {
					continue;
				}
				w.BeginObject();
				w.Key("slot").Integer(static_cast<std::int64_t>(i + 1));
				w.Key("name").String(s.hotkeys[i].name);
				w.Key("kind").String(s.hotkeys[i].kind);
				w.EndObject();
			}
			w.EndArray();
			w.Key("potions").BeginObject();
			w.Key("health").Integer(s.potions[0]);
			w.Key("magicka").Integer(s.potions[1]);
			w.Key("stamina").Integer(s.potions[2]);
			w.EndObject();
			w.Key("torches").Integer(s.torches);
		}
		if (s.followersOk) {
			w.Key("followers").BeginArray();
			for (const auto& f : s.followers) {
				w.BeginObject().Key("name").String(f.name).Key("health").Number(f.health, 2).EndObject();
			}
			w.EndArray();
		}
		if (s.questOk) {
			if (s.questName.empty()) {
				w.Key("quest").Null();
			} else {
				w.Key("quest").BeginObject().Key("name").String(s.questName).Key("objective").String(s.objective).EndObject();
			}
		}
		if (s.bountyOk) {
			w.Key("bounty").BeginObject();
			w.Key("total").Integer(s.bountyTotal);
			w.Key("here").Integer(s.bountyHere);
			w.Key("hold").String(s.bountyHold);
			w.EndObject();
		}
		if (s.detectionOk) {
			w.Key("detection").BeginObject().Key("level").Integer(s.detectionLevel).Key("detected").Bool(s.detected).EndObject();
		}
		if (!s.off.empty()) {
			w.Key("off").BeginArray();
			for (const auto& o : s.off) {
				w.String(o);
			}
			w.EndArray();
		}
		w.EndObject();
		return Strip(w.Take());
	}

	std::string IdleBody(bool a_paused, const std::vector<std::string>& a_menus)
	{
		deck::JsonWriter w;
		w.BeginObject();
		WriteMenus(w, a_paused, a_menus);
		w.EndObject();
		return Strip(w.Take());
	}
}
