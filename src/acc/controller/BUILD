# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 The Officina SDV Authors
load("@rules_cc//cc:defs.bzl", "cc_binary")

cc_binary(
    name = "acc_controller",
    srcs = ["main.cpp"],
    data = [
        "//config:logging_controller.json",
        "//config:mw_com_config.json",
    ],
    visibility = ["//visibility:public"],
    deps = [
        "//src/acc/com:acc_services",
        "//src/acc/core:acc_core",
        "//src/acc/persistence:async_set_speed_store",
        "//src/acc/persistence:kvs_set_speed_store",
        "@score_baselibs//score/mw/log",
        "@score_communication//score/mw/com",
    ],
)
