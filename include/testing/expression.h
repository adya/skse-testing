#pragma once

#include "testing/core.h"

#include <concepts>
#include <format>
#include <ostream>
#include <ranges>
#include <sstream>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

namespace testing::detail
{
	template <class T>
	concept streamable = requires(std::ostream& os, const T& value) { os << value; };

	template <class T>
	std::string stringify(const T& value)
	{
		using type = std::remove_cvref_t<T>;

		if constexpr (std::is_same_v<type, bool>) {
			return value ? "true" : "false";
		} else if constexpr (std::is_null_pointer_v<type>) {
			return "nullptr";
		} else if constexpr (std::is_convertible_v<const type&, std::string_view>) {
			if constexpr (std::is_pointer_v<type>) {
				if (!value)
					return "nullptr";
			}
			return std::format("\"{}\"", std::string_view(value));
		} else if constexpr (std::is_enum_v<type>) {
			using underlying = std::underlying_type_t<type>;
			if constexpr (sizeof(underlying) == 1)
				return std::format("{}", static_cast<int>(value));
			else
				return std::format("{}", static_cast<underlying>(value));
		} else if constexpr (std::formattable<type, char>) {
			return std::format("{}", value);
		} else if constexpr (streamable<type>) {
			std::ostringstream stream;
			stream << value;
			return stream.str();
		} else if constexpr (std::ranges::input_range<const type&>) {
			std::string text = "{";
			bool        first = true;
			for (const auto& element : value) {
				if (!first)
					text += ", ";
				first = false;
				text += stringify(element);
			}
			return text + "}";
		} else {
			return "{?}";
		}
	}

	template <class L, class R>
	struct binary_expression
	{
		const L&    lhs;
		const R&    rhs;
		bool        result;
		const char* op;

		bool        passed() const { return result; }
		std::string describe() const { return stringify(lhs) + " " + op + " " + stringify(rhs); }
	};

	template <class L>
	struct unary_expression
	{
		const L& value;

		bool        passed() const { return static_cast<bool>(value); }
		std::string describe() const { return stringify(value); }
		explicit    operator bool() const { return passed(); }

		template <class R>
		binary_expression<L, R> operator==(const R& rhs) const
		{
			return { value, rhs, static_cast<bool>(value == rhs), "==" };
		}
		template <class R>
		binary_expression<L, R> operator!=(const R& rhs) const
		{
			return { value, rhs, static_cast<bool>(value != rhs), "!=" };
		}
		template <class R>
		binary_expression<L, R> operator<(const R& rhs) const
		{
			return { value, rhs, static_cast<bool>(value < rhs), "<" };
		}
		template <class R>
		binary_expression<L, R> operator<=(const R& rhs) const
		{
			return { value, rhs, static_cast<bool>(value <= rhs), "<=" };
		}
		template <class R>
		binary_expression<L, R> operator>(const R& rhs) const
		{
			return { value, rhs, static_cast<bool>(value > rhs), ">" };
		}
		template <class R>
		binary_expression<L, R> operator>=(const R& rhs) const
		{
			return { value, rhs, static_cast<bool>(value >= rhs), ">=" };
		}
	};

	struct decomposer
	{
		template <class L>
		unary_expression<L> operator<=(const L& value) const
		{
			return { value };
		}
	};

	template <class E>
	void check(const E& expression, bool negate, bool fatal, const char* text, const char* file, int line)
	{
		bool passed;
		if constexpr (requires { expression.passed(); })
			passed = expression.passed();
		else
			passed = static_cast<bool>(expression);

		if (passed != negate)
			return;

		std::string message;
		if constexpr (requires { expression.describe(); })
			message = expression.describe();
		else
			message = passed ? "true" : "false";
		if (negate)
			message = "expected false, got: " + message;

		record_failure(text, std::move(message), file, line, fatal);
	}
}
