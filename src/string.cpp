// Copyright (c) 2020 midnightBITS
// This code is licensed under MIT license (see LICENSE for details)

#include <diags/string.hpp>
#include <array>
#include <cstddef>
#include <diags/translator.hpp>
#include <format>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace diags::noenum::string {
	namespace {
		// std::format_args cannot be built from a runtime-sized array, so
		// dispatch on the argument count to a std::vformat call with that
		// many arguments.
		constexpr std::size_t max_format_args = 32;

		using vformat_fn = std::string (*)(std::string_view,
		                                   std::string const*);

		template <std::size_t N>
		std::string vformat_n(std::string_view subject,
		                      std::string const* args) {
			return [&]<std::size_t... I>(std::index_sequence<I...>) {
				return std::vformat(subject, std::make_format_args(args[I]...));
			}(std::make_index_sequence<N>{});
		}

		template <std::size_t... N>
		constexpr std::array<vformat_fn, sizeof...(N)> vformat_table(
		    std::index_sequence<N...>) {
			return {&vformat_n<N>...};
		}

		constexpr auto vformat_dispatch =
		    vformat_table(std::make_index_sequence<max_format_args + 1>{});
	}  // namespace

	std::string singular::dbg() const {
		return "singular{" + std::to_string(id) + "}";
	}

	std::string plural::dbg() const {
		return "plural{" + std::to_string(id) + ", " + std::to_string(count) +
		       "}";
	}

	template <>
	std::string formatable_base<argument>::dbg() const {
		std::string result =
		    "formatable{subject:" +
		    std::visit(
		        [](auto const& arg) {
			        if constexpr (std::is_same_v<decltype(arg),
			                                     std::string const&>) {
				        return "\"" + arg + "\"s";
			        } else {
				        return arg.dbg();
			        }
		        },
		        subject_);
		if (!arguments_.empty()) {
			result += ", args:";
			char comma = '{';
			for (auto const& arg : arguments_) {
				result.push_back(comma);
				result.push_back(' ');
				comma = ',';
				result += arg.dbg();
			}
			result += " }";
		}
		return result + "}";
	}

	template <>
	std::string formatable_base<argument>::format(
	    diags::translator const& tr) const {
		auto subject = std::visit(
		    [&](auto const& arg) -> std::string_view {
			    if constexpr (std::is_same_v<decltype(arg), std::string const&>)
				    return arg;
			    else
				    return arg.translated(tr);
		    },
		    subject_);

		if (subject.empty()) return {};

		std::vector<std::string> storage;
		storage.reserve(arguments_.size());
		for (auto const& arg : arguments_)
			storage.push_back(arg.format(tr));

		if (storage.size() >= vformat_dispatch.size())
			throw std::format_error("diags: too many format arguments");

		return vformat_dispatch[storage.size()](subject, storage.data());
	}

	std::string argument::dbg() const {
		base_class const& slice_ref = *this;
		return std::visit(
		    [](auto const& arg) -> std::string {
			    if constexpr (std::is_same_v<decltype(arg),
			                                 std::string const&>) {
				    return "\"" + arg + "\"s";
			    } else {
				    return arg.dbg();
			    }
		    },
		    slice_ref);
	}

	std::string argument::format(diags::translator const& tr) const {
		base_class const& slice_ref = *this;
		return std::visit(
		    [&](auto const& arg) -> std::string {
			    if constexpr (std::is_same_v<decltype(arg),
			                                 std::string const&>) {
				    return arg;
			    } else if constexpr (std::is_same_v<decltype(arg),
			                                        singular const&> ||
			                         std::is_same_v<decltype(arg),
			                                        plural const&>) {
				    auto result = arg.translated(tr);
				    return {result.data(), result.size()};
			    } else if constexpr (std::is_same_v<decltype(arg),
			                                        formatable_type const&>) {
				    return arg.format(tr);
			    }
		    },
		    slice_ref);
	}
}  // namespace diags::noenum::string

namespace diags::string {}  // namespace diags::string
