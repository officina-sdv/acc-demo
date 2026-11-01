# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 The Officina SDV Authors
load("@rules_cc//cc:defs.bzl", "cc_library", "cc_test")

cc_library(
    name = "kvs_set_speed_store",
    srcs = ["kvs_set_speed_store.cpp"],
    hdrs = ["kvs_set_speed_store.h"],
    visibility = ["//visibility:public"],
    deps = [
        "//src/acc/core:acc_core",
        "@score_persistency//score/kvs:kvs_cpp",
    ],
)

cc_test(
    name = "kvs_set_speed_store_test",
    size = "small",
    srcs = ["kvs_set_speed_store_test.cpp"],
    deps = [
        ":kvs_set_speed_store",
        "//src/acc/core:acc_core",
        "@googletest//:gtest_main",
    ],
)

cc_library(
    name = "async_set_speed_store",
    srcs = ["async_set_speed_store.cpp"],
    hdrs = ["async_set_speed_store.h"],
    visibility = ["//visibility:public"],
    deps = ["//src/acc/core:acc_core"],
)

cc_test(
    name = "async_set_speed_store_test",
    size = "small",
    srcs = ["async_set_speed_store_test.cpp"],
    deps = [
        ":async_set_speed_store",
        "@googletest//:gtest_main",
    ],
)
