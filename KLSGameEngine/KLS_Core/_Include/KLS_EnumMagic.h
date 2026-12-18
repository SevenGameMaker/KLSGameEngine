// parse this file only once
#pragma once

// include the needed header files
#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/_KLS_Enums.h>
#include <magic_enum/magic_enum.hpp>

// Provide constexpr inline template helpers that mirror the original
// macro names but support the template-style usage found in the codebase
// (e.g. KLS_ENUM_TO_STRING<MyEnum>(value)). These live in the global
// namespace so existing call sites do not need to be changed.

template<typename Enum>
inline std::string_view KLS_ENUM_NAME(Enum value)
{
    static_assert(std::is_enum_v<Enum>, "KLS_ENUM_NAME requires an enum type");
    return magic_enum::enum_name<Enum>(value);
}

template<typename Enum>
inline std::string KLS_ENUM_TO_STRING(Enum value)
{
    static_assert(std::is_enum_v<Enum>, "KLS_ENUM_TO_STRING requires an enum type");
    return std::string(magic_enum::enum_name<Enum>(value));
}

template<typename Enum>
inline std::optional<Enum> KLS_ENUM_FROM_STRING(std::string_view name)
{
    static_assert(std::is_enum_v<Enum>, "KLS_ENUM_FROM_STRING requires an enum type");
    return magic_enum::enum_cast<Enum>(name);
}

template<typename Enum>
inline Enum KLS_ENUM_FROM_STRING_OR(std::string_view name, Enum def)
{
    static_assert(std::is_enum_v<Enum>, "KLS_ENUM_FROM_STRING_OR requires an enum type");
    return magic_enum::enum_cast<Enum>(name).value_or(def);
}

template<typename Enum>
inline constexpr std::size_t KLS_ENUM_COUNT()
{
    static_assert(std::is_enum_v<Enum>, "KLS_ENUM_COUNT requires an enum type");
    return magic_enum::enum_count<Enum>();
}

template<typename Enum>
inline constexpr auto KLS_ENUM_VALUES()
{
    static_assert(std::is_enum_v<Enum>, "KLS_ENUM_VALUES requires an enum type");
    return magic_enum::enum_values<Enum>();
}

template<typename Enum>
inline constexpr auto KLS_ENUM_NAMES()
{
    static_assert(std::is_enum_v<Enum>, "KLS_ENUM_NAMES requires an enum type");
    return magic_enum::enum_names<Enum>();
}

template<typename Enum>
inline constexpr auto KLS_ENUM_ENTRIES()
{
    static_assert(std::is_enum_v<Enum>, "KLS_ENUM_ENTRIES requires an enum type");
    return magic_enum::enum_entries<Enum>();
}

template<typename Enum>
inline bool KLS_ENUM_CONTAINS(std::string_view name)
{
    static_assert(std::is_enum_v<Enum>, "KLS_ENUM_CONTAINS requires an enum type");
    return static_cast<bool>(magic_enum::enum_cast<Enum>(name));
}

