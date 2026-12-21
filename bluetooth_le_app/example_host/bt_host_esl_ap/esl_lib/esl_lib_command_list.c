/***************************************************************************//**
 * @file
 * @brief ESL Command List manipulation.
 *******************************************************************************
 * # License
 * <b>Copyright 2023 Silicon Laboratories Inc. www.silabs.com</b>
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
#include <stdlib.h>
#include <pthread.h>
#include "esl_lib_command_list.h"
#include "esl_lib_memory.h"

// -----------------------------------------------------------------------------
// Private variables

// Command counter
static uint32_t list_id = 0;

// Mutex protecting command list manipulation across threads
static pthread_mutex_t command_list_mutex = PTHREAD_MUTEX_INITIALIZER;

// -----------------------------------------------------------------------------
// Public function definitions

sl_status_t esl_lib_command_list_remove(sl_slist_node_t            **list,
                                        esl_lib_command_list_cmd_t *cmd)
{
  sl_status_t sc = SL_STATUS_OK;
  if (cmd == NULL) {
    sc = SL_STATUS_NULL_POINTER;
  } else {
    // Remove and free up list item
    pthread_mutex_lock(&command_list_mutex);
    if (list != NULL && *list != NULL) {
      sl_slist_remove(list, &cmd->node);
    }
    pthread_mutex_unlock(&command_list_mutex);
    esl_lib_memory_free(cmd);
  }
  return sc;
}

esl_lib_command_list_cmd_t *esl_lib_command_list_get(sl_slist_node_t **list)
{
  esl_lib_command_list_cmd_t *cmd;
  pthread_mutex_lock(&command_list_mutex);
  cmd = (esl_lib_command_list_cmd_t *)sl_slist_pop(list);
  pthread_mutex_unlock(&command_list_mutex);
  return cmd;
}

sl_status_t esl_lib_command_list_put(sl_slist_node_t            **list,
                                     esl_lib_command_list_cmd_t *cmd)
{
  sl_status_t sc = SL_STATUS_OK;
  if (cmd == NULL) {
    sc = SL_STATUS_NULL_POINTER;
  } else {
    pthread_mutex_lock(&command_list_mutex);
    cmd->id = list_id++;
    // Add the new item to the command list
    sl_slist_push_back(list, &cmd->node);
    pthread_mutex_unlock(&command_list_mutex);
  }
  return sc;
}

void esl_lib_command_list_cleanup(sl_slist_node_t **list)
{
  esl_lib_command_list_cmd_t *cmd;
  if (list != NULL) {
    for (;; ) {
      pthread_mutex_lock(&command_list_mutex);
      cmd = (*list != NULL) ? (esl_lib_command_list_cmd_t *)sl_slist_pop(list) : NULL;
      pthread_mutex_unlock(&command_list_mutex);
      if (cmd == NULL) {
        break;
      }
      esl_lib_memory_free(cmd);
    }
  }
}
