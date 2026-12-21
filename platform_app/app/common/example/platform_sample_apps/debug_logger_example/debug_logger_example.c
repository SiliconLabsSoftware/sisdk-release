/***************************************************************************//**
 * @file
 * @brief Debug Logger example — I/O Stream / SystemView backends over VCOM
 *
 * Periodic DEBUG/INFO/WARN/ERROR prints and BTN0 runtime log-level cycling.
 * Backend-specific print rules follow the active logger catalog component so
 * the same sources remain valid after Studio Replace of the backend.
 *******************************************************************************
 * # License
 * <b>Copyright 2026 Silicon Laboratories Inc. www.silabs.com</b>
 *******************************************************************************
 *
 * The licensor of this software is Silicon Laboratories Inc. Your use of this
 * software is governed by the terms of Silicon Labs Master Software License
 * Agreement (MSLA) available at
 * www.silabs.com/about-us/legal/master-software-license-agreement. This
 * software is distributed to you in Source Code format and is governed by the
 * sections of the MSLA applicable to Source Code.
 *
 ******************************************************************************/

#include "debug_logger_example.h"

#include "sl_log_helper.h"
#if defined(SL_CATALOG_LOG_BACKEND_PROPRIETARY_PRESENT) \
  && !defined(SL_CATALOG_LOG_FORMATTED_OUTPUT_PRESENT) \
  && !defined(SL_CATALOG_LOG_BACKEND_SYSTEMVIEW_PRESENT)
#include "sl_log_proprietary_config.h"
#endif
#include "sl_sleeptimer.h"
#include "sl_simple_button_instances.h"

#include <stdbool.h>
#include <stdint.h>

/*******************************************************************************
 *******************************   DEFINES   ***********************************
 ******************************************************************************/

#ifndef BUTTON_INSTANCE_0
#define BUTTON_INSTANCE_0   sl_button_btn0
#endif

/** Period between log bursts. */
#define DEBUG_LOGGER_PERIOD_MS  1000U

/*******************************************************************************
 ***************************  LOCAL VARIABLES   ********************************
 ******************************************************************************/

/** Runtime filter; seeded from compile-time UC default, cycled by BTN0. */
static sl_log_level_t log_level = SL_LOG_CONFIG_LEVEL_COMPILE_TIME;

static sl_sleeptimer_timer_handle_t log_timer;
static volatile bool log_tick = false;

#if defined(SL_CATALOG_LOG_FORMATTED_OUTPUT_PRESENT)
static const char * const level_names[] = {
  "DEBUG", "INFO", "WARN", "ERROR"
};
#endif

/*******************************************************************************
 ************************   LOCAL FUNCTIONS   **********************************
 ******************************************************************************/

static void on_log_timer(sl_sleeptimer_timer_handle_t *handle, void *data)
{
  (void)handle;
  (void)data;
  log_tick = true;
}

static void debug_logger_print_backend_banner(void)
{
#if defined(SL_CATALOG_LOG_BACKEND_SYSTEMVIEW_PRESENT)
  SL_PRINT_STRING_INFO("Log Backend: SystemView\r\n");
#elif defined(SL_CATALOG_LOG_FORMATTED_OUTPUT_PRESENT)
  SL_PRINT_STRING_INFO("Log Backend: iostream formatted logging with VCOM\r\n");
#else
  SL_PRINT_STRING_INFO("Log Backend: iostream compact (encoded) logging\r\n");
#endif
}

/***************************************************************************//**
 * Emit one burst of leveled logs for the active backend.
 ******************************************************************************/
static void debug_logger_emit_logs(void)
{
  const uint32_t test_number = 67;
  const uint32_t another_number = 69;
  const uint32_t i_value = 420;
#if defined(SL_CATALOG_LOG_BACKEND_SYSTEMVIEW_PRESENT) \
  || defined(SL_CATALOG_LOG_FORMATTED_OUTPUT_PRESENT)
  const char *test_str1 = "first_string";
  const char *test_str2 = "second_string";
#endif
#if defined(SL_CATALOG_LOG_FORMATTED_OUTPUT_PRESENT)
  const char *curr_level_str =
    (log_level >= SL_LOG_CONFIG_LEVEL_DEBUG && log_level <= SL_LOG_CONFIG_LEVEL_ERROR)
    ? level_names[log_level - SL_LOG_CONFIG_LEVEL_DEBUG]
    : "UNKNOWN";
#endif

#if defined(SL_CATALOG_LOG_BACKEND_SYSTEMVIEW_PRESENT)
  /* Use target formatting so SystemView records runtime strings as text. */
  switch (log_level) {
    case SL_LOG_CONFIG_LEVEL_DEBUG:
      SL_PRINT_FMT_DEBUG("DEBUG mix: int=%d, str=%s, int=%d\r\n",
                         (int)test_number,
                         test_str1,
                         (int)another_number);
      SL_PRINT_FMT_INFO("INFO : str=%s, int=%d\r\n", test_str2, (int)i_value);
      SL_PRINT_FMT_WARN("WARN : int=%d, str=%s\r\n", 100, test_str1);
      SL_PRINT_FMT_ERROR("ERROR : str=%s, int=%d\r\n", test_str2, 999);
      break;

    case SL_LOG_CONFIG_LEVEL_INFO:
      SL_PRINT_FMT_INFO("INFO : str=%s, int=%d\r\n", test_str2, (int)i_value);
      SL_PRINT_FMT_WARN("WARN : int=%d, str=%s\r\n", 100, test_str1);
      SL_PRINT_FMT_ERROR("ERROR : str=%s, int=%d\r\n", test_str2, 999);
      break;

    case SL_LOG_CONFIG_LEVEL_WARN:
      SL_PRINT_FMT_WARN("WARN : int=%d, str=%s\r\n", 100, test_str1);
      SL_PRINT_FMT_ERROR("ERROR : str=%s, int=%d\r\n", test_str2, 999);
      break;

    case SL_LOG_CONFIG_LEVEL_ERROR:
      SL_PRINT_FMT_ERROR("ERROR : str=%s, int=%d\r\n", test_str2, 999);
      break;

    default:
      SL_PRINT_FMT_ERROR("Unknown log level (%d); no sample logs emitted.\r\n", (int)log_level);
      break;
  }

#elif defined(SL_CATALOG_LOG_FORMATTED_OUTPUT_PRESENT)
  /* Formatted I/O Stream expands mixed integer and string arguments on target. */
  SL_PRINT_STRING_INFO("Current log level: %d (%s)\r\n",
                       (int)log_level,
                       curr_level_str);

  switch (log_level) {
    case SL_LOG_CONFIG_LEVEL_DEBUG:
      SL_PRINT_STRING_DEBUG("All log prints will be visible: DEBUG, INFO, WARN, ERROR.\r\n");
      SL_PRINT_STRING_DEBUG("DEBUG mix: int=%d, str=%s, int=%d\r\n",
                            (int)test_number,
                            test_str1,
                            (int)another_number);
      SL_PRINT_STRING_INFO("INFO : str=%s, int=%d\r\n", test_str2, (int)i_value);
      SL_PRINT_STRING_WARN("WARN : int=%d, str=%s\r\n", 100, test_str1);
      SL_PRINT_STRING_ERROR("ERROR : str=%s, int=%d\r\n", test_str2, 999);
      break;

    case SL_LOG_CONFIG_LEVEL_INFO:
      SL_PRINT_STRING_INFO("Visible prints: INFO, WARN, ERROR. DEBUG will be filtered out.\r\n");
      SL_PRINT_STRING_INFO("INFO : int=%d, str=%s\r\n", (int)(i_value + 1), test_str1);
      SL_PRINT_STRING_WARN("WARN : str=%s, int=%d\r\n", test_str2, (int)another_number);
      SL_PRINT_STRING_ERROR("ERROR : int=%d, str=%s\r\n", 500, test_str1);
      break;

    case SL_LOG_CONFIG_LEVEL_WARN:
      SL_PRINT_STRING_WARN("Visible prints: WARN and ERROR. DEBUG/INFO will be filtered out.\r\n");
      SL_PRINT_STRING_WARN("WARN : int=%d, str=%s, int=%d\r\n",
                           (int)test_number,
                           test_str1,
                           (int)another_number);
      SL_PRINT_STRING_ERROR("ERROR : str=%s, int=%d\r\n", test_str2, (int)i_value);
      break;

    case SL_LOG_CONFIG_LEVEL_ERROR:
      SL_PRINT_STRING_ERROR("Visible prints: ERROR only. DEBUG/INFO/WARN will be filtered out.\r\n");
      SL_PRINT_STRING_ERROR("ERROR : int=%d, str=%s, int=%d\r\n",
                            (int)test_number,
                            test_str1,
                            (int)i_value);
      break;

    default:
      SL_PRINT_STRING_INFO("Unknown log level. No log prints will be visible.\r\n");
      break;
  }
#else
  /* Compact logging sends numeric arguments for host-side decoding. Runtime
   * string arguments (for example, %s) are target addresses, not string data. */
  SL_PRINT_STRING_INFO("Current log level: %u\r\n", (unsigned)log_level);

  switch (log_level) {
    case SL_LOG_CONFIG_LEVEL_DEBUG:
      SL_PRINT_STRING_DEBUG("All log prints will be visible: DEBUG, INFO, WARN, ERROR.\r\n");
      SL_PRINT_STRING_DEBUG("DEBUG values: %u %u %u\r\n",
                            (unsigned)test_number,
                            (unsigned)another_number,
                            (unsigned)i_value);
      SL_PRINT_STRING_INFO("INFO values: %u %u\r\n",
                           (unsigned)(test_number + 1U),
                           (unsigned)(i_value + 1U));
      SL_PRINT_STRING_WARN("WARN values: %u %u %u\r\n", 100U, 200U, 300U);
      SL_PRINT_STRING_ERROR("ERROR value: %u\r\n", 999U);
      break;

    case SL_LOG_CONFIG_LEVEL_INFO:
      SL_PRINT_STRING_INFO("Visible prints: INFO, WARN, ERROR. DEBUG will be filtered out.\r\n");
      SL_PRINT_STRING_INFO("INFO values: %u %u\r\n",
                           (unsigned)(i_value + 2U),
                           (unsigned)(i_value + 3U));
      SL_PRINT_STRING_WARN("WARN values: %u %u\r\n",
                           (unsigned)another_number,
                           (unsigned)test_number);
      SL_PRINT_STRING_ERROR("ERROR value: %u\r\n", 500U);
      break;

    case SL_LOG_CONFIG_LEVEL_WARN:
      SL_PRINT_STRING_WARN("Visible prints: WARN and ERROR. DEBUG/INFO will be filtered out.\r\n");
      SL_PRINT_STRING_WARN("WARN values: %u %u %u\r\n",
                           (unsigned)test_number,
                           (unsigned)another_number,
                           300U);
      SL_PRINT_STRING_ERROR("ERROR value: %u\r\n", (unsigned)i_value);
      break;

    case SL_LOG_CONFIG_LEVEL_ERROR:
      SL_PRINT_STRING_ERROR("Visible prints: ERROR only. DEBUG/INFO/WARN will be filtered out.\r\n");
      SL_PRINT_STRING_ERROR("ERROR values: %u %u\r\n",
                            (unsigned)test_number,
                            (unsigned)i_value);
      break;

    default:
      SL_PRINT_STRING_INFO("Unknown log level. No log prints will be visible.\r\n");
      break;
  }
#endif
}

/*******************************************************************************
 **************************   GLOBAL FUNCTIONS   *******************************
 ******************************************************************************/

void debug_logger_example_init(void)
{
  sl_log_set_loglevel(log_level);

  debug_logger_print_backend_banner();
  SL_PRINT_STRING_INFO("Press BTN0 to cycle runtime log level (DEBUG -> INFO -> WARN -> ERROR)\r\n");

  sl_status_t status = sl_sleeptimer_start_periodic_timer_ms(&log_timer,
                                                             DEBUG_LOGGER_PERIOD_MS,
                                                             on_log_timer,
                                                             NULL,
                                                             0,
                                                             SL_SLEEPTIMER_NO_HIGH_PRECISION_HF_CLOCKS_REQUIRED_FLAG);
  if (status != SL_STATUS_OK) {
    SL_PRINT_STRING_ERROR("Failed to start log timer: status=%d\r\n", (int)status);
  }

  /* Emit first burst immediately so VCOM shows output without waiting. */
  log_tick = true;
}

void debug_logger_example_process_action(void)
{
  if (log_tick) {
    log_tick = false;
    debug_logger_emit_logs();
  }

  /* Only compact host mode needs the ring-buffer drain call. */
#if defined(SL_CATALOG_LOG_BACKEND_PROPRIETARY_PRESENT) \
  && !defined(SL_CATALOG_LOG_FORMATTED_OUTPUT_PRESENT) \
  && !defined(SL_CATALOG_LOG_BACKEND_SYSTEMVIEW_PRESENT) \
  && (SL_LOG_CONFIG_MODE == SL_LOG_CONFIG_MODE_HOST)
  (void)sl_log_flush();
#endif
}

/***************************************************************************//**
 * Callback on button change — cycle runtime log level.
 ******************************************************************************/
void sl_button_on_change(const sl_button_t *handle)
{
  if (sl_button_get_state(handle) != SL_SIMPLE_BUTTON_PRESSED) {
    return;
  }
  if (handle != &BUTTON_INSTANCE_0) {
    return;
  }

  log_level++;
  if (log_level > SL_LOG_CONFIG_LEVEL_ERROR) {
    log_level = SL_LOG_CONFIG_LEVEL_DEBUG;
  }
  sl_log_set_loglevel(log_level);
}
