<!--
SPDX-License-Identifier: Apache-2.0
SPDX-FileCopyrightText: 2026 The Officina SDV Authors
-->

# Run-time configuration of the two applications

`config/`

This folder holds the files that `acc_gateway` and `acc_controller` read when they start. The applications themselves are in [`../src`](../src/README.md).

| File | Read by | Content |
|---|---|---|
| `mw_com_config.json` | both applications | S-CORE `mw::com` service instance manifest: the service types `/acc/AccInput` and `/acc/AccCommand`, their events, and the instances `acc/input` and `acc/command` on the shared-memory binding |
| `logging_gateway.json` | `acc_gateway` | `mw::log` settings of the gateway: application ID `ACCG`, console output, log level info |
| `logging_controller.json` | `acc_controller` | `mw::log` settings of the controller (application ID `ACCC`) |
| `BUILD` | Bazel | Exports the three files to other packages |

The event names in `mw_com_config.json` must match the service interfaces in [`../src/acc/com/acc_services.h`](../src/acc/com/acc_services.h).

## How the files are used

[`../scripts/run_acc.sh`](../scripts/README.md) passes them to both processes. By hand, from the repository root:

```bash
MW_LOG_CONFIG_FILE=config/logging_gateway.json \
    bazel-bin/src/acc/gateway/acc_gateway --connect tcp/127.0.0.1:7447 \
    --service_instance_manifest config/mw_com_config.json
MW_LOG_CONFIG_FILE=config/logging_controller.json \
    bazel-bin/src/acc/controller/acc_controller --kvs-dir run/kvs \
    --service_instance_manifest config/mw_com_config.json
```

Without `MW_LOG_CONFIG_FILE` the applications still log to the console.
