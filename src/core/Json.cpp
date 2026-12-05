#include "Json.h"

#include <charconv>
#include <cmath>

namespace deck
{
	std::string JsonEscape(std::string_view a_text)
	{
		std::string out;
		out.reserve(a_text.size() + 2);
		for (const char c : a_text) {
			switch (c) {
			case '"':
				out += "\\\"";
				break;
			case '\\':
				out += "\\\\";
				break;
			case '\n':
				out += "\\n";
				break;
			case '\r':
				out += "\\r";
				break;
			case '\t':
				out += "\\t";
				break;
			default:
				if (static_cast<unsigned char>(c) < 0x20) {
					static constexpr char hex[] = "0123456789abcdef";
					out += "\\u00";
					out += hex[(c >> 4) & 0xF];
					out += hex[c & 0xF];
				} else {
					out += c;
				}
			}
		}
		return out;
	}

	void JsonWriter::BeforeValue()
	{
		if (_afterKey) {
			_afterKey = false;
			return;
		}
		if (!_first.empty()) {
			if (!_first.back()) {
				_out += ',';
			}
			_first.back() = false;
		}
	}

	JsonWriter& JsonWriter::BeginObject()
	{
		BeforeValue();
		_out += '{';
		_first.push_back(true);
		return *this;
	}

	JsonWriter& JsonWriter::EndObject()
	{
		_out += '}';
		if (!_first.empty()) {
			_first.pop_back();
		}
		return *this;
	}

	JsonWriter& JsonWriter::BeginArray()
	{
		BeforeValue();
		_out += '[';
		_first.push_back(true);
		return *this;
	}

	JsonWriter& JsonWriter::EndArray()
	{
		_out += ']';
		if (!_first.empty()) {
			_first.pop_back();
		}
		return *this;
	}

	JsonWriter& JsonWriter::Key(std::string_view a_key)
	{
		BeforeValue();
		_out += '"';
		_out += JsonEscape(a_key);
		_out += "\":";
		_afterKey = true;
		return *this;
	}

	JsonWriter& JsonWriter::String(std::string_view a_value)
	{
		BeforeValue();
		_out += '"';
		_out += JsonEscape(a_value);
		_out += '"';
		return *this;
	}

	JsonWriter& JsonWriter::Number(double a_value, int a_decimals)
	{
		if (!std::isfinite(a_value)) {
			return Null();
		}
		BeforeValue();
		char buf[64];
		auto [end, ec] = std::to_chars(buf, buf + sizeof(buf), a_value, std::chars_format::fixed, a_decimals);
		if (ec != std::errc{}) {
			_out += '0';
			return *this;
		}
		std::string_view text(buf, static_cast<std::size_t>(end - buf));
		if (text.find('.') != std::string_view::npos) {
			while (!text.empty() && text.back() == '0') {
				text.remove_suffix(1);
			}
			if (!text.empty() && text.back() == '.') {
				text.remove_suffix(1);
			}
		}
		if (text == "-0") {
			text = "0";
		}
		_out += text;
		return *this;
	}

	JsonWriter& JsonWriter::Integer(std::int64_t a_value)
	{
		BeforeValue();
		_out += std::to_string(a_value);
		return *this;
	}

	JsonWriter& JsonWriter::Bool(bool a_value)
	{
		BeforeValue();
		_out += a_value ? "true" : "false";
		return *this;
	}

	JsonWriter& JsonWriter::Null()
	{
		BeforeValue();
		_out += "null";
		return *this;
	}

	JsonWriter& JsonWriter::Raw(std::string_view a_json)
	{
		BeforeValue();
		_out += a_json;
		return *this;
	}

	namespace
	{
		struct Cursor
		{
			std::string_view text;
			std::size_t      at{ 0 };

			void SkipSpace()
			{
				while (at < text.size() && (text[at] == ' ' || text[at] == '\t' || text[at] == '\r' || text[at] == '\n')) {
					++at;
				}
			}
			bool Eat(char c)
			{
				SkipSpace();
				if (at < text.size() && text[at] == c) {
					++at;
					return true;
				}
				return false;
			}
		};

		void AppendUtf8(std::string& out, unsigned code)
		{
			if (code < 0x80) {
				out += static_cast<char>(code);
			} else if (code < 0x800) {
				out += static_cast<char>(0xC0 | (code >> 6));
				out += static_cast<char>(0x80 | (code & 0x3F));
			} else {
				out += static_cast<char>(0xE0 | (code >> 12));
				out += static_cast<char>(0x80 | ((code >> 6) & 0x3F));
				out += static_cast<char>(0x80 | (code & 0x3F));
			}
		}

		std::optional<std::string> ReadString(Cursor& c)
		{
			if (!c.Eat('"')) {
				return std::nullopt;
			}
			std::string out;
			while (c.at < c.text.size()) {
				const char ch = c.text[c.at++];
				if (ch == '"') {
					return out;
				}
				if (ch != '\\') {
					out += ch;
					continue;
				}
				if (c.at >= c.text.size()) {
					return std::nullopt;
				}
				const char esc = c.text[c.at++];
				switch (esc) {
				case '"':
				case '\\':
				case '/':
					out += esc;
					break;
				case 'n':
					out += '\n';
					break;
				case 'r':
					out += '\r';
					break;
				case 't':
					out += '\t';
					break;
				case 'b':
					out += '\b';
					break;
				case 'f':
					out += '\f';
					break;
				case 'u':
					{
						if (c.at + 4 > c.text.size()) {
							return std::nullopt;
						}
						unsigned code = 0;
						auto [p, ec] = std::from_chars(c.text.data() + c.at, c.text.data() + c.at + 4, code, 16);
						if (ec != std::errc{} || p != c.text.data() + c.at + 4) {
							return std::nullopt;
						}
						c.at += 4;
						AppendUtf8(out, code);
						break;
					}
				default:
					return std::nullopt;
				}
			}
			return std::nullopt;
		}

		std::optional<std::string> ReadScalar(Cursor& c)
		{
			c.SkipSpace();
			const std::size_t start = c.at;
			while (c.at < c.text.size()) {
				const char ch = c.text[c.at];
				if ((ch >= '0' && ch <= '9') || ch == '-' || ch == '+' || ch == '.' || ch == 'e' || ch == 'E' || (ch >= 'a' && ch <= 'z')) {
					++c.at;
				} else {
					break;
				}
			}
			if (c.at == start) {
				return std::nullopt;
			}
			std::string word(c.text.substr(start, c.at - start));
			if (word == "true" || word == "false" || word == "null") {
				return word;
			}
			double value = 0;
			auto [p, ec] = std::from_chars(word.data(), word.data() + word.size(), value);
			if (ec != std::errc{} || p != word.data() + word.size()) {
				return std::nullopt;
			}
			return word;
		}
	}

	std::optional<FlatObject> ParseFlatObject(std::string_view a_text)
	{
		if (a_text.size() >= 3 && static_cast<unsigned char>(a_text[0]) == 0xEF && static_cast<unsigned char>(a_text[1]) == 0xBB && static_cast<unsigned char>(a_text[2]) == 0xBF) {
			a_text.remove_prefix(3);
		}
		Cursor     c{ a_text };
		FlatObject out;
		if (!c.Eat('{')) {
			return std::nullopt;
		}
		if (c.Eat('}')) {
			return out;
		}
		for (;;) {
			auto key = ReadString(c);
			if (!key || !c.Eat(':')) {
				return std::nullopt;
			}
			c.SkipSpace();
			std::optional<std::string> value;
			if (c.at < c.text.size() && c.text[c.at] == '"') {
				value = ReadString(c);
			} else {
				value = ReadScalar(c);
			}
			if (!value) {
				return std::nullopt;
			}
			out[*key] = *value;
			if (c.Eat(',')) {
				continue;
			}
			if (c.Eat('}')) {
				break;
			}
			return std::nullopt;
		}
		c.SkipSpace();
		if (c.at != c.text.size()) {
			return std::nullopt;
		}
		return out;
	}
}
