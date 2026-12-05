#include "Bridge.h"

#include "../core/Timing.h"
#include "Commands.h"
#include "Events.h"
#include "SafeCall.h"
#include "StateJson.h"

namespace thane
{
	Bridge& Bridge::Get()
	{
		static Bridge instance;
		return instance;
	}

	void Bridge::Start(std::string a_version, std::string a_runtime)
	{
		if (_worker) {
			return;
		}
		_dir = deck::BridgeFiles::DefaultDir(L"ThaneDeck");
		if (_dir.empty()) {
			logger::error("Windows did not say where AppData\\Roaming is; the bridge is off"sv);
			return;
		}
		deck::BridgeFiles files(_dir);
		if (!files.EnsureDir()) {
			logger::error("cannot create {}; the bridge is off", _dir.string());
			return;
		}
		deck::Header header;
		header.protocol = kProtocol;
		header.bridge = std::move(a_version);
		header.game = "SkyrimSE";
		header.runtime = std::move(a_runtime);
		_worker = std::make_unique<deck::Worker>(*this, std::move(files), std::move(header), [](const std::string& a_line) { logger::info("{}", a_line); });
		Events::Get().SetOnChange([this] {
			if (_worker) {
				_worker->Nudge();
			}
		});
		_worker->Start();
	}

	void Bridge::OnDataLoaded()
	{
		_reader.OnDataLoaded();
	}

	void Bridge::OnGameLoaded()
	{
		_reader.OnGameLoaded();
	}

	std::string_view Bridge::Phase()
	{
		return Events::Get().Phase();
	}

	bool Bridge::QueueSnapshot(std::uint64_t a_tick)
	{
		auto* tasks = SKSE::GetTaskInterface();
		if (!tasks) {
			return false;
		}
		tasks->AddTask([this, a_tick] { Capture(a_tick); });
		return true;
	}

	void Bridge::Capture(std::uint64_t a_tick)
	{
		deck::Stopwatch                sw;
		Snapshot                       snap;
		std::vector<deck::SectionTime> times;
		times.reserve(24);
		_reader.Capture(a_tick, snap, times);
		if (auto* ui = RE::UI::GetSingleton()) {
			snap.paused = ui->GameIsPaused();
		}
		snap.menus = Events::Get().Menus();
		const double total = sw.Ms();
		{
			std::scoped_lock l(_lock);
			_pending = std::move(snap);
			_pendingTimes = std::move(times);
			_pendingMs = total;
		}
		if (_worker) {
			_worker->Delivered();
		}
	}

	std::string Bridge::TakeBody(double& a_totalMs, std::vector<deck::SectionTime>& a_sections)
	{
		Snapshot snap;
		{
			std::scoped_lock l(_lock);
			snap = std::move(_pending);
			a_sections = std::move(_pendingTimes);
			a_totalMs = _pendingMs;
			_pending = Snapshot{};
			_pendingTimes.clear();
		}
		return StateBody(snap);
	}

	std::string Bridge::IdleBody()
	{
		return thane::IdleBody(false, Events::Get().Menus());
	}

	bool Bridge::QueueCommand(const deck::Command& a_command)
	{
		auto* tasks = SKSE::GetTaskInterface();
		if (!tasks || !_worker) {
			return false;
		}
		tasks->AddTask([this, a_command] {
			Result r;
			try {
				if (deck::BridgeFiles::NowMs() - a_command.at > deck::CommandGate::kMaxAgeMs) {

					r = { false, "not now" };
				} else {
					struct Ctx
					{
						const deck::Command* command;
						Result               result;
					} ctx{ &a_command, {} };
					if (SafeCall([](void* a_ctx) { auto& c = *static_cast<Ctx*>(a_ctx); c.result = RunCommand(*c.command); }, &ctx)) {
						r = std::move(ctx.result);
					} else {
						r = { false, "failed" };
						logger::warn("command {} faulted", a_command.cmd);
					}
				}
			} catch (const std::exception& e) {
				r = { false, "failed" };
				logger::warn("command {}: {}", a_command.cmd, e.what());
			}
			logger::info("command {} {}: {}", a_command.cmd, a_command.arg, r.msg);
			_worker->Answers().Set({ a_command.id, a_command.cmd, r.ok, r.msg });
			_worker->Nudge();
		});
		return true;
	}
}
