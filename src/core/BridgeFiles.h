#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace deck
{
	enum class WriteResult
	{
		kReplaced,
		kRewrittenInPlace,
		kFailed
	};

	class BridgeFiles
	{
	public:
		explicit BridgeFiles(std::filesystem::path a_dir);

		static std::filesystem::path DefaultDir(std::wstring_view a_name);
		static std::int64_t          NowMs();

		bool                       EnsureDir() const;
		WriteResult                WriteState(std::string_view a_json) const;
		std::optional<std::string> TakeCommand() const;

		[[nodiscard]] const std::filesystem::path& Dir() const noexcept { return _dir; }
		[[nodiscard]] const std::filesystem::path& StatePath() const noexcept { return _state; }
		[[nodiscard]] const std::filesystem::path& CommandPath() const noexcept { return _command; }

	private:
		std::filesystem::path _dir;
		std::filesystem::path _state;
		std::filesystem::path _temp;
		std::filesystem::path _command;
	};
}
