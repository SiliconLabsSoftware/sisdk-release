/***************************************************************************//**
 * @file
 * @brief Object context tables for the Bluetooth LE controller
 *******************************************************************************
 * # License
 * <b>Copyright 2026 Silicon Laboratories Inc. www.silabs.com</b>
 *******************************************************************************
 *
 * SPDX-License-Identifier: Zlib
 *
 * The licensor of this software is Silicon Laboratories Inc.
 *
 * This software is provided 'as-is', without any express or implied
 * warranty. In no event will the authors be held liable for any damages
 * arising from the use of this software.
 *
 * Permission is granted to anyone to use this software for any purpose,
 * including commercial applications, and to alter it and redistribute it
 * freely, subject to the following restrictions:
 *
 * 1. The origin of this software must not be misrepresented; you must not
 *    claim that you wrote the original software. If you use this software
 *    in a product, an acknowledgment in the product documentation would be
 *    appreciated but is not required.
 * 2. Altered source versions must be plainly marked as such, and must not be
 *    misrepresented as being the original software.
 * 3. This notice may not be removed or altered from any source distribution.
 *
 ******************************************************************************/

#include <stddef.h>
#include "sli_bluetooth_common_init.h"
#include "sli_ll_context_declarations.h"

#ifdef SL_COMPONENT_CATALOG_PRESENT
#include "sl_component_catalog.h"
#endif // SL_COMPONENT_CATALOG_PRESENT
// -----------------------------------------------------------------------------
// Object type `sli_ll_conn`

// NULL-terminated array of `sli_ll_conn` context descriptors.
static sli_btcommon_context_t * const sli_ll_conn_contexts[] = {
#if defined(SL_CATALOG_BLUETOOTH_FEATURE_CONNECTION_PRESENT)
  &sli_ll_conn_context,
#endif
#if defined(SL_CATALOG_BLUETOOTH_FEATURE_CONNECTION_PRESENT)
  &sli_ll_conn_task_schedule_context,
#endif
#if defined(SL_CATALOG_BLUETOOTH_FEATURE_CONNECTION_STATISTICS_PRESENT)
  &sli_ll_conn_stats_context,
#endif
  NULL
};

// NULL-terminated array of `sli_ll_conn` deinit functions, reverse of init order.
static sli_btcommon_object_deinit_func_t * const sli_ll_conn_context_deinit[] = {
#if defined(SL_CATALOG_BLUETOOTH_FEATURE_CONNECTION_STATISTICS_PRESENT)
  sli_ll_conn_stats_object_deinit,
#endif
  NULL
};

// Object type descriptor for `sli_ll_conn`
const sli_btcommon_object_type_t sli_ll_conn_object_type = {
  .contexts = sli_ll_conn_contexts,
  .init = NULL,
  .deinit = sli_ll_conn_context_deinit,
};
