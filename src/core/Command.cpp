#include "Command.h"

#include "Json.h"

#include <charconv>

namespace deck
{
	std::optional<Command> ParseCommand(std::string_view a_text)
	{
		auto obj = ParseFlatObject(a_text);
		if (!obj) {
			return std::nullopt;
		}
		Command c;
		auto    get = [&](const char* k) -> std::string {
			auto it = obj->find(k);
			return it == obj->end() ? std::string{} : it->second;
		};
		c.id = get("id");
		c.cmd = get("cmd");
		c.arg = get("arg");
		const std::string at = get("at");
		double            atValue = 0;
		auto [p, ec] = std::from_chars(at.data(), at.data() + at.size(), atValue);
		if (ec != std::errc{} || c.id.empty() || c.id.size() > 64 || c.cmd.empty() || c.cmd.size() > 32 || c.arg.size() > 64) {
			return std::nullopt;
		}
		c.at = static_cast<std::int64_t>(atValue);
		return c;
	}

	bool CommandGate::Accept(const Command& a_command, std::int64_t a_nowMs)
	{
		if (a_command.at <= 0 || a_nowMs - a_command.at > kMaxAgeMs || a_command.at - a_nowMs > kMaxAgeMs) {
			return false;
		}
		for (const auto& id : _seen) {
			if (!id.empty() && id == a_command.id) {
				return false;
			}
		}
		_seen[_next] = a_command.id;
		_next = (_next + 1) % _seen.size();
		return true;
	}

	void AnswerBox::Set(Answer a_answer)
	{
		std::scoped_lock l(_lock);
		_answer = std::move(a_answer);
	}

	std::optional<Answer> AnswerBox::Get() const
	{
		std::scoped_lock l(_lock);
		return _answer;
	}
}
