// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 The Officina SDV Authors
#include "src/acc/xcom/payload.h"

#include "src/acc/xcom/xcom_keys.h"

#include <gtest/gtest.h>

#include <limits>
#include <string>

namespace acc::xcom
{
namespace
{

TEST(PayloadTest, ParsesNumbers)
{
    EXPECT_DOUBLE_EQ(ParseNumber("80").value(), 80.0);
    EXPECT_DOUBLE_EQ(ParseNumber(" -1.5 ").value(), -1.5);
    EXPECT_DOUBLE_EQ(ParseNumber("1e2").value(), 100.0);
}

TEST(PayloadTest, RejectsInvalidNumbers)
{
    EXPECT_FALSE(ParseNumber("").has_value());
    EXPECT_FALSE(ParseNumber("abc").has_value());
    EXPECT_FALSE(ParseNumber("12abc").has_value());
    EXPECT_FALSE(ParseNumber("nan").has_value());
    EXPECT_FALSE(ParseNumber("inf").has_value());
}

TEST(PayloadTest, ParsesBooleans)
{
    EXPECT_TRUE(ParseBool("true").value());
    EXPECT_TRUE(ParseBool("True").value());
    EXPECT_TRUE(ParseBool("1").value());
    EXPECT_FALSE(ParseBool("false").value());
    EXPECT_FALSE(ParseBool("0").value());
    EXPECT_FALSE(ParseBool("maybe").has_value());
}

TEST(PayloadTest, FormatsValues)
{
    EXPECT_EQ(FormatNumber(-1.25), "-1.250");
    EXPECT_EQ(FormatNumber(2.0), "2.000");
    EXPECT_EQ(FormatBool(true), "true");
    EXPECT_EQ(FormatBool(false), "false");
}

TEST(XcomKeysTest, AccelerationRequestNamesItsUnit)
{
    const std::string key{kAccelerationRequest};
    EXPECT_NE(key.find("mps2"), std::string::npos);
}

}  // namespace
}  // namespace acc::xcom
