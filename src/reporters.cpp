#include "testing/core.h"

#include <format>
#include <fstream>
#include <map>
#include <sstream>

namespace testing
{
	namespace
	{
		std::vector<std::string_view> lines_of(std::string_view text)
		{
			std::vector<std::string_view> lines;
			while (true) {
				const auto end = text.find('\n');
				lines.push_back(text.substr(0, end));
				if (end == std::string_view::npos)
					break;
				text.remove_prefix(end + 1);
			}
			return lines;
		}

		class console final : public reporter
		{
		public:
			console(std::function<void(std::string_view)> out, bool verbose) :
				out(std::move(out)),
				verbose(verbose)
			{}

			void on_start(std::size_t total) override
			{
				if (verbose)
					out(std::format("running {} tests", total));
			}

			void on_result(const result& r) override
			{
				auto line = std::format("{} {}", r.passed() ? "✅" : "❌", r.name);
				if (verbose)
					line += std::format(" ({:.2f} ms)", static_cast<double>(r.time.count()) / 1000.0);
				out(line);

				for (const auto& f : r.failures) {
					if (f.expression.empty())
						out(std::format("     {}:{}", f.file, f.line));
					else
						out(std::format("     {}:{}: {}", f.file, f.line, f.expression));
					for (const auto text : lines_of(f.message))
						out(std::format("       {}", text));
				}
			}

			void on_end(const summary& s) override
			{
				for (const auto& error : s.errors)
					out(std::format("error: {}", error));
				out(std::format("{} tests: {} passed, {} failed ({:.1f} ms)", s.results.size(), s.passed(), s.failed(), static_cast<double>(s.time().count()) / 1000.0));
			}

		private:
			std::function<void(std::string_view)> out;
			bool                                  verbose;
		};

		std::string escape(std::string_view text)
		{
			std::string result;
			for (const char c : text) {
				switch (c) {
				case '&':
					result += "&amp;";
					break;
				case '<':
					result += "&lt;";
					break;
				case '>':
					result += "&gt;";
					break;
				case '"':
					result += "&quot;";
					break;
				default:
					result += c;
				}
			}
			return result;
		}

		std::string seconds(std::chrono::microseconds time)
		{
			return std::format("{:.6f}", static_cast<double>(time.count()) / 1e6);
		}
	}

	std::unique_ptr<reporter> console_reporter(std::function<void(std::string_view)> out, bool verbose)
	{
		return std::make_unique<console>(std::move(out), verbose);
	}

	bool write_junit(const std::filesystem::path& path, const summary& s)
	{
		std::vector<std::string>                          order;
		std::map<std::string, std::vector<const result*>> by_module;
		for (const auto& r : s.results) {
			if (!by_module.contains(r.module))
				order.push_back(r.module);
			by_module[r.module].push_back(&r);
		}

		std::ostringstream xml;
		xml << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n";
		xml << std::format("<testsuites tests=\"{}\" failures=\"{}\" time=\"{}\">\n", s.results.size(), s.failed(), seconds(s.time()));
		for (const auto& module : order) {
			const auto&               results = by_module[module];
			std::size_t               failed = 0;
			std::chrono::microseconds time{};
			for (const auto* r : results) {
				failed += r->passed() ? 0 : 1;
				time += r->time;
			}
			xml << std::format("  <testsuite name=\"{}\" tests=\"{}\" failures=\"{}\" time=\"{}\">\n", escape(module), results.size(), failed, seconds(time));
			for (const auto* r : results) {
				xml << std::format("    <testcase classname=\"{}\" name=\"{}\" time=\"{}\"", escape(module), escape(r->name), seconds(r->time));
				if (r->passed()) {
					xml << "/>\n";
					continue;
				}
				xml << ">\n";
				for (const auto& f : r->failures)
					xml << std::format("      <failure message=\"{}:{} {}\">{}</failure>\n", escape(f.file), f.line, escape(f.expression), escape(f.message));
				xml << "    </testcase>\n";
			}
			xml << "  </testsuite>\n";
		}
		xml << "</testsuites>\n";

		std::ofstream file(path, std::ios::binary);
		file << xml.str();
		return static_cast<bool>(file);
	}
}
