#include "Timing.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <Windows.h>

#include <cstdio>

namespace deck
{
	namespace
	{
		std::int64_t Ticks()
		{
			LARGE_INTEGER t{};
			::QueryPerformanceCounter(&t);
			return t.QuadPart;
		}
		double Frequency()
		{
			static const double f = [] {
				LARGE_INTEGER q{};
				::QueryPerformanceFrequency(&q);
				return static_cast<double>(q.QuadPart);
			}();
			return f;
		}
		std::string Fixed(double a_value, int a_decimals)
		{
			char buf[32];
			std::snprintf(buf, sizeof(buf), "%.*f", a_decimals, a_value);
			return buf;
		}
	}

	Stopwatch::Stopwatch() :
		_start(Ticks())
	{}

	double Stopwatch::Ms() const
	{
		return static_cast<double>(Ticks() - _start) * 1000.0 / Frequency();
	}

	std::string Timing::Line(std::int64_t a_nowMs)
	{
		const auto  seconds = (a_nowMs - _since) / 1000;
		std::string out = "timing " + std::to_string(seconds) + "s: " + std::to_string(_snapshot.n) + " snapshots";
		if (_snapshot.n) {
			out += ", game thread avg " + Fixed(_snapshot.Avg(), 2) + " ms worst " + Fixed(_snapshot.worst, 2) + " ms";
			std::string parts;
			for (const auto& [name, s] : _sections) {
				if (!s.n) {
					continue;
				}
				if (!parts.empty()) {
					parts += ", ";
				}
				parts += name + " " + Fixed(s.Avg(), 2) + "/" + Fixed(s.worst, 2);
			}
			if (!parts.empty()) {
				out += " (" + parts + ")";
			}
		}
		if (_write.n) {
			out += ", write avg " + Fixed(_write.Avg(), 1) + " ms worst " + Fixed(_write.worst, 1) + " ms";
		}
		out += ", held-file rewrites " + std::to_string(_held);
		if (_failed) {
			out += ", failed writes " + std::to_string(_failed);
		}
		out += ", commands " + std::to_string(_commands);
		*this = Timing(a_nowMs);
		return out;
	}
}
