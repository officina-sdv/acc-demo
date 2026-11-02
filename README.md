<!--
SPDX-License-Identifier: Apache-2.0
SPDX-FileCopyrightText: 2026 The Officina SDV Authors
-->

# acc-demo

An adaptive cruise control (ACC) application built on [Eclipse S-CORE](https://eclipse-score.github.io/) v0.9, in C++ with Bazel.

acc-demo keeps the speed the driver sets and keeps a safe time gap to the vehicle ahead. It talks to the vehicle over the X-COM bus (Zenoh, text payloads). It uses the key names and units that the X-Verse virtual vehicle already uses for its ADAS slot.

## What it does

| Behaviour | Details |
|---|---|
| Set speed | The first engage request takes the current speed, rounded to 1 km/h, as the set speed. `delta_speed` changes it within 30 to 180 km/h. Later engage requests resume the stored set speed. |
| Gap keeping | Constant time gap: desired gap = 5 m + 1.8 s × speed. The controller takes the lower of the speed-loop and gap-loop accelerations. While the gap is shorter than 1.8 s × speed, it always brakes, even below the set speed. |
| Acceleration request | Given in m/s² and limited to [−3, +2]. The unit is part of the key name. |
| Freshness watchdog | The clock, speed, obstacle distance and engaged status are expected every 20 ms. Each one has a 35 ms deadline. If any of them goes stale while engaged, the controller cancels and requests zero acceleration. A vehicle clock that stops advancing also counts as stale. The cancel stays latched until the driver engages again. |
| Reaction budget | At most 50 ms from the last sample of a lost input to the cancel on the bus. Worst case by design: 35 ms deadline + 5 ms control cycle + 5 ms transport margin = 45 ms. The configuration check rejects settings that cannot meet the budget. |
| Silent controller | If the controller stops sending commands for 30 ms, the gateway cancels on its behalf and requests zero acceleration. |
| Set speed persistence | The set speed is stored in the S-CORE key-value store (persistency), so it survives a restart. The write runs on a background thread, so a slow storage write never delays the control cycle. |

## Architecture

```
            X-COM bus (Zenoh, UTF-8 text)
                     │
            ┌────────┴────────┐
            │   acc_gateway   │  parses and time-stamps inputs; publishes commands
            └───┬─────────▲───┘
   mw::com      │ inputs  │ commands       (S-CORE communication, shared memory)
            ┌───▼─────────┴───┐
            │ acc_controller  │  set speed, gap keeping, freshness watchdog
            └────────┬────────┘
                     │ S-CORE persistency (key-value store)
                 set speed
```

| Part | Source | S-CORE modules |
|---|---|---|
| Controller logic (no I/O, no threads) | `src/acc/core` | none |
| Set speed storage | `src/acc/persistence` | persistency (KVS) |
| X-COM keys and payload codec | `src/acc/xcom` | none |
| mw::com service interfaces | `src/acc/com` | communication |
| `acc_gateway` application and its output policy | `src/acc/gateway` | communication, logging (mw::log) |
| `acc_controller` application | `src/acc/controller` | communication, persistency, logging |
| mw::com and logging configuration | `config/` | |

## X-COM interface

Every payload is UTF-8 text: numbers in decimal notation, booleans as `true`/`false` (`1`/`0` are also accepted on input).

| Key | Direction | Type and unit |
|---|---|---|
| `vehicle/status/clock_status` | in | elapsed time, s (periodic) |
| `vehicle/status/velocity_status` | in | vehicle speed, km/h (periodic) |
| `adas/radar_sensor/near_obstacle_distance` | in | distance to the nearest obstacle ahead, m; −1 = none (periodic) |
| `vcu/control/cc_engage_sts` | in | cruise control engaged by the vehicle control unit, bool (periodic) |
| `vehicle/control/cc_engage_req` | in | driver engage request, bool; a rising edge engages |
| `vehicle/control/delta_speed` | in | set speed change, km/h; 0 is ignored |
| `adas/cruise_control/target_speed` | out | set speed, km/h, every 20 ms |
| `adas/cruise_control/acceleration_request_mps2` | out | acceleration request, m/s², [−3, +2], every 20 ms |
| `adas/cruise_control/thruttle_req` | out | the same value under the spelling that existing vehicle units read; turn it off with `--no-compat-key` |
| `adas/cruise_control/cancel_req` | out | `true` as soon as a cancel latches, then every 20 ms while latched; `false` once when it clears |

Freshness is measured from the moment the gateway receives each sample from the bus.

The periodic inputs must arrive at 50 Hz or faster. A slower publisher, for example a simulator stepping at 20 Hz, makes acc-demo cancel at once, because the deadlines are what keep the reaction within the 50 ms budget.

## Eclipse S-CORE versions

From the S-CORE v0.9 release (reference integration v0.9.0), resolved by Bazel and recorded in `MODULE.bazel.lock`:

| Module | Version |
|---|---|
| Bazel | 8.6.0 (`.bazelversion`) |
| `score_baselibs` | 0.2.12 |
| `score_communication` | 0.4.0 |
| `score_persistency` | 0.3.5 |
| `score_logging` | 0.2.4 |
| `score_bazel_cpp_toolchains` | 0.5.4 (GCC 12.2.0, Linux x86_64) |
| `score_bazel_platforms` | 1.1.0 (required by `score_logging` 0.2.4) |
| `zenoh-cpp`, `zenoh-pico` | 1.10.1 (Bazel Central Registry) |
| `googletest` | 1.17.0.bcr.2 |

## Build

Prerequisites:

- Linux x86_64.
- [Bazelisk](https://github.com/bazelbuild/bazelisk). It reads `.bazelversion` and downloads Bazel 8.6.0.
- Network access to the S-CORE and Bazel Central registries and to GitHub for the first build. The S-CORE GCC toolchain is downloaded too, so no system compiler is needed.
- About 4 GB of disk for the Bazel cache.

```bash
bazelisk build //src/...
```

## Test

```bash
bazelisk test //src/...
```

| Test target | Covers |
|---|---|
| `//src/acc/core:acc_controller_test` | Freshness watchdog on every periodic input, reaction budget, acceleration unit and range, gap keeping, set speed handling |
| `//src/acc/persistence:kvs_set_speed_store_test` | Set speed survives a restart, on the real S-CORE key-value store |
| `//src/acc/persistence:async_set_speed_store_test` | Storage writes never block the control cycle |
| `//src/acc/gateway:output_policy_test` | Output timing, immediate cancel, cancel on behalf of a silent controller |
| `//src/acc/xcom:payload_test` | Text payload parsing and formatting, unit in the key name |

## Run

acc-demo is a Zenoh client. It needs a Zenoh router, by default on `tcp/127.0.0.1:7447`. The `officina-validation` harness provides one, together with a vehicle model.

```bash
bazelisk build //src/...
scripts/run_acc.sh                                    # gateway + controller, state in ./run
ACC_CONNECT=tcp/192.0.2.10:7447 scripts/run_acc.sh    # another router
```

The two binaries can also be started on their own:

```bash
bazel-bin/src/acc/gateway/acc_gateway --connect tcp/127.0.0.1:7447 \
    --service_instance_manifest config/mw_com_config.json
bazel-bin/src/acc/controller/acc_controller --kvs-dir run/kvs \
    --service_instance_manifest config/mw_com_config.json
```

Logging goes to the console. Set `MW_LOG_CONFIG_FILE` to `config/logging_gateway.json` or `config/logging_controller.json` to set the application IDs and log levels.

## Validation

[officina-validation](https://github.com/officina-sdv/officina-validation) drives acc-demo end to end: a headless vehicle model on the same X-COM bus, five scenarios (nominal cruise, lead vehicle approach, speed signal loss, silent controller, reaction timing) and a verdict with evidence for each. As Officina SDV gains its pieces, the same build, tests and scenarios run through it: first as workflows on an Officina SDV lab, then as pull-request checks with the scenarios as required checks.

## Not yet included

- Start-up and restart of the processes by the S-CORE lifecycle launch manager. `scripts/run_acc.sh` starts both processes and stops both when one of them exits.
- Requirements in docs-as-code linked to the tests.
- The S-CORE time module. The controller uses the steady clock.
- QNX targets, Rust, SOME/IP.

## License

Apache License 2.0. See [LICENSE](LICENSE).
