#include "Worker.h"

#include "Json.h"

#include <chrono>

namespace deck
{
	Worker::Worker(Game& a_game, BridgeFiles a_files, Header a_header, Log a_log) :
		_game(a_game),
		_files(std::move(a_files)),
		_header(std::move(a_header)),
		_log(std::move(a_log)),
		_timing(BridgeFiles::NowMs())
	{}

	Worker::~Worker()
	{
		Stop();
	}

	void Worker::Start()
	{
		if (_thread.joinable()) {
			return;
		}
		_files.EnsureDir();
		_thread = std::jthread([this](std::stop_token a_stop) { Run(a_stop); });
	}

	void Worker::Stop()
	{
		if (_thread.joinable()) {
			_thread.request_stop();
			_wake.notify_all();
			_thread.join();
		}
	}

	void Worker::Delivered()
	{
		_delivered.store(true, std::memory_order_release);
		_wake.notify_all();
	}

	void Worker::Nudge()
	{
		_nudged.store(true, std::memory_order_release);
		_wake.notify_all();
	}

	std::string Worker::Assemble(const Header& a_header, std::string_view a_state, std::string_view a_body, const std::optional<Answer>& a_answer)
	{
		JsonWriter w;
		w.BeginObject();
		w.Key("protocol").Integer(a_header.protocol);
		w.Key("bridge").String(a_header.bridge);
		w.Key("game").String(a_header.game);
		w.Key("runtime").String(a_header.runtime);
		w.Key("seq").Integer(a_header.seq);
		w.Key("at").Integer(a_header.at);
		w.Key("state").String(a_state);
		std::string out = w.Take();
		if (!a_body.empty()) {
			out += ',';
			out += a_body;
		}
		if (a_answer) {
			JsonWriter a;
			a.BeginObject();
			a.Key("id").String(a_answer->id);
			a.Key("cmd").String(a_answer->cmd);
			a.Key("ok").Bool(a_answer->ok);
			a.Key("msg").String(a_answer->msg);
			a.EndObject();
			out += ",\"ack\":";
			out += a.Str();
		}
		out += ",\"end\":true}";
		return out;
	}

	void Worker::WriteState(std::string_view a_phase, std::string a_body, double a_gameMs, const std::vector<SectionTime>& a_sections)
	{
		const auto now = BridgeFiles::NowMs();
		++_header.seq;
		_header.at = now;
		const std::string json = Assemble(_header, a_phase, a_body, _answers.Get());
		Stopwatch         sw;
		const auto        result = _files.WriteState(json);
		_timing.Write(sw.Ms());
		if (a_gameMs >= 0) {
			_timing.Snapshot(a_gameMs);
			for (const auto& s : a_sections) {
				_timing.Section(s.name, s.ms);
			}
		}
		if (result == WriteResult::kRewrittenInPlace) {
			_timing.HeldRewrite();
		}
		if (result == WriteResult::kFailed) {
			_timing.WriteFailed();
			if (!_warnedWrite) {
				_warnedWrite = true;
				_log("cannot write " + _files.StatePath().string() + " (trying again every second)");
			}
		} else if (_warnedWrite) {
			_warnedWrite = false;
			_log("writing " + _files.StatePath().string() + " again");
		}
	}

	void Worker::CheckCommand(std::int64_t a_now)
	{
		auto text = _files.TakeCommand();
		if (!text) {
			return;
		}
		auto command = ParseCommand(*text);
		if (!command) {
			_log("command file not understood, ignored");
			return;
		}
		if (!_gate.Accept(*command, a_now)) {
			return;
		}
		_timing.CommandRun();
		if (!_game.QueueCommand(*command)) {
			_answers.Set({ command->id, command->cmd, false, "not now" });
			Nudge();
		}
	}

	void Worker::Run(std::stop_token a_stop)
	{
		using namespace std::chrono_literals;
		std::int64_t  nextState = BridgeFiles::NowMs();
		std::int64_t  nextCommand = nextState;
		std::int64_t  queuedAt = 0;
		std::uint64_t tick = 0;
		bool          inFlight = false;
		_timing = Timing(nextState);

		while (!a_stop.stop_requested()) {
			const auto now = BridgeFiles::NowMs();
			if (now >= nextCommand) {
				CheckCommand(now);
				nextCommand = now + 250;
			}
			const bool        nudged = _nudged.exchange(false, std::memory_order_acq_rel);
			const std::string phase(_game.Phase());

			if (phase == "ingame") {
				if (inFlight && _delivered.exchange(false, std::memory_order_acq_rel)) {
					double                   gameMs = 0;
					std::vector<SectionTime> sections;
					std::string              body = _game.TakeBody(gameMs, sections);
					WriteState("ingame", std::move(body), gameMs, sections);
					inFlight = false;
					nextState = now + 1000;
				} else if (inFlight && now - queuedAt > 2000) {
					WriteState("loading", _game.IdleBody(), -1, {});
					inFlight = false;
					nextState = now + 1000;
				}
				if (!inFlight && (now >= nextState || nudged)) {

					_delivered.store(false, std::memory_order_release);
					if (_game.QueueSnapshot(tick++)) {
						inFlight = true;
						queuedAt = now;
					} else {
						WriteState("loading", _game.IdleBody(), -1, {});
						nextState = now + 1000;
					}
				}
			} else {
				inFlight = false;
				_delivered.store(false, std::memory_order_release);
				if (now >= nextState || nudged) {
					WriteState(phase, _game.IdleBody(), -1, {});
					nextState = now + (phase == "menu" ? 2000 : 1000);
				}
			}

			if (_timing.Due(now)) {
				if (_timing.Busy()) {
					_log(_timing.Line(now));
				} else {
					_timing = Timing(now);
				}
			}

			std::unique_lock lock(_wakeLock);

			_wake.wait_for(lock, a_stop, 50ms, [this, &inFlight] {
				return (inFlight && _delivered.load(std::memory_order_acquire)) || _nudged.load(std::memory_order_acquire);
			});
		}
	}
}
