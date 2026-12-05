#include "BridgeFiles.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <Windows.h>
#include <KnownFolders.h>
#include <ShlObj.h>

#include <chrono>

namespace deck
{
	namespace
	{
		bool WriteWhole(const std::filesystem::path& a_path, std::string_view a_bytes, DWORD a_share)
		{
			HANDLE h = ::CreateFileW(a_path.c_str(), GENERIC_WRITE, a_share, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
			if (h == INVALID_HANDLE_VALUE) {
				return false;
			}
			DWORD      written = 0;
			const BOOL ok = ::WriteFile(h, a_bytes.data(), static_cast<DWORD>(a_bytes.size()), &written, nullptr);
			::CloseHandle(h);
			return ok && written == a_bytes.size();
		}
	}

	BridgeFiles::BridgeFiles(std::filesystem::path a_dir) :
		_dir(std::move(a_dir)),
		_state(_dir / L"state.json"),
		_temp(_dir / L"state.json.tmp"),
		_command(_dir / L"command.json")
	{}

	std::filesystem::path BridgeFiles::DefaultDir(std::wstring_view a_name)
	{
		PWSTR                 raw = nullptr;
		std::filesystem::path out;
		if (SUCCEEDED(::SHGetKnownFolderPath(FOLDERID_RoamingAppData, KF_FLAG_DEFAULT, nullptr, &raw)) && raw) {
			out = std::filesystem::path(raw) / std::wstring(a_name);
		}
		if (raw) {
			::CoTaskMemFree(raw);
		}
		return out;
	}

	std::int64_t BridgeFiles::NowMs()
	{
		using namespace std::chrono;
		return duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
	}

	bool BridgeFiles::EnsureDir() const
	{
		std::error_code ec;
		std::filesystem::create_directories(_dir, ec);
		return std::filesystem::is_directory(_dir, ec);
	}

	WriteResult BridgeFiles::WriteState(std::string_view a_json) const
	{
		if (!WriteWhole(_temp, a_json, FILE_SHARE_READ)) {
			if (!EnsureDir() || !WriteWhole(_temp, a_json, FILE_SHARE_READ)) {
				return WriteResult::kFailed;
			}
		}
		for (int attempt = 0; attempt < 3; ++attempt) {
			if (::MoveFileExW(_temp.c_str(), _state.c_str(), MOVEFILE_REPLACE_EXISTING)) {
				return WriteResult::kReplaced;
			}
			if (attempt < 2) {
				::Sleep(5);
			}
		}
		const bool ok = WriteWhole(_state, a_json, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE);
		::DeleteFileW(_temp.c_str());
		return ok ? WriteResult::kRewrittenInPlace : WriteResult::kFailed;
	}

	std::optional<std::string> BridgeFiles::TakeCommand() const
	{
		HANDLE h = ::CreateFileW(_command.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
		if (h == INVALID_HANDLE_VALUE) {
			return std::nullopt;
		}
		LARGE_INTEGER size{};
		std::string   text;
		if (::GetFileSizeEx(h, &size) && size.QuadPart > 0 && size.QuadPart < 64 * 1024) {
			text.resize(static_cast<std::size_t>(size.QuadPart));
			DWORD read = 0;
			if (!::ReadFile(h, text.data(), static_cast<DWORD>(text.size()), &read, nullptr)) {
				read = 0;
			}
			text.resize(read);
		}
		::CloseHandle(h);
		::DeleteFileW(_command.c_str());
		if (text.empty()) {
			return std::nullopt;
		}
		return text;
	}
}
