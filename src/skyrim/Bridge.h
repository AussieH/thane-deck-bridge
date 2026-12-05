#pragma once

#include "../core/Worker.h"
#include "Reader.h"

#include <memory>

namespace thane
{
	inline constexpr int kProtocol = 1;

	class Bridge : public deck::Game
	{
	public:
		static Bridge& Get();

		void Start(std::string a_version, std::string a_runtime);
		void OnDataLoaded();
		void OnGameLoaded();

		std::string_view Phase() override;
		bool             QueueSnapshot(std::uint64_t a_tick) override;
		std::string      TakeBody(double& a_totalMs, std::vector<deck::SectionTime>& a_sections) override;
		std::string      IdleBody() override;
		bool             QueueCommand(const deck::Command& a_command) override;

		[[nodiscard]] const std::filesystem::path& Dir() const noexcept { return _dir; }

	private:
		void Capture(std::uint64_t a_tick);

		Reader                        _reader;
		std::unique_ptr<deck::Worker> _worker;
		std::filesystem::path         _dir;
		std::mutex                    _lock;
		Snapshot                      _pending;
		std::vector<deck::SectionTime> _pendingTimes;
		double                        _pendingMs{ 0 };
	};
}
