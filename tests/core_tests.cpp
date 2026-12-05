#include "core/BridgeFiles.h"
#include "core/Command.h"
#include "core/Json.h"
#include "core/Race.h"
#include "core/Timing.h"
#include "core/Worker.h"
#include "skyrim/StateJson.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <Windows.h>

#include <cstdio>
#include <fstream>
#include <limits>
#include <sstream>

namespace
{
	int g_failed = 0;
	int g_passed = 0;

	void Check(bool a_ok, const char* a_what)
	{
		if (a_ok) {
			++g_passed;
		} else {
			++g_failed;
			std::printf("  FAIL  %s\n", a_what);
		}
	}

	std::string ReadAll(const std::filesystem::path& a_path)
	{
		std::ifstream in(a_path, std::ios::binary);
		std::stringstream ss;
		ss << in.rdbuf();
		return ss.str();
	}

	void JsonTests()
	{
		Check(deck::JsonEscape("a\"b\\c\nd") == "a\\\"b\\\\c\\nd", "escape quotes, backslashes and newlines");
		Check(deck::JsonEscape(std::string("x\x01y", 3)) == "x\\u0001y", "escape control characters");
		deck::JsonWriter w;
		w.BeginObject().Key("a").Integer(1).Key("b").Number(2.50, 2).Key("c").Number(3.0, 1).Key("d").BeginArray().Bool(true).Null().EndArray().Key("e").String("Whiterun").EndObject();
		Check(w.Str() == R"({"a":1,"b":2.5,"c":3,"d":[true,null],"e":"Whiterun"})", "writer output");
		deck::JsonWriter n;
		n.BeginArray().Number(-0.0001, 2).Number(std::numeric_limits<double>::infinity(), 2).EndArray();
		Check(n.Str() == "[0,null]", "negative zero and infinity");

		auto obj = deck::ParseFlatObject(R"({"id":"ab12","cmd":"potion","arg":"health","at":1700000000000})");
		Check(obj && obj->at("cmd") == "potion" && obj->at("at") == "1700000000000", "flat object parses");
		Check(!deck::ParseFlatObject(R"({"a":{"b":1}})"), "nested objects are refused");
		Check(!deck::ParseFlatObject(R"({"a":"b")"), "a cut file is refused");
		Check(!deck::ParseFlatObject(""), "an empty file is refused");
		auto esc = deck::ParseFlatObject(R"({"t":"a\"bé"})");
		Check(esc && esc->at("t") == "a\"b\xC3\xA9", "string escapes and \\u");
	}

	void CommandTests()
	{
		const auto now = deck::BridgeFiles::NowMs();
		const std::string text = R"({"id":"c1","cmd":"torch","arg":"","at":)" + std::to_string(now) + "}";
		auto c = deck::ParseCommand(text);
		Check(c && c->id == "c1" && c->cmd == "torch" && c->at == now, "command parses");
		Check(!deck::ParseCommand(R"({"cmd":"torch","at":1})"), "a command without an id is refused");
		deck::CommandGate gate;
		Check(c && gate.Accept(*c, now), "a fresh command is accepted");
		Check(c && !gate.Accept(*c, now), "the same id runs once");
		deck::Command old{ "c2", "torch", "", now - 6000 };
		Check(!gate.Accept(old, now), "a command older than 5 s is dropped");
		deck::Command future{ "c3", "torch", "", now + 60000 };
		Check(!gate.Accept(future, now), "a command from the future is dropped");
	}

	void FileTests()
	{
		wchar_t tmp[MAX_PATH];
		::GetTempPathW(MAX_PATH, tmp);
		const auto dir = std::filesystem::path(tmp) / L"thane-core-tests";
		std::error_code ec;
		std::filesystem::remove_all(dir, ec);
		deck::BridgeFiles files(dir);
		Check(files.EnsureDir(), "the folder is created");
		Check(files.WriteState(R"({"seq":1,"end":true})") == deck::WriteResult::kReplaced, "a normal write swaps the file in");
		Check(ReadAll(files.StatePath()) == R"({"seq":1,"end":true})", "the file holds the state");


		HANDLE held = ::CreateFileW(files.StatePath().c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
		Check(held != INVALID_HANDLE_VALUE, "the test can hold the file");
		const auto r = files.WriteState(R"({"seq":2,"end":true})");
		Check(r == deck::WriteResult::kRewrittenInPlace, "a held file is rewritten in place");
		::CloseHandle(held);
		Check(ReadAll(files.StatePath()) == R"({"seq":2,"end":true})", "the held file got the new state");
		Check(!std::filesystem::exists(dir / L"state.json.tmp"), "no temp file is left behind");

		Check(!files.TakeCommand(), "no command, nothing taken");
		{
			std::ofstream out(files.CommandPath(), std::ios::binary);
			out << R"({"id":"x","cmd":"ping","at":1})";
		}
		auto taken = files.TakeCommand();
		Check(taken && taken->find("ping") != std::string::npos, "a command is read");
		Check(!std::filesystem::exists(files.CommandPath()), "and deleted");
		std::filesystem::remove_all(dir, ec);
		Check(!deck::BridgeFiles::DefaultDir(L"ThaneDeck").empty(), "AppData\\Roaming is found");
	}

	void TimingTests()
	{
		deck::Timing t(0);
		Check(!t.Busy() && !t.Due(59999) && t.Due(60000), "a minute");
		t.Snapshot(0.06);
		t.Snapshot(0.30);
		t.Section("effects", 0.02);
		t.Write(0.5);
		t.HeldRewrite();
		t.CommandRun();
		const auto line = t.Line(60000);
		Check(line.rfind("timing 60s: 2 snapshots, game thread avg 0.18 ms worst 0.30 ms (effects 0.02/0.02), write avg 0.5 ms worst 0.5 ms, held-file rewrites 1, commands 1", 0) == 0, "the timing line");
		Check(!t.Busy(), "the line starts a new minute");
	}

	void StateTests()
	{
		thane::Snapshot s;
		s.health = { true, 180, 250 };
		s.magicka = { true, 90, 100 };
		s.stamina = { true, 0, 150 };
		s.levelOk = true;
		s.level = 23;
		s.xp = 120;
		s.xpNext = 400;
		s.right = { true, "Steel Sword", "sword" };
		s.left = { true, "Healing", "spell" };
		s.powerOk = true;
		s.powerName = "Unrelenting Force";
		s.powerKind = "shout";
		s.cooldown = 12.4f;
		s.questOk = true;
		s.questName = "The \"Golden\" Claw";
		s.objective = "Retrieve the claw";
		s.itemsOk = true;
		s.hotkeys[0] = { true, "Healing", "spell" };
		s.off = { "bounty" };
		s.formOk = true;
		s.race = "dunmer";
		const auto body = thane::StateBody(s);
		deck::Header h;
		h.bridge = "0.1.0";
		h.game = "SkyrimSE";
		h.runtime = "1.6.1170.0";
		h.seq = 7;
		h.at = 1700000000000;
		const auto json = deck::Worker::Assemble(h, "ingame", body, deck::Answer{ "c1", "potion", true, "drank Potion of Healing" });
		Check(json.rfind(R"({"protocol":1,"bridge":"0.1.0","game":"SkyrimSE","runtime":"1.6.1170.0","seq":7,"at":1700000000000,"state":"ingame","paused":false,"menus":[])", 0) == 0, "the header comes first");
		Check(json.find(R"("vitals":{"health":{"cur":180,"max":250},"magicka":{"cur":90,"max":100},"stamina":{"cur":0,"max":150}})") != std::string::npos, "vitals");
		Check(json.find(R"("power":{"name":"Unrelenting Force","kind":"shout","cooldown":12.4})") != std::string::npos, "the shout and its cooldown");
		Check(json.find(R"("quest":{"name":"The \"Golden\" Claw")") != std::string::npos, "quotes in names are escaped");
		Check(json.find(R"("hotkeys":[{"slot":1,"name":"Healing","kind":"spell"}])") != std::string::npos, "only filled hotkeys");
		Check(json.find(R"("off":["bounty"])") != std::string::npos, "sections switched off are named");
		Check(json.find(R"("form":"normal","vampire":false,"race":"dunmer")") != std::string::npos, "the form and the race");
		Check(deck::RaceKey("NordRace") == "nord" && deck::RaceKey("DarkElfRaceVampire") == "dunmer" && deck::RaceKey("HighElfRace") == "altmer", "race keys, vampires counted as their race");
		Check(deck::RaceKey("WerewolfBeastRace").empty() && deck::RaceKey("Vampire").empty() && deck::RaceKey("").empty() && deck::RaceKey("MyModRace").empty(), "other races give no key");
		Check(json.find(R"("ack":{"id":"c1","cmd":"potion","ok":true,"msg":"drank Potion of Healing"},"end":true})") != std::string::npos, "the answer and the end marker close the file");
		Check(json.find("\"horse\":") == std::string::npos && json.find("\"bounty\":") == std::string::npos, "unread sections are left out");
		const auto idle = deck::Worker::Assemble(h, "menu", thane::IdleBody(false, {}), std::nullopt);
		Check(idle.find(R"("state":"menu","paused":false,"menus":[],"end":true})") != std::string::npos, "a state with no snapshot");
	}
}

int main()
{
	JsonTests();
	CommandTests();
	FileTests();
	TimingTests();
	StateTests();
	std::printf("core: %d passed, %d failed\n", g_passed, g_failed);
	return g_failed ? 1 : 0;
}
