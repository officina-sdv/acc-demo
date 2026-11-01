#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 The Officina SDV Authors
#
# Starts the ACC (gateway and controller) from a Bazel build output.
# Stops both when either exits or when this script receives SIGINT/SIGTERM.
#
# Environment:
#   ACC_BIN_DIR   directory with bazel-bin contents (default: <repo>/bazel-bin)
#   ACC_RUN_DIR   working directory for state such as the set speed (default: <repo>/run)
#   ACC_CONNECT   Zenoh endpoint of the X-COM router (default: tcp/127.0.0.1:7447)
set -euo pipefail

repo="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
bin_dir="${ACC_BIN_DIR:-${repo}/bazel-bin}"
run_dir="${ACC_RUN_DIR:-${repo}/run}"
connect="${ACC_CONNECT:-tcp/127.0.0.1:7447}"
config_dir="${repo}/config"

mkdir -p "${run_dir}/kvs"
cd "${run_dir}"

MW_LOG_CONFIG_FILE="${config_dir}/logging_gateway.json" \
  "${bin_dir}/src/acc/gateway/acc_gateway" \
  --connect "${connect}" \
  --service_instance_manifest "${config_dir}/mw_com_config.json" "$@" &
gateway=$!

MW_LOG_CONFIG_FILE="${config_dir}/logging_controller.json" \
  "${bin_dir}/src/acc/controller/acc_controller" \
  --kvs-dir "${run_dir}/kvs" \
  --service_instance_manifest "${config_dir}/mw_com_config.json" &
controller=$!

stop() {
  kill -TERM "${gateway}" "${controller}" 2>/dev/null || true
  wait "${gateway}" "${controller}" 2>/dev/null || true
}
trap stop INT TERM EXIT

wait -n "${gateway}" "${controller}"
