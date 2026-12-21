/*******************************************************************************
 * @file
 * @brief Core application logic (OT RCP + BLE CS NCP ACP).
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

#include <assert.h>
#include <openthread-core-config.h>
#include <openthread/config.h>

#include <openthread/ncp.h>

#include "app.h"
#include "openthread-system.h"

#include "reset_util.h"

#include "sl_component_catalog.h"
#include "sl_status.h"

#ifdef SL_CATALOG_APP_LOG_PRESENT
#include "app_log.h"
#endif
#ifdef SL_CATALOG_IOSTREAM_BGAPI_TRACE_PRESENT
#include "iostream_bgapi_trace.h"
#endif
#ifdef SL_CATALOG_BLUETOOTH_FEATURE_BGAPI_TRACE_PRESENT
#include "sli_bgapi_trace.h"
#endif
#ifdef SL_CATALOG_CS_ACP_TARGET_PRESENT
#include "cs_acp_common.h"
#include "cs_acp_target.h"
#include "cs_algo.h"
#include "cs_algo_rtl_log.h"
#endif

/* Single OT RCP instance (OT+BLE DMP; no multipan / multi-IID). */
extern void otAppNcpInit(otInstance *aInstance);

static otInstance *sInstance = NULL;

otInstance *otGetInstance(void)
{
    return sInstance;
}

void sl_ot_create_instance(void)
{
    sInstance = otInstanceInitSingle();
    assert(sInstance);
}

void sl_ot_ncp_init(void)
{
    otAppNcpInit(sInstance);
}

/******************************************************************************
 * Application Init.
 *****************************************************************************/
void app_init(void)
{
    OT_SETUP_RESET_JUMP(argv);
#if defined(SL_CATALOG_APP_LOG_PRESENT) && defined(SL_CATALOG_IOSTREAM_BGAPI_TRACE_PRESENT)
    /* Keep CS/app logs on BGAPI Trace (RTT), not VCOM/CPC UART. */
    app_log_iostream_set(iostream_bgapi_trace_handle);
#endif
}

/******************************************************************************
 * Application Process Action.
 *
 * Return early when idle (same pattern as bt_cs_ncp_acp). A busy loop here can
 * starve BLE NCP/CPC tasks. OT runs on its own stack task.
 *****************************************************************************/
void app_process_action(void)
{
    if (false == app_is_process_required()) {
        return;
    }
}

/**************************************************************************//**
 * CS ACP host command handler. Handles ENABLE_TRACE; other CS commands are
 * handled by cs_rreq / cs_algo / cs_rrsp.
 *****************************************************************************/
void app_on_acp_command(const void *data)
{
#if defined(SL_CATALOG_CS_ACP_TARGET_PRESENT)
    sl_status_t sc;
    uint8array *data_arr = (uint8array *)data;
    cs_acp_cmd_t *cs_cmd = (cs_acp_cmd_t *)(data_arr->data);

    switch (cs_cmd->id) {
        case CS_ACP_CMD_ENABLE_TRACE:
            if (cs_cmd->data.cs_acp_cmd_enable_trace == 0) {
                cs_algo_rtl_log_deinit();
#ifdef SL_CATALOG_BLUETOOTH_FEATURE_BGAPI_TRACE_PRESENT
                sli_bgapi_trace_stop();
#endif
            } else {
#ifdef SL_CATALOG_BLUETOOTH_FEATURE_BGAPI_TRACE_PRESENT
                sli_bgapi_trace_start();
#endif
                cs_algo_rtl_log_init();
            }
            sc = SL_STATUS_OK;
            cs_acp_send_cmd_rsp(sc, 0, NULL);
            break;
        default:
            return;
    }
#else
    (void)data;
#endif
}

/******************************************************************************
 * Application Exit.
 *****************************************************************************/
void app_exit(void)
{
    otInstanceFinalize(sInstance);
}
