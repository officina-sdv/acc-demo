// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 The Officina SDV Authors
#include "src/acc/xcom/payload.h"

#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace acc::xcom
{
namespace
{

std::string_view Trim(std::string_view text)
{
    while (!text.empty() && std::isspace(static_cast<unsigned char>(text.front())) != 0)
    {
        text.remove_prefix(1);
    }
    while (!text.empty() && std::isspace(static_cast<unsigned char>(text.back())) != 0)
    {
        text.remove_suffix(1);
    }
    return text;
}

}  // namespace

std::optional<double> ParseNumber(std::string_view text)
{
    const std::string trimmed{Trim(text)};
    if (trimmed.empty())
    {
        return std::nullopt;
    }
    char* end = nullptr;
    const double value = std::strtod(trimmed.c_str(), &end);
    if (end != trimmed.c_str() + trimmed.size() || !std::isfinite(value))
    {
        return std::nullopt;
    }
    return value;
}

std::optional<bool> ParseBool(std::string_view text)
{
    std::string lower{Trim(text)};
    for (char& c : lower)
    {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    if (lower == "true" || lower == "1")
    {
        return true;
    }
    if (lower == "false" || lower == "0")
    {
        return false;
    }
    return std::nullopt;
}

std::string FormatNumber(double value)
{
    char buffer[32];
    const int written = std::snprintf(buffer, sizeof(buffer), "%.3f", value);
    return written > 0 ? std::string{buffer, static_cast<std::size_t>(written)} : std::string{"0.000"};
}

std::string FormatBool(bool value)
{
    return value ? "true" : "false";
}

}  // namespace acc::xcom
