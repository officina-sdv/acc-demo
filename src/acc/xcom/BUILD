# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 The Officina SDV Authors
load("@rules_cc//cc:defs.bzl", "cc_library", "cc_test")

cc_library(
    name = "xcom",
    srcs = ["payload.cpp"],
    hdrs = [
        "payload.h",
        "xcom_keys.h",
    ],
    visibility = ["//visibility:public"],
)

cc_test(
    name = "payload_test",
    size = "small",
    srcs = ["payload_test.cpp"],
    deps = [
        ":xcom",
        "@googletest//:gtest_main",
    ],
)
