# Debug Logger Example

This example demonstrates the bare-metal Platform Debug Logger and how logs are routed through different backends: SEGGER SystemView, I/O Stream Compact, or I/O Stream Formatted. By default, log output is sent through I/O Stream Formatted over VCOM.

## Table of Contents

- [Purpose / Scope](#purpose--scope)
- [SL Log Service Feature Overview](#sl-log-service-feature-overview)
- [Prerequisites / Setup Requirements](#prerequisites--setup-requirements)
- [Application Build Environment](#application-build-environment)
- [Steps to Run Demo](#steps-to-run-demo)
- [Logger Levels](#logger-levels)
- [Note on Log Flushing (`sl_log_flush`)](#note-on-log-flushing-sl_log_flush)
- [UC Config](#uc-config)
- [Backends](#backends)
- [Public APIs Not Demonstrated](#public-apis-not-demonstrated)
- [Limitations](#limitations)
- [Troubleshooting](#troubleshooting)
- [Resources](#resources)
- [Report Bugs & Get Support](#report-bugs--get-support)

## Purpose / Scope

- Uses `SL_PRINT_STRING_DEBUG` / `INFO` / `WARN` / `ERROR` from `sl_log_helper.h`
- Default backend: `log_backend_iostream_formatted` (human-readable text on VCOM)
- The application demonstrates leveled string logging with formatted I/O Stream, compact I/O Stream, and SystemView backends; backend-specific behavior is selected from the component catalog.
- Optional timestamp prefix on each line (`SL_LOG_FORMATTED_IOSTREAM_PREFIX_TIMESTAMP`)
- BTN0 cycles the runtime filter via `sl_log_set_loglevel()`
- Logger init is automatic via the `log` component (`sl_log_init_stage2` on `service_init`) — the application does not call init APIs

## SL Log Service Feature Overview

The sample exercises a subset of `sl_log`. Features marked **Yes** are demonstrated here; the others remain available from the same service without sample changes.

| Feature | Description | Demonstrated |
| --- | --- | :---: |
| Printf-style logging | `SL_PRINT_STRING_DEBUG/INFO/WARN/ERROR(fmt, ...)` | Yes |
| Event-style logging | `SL_PRINT_EVENT_*` (numeric event id; no format string) | No — no-ops under formatted backend |
| Runtime log levels demonstrated | DEBUG, INFO, WARN, ERROR | Yes — BTN0 cycles through these four levels |
| Compile-time level filter | `SL_LOG_CONFIG_LEVEL_COMPILE_TIME` (UC) | Yes (project default DEBUG) |
| Runtime level filter | `sl_log_set_loglevel()` / `sl_log_get_loglevel()` | Yes (BTN0; get used in troubleshooting) |
| Configurable max args | UC `CONFIG_MAX_ARGS` / `SL_LOG_CONFIG_ARG` (default **3**) | Yes — sample calls use at most 3 value args |
| Ring-buffered delivery | Compact host mode queues events for `sl_log_flush()`; formatted and compact console modes write directly | Compact host mode only |
| Overflow reporting | Synthetic overflow event when records drop | Indirectly |
| Multi-backend support | Formatted / compact iostream, SystemView | Formatted default; others via Studio Replace |
| Multi-core timestamp sync | `sl_log_sync_timestamp()` | No — single-core Gecko sample |
| Power-management hooks | `sl_log_pre_sleep_process()` / `sl_log_post_sleep_process()` | No |
| Host compact decoder | ELF `.log_fmt` + encoded stream decoder | No — formatted path needs no decoder |

## Prerequisites / Setup Requirements

**Hardware**
- Silicon Labs kit with UART/VCOM and at least one simple button (BTN0).

**Software**
- Simplicity Studio 5 (or later).
- A serial terminal connected to the kit VCOM port.

## Application Build Environment

### File Layout

| File | Purpose |
| --- | --- |
| `app.c` / `app.h` | Standard entry. `app_init()` / `app_process_action()` call the example. |
| `debug_logger_example.c/.h` | Periodic leveled prints, BTN0 runtime level cycling, `sl_log_flush()` in the process loop. |
| `debug_logger_example.slcp` | Project descriptor (components, UC defaults). |

### Application Configuration Parameters

| Parameter | Where | Default in this project | Notes |
| --- | --- | --- | --- |
| Initial runtime log level | `debug_logger_example.c` (`log_level`) | Seeded from compile-time UC level | Cycles on each BTN0 press: DEBUG → INFO → WARN → ERROR → DEBUG |
| Compile-time level filter | UC: *Logger → LOG_LEVEL* | `DEBUG` | Calls below this level are removed by the preprocessor |
| Maximum arguments per call | UC: *Logger → CONFIG_MAX_ARGS* | **3** (SDK default; not overridden) | Sample calls use ≤3 value arguments |
| Ring-buffer depth | UC: *Logger → No of Logs* | `128` | Older entries overwrite if not flushed |
| Timestamp prefix | UC formatted iostream | Enabled | `SL_LOG_FORMATTED_IOSTREAM_PREFIX_TIMESTAMP` |
| Button instance | `BUTTON_INSTANCE_0` | `sl_button_btn0` | Override before include if needed |

## Steps to Run Demo

1. Open this example in Simplicity Studio and build it.
2. Connect the kit over USB, flash, and run the application.
3. Open the Studio Console or a serial terminal on the kit VCOM port.
4. Observe leveled log lines about once per second.
5. Press **BTN0** to cycle the runtime level: DEBUG → INFO → WARN → ERROR → DEBUG.
   Lower-severity lines are filtered out as the level increases.

## Logger Levels

| Level | Numeric | Macro | Typical use |
| --- | :---: | --- | --- |
| DEBUG | 1 | `SL_PRINT_STRING_DEBUG` | Verbose developer trace |
| INFO | 2 | `SL_PRINT_STRING_INFO` | Normal progress |
| WARN | 3 | `SL_PRINT_STRING_WARN` | Recoverable anomalies |
| ERROR | 4 | `SL_PRINT_STRING_ERROR` | Failures requiring attention |

This sample cycles through these four runtime levels. `NONE` is a compile-time logging setting, not a runtime level selectable with BTN0; see [UC Config](#uc-config).

A higher numeric value means a more critical event. Setting the runtime/compile-time filter to `N` allows level `N` and above through.

> **Important:** If `SL_LOG_CONFIG_LEVEL_COMPILE_TIME` is `NONE`, logging macros are stripped at build time. BTN0 may still change the runtime variable, but no output appears until you rebuild with a non-`NONE` level. See [Disabled Logging Macros](https://docs.silabs.com/gecko-platform/latest/platform-service/sl-log-disabled-macros) in the Platform API documentation.

For the full `sl_log` service (levels, backends, APIs, and NONE behavior), see the Platform DSC pages listed under [Resources](#resources).

## Note on Log Flushing (`sl_log_flush`)

`sl_log_flush()` is needed to drain the ring buffer in compact I/O Stream **host mode**. This sample calls it from `debug_logger_example_process_action()` only when the proprietary logger backend is present, neither formatted output nor SystemView is selected, and `SL_LOG_CONFIG_MODE` is `SL_LOG_CONFIG_MODE_HOST`. Formatted output and compact I/O Stream console mode write directly and do not require this call.

The process action runs in the bare-metal main loop, a low-priority context suitable for starting compact host transfers. If adapting the sample to an RTOS application, call `sl_log_flush()` from a dedicated low-priority task and before sleeping when pending compact host records must be sent.

> When Power Manager (or similar) already owns the RTOS idle hook, call `sl_log_flush()` from a low-priority task instead of the idle hook.

## UC Config

In Simplicity Studio, open **Software Components** and select the logger / logger-backend component to edit Universal Configurator (UC) parameters backed by `config/sl_log_common_config.h` (and formatted-iostream config as applicable).

1. **LOG_LEVEL** (`SL_LOG_CONFIG_LEVEL_COMPILE_TIME`)
   - `NONE` — all `SL_PRINT_STRING_*` macros compile out
   - `DEBUG` / `INFO` / `WARN` / `ERROR` — macros remain; value seeds the initial runtime filter
2. **CONFIG_MAX_ARGS** (`SL_LOG_CONFIG_ARG`) — max arguments per print (UC range typically 3–10). **Default is 3.** This sample does not override it; all demo calls use at most three value arguments. Raising it enlarges each ring-buffer event (about 4 bytes per extra `uint32_t` slot × number of events).
3. **No of Logs** (`SL_LOG_NUMBER_OF_EVENTS`) — ring depth (1–255, default 128).
4. **Enable Debug Assertions** — toggles `SL_LOG_DEBUG_ASSERT_ENABLE` (off by default).

Formatted I/O Stream settings include the optional **prefix timestamp** and **append core ID** options. Proprietary Buffer, Console, and Host mode settings apply to the compact logger backend; they are not formatted-output options.

## Backends

### Choosing a Backend

`sl_log` routes events to **exactly one** installed backend. This project defaults to formatted I/O Stream over VCOM:

- `log`
- `log_backend_iostream`
- `log_backend_iostream_formatted`
- `log_platform_specific`
- `iostream_recommended_console` (VCOM)

| Backend component | Component id | On-the-wire format | Best for |
| --- | --- | --- | --- |
| IO Stream **formatted** | `log_backend_iostream_formatted` | Human-readable text | Terminal / VCOM reading — no host decoder |
| IO Stream **compact** | `log_backend_iostream_compact` | Encoded `sl_log_event_t` | Throughput / encoded streams; needs a host decoder |
| SEGGER SystemView | `log_backend_systemview` | SystemView trace events | Correlate logs with RTOS / interrupt timelines |

> **Single-backend rule:** Install only one backend at a time. With the formatted backend, `SL_PRINT_EVENT_*` macros are no-ops — use compact for event-style logging.

Application sources use `sl_component_catalog.h` to select backend behavior. The catalog exposes `SL_CATALOG_LOG_FORMATTED_OUTPUT_PRESENT`, `SL_CATALOG_LOG_BACKEND_SYSTEMVIEW_PRESENT`, and `SL_CATALOG_LOG_BACKEND_PROPRIETARY_PRESENT`; the proprietary backend configuration (`SL_LOG_CONFIG_MODE`) distinguishes compact host from compact console mode. Select exactly one backend and build the project again after using Studio Replace.

The formatted branch demonstrates mixed integer and runtime string arguments because formatting happens on the target. The compact branch uses numeric arguments only: compact records carry the format-string reference and numeric values, while the host decoder uses the application ELF `.log_fmt` section to resolve the message. A runtime string passed with `%s` would be represented by its target address, not its contents.

### Switching or Replacing the Logger Backend

1. Open **Software Components** for the project.
2. Add the desired backend (`log_backend_iostream_compact` or `log_backend_systemview`).
3. If Studio reports a conflict with the installed backend, choose **Replace**.
4. Generate and build, then follow the corresponding output flow:
   - **Formatted I/O Stream:** open a serial terminal on VCOM to read text.
   - **Compact I/O Stream, host mode:** capture the encoded VCOM stream and decode it with the matching Platform log decoder and build output. This mode uses `sl_log_flush()` to start transfers.
   - **Compact I/O Stream, console mode:** use the configured console transport; no host-mode flush is needed.
   - **SystemView:** connect with the SystemView host application and configured trace transport.

### Formatted I/O Stream Notes

With `log_backend_iostream_formatted`, each line is the expanded message text. Include `\r\n` in the format string when you want a line break. Optional timestamp / core-id prefixes are controlled in the formatted-iostream UC config (`SL_LOG_FORMATTED_IOSTREAM_PREFIX_TIMESTAMP`, and related options when available). Compact output is encoded and is not readable as plain text in a serial terminal; use the Platform compact-log decoding flow instead.

Backend selection, init, and write behavior are documented in the Platform DSC [Silicon Labs Debug Logger (`sl_log`)](https://docs.silabs.com/gecko-platform/latest/platform-service/sl-log) and [Platform-Specific API](https://docs.silabs.com/gecko-platform/latest/platform-service/sl-log-api-platform) pages.

## Public APIs Not Demonstrated

These public `sl_log` / helper surfaces are intentionally unused in this sample:

| API / macro | Reason omitted |
| --- | --- |
| `SL_PRINT_EVENT_*` | Event IDs; no-ops under the formatted backend shipped here |
| `SL_PRINT_FMT_*` | Prefer `SL_PRINT_STRING_*`; FMT is the formatted implementation path |
| `sl_log_init_stage1` / `sl_log_init_stage2` | Invoked automatically by `service_init` |
| `sl_log_send_no_args` / `sl_log_send_arg1`…`arg10` | Low-level ring send; apps use `SL_PRINT_*` |
| `sl_log_sync_timestamp` / timestamp getters | Multi-core / host-decoder paths |
| `sl_log_pre_sleep_process` / `sl_log_post_sleep_process` | Power-manager integration |
| `sl_log_backend_*` / `sl_log_platform_core_*` | Backend and platform internals |
| `sl_log_set_configurations` / `sl_log_get_configurations` | Per-core configuration |
| `sl_log_get_config` / ring-buffer helpers | Advanced introspection |
| `SLI_LOG_COMPONENT_PRINT*` | Per-component tagged tracing for stacks/drivers |

## Limitations

1. **Argument count:** Keep each `SL_PRINT_STRING_*` call within `CONFIG_MAX_ARGS` (default 3). Extra arguments are unused capacity on the formatted path and enlarge early buffer storage if the UC value is raised.
2. **Single backend:** Only one logger backend should be installed.
3. **Compile-time NONE:** Rebuild is required to restore logging after setting LOG_LEVEL to NONE.
4. **Overflow:** If the ring fills before flush, older events can be dropped (overflow marker on supported backends).

## Troubleshooting

- **No VCOM output:** Confirm `SL_BOARD_ENABLE_VCOM` is 1 and the terminal is on the correct port/baud.
- **Only ERROR lines:** Press BTN0 until the level is DEBUG, or check `sl_log_get_loglevel()` / compile-time level.
- **No DEBUG/INFO after rebuild:** If `SL_LOG_CONFIG_LEVEL_COMPILE_TIME` is WARN or ERROR, lower levels are removed at compile time.

## Resources

- [Silicon Labs Debug Logger](https://docs.silabs.com/gecko-platform/latest/platform-service/sl-log)
- [Common API Functions](https://docs.silabs.com/gecko-platform/latest/platform-service/sl-log-api-common)
- [I/O Stream Documentation](https://docs.silabs.com/gecko-platform/latest/service-api/group-iostream)

## Report Bugs & Get Support

You are encouraged to report issues and get help from the community:

- [Silicon Labs Community](https://www.silabs.com/community)
