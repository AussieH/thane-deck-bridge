#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <string_view>

namespace deck
{

	class Stopwatch
	{
	public:
		Stopwatch();
		[[nodiscard]] double Ms() const;

	private:
		std::int64_t _start;
	};

	struct Stat
	{
		std::uint32_t n{ 0 };
		double        sum{ 0 };
		double        worst{ 0 };

		void Add(double a_ms)
		{
			++n;
			sum += a_ms;
			if (a_ms > worst) {
				worst = a_ms;
			}
		}
		[[nodiscard]] double Avg() const { return n ? sum / n : 0.0; }
	};

	class Timing
	{
	public:
		static constexpr std::int64_t kEveryMs = 60000;

		explicit Timing(std::int64_t a_nowMs = 0) :
			_since(a_nowMs) {}

		void Snapshot(double a_ms) { _snapshot.Add(a_ms); }
		void Section(std::string_view a_name, double a_ms) { _sections[std::string(a_name)].Add(a_ms); }
		void Write(double a_ms) { _write.Add(a_ms); }
		void HeldRewrite() { ++_held; }
		void WriteFailed() { ++_failed; }
		void CommandRun() { ++_commands; }

		[[nodiscard]] bool Due(std::int64_t a_nowMs) const { return a_nowMs - _since >= kEveryMs; }

		[[nodiscard]] bool Busy() const { return _snapshot.n > 0 || _commands > 0; }

		std::string Line(std::int64_t a_nowMs);

	private:
		std::int64_t                _since;
		Stat                        _snapshot;
		Stat                        _write;
		std::map<std::string, Stat> _sections;
		std::uint32_t               _held{ 0 };
		std::uint32_t               _failed{ 0 };
		std::uint32_t               _commands{ 0 };
	};
}
