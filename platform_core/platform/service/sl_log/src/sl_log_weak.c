/***************************************************************************/ /**
* @file sl_log_weak.c
* @brief weak implementation of the Silicon Labs Debug Logger functions
* @version 1.0.0
*******************************************************************************
* # License
* <b>Copyright 2025 Silicon Laboratories Inc. www.silabs.com</b>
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


#include "sl_log.h"
#include "sl_log_platform_specific.h"
#include "sl_common.h"


/*******************************************************************************
 * Weak Symbol Implementations
 *
 * Every function below is a SL_WEAK fallback that the linker selects only
 * when no log backend or feature module provides a strong override. Their
 * empty / SL_STATUS_OK bodies are intentional, not stubs:
 *
 *   - They keep callers in the core (and in user code) link-clean when the
 *     matching backend (iostream-formatted, iostream-compact, SystemView,
 *     log_none, ...) or capability (timestamping, sleep hooks, ring buffer,
 *     extended-arg send paths) is absent from the build.
 *   - Returning SL_STATUS_OK / 0 / NULL from a no-op is the documented
 *     "logging unavailable" behavior (see sl_log.h API contracts), not a
 *     silent failure mode that needs filling in later.
 *   - "Send" / "write" paths discard their inputs via (void)cast to suppress
 *     unused-parameter warnings on the no-op build path.
 *   - sli_log_assert_implementation is the exception: under log_none it must
 *     halt (while-loop, no print) so SL_LOG_*_ASSERT failures are not silent.
 *     This weak body is selected only when log_none is used (no strong override
 *     from sl_log.c). EFM_ASSERT / assertEFM are unchanged by this file.
 *     Marked noinline (GCC/Clang/LLVM and IAR) so LTO does not duplicate the
 *     spin at every assert call site. Flash: ~2 B once for the handler under
 *     LTO; ~6-8 B per call edge; +0 if assert macros are unused / GC'd.
 *     The full log component provides a strong override with print/BKPT.
 *
 * Reviewers / static analyzers flagging individual bodies as "empty method"
 * or "incomplete implementation" should treat this header as the rationale
 * for the entire file (except the assert halt noted above).
 ******************************************************************************/

#if defined(__ICCARM__)
  #define SLI_LOG_ASSERT_NOINLINE   _Pragma("inline=never")
#elif defined(__GNUC__) || defined(__clang__)
  #define SLI_LOG_ASSERT_NOINLINE   __attribute__((noinline))
#else
  #define SLI_LOG_ASSERT_NOINLINE
#endif

SL_WEAK void sl_log_init_stage1(void) {
  /* Intentionally empty. sl_log_init_stage1() is called from sl_main before
   * any backend or timestamp source is available. When the @c log component
   * is not installed, this weak no-op satisfies the call-site so sl_main
   * can run unmodified. The strong override in sl_log.c performs the real
   * pre-backend setup (ring buffer config, level cache, etc.). */
}

SL_WEAK sl_status_t sl_log_init_stage2(void) {
  return SL_STATUS_OK;
}

SL_WEAK void sl_log_send_no_args(uint32_t event_id, uint8_t flags) {
(void) event_id;
(void) flags;
}

 SL_WEAK void sl_log_send_arg1(uint32_t event_id, uint8_t flags, uint32_t arg1) {
  (void)event_id;
  (void)flags;
  (void)arg1;
}

SL_WEAK void sl_log_send_arg2(uint32_t event_id, uint8_t flags, uint32_t arg1,
                      uint32_t arg2) {
  (void)event_id;
  (void)flags;
  (void)arg1;
  (void)arg2;
}


SL_WEAK void sl_log_send_arg3(uint32_t event_id, uint8_t flags, uint32_t arg1,
                      uint32_t arg2, uint32_t arg3) {
  (void)event_id;
  (void)flags;
  (void)arg1;
  (void)arg2;
  (void)arg3;
}

#if (SL_LOG_CONFIG_ARG >= 4)
SL_WEAK void sl_log_send_arg4(uint32_t event_id, uint8_t flags, uint32_t arg1,
                              uint32_t arg2, uint32_t arg3, uint32_t arg4) {
  (void)event_id;
  (void)flags;
  (void)arg1;
  (void)arg2;
  (void)arg3;
  (void)arg4;
}
#endif

#if (SL_LOG_CONFIG_ARG >= 5)
SL_WEAK void sl_log_send_arg5(uint32_t event_id, uint8_t flags, uint32_t arg1,
                              uint32_t arg2, uint32_t arg3, uint32_t arg4,
                              uint32_t arg5) {
  (void)event_id;
  (void)flags;
  (void)arg1;
  (void)arg2;
  (void)arg3;
  (void)arg4;
  (void)arg5;
}
#endif

#if (SL_LOG_CONFIG_ARG >= 6)
SL_WEAK void sl_log_send_arg6(uint32_t event_id, uint8_t flags, uint32_t arg1,
                              uint32_t arg2, uint32_t arg3, uint32_t arg4,
                              uint32_t arg5, uint32_t arg6) {
  (void)event_id;
  (void)flags;
  (void)arg1;
  (void)arg2;
  (void)arg3;
  (void)arg4;
  (void)arg5;
  (void)arg6;
}
#endif

#if (SL_LOG_CONFIG_ARG >= 7)
SL_WEAK void sl_log_send_arg7(uint32_t event_id, uint8_t flags, uint32_t arg1,
                              uint32_t arg2, uint32_t arg3, uint32_t arg4,
                              uint32_t arg5, uint32_t arg6, uint32_t arg7) {
  (void)event_id;
  (void)flags;
  (void)arg1;
  (void)arg2;
  (void)arg3;
  (void)arg4;
  (void)arg5;
  (void)arg6;
  (void)arg7;
}
#endif

#if (SL_LOG_CONFIG_ARG >= 8)
SL_WEAK void sl_log_send_arg8(uint32_t event_id, uint8_t flags, uint32_t arg1,
                              uint32_t arg2, uint32_t arg3, uint32_t arg4,
                              uint32_t arg5, uint32_t arg6, uint32_t arg7,
                              uint32_t arg8) {
  (void)event_id;
  (void)flags;
  (void)arg1;
  (void)arg2;
  (void)arg3;
  (void)arg4;
  (void)arg5;
  (void)arg6;
  (void)arg7;
  (void)arg8;
}
#endif

#if (SL_LOG_CONFIG_ARG >= 9)
SL_WEAK void sl_log_send_arg9(uint32_t event_id, uint8_t flags, uint32_t arg1,
                              uint32_t arg2, uint32_t arg3, uint32_t arg4,
                              uint32_t arg5, uint32_t arg6, uint32_t arg7,
                              uint32_t arg8, uint32_t arg9) {
  (void)event_id;
  (void)flags;
  (void)arg1;
  (void)arg2;
  (void)arg3;
  (void)arg4;
  (void)arg5;
  (void)arg6;
  (void)arg7;
  (void)arg8;
  (void)arg9;
}
#endif

#if (SL_LOG_CONFIG_ARG >= 10)
SL_WEAK void sl_log_send_arg10(uint32_t event_id, uint8_t flags, uint32_t arg1,
                               uint32_t arg2, uint32_t arg3, uint32_t arg4,
                               uint32_t arg5, uint32_t arg6, uint32_t arg7,
                               uint32_t arg8, uint32_t arg9, uint32_t arg10) {
  (void)event_id;
  (void)flags;
  (void)arg1;
  (void)arg2;
  (void)arg3;
  (void)arg4;
  (void)arg5;
  (void)arg6;
  (void)arg7;
  (void)arg8;
  (void)arg9;
  (void)arg10;
}
#endif

SL_WEAK sl_status_t sl_log_flush(void) {
  return SL_STATUS_OK; // Data successfully sent
}

SL_WEAK sl_status_t sl_log_set_loglevel(sl_log_level_t level) {
    (void)level;
  return SL_STATUS_OK;
}
SL_WEAK sl_log_level_t sl_log_get_loglevel(void) { return SL_LOG_ENUM_CONFIG_NONE; }

SL_WEAK int sl_log_get_timestamp_delta(void) { return 0; }

SL_WEAK sl_status_t sl_log_platform_core_init(void) {
  return SL_STATUS_OK;
}

SL_WEAK uint32_t sl_log_get_timestamp_count(uint8_t core_id) {
    (void)core_id;
   return 0U;
}

SL_WEAK uint32_t sl_log_get_timestamp_epoch(uint8_t core_id) {
    (void)core_id;
   return 0U;
}

SL_WEAK sl_status_t sl_log_platform_core_deinit(void) {
 return SL_STATUS_OK;
}

SL_WEAK sl_log_api_backend_t *sl_log_get_api_backend(void)
{
  return (sl_log_api_backend_t *)0;
}

SL_WEAK sl_status_t sl_log_backend_init(void) {
  return SL_STATUS_OK;
}

SL_WEAK sl_status_t sl_log_pre_sleep_process(const void *args)
{
  (void)args;
  return SL_STATUS_OK;
}

SL_WEAK sl_status_t sl_log_post_sleep_process(const void *args)
{
  (void)args;
  return SL_STATUS_OK;
}

SL_WEAK sl_status_t sl_log_set_configurations(const void *args, uint8_t core_id)
{
  (void)args;
  (void)core_id;
  return SL_STATUS_OK;
}

SL_WEAK sl_status_t sl_log_get_configurations(void *args, uint8_t core_id)
{
  (void)args;
  (void)core_id;
  return SL_STATUS_OK;
}

SL_WEAK sl_status_t sl_log_backend_write(const sl_log_event_t *buffer, uint32_t read_index,
                                         uint32_t event_count)
{
  (void)buffer;
  (void)read_index;
  (void)event_count;
  return SL_STATUS_OK;
}

SL_WEAK uint32_t sl_log_get_timestamp_timer_frequency(uint8_t core_id){
    (void)core_id;
   return 0U;
}

SL_WEAK sl_status_t sl_log_sync_timestamp(uint8_t core_id, const void *args)
{
  (void)core_id;
  (void)args;
  return SL_STATUS_OK;
}

SL_WEAK sl_log_ring_buffer_t *sl_log_get_ring_buffer_config(void){
  return (void*)0;
}

SLI_LOG_ASSERT_NOINLINE
SL_WEAK void sli_log_assert_implementation(const char* string_value)
{
  (void)string_value;
  /* log_none: halt on assert. Full log overrides this with print/BKPT/spin. */
  while (true) {
    /* Intentionally empty: spin here so a debugger can be attached to inspect
     * the call site that triggered the failed assertion. */
  }
}

SL_WEAK void sl_log_vprint_target_ex(uint32_t options, const char *fmt, va_list ap) {
  (void)options;
  (void)fmt;
  (void)ap;
}
