// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 The Officina SDV Authors
#ifndef ACC_XCOM_PAYLOAD_H
#define ACC_XCOM_PAYLOAD_H

#include <optional>
#include <string>
#include <string_view>

/// Text payload encoding of the X-COM bus.
namespace acc::xcom
{

/// Parses a finite decimal number. Surrounding whitespace is allowed.
std::optional<double> ParseNumber(std::string_view text);

/// Parses a boolean: true/false (any case) or 1/0.
std::optional<bool> ParseBool(std::string_view text);

/// Formats a number with three decimals, e.g. "-1.250".
std::string FormatNumber(double value);

/// Formats a boolean as "true" or "false".
std::string FormatBool(bool value);

}  // namespace acc::xcom

#endif  // ACC_XCOM_PAYLOAD_H
