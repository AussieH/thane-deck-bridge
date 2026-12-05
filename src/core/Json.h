#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace deck
{
	std::string JsonEscape(std::string_view a_text);

	class JsonWriter
	{
	public:
		JsonWriter& BeginObject();
		JsonWriter& EndObject();
		JsonWriter& BeginArray();
		JsonWriter& EndArray();
		JsonWriter& Key(std::string_view a_key);
		JsonWriter& String(std::string_view a_value);
		JsonWriter& Number(double a_value, int a_decimals = 2);
		JsonWriter& Integer(std::int64_t a_value);
		JsonWriter& Bool(bool a_value);
		JsonWriter& Null();

		JsonWriter& Raw(std::string_view a_json);

		[[nodiscard]] const std::string& Str() const noexcept { return _out; }
		[[nodiscard]] std::string        Take() noexcept { return std::move(_out); }

	private:
		void BeforeValue();

		std::string       _out;
		std::vector<bool> _first;
		bool              _afterKey{ false };
	};

	using FlatObject = std::unordered_map<std::string, std::string>;
	std::optional<FlatObject> ParseFlatObject(std::string_view a_text);
}
