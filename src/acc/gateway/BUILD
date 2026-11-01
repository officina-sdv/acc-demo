# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 The Officina SDV Authors
load("@rules_cc//cc:defs.bzl", "cc_binary", "cc_library", "cc_test")

cc_library(
    name = "output_policy",
    srcs = ["output_policy.cpp"],
    hdrs = ["output_policy.h"],
    deps = ["//src/acc/xcom"],
)

cc_test(
    name = "output_policy_test",
    size = "small",
    srcs = ["output_policy_test.cpp"],
    deps = [
        ":output_policy",
        "//src/acc/xcom",
        "@googletest//:gtest_main",
    ],
)

cc_binary(
    name = "acc_gateway",
    srcs = ["main.cpp"],
    data = [
        "//config:logging_gateway.json",
        "//config:mw_com_config.json",
    ],
    visibility = ["//visibility:public"],
    deps = [
        ":output_policy",
        "//src/acc/com:acc_services",
        "//src/acc/xcom",
        "@score_baselibs//score/mw/log",
        "@score_communication//score/mw/com",
        "@zenoh-cpp",
    ],
)
