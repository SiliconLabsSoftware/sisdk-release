/***************************************************************************//**
 * @file
 * @brief Entropy driver for Silicon Labs devices.
 *******************************************************************************
 * # License
 * <b>Copyright 2020 Silicon Laboratories Inc. www.silabs.com</b>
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

// -------------------------------------
// Includes

#include "tf-psa-crypto/build_info.h"

#if defined(MBEDTLS_PSA_DRIVER_GET_ENTROPY)
#include "entropy_poll.h"
#include "psa/crypto.h"
#include "psa/crypto_driver_random.h"

psa_status_t mbedtls_psa_external_get_random(
  mbedtls_psa_external_random_context_t *context,
  uint8_t *output, size_t output_size, size_t *output_length);

// -------------------------------------
// Global function definitions

int mbedtls_platform_get_entropy(psa_driver_get_entropy_flags_t flags,
  size_t *estimate_bits,
  unsigned char *output, size_t output_size)
{
  psa_status_t psa_status;
  size_t output_length;
  (void)flags;
  if ((estimate_bits == NULL) || (output == NULL)) {
    return PSA_ERROR_INVALID_ARGUMENT;
  }

  psa_status = mbedtls_psa_external_get_random( NULL, output, output_size, &output_length);

  if ((psa_status == PSA_SUCCESS) && (output_length == output_size)) {
    *estimate_bits = 8 * output_size;
    return 0;
  } else {
    return PSA_ERROR_INSUFFICIENT_ENTROPY;
  }
}
#endif // MBEDTLS_PSA_DRIVER_GET_ENTROPY
