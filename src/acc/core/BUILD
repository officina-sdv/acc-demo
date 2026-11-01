# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 The Officina SDV Authors
load("@rules_cc//cc:defs.bzl", "cc_library", "cc_test")

cc_library(
    name = "acc_core",
    srcs = [
        "acc_config.cpp",
        "acc_controller.cpp",
    ],
    hdrs = [
        "acc_config.h",
        "acc_controller.h",
        "set_speed_store.h",
    ],
    visibility = ["//visibility:public"],
)

cc_test(
    name = "acc_controller_test",
    size = "small",
    srcs = ["acc_controller_test.cpp"],
    deps = [
        ":acc_core",
        "@googletest//:gtest_main",
    ],
)
