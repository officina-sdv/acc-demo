<!--
SPDX-License-Identifier: Apache-2.0
SPDX-FileCopyrightText: 2026 The Officina SDV Authors
-->

# Source code of the adaptive cruise control

`src/`

All code is under `src/acc`, one Bazel package per part. The control logic is kept apart from the bus and from the middleware, so it can be tested on its own.

| Package | Holds | Test target |
|---|---|---|
| `acc/core` | Controller logic without I/O or threads: set speed, gap keeping, freshness watchdog, configuration check of the reaction budget | `//src/acc/core:acc_controller_test` |
| `acc/persistence` | Set speed storage on the S-CORE key-value store, with a background writer so that storage never delays the control cycle | `//src/acc/persistence:kvs_set_speed_store_test`, `//src/acc/persistence:async_set_speed_store_test` |
| `acc/xcom` | X-COM (Zenoh) key names and the text payload codec | `//src/acc/xcom:payload_test` |
| `acc/com` | S-CORE `mw::com` service interfaces between the two applications | |
| `acc/gateway` | `acc_gateway`: bridges the X-COM bus and `mw::com`, time-stamps inputs, and decides what goes on the bus and when (output policy) | `//src/acc/gateway:output_policy_test` |
| `acc/controller` | `acc_controller`: runs the control cycle and stores the set speed | |

The applications read their run-time configuration from [`../config`](../config/README.md). [`../scripts/run_acc.sh`](../scripts/README.md) starts both.

## Build and test

From the repository root:

```bash
bazelisk build //src/...
bazelisk test //src/...
bazelisk test //src/acc/core:acc_controller_test    # one target
```

The binaries are `bazel-bin/src/acc/gateway/acc_gateway` and `bazel-bin/src/acc/controller/acc_controller`.
