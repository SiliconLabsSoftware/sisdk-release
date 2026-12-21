/***************************************************************************//**
 * @file
 * @brief Silicon Labs PSA Crypto utility functions.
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

#ifndef SL_PSA_CRYPTO_H
#define SL_PSA_CRYPTO_H

#include "psa/crypto.h"
#if defined(MBEDTLS_PSA_DRIVER_GET_ENTROPY)
#include "psa/crypto_driver_random.h"
#endif

#include "sl_psa_values.h"

#include <stddef.h>

// -----------------------------------------------------------------------------
// Functions

#ifdef __cplusplus
extern "C" {
#endif

/***************************************************************************//**
 * \addtogroup sl_psa_key_management
 * \{
 ******************************************************************************/

/***************************************************************************//**
 * @brief
 *   Initialize the Silicon Labs platform integration of PSA Crypto.
 *
 * @return
 *   This function must be called by an application before using any
 *   PSA Crypto functions. This function will make sure that the platform hooks
 *   PSA Crypto are configured to ensure correct runtime behavior.
 ******************************************************************************/
void sl_psa_crypto_init(void);

#if defined(MBEDTLS_PSA_DRIVER_GET_ENTROPY)
/***************************************************************************//**
 * \brief       User defined callback function that is used from the entropy
 *              module to gather entropy data from some hardware device.
 *
 * \param flags                 A mask of `PSA_DRIVER_GET_ENTROPY_xxx` flags.
 *                              As of TF-PSA-Crypto 1.0, this is always \c 0.
 * \param[out] estimate_bits    Measure of the entropy content (in bits) of the
 *                              data written in the \p output buffer.
 * \param[out] output           Output buffer where the entropy data will be
 *                              stored.
 * \param output_size           Size of the \p output buffer in bytes.
 *
 * \retval 0
 *         Success.
 * \retval #PSA_ERROR_INSUFFICIENT_ENTROPY
 *         The entropy source failed.
 * \retval #PSA_ERROR_NOT_SUPPORTED
 *         The value of \p flags is not supported.
 *
 * \warning     For the time being TF-PSA-Crypto only supports implementations
 *              that return a maximum entropy output on each call, i.e.
 *              \p estimate_bits = `8 * output_size`. Returning a smaller
 *              entropy content is the same as returning
 *              #PSA_ERROR_INSUFFICIENT_ENTROPY so the hardware polling will
 *              fail.
 *              In the future TF-PSA-Crypto will be smarter and capable to cope
 *              with entropy sources with lower entropy content (i.e.
 *              0 < \p estimate_bits < 8 * output_size) by calling the callback
 *              function in loop.
 *
 * \note        This function is not meant to be called by application code, and
 *              it is not guaranteed that this function will exist or will behave
 *              in the same way in future versions of the library. Applications
 *              should call psa_generate_random() to obtain random data.
 ******************************************************************************/
 int mbedtls_platform_get_entropy(psa_driver_get_entropy_flags_t flags,
  size_t *estimate_bits,
  unsigned char *output, size_t output_size);
#endif

/***************************************************************************//**
 * @brief
 *   Set the location attribute of a key in PSA Crypto according to a given
 *   persistence level, and a preferred location. If the preferred location is
 *   not available, perhaps because the device does not support this location,
 *   the primary local storage (PSA_KEY_LOCATION_LOCAL_STORAGE) will be used.
 *
 * @param[out] attributes
 *   The attribute structure to write to.
 *
 * @param[in] persistence
 *   The persistence level of the key. If this is #PSA_KEY_PERSISTENCE_VOLATILE,
 *   the key will be volatile, and the key identifier attribute is reset to 0.
 *
 * @param[in] preferred_location
 *   The location of the key. Can be \ref SL_PSA_KEY_LOCATION_WRAPPED,
 *   \ref SL_PSA_KEY_LOCATION_BUILTIN, or PSA_KEY_LOCATION_LOCAL_STORAGE.
 ******************************************************************************/
void sl_psa_set_key_lifetime_with_location_preference(
  psa_key_attributes_t *attributes,
  psa_key_persistence_t persistence,
  psa_key_location_t preferred_location);

/***************************************************************************//**
 * @brief
 *   Get the 'most secure' location attribute of a key usable in this
 *   implementation of PSA Crypto.
 *
 * @return
 *   The 'most secure' usable location of a key. In order of preference, the
 *   following values can be returned: \ref SL_PSA_KEY_LOCATION_WRAPPED,
 *   or PSA_KEY_LOCATION_LOCAL_STORAGE.
 ******************************************************************************/
psa_key_location_t sl_psa_get_most_secure_key_location(void);

/** \} (end addtogroup sl_psa_key_management) */

/***************************************************************************//**
 * \defgroup sl_psa_crypto PSA Crypto Extensions
 *  @brief Silicon Labs specific extensions to the PSA Crypto API
 *  @{
 ******************************************************************************/

/***************************************************************************//**
 * \defgroup sl_psa_key_derivation Key Derivation
 *  @brief Key Derivation extensions to the PSA Crypto API
 *  @{
 ******************************************************************************/

/** Perform a single-shot key derivation operation and output the resulting key.
 *
 * This function supports HKDF, PBKDF2, and NIST SP 800-108r1 KDF in Counter
 * Mode with AES-CMAC as the PRF (#PSA_ALG_SP800_108R1_CMAC).
 *
 * \note
 * - PBKDF2-CMAC is not supported on xG21.
 * - On VSE devices with a PUF key, SP 800-108r1 is the default
 *   PUF-entangled key derivation algorithm.
 * - For #PSA_ALG_SP800_108R1_CMAC, \p salt carries the caller-supplied
 *   Context field and \p iterations is ignored.
 *
 * This function obtains its secret input from a key object, and any additional
 * inputs such as buffers and integers. The output of this function is a key
 * object containing the output of the selected key derivation function.
 *
 * \param alg                     The key derivation algorithm to compute
 *                                (\c PSA_ALG_XXX value such that
 *                                #PSA_ALG_IS_KEY_DERIVATION(\p alg) is true).
 * \param key_in                  Identifier of the secret key to input to the
 *                                operation. It must allow the usage
 *                                PSA_KEY_USAGE_DERIVE and be of a symmetric
 *                                type.
 * \param[in] info                A context- and application specific
 *                                information string. Only used for HKDF, but
 *                                can be omitted.
 * \param info_length             The length of the provided info in bytes.
 * \param[in] salt                An optional salt value (a non-secret random
 *                                value). Used for HKDF and PBKDF2
 *                                (recommended for PBKDF2). For
 *                                #PSA_ALG_SP800_108R1_CMAC this carries the
 *                                Context field (user secret || salt) and must
 *                                be non-empty.
 * \param salt_length             The length of the provided salt in bytes.
 * \param iterations              The number of iterations to use. Maximum
 *                                supported value is 16384. Only used for
 *                                PBKDF2; ignored for SP 800-108r1.
 * \param[in] key_out_attributes  The attributes for the new key output by the
 *                                derivation operation. The key must be of a
 *                                symmetric type.
 * \param[out] key_out            The identifier of the new key output by the
 *                                derivation operation.
 *
 * \retval #PSA_SUCCESS
 *         Success.
 * \retval #PSA_ERROR_INVALID_HANDLE
 * \retval #PSA_ERROR_NOT_PERMITTED
 *         The input key does not have the required usage policy set.
 * \retval #PSA_ERROR_INVALID_ARGUMENT
 *         The input- or output key is not of a symmetric type.
 * \retval #PSA_ERROR_INVALID_ARGUMENT
 *         The input- or output key is larger than what the SE can handle.
 * \retval #PSA_ERROR_NOT_SUPPORTED
 *         The requested algorithm is not supported.
 * \retval #PSA_ERROR_HARDWARE_FAILURE
 * \retval #PSA_ERROR_INSUFFICIENT_MEMORY
 * \retval #PSA_ERROR_STORAGE_FAILURE
 * \retval #PSA_ERROR_BAD_STATE
 *         The library has not been previously initialized by psa_crypto_init().
 *         It is implementation-dependent whether a failure to initialize
 *         results in this error code.
 */
psa_status_t sl_psa_key_derivation_single_shot(
  psa_algorithm_t alg,
  mbedtls_svc_key_id_t key_in,
  const uint8_t *info,
  size_t info_length,
  const uint8_t *salt,
  size_t salt_length,
  size_t iterations,
  const psa_key_attributes_t *key_out_attributes,
  mbedtls_svc_key_id_t *key_out);

/** @} */ // end defgroup sl_psa_key_derivation

/***************************************************************************//**
 * \defgroup sl_psa_pake PAKE
 *  @brief PAKE extensions to the PSA Crypto API
 *  @{
 ******************************************************************************/

/**
 * \brief Derive the EC J-PAKE TLS premaster secret from a completed PAKE
 *        operation (Silicon Labs extension).
 *
 * Direct export of the Secure Engine implicit key for callers that cannot use
 * the #PSA_ALG_TLS12_ECJPAKE_TO_PMS key-derivation path (e.g. TF-M veneers).
 * TLS uses the standard KDF path; on devices with a transparent SE PAKE
 * driver the key-derivation passthrough returns the 32-byte material without
 * SHA-256.
 *
 * \note Available when the transparent SE PAKE driver is built
 *       (#SLI_MBEDTLS_DEVICE_HSE and #SLI_PSA_DRIVER_FEATURE_PAKE). The
 *       implementation lives on Secure / trustzone_unaware; TrustZone
 *       non-secure clients call the TF-M NS veneer which dispatches here.
 *
 * \param[in,out] operation  Active PAKE operation in the computation stage
 *                           after a finished J-PAKE exchange. Aborted on
 *                           return.
 * \param[out] key_buf       Buffer for the premaster secret.
 * \param key_length         Size of \p key_buf in bytes (must be 32).
 *
 * \retval #PSA_SUCCESS
 * \retval #PSA_ERROR_INVALID_ARGUMENT
 * \retval #PSA_ERROR_BAD_STATE
 * \retval #PSA_ERROR_NOT_SUPPORTED
 * \retval #PSA_ERROR_HARDWARE_FAILURE
 */
psa_status_t psa_pake_derive_secret(psa_pake_operation_t *operation,
                                    uint8_t *key_buf,
                                    size_t key_length);

/** @} */ // end defgroup sl_psa_pake
/** @} */ // end defgroup sl_psa_crypto

#ifdef __cplusplus
}
#endif

#endif // SL_PSA_CRYPTO_H
