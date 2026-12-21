/***************************************************************************//**
 * @file
 * @brief Debug Logger example functions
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

#ifndef DEBUG_LOGGER_EXAMPLE_H
#define DEBUG_LOGGER_EXAMPLE_H

/***************************************************************************//**
 * Initialize the Debug Logger example.
 *
 * Starts a one-second sleeptimer that drives periodic log output. Call once
 * from app_init() during system startup. Logger init is handled by the log
 * component service_init handler (sl_log_init_stage2).
 ******************************************************************************/
void debug_logger_example_init(void);

/***************************************************************************//**
 * Process Debug Logger example actions.
 *
 * Emits leveled log lines when the periodic timer fires and drains any
 * pending work. Call from app_process_action().
 ******************************************************************************/
void debug_logger_example_process_action(void);

#endif // DEBUG_LOGGER_EXAMPLE_H
