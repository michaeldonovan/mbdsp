#pragma once
#include <type_traits>
#include <utility>
#include "../Concepts.hpp"

namespace mbdsp
{

template <typename T>
auto MakeInvocable(auto&& input)
    requires concepts::invocable<decltype(input), T>
{
    return std::forward<decltype(input)>(input);
}

template <typename T>
auto MakeInvocable(auto* input)
    requires concepts::value_provider<std::remove_pointer_t<decltype(input)>, T>
{
    return [input] {
        return input->Value();
    };
}

}  // namespace mbdsp