#pragma once

#include "testing/core.h"
#include "testing/expression.h"

#define BEFORE_ALL TESTING_HOOK_(before_all)
#define AFTER_ALL TESTING_HOOK_(after_all)
#define BEFORE_EACH TESTING_HOOK_(before_each)
#define AFTER_EACH TESTING_HOOK_(after_each)

#define TEST(name)                                                                                                                     \
	static void                               testing_body_##name();                                                                   \
	static const ::testing::detail::registrar testing_registrar_##name{ moduleName, #name, __FILE__, __LINE__, &testing_body_##name }; \
	static void                               testing_body_##name()

#define REQUIRE(...) TESTING_CHECK_(false, true, "REQUIRE", __VA_ARGS__)
#define CHECK(...) TESTING_CHECK_(false, false, "CHECK", __VA_ARGS__)
#define REQUIRE_FALSE(...) TESTING_CHECK_(true, true, "REQUIRE_FALSE", __VA_ARGS__)
#define CHECK_FALSE(...) TESTING_CHECK_(true, false, "CHECK_FALSE", __VA_ARGS__)

#define REQUIRE_THROWS(...) TESTING_THROWS_(true, "REQUIRE_THROWS", __VA_ARGS__)
#define CHECK_THROWS(...) TESTING_THROWS_(false, "CHECK_THROWS", __VA_ARGS__)
#define REQUIRE_THROWS_AS(expr, type) TESTING_THROWS_AS_(true, "REQUIRE_THROWS_AS", expr, type)
#define CHECK_THROWS_AS(expr, type) TESTING_THROWS_AS_(false, "CHECK_THROWS_AS", expr, type)

#define FAIL(...) ::testing::detail::record_failure("FAIL", std::format(__VA_ARGS__), __FILE__, __LINE__, true)
#define INFO(...) ::testing::detail::add_info(std::format(__VA_ARGS__))

#define TESTING_HOOK_(kind)                                                                                                                                 \
	static void                                    testing_hook_##kind();                                                                                   \
	static const ::testing::detail::hook_registrar testing_hook_##kind##_registrar{ moduleName, ::testing::detail::hook_kind::kind, &testing_hook_##kind }; \
	static void                                    testing_hook_##kind()

#define TESTING_CHECK_(negate, fatal, name, ...)                                                                                                \
	do {                                                                                                                                        \
		::testing::detail::check(::testing::detail::decomposer{} <= __VA_ARGS__, negate, fatal, name "(" #__VA_ARGS__ ")", __FILE__, __LINE__); \
	} while (false)

#define TESTING_THROWS_(fatal, name, ...)                                                                                  \
	do {                                                                                                                   \
		bool testing_threw_ = false;                                                                                       \
		try {                                                                                                              \
			(void)(__VA_ARGS__);                                                                                           \
		} catch (...) {                                                                                                    \
			testing_threw_ = true;                                                                                         \
		}                                                                                                                  \
		if (!testing_threw_)                                                                                               \
			::testing::detail::record_failure(name "(" #__VA_ARGS__ ")", "nothing was thrown", __FILE__, __LINE__, fatal); \
	} while (false)

#define TESTING_THROWS_AS_(fatal, name, expr, type)                                                                        \
	do {                                                                                                                   \
		const char* testing_problem_ = "nothing was thrown";                                                               \
		try {                                                                                                              \
			(void)(expr);                                                                                                  \
		} catch (const type&) {                                                                                            \
			testing_problem_ = nullptr;                                                                                    \
		} catch (...) {                                                                                                    \
			testing_problem_ = "a different exception was thrown";                                                         \
		}                                                                                                                  \
		if (testing_problem_)                                                                                              \
			::testing::detail::record_failure(name "(" #expr ", " #type ")", testing_problem_, __FILE__, __LINE__, fatal); \
	} while (false)
