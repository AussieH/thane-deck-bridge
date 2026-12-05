#pragma once

#include <array>
#include <cstdint>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>

namespace deck
{
	struct Command
	{
		std::string  id;
		std::string  cmd;
		std::string  arg;
		std::int64_t at{ 0 };
	};

	std::optional<Command> ParseCommand(std::string_view a_text);

	class CommandGate
	{
	public:
		static constexpr std::int64_t kMaxAgeMs = 5000;

		bool Accept(const Command& a_command, std::int64_t a_nowMs);

	private:
		std::array<std::string, 32> _seen{};
		std::size_t                 _next{ 0 };
	};

	struct Answer
	{
		std::string id;
		std::string cmd;
		bool        ok{ false };
		std::string msg;
	};

	class AnswerBox
	{
	public:
		void                  Set(Answer a_answer);
		std::optional<Answer> Get() const;

	private:
		mutable std::mutex    _lock;
		std::optional<Answer> _answer;
	};
}
