#pragma once

#include "testing/core.h"

#include <RE/Skyrim.h>
#include <spdlog/spdlog.h>

#include <cstdlib>
#include <format>
#include <source_location>

namespace testing::skyrim
{
	inline summary run(std::string_view mod_name)
	{
		const auto logger = spdlog::default_logger();
		const auto level = logger->level();
		logger->set_level(spdlog::level::critical);

		const auto out = console_reporter([](std::string_view line) { spdlog::critical("{}", line); }, false);
		auto       outcome = testing::run(options{}, *out);

		logger->set_level(level);

		const auto failed = outcome.failed() + outcome.errors.size();
		if (failed > 0) {
			if (auto* console = RE::ConsoleLog::GetSingleton())
				console->Print("[%s] tests: %zu of %zu failed, see the log", std::string(mod_name).c_str(), failed, outcome.results.size());
#ifdef TESTING_ABORT_ON_FAILURE
			std::abort();
#endif
		}
		return outcome;
	}

	template <class T>
	T* get_form(RE::FormID id, std::source_location where = std::source_location::current())
	{
		auto* form = RE::TESForm::LookupByID<T>(id);
		if (!form)
			detail::record_failure("get_form", std::format("form {:08X} was not found", id), where.file_name(), static_cast<int>(where.line()), true);
		return form;
	}
}
