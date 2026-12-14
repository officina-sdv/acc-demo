<!--
SPDX-License-Identifier: Apache-2.0
SPDX-FileCopyrightText: 2026 The Officina SDV Authors
-->

# Start script for the two applications

`scripts/`

`run_acc.sh` starts `acc_gateway` and `acc_controller` from a Bazel build output, with the configuration in [`../config`](../config/README.md). It stops both when either exits, or when it receives `SIGINT` or `SIGTERM`.

The script needs a Zenoh router for the X-COM bus. The [officina-validation](https://github.com/officina-sdv/officina-validation) harness provides one, together with a vehicle model.

## Use

From the repository root:

```bash
bazelisk build //src/...
scripts/run_acc.sh                                    # gateway + controller, state in ./run
ACC_CONNECT=tcp/192.0.2.10:7447 scripts/run_acc.sh    # another router
```

| Variable | Meaning | Default |
|---|---|---|
| `ACC_BIN_DIR` | Directory with the `bazel-bin` contents | `<repository>/bazel-bin` |
| `ACC_RUN_DIR` | Working directory for state such as the stored set speed | `<repository>/run` |
| `ACC_CONNECT` | Zenoh endpoint of the X-COM router | `tcp/127.0.0.1:7447` |

Arguments given to the script go to `acc_gateway`, for example `scripts/run_acc.sh --no-compat-key`.
