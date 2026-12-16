#include "testing/core.h"

#include <algorithm>
#include <cctype>
#include <exception>
#include <format>
#include <map>
#include <set>
#include <stdexcept>
#include <tuple>

namespace testing
{
	namespace
	{
		struct test_def
		{
			std::string module;
			std::string name;
			std::string file;
			int         line;
			void (*body)();
		};

		struct hook_set
		{
			std::vector<void (*)()> before_all;
			std::vector<void (*)()> after_all;
			std::vector<void (*)()> before_each;
			std::vector<void (*)()> after_each;
		};

		struct registry
		{
			std::vector<test_def>           tests;
			std::map<std::string, hook_set> hooks;
		};

		registry& instance()
		{
			static registry value;
			return value;
		}

		struct context
		{
			std::vector<failure>     failures;
			std::vector<std::string> infos;
			std::string              file;
			int                      line{ 0 };
		};

		thread_local context* current = nullptr;

		bool is_hidden(std::string_view module) { return module.starts_with('.'); }

		std::string visible_module(std::string_view module) { return std::string(is_hidden(module) ? module.substr(1) : module); }

		std::string full_name(const test_def& test)
		{
			std::string name = test.name;
			std::ranges::replace(name, '_', ' ');
			return visible_module(test.module) + ": " + name;
		}

		std::string lower(std::string_view text)
		{
			std::string result(text);
			std::ranges::transform(result, result.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
			return result;
		}

		bool glob(std::string_view pattern, std::string_view text)
		{
			std::size_t p = 0;
			std::size_t t = 0;
			std::size_t star = std::string_view::npos;
			std::size_t mark = 0;
			while (t < text.size()) {
				if (p < pattern.size() && pattern[p] == '*') {
					star = p++;
					mark = t;
				} else if (p < pattern.size() && pattern[p] == text[t]) {
					++p;
					++t;
				} else if (star != std::string_view::npos) {
					p = star + 1;
					t = ++mark;
				} else {
					return false;
				}
			}
			while (p < pattern.size() && pattern[p] == '*')
				++p;
			return p == pattern.size();
		}

		struct term
		{
			bool        negated{ false };
			bool        tag{ false };
			std::string text;
		};

		term parse_term(std::string_view raw)
		{
			term result;
			if (raw.starts_with('~')) {
				result.negated = true;
				raw.remove_prefix(1);
			}
			if (raw.size() >= 2 && raw.front() == '[' && raw.back() == ']') {
				result.tag = true;
				raw = raw.substr(1, raw.size() - 2);
			}
			result.text = std::string(raw);
			return result;
		}

		bool matches(const term& t, const test_def& test, const std::set<std::string>& names)
		{
			const auto name = full_name(test);
			if (t.tag)
				return lower(visible_module(test.module)) == lower(visible_module(t.text));
			if (names.contains(t.text))
				return name == t.text;
			return glob("*" + lower(t.text) + "*", lower(name));
		}

		std::vector<const test_def*> ordered_unique(std::vector<std::string>& errors)
		{
			std::vector<const test_def*> sorted;
			for (const auto& test : instance().tests)
				sorted.push_back(&test);
			std::ranges::stable_sort(sorted, [](const test_def* a, const test_def* b) { return std::tie(a->file, a->line) < std::tie(b->file, b->line); });

			std::vector<const test_def*> unique;
			std::set<std::string>        names;
			for (const auto* test : sorted) {
				if (!names.insert(full_name(*test)).second) {
					errors.push_back(std::format("duplicate test '{}' at {}:{}", full_name(*test), test->file, test->line));
					continue;
				}
				unique.push_back(test);
			}
			return unique;
		}

		std::vector<const test_def*> select(const options& opts, std::vector<std::string>& errors)
		{
			const auto            unique = ordered_unique(errors);
			std::set<std::string> names;
			for (const auto* test : unique)
				names.insert(full_name(*test));

			std::vector<term> positive;
			std::vector<term> negative;
			for (const auto& raw : opts.filter)
				(parse_term(raw).negated ? negative : positive).push_back(parse_term(raw));

			std::vector<const test_def*> selected;
			for (const auto* test : unique) {
				bool keep = std::ranges::none_of(negative, [&](const term& t) { return matches(t, *test, names); }) &&
				            std::ranges::all_of(positive, [&](const term& t) { return matches(t, *test, names); });
				if (keep && is_hidden(test->module)) {
					keep = std::ranges::any_of(positive, [&](const term& t) {
						return t.tag ? matches(t, *test, names) : full_name(*test) == t.text;
					});
				}
				if (keep)
					selected.push_back(test);
			}

			if (!opts.filter.empty() && selected.empty()) {
				std::string joined;
				for (const auto& raw : opts.filter)
					joined += (joined.empty() ? "" : " ") + raw;
				errors.push_back(std::format("no test matches '{}'", joined));
			}
			return selected;
		}

		bool guarded(context& ctx, void (*fn)())
		{
			try {
				fn();
				return true;
			} catch (const detail::assertion_failed&) {
				return false;
			} catch (const std::exception& e) {
				ctx.failures.push_back({ "", std::string("unexpected exception: ") + e.what(), ctx.file, ctx.line });
				return false;
			} catch (...) {
				ctx.failures.push_back({ "", "unexpected exception of unknown type", ctx.file, ctx.line });
				return false;
			}
		}

		std::string run_hooks(const std::vector<void (*)()>& hooks, const char* what)
		{
			context ctx;
			current = &ctx;
			for (auto* hook : hooks) {
				if (!guarded(ctx, hook))
					break;
			}
			current = nullptr;
			if (ctx.failures.empty())
				return {};
			return std::format("{} failed: {}", what, ctx.failures.front().message);
		}

		result run_one(const test_def& test, const hook_set& hooks, const std::string& setup_error)
		{
			result outcome;
			outcome.name = full_name(test);
			outcome.module = visible_module(test.module);
			outcome.hidden = is_hidden(test.module);

			context ctx;
			ctx.file = test.file;
			ctx.line = test.line;
			current = &ctx;

			const auto start = std::chrono::steady_clock::now();
			if (!setup_error.empty()) {
				ctx.failures.push_back({ "", setup_error, test.file, test.line });
			} else {
				bool ready = true;
				for (auto* hook : hooks.before_each) {
					if (!(ready = guarded(ctx, hook)))
						break;
				}
				if (ready)
					guarded(ctx, test.body);
				for (auto* hook : hooks.after_each)
					guarded(ctx, hook);
			}
			outcome.time = std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - start);

			current = nullptr;
			outcome.failures = std::move(ctx.failures);
			return outcome;
		}
	}

	namespace detail
	{
		registrar::registrar(const char* module, const char* name, const char* file, int line, void (*body)())
		{
			instance().tests.push_back({ module, name, file, line, body });
		}

		hook_registrar::hook_registrar(const char* module, hook_kind kind, void (*body)())
		{
			auto& hooks = instance().hooks[module];
			switch (kind) {
			case hook_kind::before_all:
				hooks.before_all.push_back(body);
				break;
			case hook_kind::after_all:
				hooks.after_all.push_back(body);
				break;
			case hook_kind::before_each:
				hooks.before_each.push_back(body);
				break;
			case hook_kind::after_each:
				hooks.after_each.push_back(body);
				break;
			}
		}

		void record_failure(std::string expression, std::string message, const char* file, int line, bool fatal)
		{
			if (!current)
				throw std::logic_error("a testing assertion was used outside of a running test");

			for (const auto& info : current->infos)
				message += "\n  with: " + info;
			current->infos.clear();
			current->failures.push_back({ std::move(expression), std::move(message), file, line });
			if (fatal)
				throw assertion_failed{};
		}

		void add_info(std::string message)
		{
			if (!current)
				throw std::logic_error("a testing assertion was used outside of a running test");
			current->infos.push_back(std::move(message));
		}
	}

	std::vector<test_info> list()
	{
		std::vector<std::string> errors;
		std::vector<test_info>   infos;
		for (const auto* test : ordered_unique(errors))
			infos.push_back({ full_name(*test), visible_module(test->module), is_hidden(test->module), test->file, test->line });
		return infos;
	}

	summary run(const options& opts, reporter& rep)
	{
		summary    outcome;
		const auto selected = select(opts, outcome.errors);

		std::vector<std::string>                            order;
		std::map<std::string, std::vector<const test_def*>> by_module;
		for (const auto* test : selected) {
			if (!by_module.contains(test->module))
				order.push_back(test->module);
			by_module[test->module].push_back(test);
		}

		rep.on_start(selected.size());
		for (const auto& module : order) {
			const auto& hooks = instance().hooks[module];
			const auto  setup_error = run_hooks(hooks.before_all, "before-all");
			for (const auto* test : by_module[module]) {
				outcome.results.push_back(run_one(*test, hooks, setup_error));
				rep.on_result(outcome.results.back());
			}
			if (const auto teardown_error = run_hooks(hooks.after_all, "after-all"); !teardown_error.empty())
				outcome.errors.push_back(std::format("{}: {}", visible_module(module), teardown_error));
		}
		rep.on_end(outcome);
		return outcome;
	}
}
