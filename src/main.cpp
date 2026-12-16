#include "testing/core.h"

#include <iostream>
#include <string_view>

#ifdef _WIN32
#	define WIN32_LEAN_AND_MEAN
#	define NOMINMAX
#	include <windows.h>
#endif

namespace
{
	constexpr auto usage =
		"usage: <exe> [filter...] [--verbose] [--junit <file>] [--list]\n"
		"  filter: text | [module] | ~text | ~[module]; hidden modules run only when named\n"
		"exit codes: 0 all passed, 1 a test failed, 2 an error in the run itself\n";
}

int main(int argc, char** argv)
{
#ifdef _WIN32
	SetConsoleOutputCP(CP_UTF8);
#endif

	testing::options      opts;
	std::filesystem::path junit;
	bool                  list = false;

	for (int i = 1; i < argc; ++i) {
		const std::string_view arg = argv[i];
		if (arg == "--verbose") {
			opts.verbose = true;
		} else if (arg == "--list") {
			list = true;
		} else if (arg == "--junit") {
			if (++i >= argc) {
				std::cerr << "--junit needs a file\n"
						  << usage;
				return 2;
			}
			junit = argv[i];
		} else if (arg == "--help") {
			std::cout << usage;
			return 0;
		} else if (arg.starts_with("--")) {
			std::cerr << "unknown option '" << arg << "'\n"
					  << usage;
			return 2;
		} else {
			opts.filter.emplace_back(arg);
		}
	}

	if (list) {
		for (const auto& info : testing::list())
			std::cout << info.name << '\t' << (info.hidden ? "hidden" : "visible") << '\t' << std::filesystem::path(info.file).generic_string() << ':' << info.line << '\n';
		return 0;
	}

	const auto reporter = testing::console_reporter([](std::string_view line) { std::cout << line << '\n'; }, opts.verbose);
	const auto outcome = testing::run(opts, *reporter);

	if (!junit.empty() && !testing::write_junit(junit, outcome)) {
		std::cerr << "could not write '" << junit.string() << "'\n";
		return 2;
	}
	if (!outcome.errors.empty())
		return 2;
	return outcome.failed() == 0 ? 0 : 1;
}
