#pragma once

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace testing
{
	struct failure
	{
		std::string expression;
		std::string message;
		std::string file;
		int         line{ 0 };
	};

	struct result
	{
		std::string               name;
		std::string               module;
		bool                      hidden{ false };
		std::vector<failure>      failures;
		std::chrono::microseconds time{};

		bool passed() const { return failures.empty(); }
	};

	struct summary
	{
		std::vector<result>      results;
		std::vector<std::string> errors;

		std::size_t               passed() const { return static_cast<std::size_t>(std::ranges::count_if(results, &result::passed)); }
		std::size_t               failed() const { return results.size() - passed(); }
		bool                      ok() const { return failed() == 0 && errors.empty(); }
		std::chrono::microseconds time() const
		{
			std::chrono::microseconds total{};
			for (const auto& r : results)
				total += r.time;
			return total;
		}
	};

	struct options
	{
		std::vector<std::string> filter;
		bool                     verbose{ false };
	};

	struct test_info
	{
		std::string name;
		std::string module;
		bool        hidden{ false };
		std::string file;
		int         line{ 0 };
	};

	class reporter
	{
	public:
		virtual ~reporter() = default;

		virtual void on_start(std::size_t total) = 0;
		virtual void on_result(const result& r) = 0;
		virtual void on_end(const summary& s) = 0;
	};

	summary                run(const options& opts, reporter& rep);
	std::vector<test_info> list();

	std::unique_ptr<reporter> console_reporter(std::function<void(std::string_view)> out, bool verbose);
	bool                      write_junit(const std::filesystem::path& path, const summary& s);

	namespace detail
	{
		struct assertion_failed
		{};

		enum class hook_kind
		{
			before_all,
			after_all,
			before_each,
			after_each
		};

		struct registrar
		{
			registrar(const char* module, const char* name, const char* file, int line, void (*body)());
		};

		struct hook_registrar
		{
			hook_registrar(const char* module, hook_kind kind, void (*body)());
		};

		void record_failure(std::string expression, std::string message, const char* file, int line, bool fatal);
		void add_info(std::string message);
	}
}
