#pragma once
#include <concepts>
#include <type_traits>

namespace mbdsp
{
namespace concepts
{
template <typename T>
concept numeric = std::integral<T> || std::floating_point<T>;

template <typename T, typename R, typename... Args>
concept invocable = std::is_invocable_r_v<R, T, Args...>;

template <typename T, typename V>
concept value_provider = requires(T t) {
    { t.Value() } -> std::convertible_to<V>;
};

}  // namespace concepts
}  // namespace mbdsp
