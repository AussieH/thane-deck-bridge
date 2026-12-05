#pragma once

#include "BridgeFiles.h"
#include "Command.h"
#include "Timing.h"

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace deck
{

	struct Header
	{
		int          protocol{ 1 };
		std::string  bridge;
		std::string  game;
		std::string  runtime;
		std::int64_t seq{ 0 };
		std::int64_t at{ 0 };
	};

	struct SectionTime
	{
		const char* name;
		double      ms;
	};

	class Game
	{
	public:
		virtual ~Game() = default;

		virtual std::string_view Phase() = 0;

		virtual bool QueueSnapshot(std::uint64_t a_tick) = 0;

		virtual std::string TakeBody(double& a_totalMs, std::vector<SectionTime>& a_sections) = 0;

		virtual std::string IdleBody() = 0;

		virtual bool QueueCommand(const Command& a_command) = 0;
	};

	class Worker
	{
	public:
		using Log = std::function<void(const std::string&)>;

		Worker(Game& a_game, BridgeFiles a_files, Header a_header, Log a_log);
		~Worker();

		void Start();
		void Stop();
		void Delivered();

		void Nudge();

		AnswerBox& Answers() noexcept { return _answers; }

		static std::string Assemble(const Header& a_header, std::string_view a_state, std::string_view a_body, const std::optional<Answer>& a_answer);

	private:
		void Run(std::stop_token a_stop);
		void WriteState(std::string_view a_phase, std::string a_body, double a_gameMs, const std::vector<SectionTime>& a_sections);
		void CheckCommand(std::int64_t a_now);

		Game&                   _game;
		BridgeFiles             _files;
		Header                  _header;
		Log                     _log;
		AnswerBox               _answers;
		CommandGate             _gate;
		Timing                  _timing;
		std::jthread            _thread;
		std::mutex              _wakeLock;
		std::condition_variable_any _wake;
		std::atomic<bool>       _delivered{ false };
		std::atomic<bool>       _nudged{ false };
		bool                    _warnedWrite{ false };
	};
}
