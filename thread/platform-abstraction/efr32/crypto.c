/*
 *  Copyright (c) 2023, The OpenThread Authors.
 *  All rights reserved.
 *
 *  Redistribution and use in source and binary forms, with or without
 *  modification, are permitted provided that the following conditions are met:
 *  1. Redistributions of source code must retain the above copyright
 *     notice, this list of conditions and the following disclaimer.
 *  2. Redistributions in binary form must reproduce the above copyright
 *     notice, this list of conditions and the following disclaimer in the
 *     documentation and/or other materials provided with the distribution.
 *  3. Neither the name of the copyright holder nor the
 *     names of its contributors may be used to endorse or promote products
 *     derived from this software without specific prior written permission.
 *
 *  THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
 *  AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 *  IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
 *  ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE
 *  LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
 *  CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
 *  SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 *  INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
 *  CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
 *  ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
 *  POSSIBILITY OF SUCH DAMAGE.
 */

/**
 * @file
 *   This file implements the OpenThread platform abstraction for PSA.
 *
 */

#include <openthread-core-config.h>
#include <openthread/error.h>
#include <openthread/platform/crypto.h>

#if OPENTHREAD_CONFIG_CRYPTO_LIB == OPENTHREAD_CONFIG_CRYPTO_LIB_PSA
#include "ieee802154mac.h"
#include "security_manager.h"
#include <stdint.h>
#include <string.h>
#include "common/debug.hpp"
#include "utils/code_utils.h"

#include "em_device.h"
#include <mbedtls/version.h>
#if (MBEDTLS_VERSION_NUMBER >= 0x04000000)
#include <mbedtls/pk.h>
#include <psa/crypto.h>
#else
#include <mbedtls/ecdsa.h>
#include <mbedtls/ecp.h>
#include <mbedtls/md.h>
#include <mbedtls/pk.h>
#endif
#include "platform-efr32.h"
#include "sl_memory_manager.h"
#include "sl_psa_crypto.h"
#include "sl_status.h"
#include "sli_psa_crypto.h"
#include <mbedtls/platform_util.h>
#include "mbedtls/psa_util.h"

#define MAX_HMAC_KEY_SIZE (32)

// Buffer size for exporting an IKM key (80 bytes is the maximum size for a SHA-256 key).
#define HKDF_IKM_EXPORT_BUFFER_BYTES (80)

#if !defined(_SILICON_LABS_32B_SERIES_3)
static psa_status_t reImportUnwrapped(const otCryptoKey *aKey, otCryptoKeyRef *aHmacKeyRef);
#endif

static inline otCryptoKeyRef getHmacKeyRef(const otCryptoKey *aKey)
{
    otCryptoKeyRef keyRef = PSA_KEY_ID_NULL;

#if defined(_SILICON_LABS_32B_SERIES_3)
    keyRef = aKey->mKeyRef;
#else
    psa_status_t status = reImportUnwrapped(aKey, &keyRef);
    if (status != PSA_SUCCESS)
    {
        keyRef = PSA_KEY_ID_NULL; // Return invalid key on error
    }
#endif

    return keyRef;
}

sl_status_t sli_ot_crypto_context_init(otCryptoContext *aContext, size_t aContextSize)
{
    sl_status_t status = SL_STATUS_OK;

    otEXPECT_ACTION((aContext != NULL), status = SL_STATUS_INVALID_PARAMETER);

#if OPENTHREAD_CONFIG_CRYPTO_PLATFORM_ALLOCS_CONTEXT
    if (aContext->mContext == NULL)
    {
        status = sl_memory_alloc_advanced(aContextSize,
                                          SL_MEMORY_BLOCK_ALIGN_8_BYTES,
                                          BLOCK_TYPE_SHORT_TERM,
                                          &aContext->mContext);
        otEXPECT(status == SL_STATUS_OK);
        aContext->mContextSize = (uint16_t)aContextSize;
    }
#else
    otEXPECT_ACTION((aContext->mContext != NULL), status = SL_STATUS_INVALID_PARAMETER);
#endif

    otEXPECT_ACTION(((size_t)aContext->mContextSize >= aContextSize), status = SL_STATUS_WOULD_OVERFLOW);
    memset(aContext->mContext, 0, aContextSize);

exit:
    return status;
}

sl_status_t sli_ot_crypto_context_deinit(otCryptoContext *aContext)
{
    sl_status_t status = SL_STATUS_OK;

    otEXPECT_ACTION((aContext != NULL), status = SL_STATUS_INVALID_PARAMETER);
    otEXPECT_ACTION((aContext->mContext != NULL), status = SL_STATUS_INVALID_PARAMETER);

    // Use a compiler-resistant scrub; plain memset() is subject to dead-store elimination.
    mbedtls_platform_zeroize(aContext->mContext, aContext->mContextSize);

#if OPENTHREAD_CONFIG_CRYPTO_PLATFORM_ALLOCS_CONTEXT
    sl_free(aContext->mContext);
    aContext->mContext     = NULL;
    aContext->mContextSize = 0;
#endif

exit:
    return status;
}

// Helper function to convert otCryptoKeyType to psa_key_type_t
static psa_key_type_t getPsaKeyType(otCryptoKeyType aKeyType)
{
    psa_key_type_t aPsaKeyType = 0;

    switch (aKeyType)
    {
    case OT_CRYPTO_KEY_TYPE_RAW:
        aPsaKeyType = PSA_KEY_TYPE_RAW_DATA;
        break;

    case OT_CRYPTO_KEY_TYPE_AES:
        aPsaKeyType = PSA_KEY_TYPE_AES;
        break;

    case OT_CRYPTO_KEY_TYPE_HMAC:
        aPsaKeyType = PSA_KEY_TYPE_HMAC;
        break;

    case OT_CRYPTO_KEY_TYPE_ECDSA:
        aPsaKeyType = PSA_KEY_TYPE_ECC_KEY_PAIR(PSA_ECC_FAMILY_SECP_R1);
        break;

    case OT_CRYPTO_KEY_TYPE_DERIVE:
        aPsaKeyType = PSA_KEY_TYPE_DERIVE;
        break;
    }

    return aPsaKeyType;
}

// Helper function to convert aKeyAlgorithm to psa_algorithm_t
static psa_algorithm_t getPsaAlgorithm(otCryptoKeyAlgorithm aKeyAlgorithm)
{
    psa_algorithm_t aPsaKeyAlgorithm = 0;

    switch (aKeyAlgorithm)
    {
    case OT_CRYPTO_KEY_ALG_VENDOR:
        aPsaKeyAlgorithm = PSA_ALG_VENDOR_FLAG;
        break;

    case OT_CRYPTO_KEY_ALG_AES_ECB:
        aPsaKeyAlgorithm = PSA_ALG_ECB_NO_PADDING;
        break;

    case OT_CRYPTO_KEY_ALG_HMAC_SHA_256:
        aPsaKeyAlgorithm = PSA_ALG_HMAC(PSA_ALG_SHA_256);
        break;

    case OT_CRYPTO_KEY_ALG_ECDSA:
        aPsaKeyAlgorithm = PSA_ALG_ECDSA(PSA_ALG_ANY_HASH);
        break;

    case OT_CRYPTO_KEY_ALG_HKDF_SHA256:
        aPsaKeyAlgorithm = PSA_ALG_HKDF(PSA_ALG_SHA_256);
        break;
    }

    return aPsaKeyAlgorithm;
}

// Helper function to convert aKeyUsage to psa_key_usage_t
static psa_key_usage_t getPsaKeyUsage(int aKeyUsage)
{
    psa_key_usage_t aPsaKeyUsage = 0;

    if (aKeyUsage & OT_CRYPTO_KEY_USAGE_EXPORT)
    {
        aPsaKeyUsage |= PSA_KEY_USAGE_EXPORT;
    }

    if (aKeyUsage & OT_CRYPTO_KEY_USAGE_ENCRYPT)
    {
        aPsaKeyUsage |= PSA_KEY_USAGE_ENCRYPT;
    }

    if (aKeyUsage & OT_CRYPTO_KEY_USAGE_DECRYPT)
    {
        aPsaKeyUsage |= PSA_KEY_USAGE_DECRYPT;
    }

    if (aKeyUsage & OT_CRYPTO_KEY_USAGE_SIGN_HASH)
    {
        aPsaKeyUsage |= PSA_KEY_USAGE_SIGN_HASH;
    }

    if (aKeyUsage & OT_CRYPTO_KEY_USAGE_VERIFY_HASH)
    {
        aPsaKeyUsage |= PSA_KEY_USAGE_VERIFY_HASH;
    }

    if (aKeyUsage & OT_CRYPTO_KEY_USAGE_DERIVE)
    {
        aPsaKeyUsage |= PSA_KEY_USAGE_DERIVE;
    }

    return aPsaKeyUsage;
}

// Helper function to convert otCryptoKeyStorage to psa_key_persistence_t
static psa_key_persistence_t getPsaKeyPersistence(otCryptoKeyStorage aKeyPersistence)
{
    psa_key_persistence_t aPsaKeyPersistence = 0;

    switch (aKeyPersistence)
    {
    case OT_CRYPTO_KEY_STORAGE_VOLATILE:
        aPsaKeyPersistence = PSA_KEY_PERSISTENCE_VOLATILE;
        break;

    case OT_CRYPTO_KEY_STORAGE_PERSISTENT:
        aPsaKeyPersistence = PSA_KEY_PERSISTENCE_DEFAULT;
        break;
    }

    return aPsaKeyPersistence;
}

// Helper function to map sl_status_t status codes to OpenThread error codes
static otError mapSlStatusToOtError(sl_status_t status)
{
    otError error = OT_ERROR_NONE;

    switch (status)
    {
    case SL_STATUS_OK:
        error = OT_ERROR_NONE;
        break;
    case SL_STATUS_INVALID_PARAMETER:
        error = OT_ERROR_INVALID_ARGS;
        break;
    case SL_STATUS_WOULD_OVERFLOW:
    case SL_STATUS_ALLOCATION_FAILED:
    case SL_STATUS_NO_MORE_RESOURCE:
        error = OT_ERROR_NO_BUFS;
        break;
    default:
        error = OT_ERROR_FAILED;
        break;
    }

    return error;
}

// Helper function to map psa_status_t status codes to OpenThread error codes
static otError mapPsaStatusToOtError(psa_status_t status)
{
    otError error = OT_ERROR_NONE;
    switch (status)
    {
    case PSA_SUCCESS:
        error = OT_ERROR_NONE;
        break;

    case PSA_ERROR_INVALID_ARGUMENT:
        error = OT_ERROR_INVALID_ARGS;
        break;

    case PSA_ERROR_DATA_INVALID:
        error = OT_ERROR_PARSE;
        break;

    case PSA_ERROR_NOT_SUPPORTED:
        error = OT_ERROR_NOT_IMPLEMENTED;
        break;

    case PSA_ERROR_ALREADY_EXISTS:
        error = OT_ERROR_ALREADY;
        break;

    case PSA_ERROR_BAD_STATE:
        error = OT_ERROR_INVALID_STATE;
        break;

    case PSA_ERROR_INVALID_HANDLE:
        error = OT_ERROR_NOT_FOUND;
        break;

    case PSA_ERROR_INSUFFICIENT_DATA:
    case PSA_ERROR_INSUFFICIENT_STORAGE:
    case PSA_ERROR_INSUFFICIENT_MEMORY:
    case PSA_ERROR_BUFFER_TOO_SMALL:
        error = OT_ERROR_NO_BUFS;
        break;

    case PSA_ERROR_INVALID_SIGNATURE:
    case PSA_ERROR_DATA_CORRUPT:
    case PSA_ERROR_CORRUPTION_DETECTED:
    case PSA_ERROR_NOT_PERMITTED:
    case PSA_ERROR_INSUFFICIENT_ENTROPY:
        error = OT_ERROR_SECURITY;
        break;

    case PSA_ERROR_COMMUNICATION_FAILURE:
        error = OT_ERROR_FAILED;
        break;

    default:
        error = OT_ERROR_FAILED;
        break;
    }

    return error;
}

static otError extractPrivateKeyFromDer(uint8_t *aPrivateKey, const uint8_t *aDer, uint8_t aDerLen)
{
    otError            error = OT_ERROR_NONE;
    mbedtls_pk_context pk;
#if (MBEDTLS_VERSION_NUMBER >= 0x04000000)
    mbedtls_svc_key_id_t keyId       = MBEDTLS_SVC_KEY_ID_INIT;
    psa_key_attributes_t attributes  = PSA_KEY_ATTRIBUTES_INIT;
    size_t               exportedLen = 0;
#else
    mbedtls_ecp_keypair *keyPair;
    int                  ret;
#endif

    mbedtls_pk_init(&pk);

#if (MBEDTLS_VERSION_NUMBER >= 0x04000000)
    otEXPECT_ACTION(mbedtls_pk_parse_key(&pk, aDer, aDerLen, NULL, 0) == 0, error = OT_ERROR_PARSE);
    otEXPECT_ACTION(mbedtls_pk_get_psa_attributes(&pk, PSA_KEY_USAGE_EXPORT, &attributes) == 0,
                    error = OT_ERROR_FAILED);
    otEXPECT_ACTION(mbedtls_pk_import_into_psa(&pk, &attributes, &keyId) == 0, error = OT_ERROR_FAILED);
    otEXPECT_ACTION(psa_export_key(keyId, aPrivateKey, SL_OPENTHREAD_ECDSA_PRIVATE_KEY_SIZE, &exportedLen)
                        == PSA_SUCCESS,
                    error = OT_ERROR_FAILED);
    otEXPECT_ACTION(exportedLen == SL_OPENTHREAD_ECDSA_PRIVATE_KEY_SIZE, error = OT_ERROR_FAILED);
#else
    otEXPECT_ACTION(mbedtls_pk_setup(&pk, mbedtls_pk_info_from_type(MBEDTLS_PK_ECKEY)) == 0, error = OT_ERROR_FAILED);

#if (MBEDTLS_VERSION_NUMBER >= 0x03000000)
    otEXPECT_ACTION(mbedtls_pk_parse_key(&pk, aDer, aDerLen, NULL, 0, mbedtls_psa_get_random, MBEDTLS_PSA_RANDOM_STATE)
                        == 0,
                    error = OT_ERROR_PARSE);
#else
    otEXPECT_ACTION(mbedtls_pk_parse_key(&pk, aDer, aDerLen, NULL, 0) == 0, error = OT_ERROR_PARSE);
#endif

    keyPair = mbedtls_pk_ec(pk);
#if (MBEDTLS_VERSION_NUMBER >= 0x03060000)
    {
        size_t olen = 0;
        ret         = mbedtls_ecp_write_key_ext(keyPair, &olen, aPrivateKey, SL_OPENTHREAD_ECDSA_PRIVATE_KEY_SIZE);
    }
#else
    ret = mbedtls_ecp_write_key(keyPair, aPrivateKey, SL_OPENTHREAD_ECDSA_PRIVATE_KEY_SIZE);
#endif
    otEXPECT_ACTION(ret == 0, error = OT_ERROR_FAILED);
#endif

exit:
#if (MBEDTLS_VERSION_NUMBER >= 0x04000000)
    if (!mbedtls_svc_key_id_is_null(keyId))
    {
        psa_destroy_key(keyId);
    }
    psa_reset_key_attributes(&attributes);
#endif
    mbedtls_pk_free(&pk);
    return error;
}

otError otPlatCryptoImportKey(otCryptoKeyRef      *aKeyId,
                              otCryptoKeyType      aKeyType,
                              otCryptoKeyAlgorithm aKeyAlgorithm,
                              int                  aKeyUsage,
                              otCryptoKeyStorage   aKeyPersistence,
                              const uint8_t       *aKey,
                              size_t               aKeyLen)
{
    otError      error = OT_ERROR_NONE;
    psa_status_t status;
    // Zero-init to avoid accidental use of uninitialized stack data if DER parsing fails.
    uint8_t         aPrivateKey[SL_OPENTHREAD_ECDSA_PRIVATE_KEY_SIZE] = {0};
    const uint8_t  *keyToImport                                       = aKey;
    size_t          keySize                                           = aKeyLen;
    psa_key_usage_t keyUsageMask                                      = 0;

    if (aKeyType == OT_CRYPTO_KEY_TYPE_ECDSA)
    {
        error = extractPrivateKeyFromDer(aPrivateKey, aKey, aKeyLen);
        // If DER parsing fails, do not attempt to import potentially invalid/uninitialized key material.
        otEXPECT(error == OT_ERROR_NONE);
        keyToImport = aPrivateKey;
        keySize     = SL_OPENTHREAD_ECDSA_PRIVATE_KEY_SIZE;
    }

#if defined(LPWAES_PRESENT) && (defined(KSU_PRESENT))
    bool is_aes_ecb_key = (aKeyType == OT_CRYPTO_KEY_TYPE_AES) && (aKeyAlgorithm == OT_CRYPTO_KEY_ALG_AES_ECB)
                          && ((aKeyUsage & OT_CRYPTO_KEY_USAGE_ENCRYPT) != 0)
                          && ((aKeyUsage & OT_CRYPTO_KEY_USAGE_DECRYPT) != 0);
    keyUsageMask = is_aes_ecb_key ? PSA_KEY_USAGE_COPY : 0;
#endif
    status = sl_sec_man_import_key(aKeyId,
                                   getPsaKeyType(aKeyType),
                                   getPsaAlgorithm(aKeyAlgorithm),
                                   getPsaKeyUsage(aKeyUsage) | keyUsageMask,
                                   getPsaKeyPersistence(aKeyPersistence),
                                   keyToImport,
                                   keySize);

    error = mapPsaStatusToOtError(status);

exit:
    // Scrub extracted private key bytes; plain memset() can be eliminated by the compiler.
    mbedtls_platform_zeroize(aPrivateKey, sizeof(aPrivateKey));
    return error;
}

otError otPlatCryptoExportKey(otCryptoKeyRef aKeyId, uint8_t *aBuffer, size_t aBufferLen, size_t *aKeyLen)
{
    otError      error = OT_ERROR_NONE;
    psa_status_t status;

    status = sl_sec_man_export_key(aKeyId, aBuffer, aBufferLen, aKeyLen);

    error = mapPsaStatusToOtError(status);

    return error;
}

otError otPlatCryptoDestroyKey(otCryptoKeyRef aKeyId)
{
    otError      error = OT_ERROR_NONE;
    psa_status_t status;

    status = sl_sec_man_destroy_key(aKeyId);

    error = mapPsaStatusToOtError(status);

    return error;
}

bool otPlatCryptoHasKey(otCryptoKeyRef aKeyRef)
{
    psa_key_attributes_t aAttr = PSA_KEY_ATTRIBUTES_INIT;

    return (sl_sec_man_get_key_attributes(aKeyRef, &aAttr) == PSA_SUCCESS);
}

// AES  Implementation
otError otPlatCryptoAesInit(otCryptoContext *aContext)
{
    otError     error = OT_ERROR_NONE;
    sl_status_t status;

    // PSA AES ECB stores `otCryptoKeyRef` (PSA key id) in `mContext`.
    status = sli_ot_crypto_context_init(aContext, sizeof(otCryptoKeyRef));
    otEXPECT_ACTION(status == SL_STATUS_OK, error = mapSlStatusToOtError(status));

    *(otCryptoKeyRef *)aContext->mContext = PSA_KEY_ID_NULL;

exit:
    return error;
}

otError otPlatCryptoAesSetKey(otCryptoContext *aContext, const otCryptoKey *aKey)
{
    otError         error   = OT_ERROR_NONE;
    otCryptoKeyRef *mKeyRef = NULL;

    otEXPECT_ACTION((aContext != NULL) && (aContext->mContext != NULL), error = OT_ERROR_INVALID_ARGS);

    mKeyRef  = (otCryptoKeyRef *)aContext->mContext;
    *mKeyRef = aKey->mKeyRef;

exit:
    return error;
}

otError otPlatCryptoAesEncrypt(otCryptoContext *aContext, const uint8_t *aInput, uint8_t *aOutput)
{
    otError         error = OT_ERROR_NONE;
    psa_status_t    status;
    otCryptoKeyRef *mKeyRef = NULL;

    otEXPECT_ACTION(((aContext != NULL) && (aContext->mContext != NULL) && (aOutput != NULL) && (aInput != NULL)),
                    error = OT_ERROR_INVALID_ARGS);
    mKeyRef = (otCryptoKeyRef *)aContext->mContext;
    status  = sl_sec_man_aes_encrypt(*mKeyRef, PSA_ALG_ECB_NO_PADDING, aInput, aOutput);

    error = mapPsaStatusToOtError(status);

exit:
    return error;
}

#if OPENTHREAD_CONFIG_CRYPTO_PLATFORM_CCM_ONE_SHOT_ENABLE

/* Mle::AesCcmAuthData = two Ip6::Address (2 * 16) + SecurityHeader (10) = 42 bytes,
 * enforced by static_assert in mle.hpp. */
#define OT_CCM_PAL_MLE_AUTH_DATA_SIZE 42u

/* Each OT message is a linked list of fixed-size Buffer nodes, each
 * OPENTHREAD_CONFIG_MESSAGE_BUFFER_SIZE bytes in total.  sizeof(otMessageBuffer)
 * is the per-node linkage overhead, leaving the remainder as usable data. */
#define OT_CCM_PAL_MSG_BUF_DATA_SIZE (OPENTHREAD_CONFIG_MESSAGE_BUFFER_SIZE - sizeof(otMessageBuffer))

/* AesEcb::kBlockSize = AesCcm::kMaxTagLength = 16 bytes. */
#define OT_CCM_PAL_MAX_CCM_TAG_SIZE 16u

/* IEEE 802.15.4 CCM* nonce length (AesCcm::Nonce). */
#define OT_CCM_PAL_MAX_NONCE_SIZE 13u

/* Worst-case flat [header|payload|tag] buffer needed by the fallback path below:
 *
 *   MAC : 127 bytes  (802.15.4 PHY limit; header + payload + tag combined).
 *
 *   MLE : OT_CCM_PAL_MLE_AUTH_DATA_SIZE                           =  42 bytes
 *         + OT_CCM_PAL_MSG_BUF_DATA_SIZE (128 - 4 = 124 on ARM32) = 124 bytes
 *         + OT_CCM_PAL_MAX_CCM_TAG_SIZE                           =  16 bytes
 *                                                                 = 182 bytes.
 *
 * 2 * OPENTHREAD_CONFIG_MESSAGE_BUFFER_SIZE = 256 > 182; scales automatically
 * if the buffer size is ever changed. */
#define OT_CCM_PAL_MAX_FRAME_SIZE (2u * OPENTHREAD_CONFIG_MESSAGE_BUFFER_SIZE)

otError otPlatCryptoAesCcmProcessOneShot(bool                            aEncrypt,
                                         const otPlatCryptoAesCcmConfig *aConfig,
                                         const uint8_t                  *aHeader,
                                         uint8_t                        *aData)
{
    otError      error = OT_ERROR_NONE;
    psa_status_t status;
    uint32_t     totalLength;
    bool         contiguous;
    uint8_t      nonce[OT_CCM_PAL_MAX_NONCE_SIZE];

    otEXPECT_ACTION(aConfig != NULL && aConfig->mNonce != NULL && aData != NULL, error = OT_ERROR_INVALID_ARGS);
    otEXPECT_ACTION(aConfig->mHeaderLength == 0 || aHeader != NULL, error = OT_ERROR_INVALID_ARGS);
    otEXPECT_ACTION(aConfig->mKey.mKey == NULL, error = OT_ERROR_INVALID_ARGS);
    otEXPECT_ACTION(aConfig->mNonceLength > 0 && aConfig->mNonceLength <= sizeof(nonce), error = OT_ERROR_INVALID_ARGS);

    totalLength = aConfig->mHeaderLength + aConfig->mPlainTextLength;
    contiguous  = (aData == aHeader + aConfig->mHeaderLength);

    /* sl_sec_man_aes_ccm_crypt takes a non-const nonce pointer. */
    memcpy(nonce, aConfig->mNonce, aConfig->mNonceLength);

    /* Contiguous [header|payload|tag] is the normal path (always true for MAC
     * frames). Non-contiguous is an edge-case fallback for API correctness. */
    if (contiguous)
    {
        /* aData is non-const and immediately follows the header in the same
         * buffer, so the frame base is aData - mHeaderLength (no const cast). */
        uint8_t *frame = aData - aConfig->mHeaderLength;

        status = sl_sec_man_aes_ccm_crypt(aConfig->mKey.mKeyRef,
                                          nonce,
                                          aEncrypt,
                                          frame,
                                          (uint16_t)aConfig->mHeaderLength,
                                          (uint16_t)totalLength,
                                          aConfig->mTagLength,
                                          frame);
        error  = mapPsaStatusToOtError(status);
        goto exit;
    }

    /* Fallback: aHeader and aData are non-contiguous.
     *
     * `otPlatCryptoAesCcmProcessOneShot` takes separate aHeader and aData
     * pointers and does not require them to be contiguous.
     * sl_sec_man_aes_ccm_crypt, however, requires a single flat
     * [header|payload|tag] buffer.  This path bridges that gap.
     *
     * Current OT stack: this path is unreachable in practice.
     *   - MAC frames always satisfy the contiguous check above.
     *   - MLE uses AesCcm::Engine::Process(Message&), which dispatches
     *     to ProcessOneShot (and hence this PAL) only when the entire
     *     security payload fits in the first message chunk.  On EFR32,
     *     OPENTHREAD_CONFIG_MESSAGE_BUFFER_SIZE = sizeof(void*) * 32
     *     = 128 bytes.  After Metadata overhead (~56 bytes) and the
     *     UDP/IPv6 reserved header (56 bytes), the first chunk for an
     *     MLE security payload is at most ~2 bytes, which is smaller
     *     than the minimum AES-CCM tag length (4 bytes).  The
     *     single-chunk check therefore never passes for MLE on this
     *     platform.
     *
     * This path is kept for API correctness and forward safety.  Without it,
     * a non-contiguous frame would silently fail authentication,
     * indistinguishable from a genuine MIC failure, dropping the link with
     * no diagnosable cause. */
    {
        uint8_t  tmpBuf[OT_CCM_PAL_MAX_FRAME_SIZE];
        uint32_t copyPayloadSize = aConfig->mPlainTextLength + (aEncrypt ? 0u : (uint32_t)aConfig->mTagLength);

        otEXPECT_ACTION(totalLength + aConfig->mTagLength <= sizeof(tmpBuf), error = OT_ERROR_NO_BUFS);

        if (aConfig->mHeaderLength > 0)
        {
            memcpy(tmpBuf, aHeader, aConfig->mHeaderLength);
        }
        memcpy(tmpBuf + aConfig->mHeaderLength, aData, copyPayloadSize);

        status = sl_sec_man_aes_ccm_crypt(aConfig->mKey.mKeyRef,
                                          nonce,
                                          aEncrypt,
                                          tmpBuf,
                                          (uint16_t)aConfig->mHeaderLength,
                                          (uint16_t)totalLength,
                                          aConfig->mTagLength,
                                          tmpBuf);
        error  = mapPsaStatusToOtError(status);
        otEXPECT(error == OT_ERROR_NONE);

        /* For encrypt: write back ciphertext and the appended tag.
         * For decrypt: write back plaintext only (tag is consumed). */
        memcpy(aData,
               tmpBuf + aConfig->mHeaderLength,
               aConfig->mPlainTextLength + (aEncrypt ? (uint32_t)aConfig->mTagLength : 0u));
    }

exit:
    return error;
}

#endif // OPENTHREAD_CONFIG_CRYPTO_PLATFORM_CCM_ONE_SHOT_ENABLE

otError otPlatCryptoAesFree(otCryptoContext *aContext)
{
    otError     error = OT_ERROR_NONE;
    sl_status_t status;

    status = sli_ot_crypto_context_deinit(aContext);
    otEXPECT_ACTION(status == SL_STATUS_OK, error = mapSlStatusToOtError(status));

exit:
    return error;
}

// HMAC implementations
otError otPlatCryptoHmacSha256Init(otCryptoContext *aContext)
{
    otError     error = OT_ERROR_NONE;
    sl_status_t status;
    size_t      contextSize;

    contextSize = sli_psa_context_get_size(SLI_PSA_CONTEXT_ENUM_NAME(psa_mac_operation_t));
    status      = sli_ot_crypto_context_init(aContext, contextSize);
    otEXPECT_ACTION(status == SL_STATUS_OK, error = mapSlStatusToOtError(status));

    *(psa_mac_operation_t *)aContext->mContext = psa_mac_operation_init();

exit:
    return error;
}

otError otPlatCryptoHmacSha256Deinit(otCryptoContext *aContext)
{
    otError      error = OT_ERROR_NONE;
    psa_status_t status;
    sl_status_t  slstatus = SL_STATUS_OK;

    otEXPECT_ACTION((aContext != NULL) && (aContext->mContext != NULL), error = OT_ERROR_INVALID_ARGS);

    status = sl_sec_man_hmac_deinit((psa_mac_operation_t *)aContext->mContext);
    error  = mapPsaStatusToOtError(status);

    slstatus = sli_ot_crypto_context_deinit(aContext);
    if (error == OT_ERROR_NONE)
    {
        otEXPECT_ACTION(slstatus == SL_STATUS_OK, error = mapSlStatusToOtError(slstatus));
    }

exit:
    return error;
}

#if !defined(_SILICON_LABS_32B_SERIES_3)
static psa_status_t reImportUnwrapped(const otCryptoKey *aKey, otCryptoKeyRef *aHmacKeyRef)
{
    psa_status_t status = PSA_SUCCESS;

#if defined(SEMAILBOX_PRESENT)
    uint8_t              hmacKeyBytes[MAX_HMAC_KEY_SIZE];
    size_t               key_size;
    psa_key_attributes_t key_attr = PSA_KEY_ATTRIBUTES_INIT;

    status = sl_sec_man_get_key_attributes(aKey->mKeyRef, &key_attr);

    otEXPECT(status == PSA_SUCCESS);

    status = sl_sec_man_export_key(aKey->mKeyRef, hmacKeyBytes, sizeof(hmacKeyBytes), &key_size);

    otEXPECT(status == PSA_SUCCESS);

    status = sl_sec_man_import_key(aHmacKeyRef,
                                   psa_get_key_type(&key_attr),
                                   psa_get_key_algorithm(&key_attr),
                                   psa_get_key_usage_flags(&key_attr),
                                   PSA_KEY_PERSISTENCE_VOLATILE,
                                   hmacKeyBytes,
                                   key_size);

    otEXPECT(status == PSA_SUCCESS);

exit:
    // Scrub plaintext HMAC/Network Key copy on all exit paths. Plain memset() is subject to
    // GCC dead-store elimination under -Os.
    mbedtls_platform_zeroize(hmacKeyBytes, sizeof(hmacKeyBytes));
#else
    *aHmacKeyRef = aKey->mKeyRef;
#endif
    return status;
}
#endif

otError otPlatCryptoHmacSha256Start(otCryptoContext *aContext, const otCryptoKey *aKey)
{
    otError              error         = OT_ERROR_NONE;
    psa_mac_operation_t *mMacOperation = (psa_mac_operation_t *)aContext->mContext;
    psa_status_t         status;
    otCryptoKeyRef       hmacKeyRef;

    hmacKeyRef = getHmacKeyRef(aKey);
    otEXPECT_ACTION(hmacKeyRef != PSA_KEY_ID_NULL, error = OT_ERROR_FAILED);

    status = sl_sec_man_hmac_start(mMacOperation, hmacKeyRef);
    error  = mapPsaStatusToOtError(status);

#if defined(SEMAILBOX_PRESENT) && !defined(_SILICON_LABS_32B_SERIES_3)
    sl_sec_man_destroy_key(hmacKeyRef);
#else
    hmacKeyRef = PSA_KEY_ID_NULL;
#endif

exit:
    return error;
}

otError otPlatCryptoHmacSha256Update(otCryptoContext *aContext, const void *aBuf, uint16_t aBufLength)
{
    otError              error         = OT_ERROR_NONE;
    psa_mac_operation_t *mMacOperation = (psa_mac_operation_t *)aContext->mContext;
    psa_status_t         status;

    status = sl_sec_man_hmac_update(mMacOperation, (const uint8_t *)aBuf, (size_t)aBufLength);

    error = mapPsaStatusToOtError(status);

    return error;
}

otError otPlatCryptoHmacSha256Finish(otCryptoContext *aContext, uint8_t *aBuf, size_t aBufLength)
{
    otError              error         = OT_ERROR_NONE;
    psa_mac_operation_t *mMacOperation = (psa_mac_operation_t *)aContext->mContext;
    psa_status_t         status;

    status = sl_sec_man_hmac_finish(mMacOperation, aBuf, aBufLength);

    error = mapPsaStatusToOtError(status);

    return error;
}

// SHA256 platform implementations
otError otPlatCryptoSha256Init(otCryptoContext *aContext)
{
    otError     error = OT_ERROR_NONE;
    sl_status_t status;
    size_t      contextSize;

    contextSize = sli_psa_context_get_size(SLI_PSA_CONTEXT_ENUM_NAME(psa_hash_operation_t));
    status      = sli_ot_crypto_context_init(aContext, contextSize);
    otEXPECT_ACTION(status == SL_STATUS_OK, error = mapSlStatusToOtError(status));

    *(psa_hash_operation_t *)aContext->mContext = sl_sec_man_hash_init();

exit:
    return error;
}

otError otPlatCryptoSha256Deinit(otCryptoContext *aContext)
{
    otError      error = OT_ERROR_NONE;
    psa_status_t status;
    sl_status_t  slstatus = SL_STATUS_OK;

    otEXPECT_ACTION((aContext != NULL) && (aContext->mContext != NULL), error = OT_ERROR_INVALID_ARGS);

    status = sl_sec_man_hash_deinit((psa_hash_operation_t *)aContext->mContext);
    error  = mapPsaStatusToOtError(status);

    slstatus = sli_ot_crypto_context_deinit(aContext);
    if (error == OT_ERROR_NONE)
    {
        otEXPECT_ACTION(slstatus == SL_STATUS_OK, error = mapSlStatusToOtError(slstatus));
    }

exit:
    return error;
}

otError otPlatCryptoSha256Start(otCryptoContext *aContext)
{
    otError      error = OT_ERROR_NONE;
    psa_status_t status;
    otEXPECT_ACTION((aContext != NULL), error = OT_ERROR_INVALID_ARGS);
    psa_hash_operation_t *ctx = (psa_hash_operation_t *)aContext->mContext;

    otEXPECT_ACTION((ctx != NULL), error = OT_ERROR_INVALID_ARGS);
    status = sl_sec_man_hash_start(ctx, PSA_ALG_SHA_256);
    error  = mapPsaStatusToOtError(status);

exit:
    return error;
}

otError otPlatCryptoSha256Update(otCryptoContext *aContext, const void *aBuf, uint16_t aBufLength)
{
    otError      error = OT_ERROR_NONE;
    psa_status_t status;
    otEXPECT_ACTION((aContext != NULL), error = OT_ERROR_INVALID_ARGS);
    psa_hash_operation_t *ctx = (psa_hash_operation_t *)aContext->mContext;

    otEXPECT_ACTION(((ctx != NULL) && (aBuf != NULL)), error = OT_ERROR_INVALID_ARGS);
    status = sl_sec_man_hash_update(ctx, (uint8_t *)aBuf, aBufLength);
    error  = mapPsaStatusToOtError(status);

exit:
    return error;
}

otError otPlatCryptoSha256Finish(otCryptoContext *aContext, uint8_t *aHash, uint16_t aHashSize)
{
    otError      error       = OT_ERROR_NONE;
    size_t       aHashLength = 0;
    psa_status_t status;
    otEXPECT_ACTION((aContext != NULL), error = OT_ERROR_INVALID_ARGS);
    psa_hash_operation_t *ctx = (psa_hash_operation_t *)aContext->mContext;

    otEXPECT_ACTION(((ctx != NULL) && (aHash != NULL)), error = OT_ERROR_INVALID_ARGS);
    status = sl_sec_man_hash_finish(ctx, aHash, aHashSize, &aHashLength);
    error  = mapPsaStatusToOtError(status);

exit:
    return error;
}

otError otPlatCryptoEcdsaGenerateAndImportKey(otCryptoKeyRef aKeyRef)
{
    otError      error      = OT_ERROR_NONE;
    size_t       aKeyLength = 256;
    psa_status_t status;

    status = sl_sec_man_generate_key(&aKeyRef,
                                     PSA_KEY_TYPE_ECC_KEY_PAIR(PSA_ECC_FAMILY_SECP_R1),
                                     PSA_ALG_ECDSA(PSA_ALG_ANY_HASH),
                                     (PSA_KEY_USAGE_SIGN_HASH | PSA_KEY_USAGE_VERIFY_HASH),
                                     PSA_KEY_LIFETIME_PERSISTENT,
                                     aKeyLength);

    error = mapPsaStatusToOtError(status);

    return error;
}

otError otPlatCryptoEcdsaExportPublicKey(otCryptoKeyRef aKeyRef, otPlatCryptoEcdsaPublicKey *aPublicKey)
{
    otError      error = OT_ERROR_NONE;
    size_t       aKeyLength;
    psa_status_t status;
    uint8_t      aByteArray[OT_CRYPTO_ECDSA_PUBLIC_KEY_SIZE + 1];

    otEXPECT_ACTION((aPublicKey != NULL), error = OT_ERROR_INVALID_ARGS);

    // Use byte array to get the public key because PSA adds a encoding header at the beginning of the array.
    // It is easier to export it to a byte array and copy only the public key to output array.
    status = sl_sec_man_export_public_key(aKeyRef, aByteArray, sizeof(aByteArray), &aKeyLength);
    otEXPECT_ACTION(status == PSA_SUCCESS, error = mapPsaStatusToOtError(status));

    memcpy(aPublicKey->m8, &aByteArray[1], OT_CRYPTO_ECDSA_PUBLIC_KEY_SIZE);

exit:
    return error;
}

otError otPlatCryptoEcdsaSignUsingKeyRef(otCryptoKeyRef                aKeyRef,
                                         const otPlatCryptoSha256Hash *aHash,
                                         otPlatCryptoEcdsaSignature   *aSignature)
{
    otError      error = OT_ERROR_NONE;
    size_t       aSignatureLength;
    psa_status_t status;
    bool         aIsHash = true;

    otEXPECT_ACTION(((aHash != NULL) && (aSignature != NULL)), error = OT_ERROR_INVALID_ARGS);

    status = sl_sec_man_sign(aKeyRef,
                             PSA_ALG_ECDSA(PSA_ALG_SHA_256),
                             aHash->m8,
                             sizeof(aHash->m8),
                             aSignature->m8,
                             sizeof(aSignature->m8),
                             &aSignatureLength,
                             aIsHash);

    error = mapPsaStatusToOtError(status);

exit:
    return error;
}

otError otPlatCryptoEcdsaVerifyUsingKeyRef(otCryptoKeyRef                    aKeyRef,
                                           const otPlatCryptoSha256Hash     *aHash,
                                           const otPlatCryptoEcdsaSignature *aSignature)
{
    otError      error = OT_ERROR_NONE;
    psa_status_t status;
    bool         aIsHash = true;

    otEXPECT_ACTION(((aHash != NULL) && (aSignature != NULL)), error = OT_ERROR_INVALID_ARGS);

    // Verify the signature.
    status = sl_sec_man_verify(aKeyRef,
                               PSA_ALG_ECDSA(PSA_ALG_SHA_256),
                               aHash->m8,
                               sizeof(aHash->m8),
                               aSignature->m8,
                               sizeof(aSignature->m8),
                               aIsHash);

    error = mapPsaStatusToOtError(status);

exit:
    return error;
}

otError otPlatCryptoPbkdf2GenerateKey(const uint8_t *aPassword,
                                      uint16_t       aPasswordLen,
                                      const uint8_t *aSalt,
                                      uint16_t       aSaltLen,
                                      uint32_t       aIterationCounter,
                                      uint16_t       aKeyLen,
                                      uint8_t       *aKey)
{
    otError      error = OT_ERROR_NONE;
    psa_status_t status;
    size_t       outSize;
    psa_key_id_t passwordKeyId = PSA_KEY_ID_NULL;
    psa_key_id_t saltKeyId     = PSA_KEY_ID_NULL;
    psa_key_id_t keyId         = PSA_KEY_ID_NULL;

    // Algorithm is PBKDF2-AES-CMAC-PRF-128
    psa_algorithm_t algo = PSA_ALG_PBKDF2_AES_CMAC_PRF_128;

    // Initialize key derivation
    psa_key_derivation_operation_t operation = psa_key_derivation_operation_init();
    status                                   = psa_key_derivation_setup(&operation, algo);
    otEXPECT_ACTION(status == PSA_SUCCESS, error = mapPsaStatusToOtError(status));

    // Set capacity
    status = psa_key_derivation_set_capacity(&operation, aKeyLen);
    otEXPECT_ACTION(status == PSA_SUCCESS, error = mapPsaStatusToOtError(status));

    // Set iteration count as cost
    status = psa_key_derivation_input_integer(&operation, PSA_KEY_DERIVATION_INPUT_COST, aIterationCounter);
    otEXPECT_ACTION(status == PSA_SUCCESS, error = mapPsaStatusToOtError(status));

    // Create salt as a key
    psa_key_attributes_t saltKeyAttr = psa_key_attributes_init();
    psa_set_key_usage_flags(&saltKeyAttr, PSA_KEY_USAGE_DERIVE);
    psa_set_key_type(&saltKeyAttr, PSA_KEY_TYPE_RAW_DATA);
    psa_set_key_algorithm(&saltKeyAttr, algo);

    status = psa_import_key(&saltKeyAttr, aSalt, aSaltLen, &saltKeyId);
    otEXPECT_ACTION(status == PSA_SUCCESS, error = mapPsaStatusToOtError(status));

    // Provide salt
    status = psa_key_derivation_input_key(&operation, PSA_KEY_DERIVATION_INPUT_SALT, saltKeyId);
    otEXPECT_ACTION(status == PSA_SUCCESS, error = mapPsaStatusToOtError(status));

    // Create key for password (key)
    psa_key_attributes_t passwordKeyAttr = psa_key_attributes_init();
    psa_set_key_usage_flags(&passwordKeyAttr, PSA_KEY_USAGE_DERIVE);
    psa_set_key_type(&passwordKeyAttr, PSA_KEY_TYPE_PASSWORD);
    psa_set_key_algorithm(&passwordKeyAttr, algo);

    status = psa_import_key(&passwordKeyAttr, aPassword, aPasswordLen, &passwordKeyId);
    otEXPECT_ACTION(status == PSA_SUCCESS, error = mapPsaStatusToOtError(status));

    // Provide password (key)
    status = psa_key_derivation_input_key(&operation, PSA_KEY_DERIVATION_INPUT_PASSWORD, passwordKeyId);
    otEXPECT_ACTION(status == PSA_SUCCESS, error = mapPsaStatusToOtError(status));

    // Configure output as a key
    psa_key_attributes_t keyAttrResult = psa_key_attributes_init();
    psa_set_key_bits(&keyAttrResult, (8 * aKeyLen));
    psa_set_key_usage_flags(&keyAttrResult, PSA_KEY_USAGE_EXPORT);
    psa_set_key_type(&keyAttrResult, PSA_KEY_TYPE_RAW_DATA);
    psa_set_key_algorithm(&keyAttrResult, PSA_ALG_CTR);

    status = psa_key_derivation_output_key(&keyAttrResult, &operation, &keyId);
    otEXPECT_ACTION(status == PSA_SUCCESS, error = mapPsaStatusToOtError(status));

    // Export output key
    status = psa_export_key(keyId, aKey, aKeyLen, &outSize);
    otEXPECT_ACTION(status == PSA_SUCCESS, error = mapPsaStatusToOtError(status));

exit:
    if (keyId != PSA_KEY_ID_NULL)
    {
        psa_destroy_key(keyId);
    }
    if (saltKeyId != PSA_KEY_ID_NULL)
    {
        psa_destroy_key(saltKeyId);
    }
    if (passwordKeyId != PSA_KEY_ID_NULL)
    {
        psa_destroy_key(passwordKeyId);
    }
    psa_key_derivation_abort(&operation);

    return error;
}

otError otPlatCryptoEcdsaVerify(const otPlatCryptoEcdsaPublicKey *aPublicKey,
                                const otPlatCryptoSha256Hash     *aHash,
                                const otPlatCryptoEcdsaSignature *aSignature)
{
    otError        error = OT_ERROR_NONE;
    psa_status_t   status;
    bool           aIsHash = true;
    uint8_t        aByteArray[OT_CRYPTO_ECDSA_PUBLIC_KEY_SIZE + 1];
    otCryptoKeyRef aKeyId;

    otEXPECT_ACTION(((aPublicKey != NULL) && (aHash != NULL) && (aSignature != NULL)), error = OT_ERROR_INVALID_ARGS);

    // Public key needs a extra byt of encoding header, which has a value of 0x04, to be included for PSA to validate
    // and process the publc key. Copy the key into a new temp array and append the encoding header to it.
    aByteArray[0] = 0x04;
    memcpy(&aByteArray[1], aPublicKey, OT_CRYPTO_ECDSA_PUBLIC_KEY_SIZE);

    // Import the public key into a temp slot.
    status = sl_sec_man_import_key(&aKeyId,
                                   PSA_KEY_TYPE_ECC_PUBLIC_KEY(PSA_ECC_FAMILY_SECP_R1),
                                   PSA_ALG_ECDSA(PSA_ALG_ANY_HASH),
                                   PSA_KEY_USAGE_VERIFY_HASH,
                                   PSA_KEY_PERSISTENCE_VOLATILE,
                                   aByteArray,
                                   OT_CRYPTO_ECDSA_PUBLIC_KEY_SIZE + 1); // To account for the padded byte.

    // Invalid peer public key is untrusted input, not a programming error.
    otEXPECT_ACTION(status == PSA_SUCCESS, error = OT_ERROR_INVALID_ARGS);

    // Verify the signature.
    status = sl_sec_man_verify(aKeyId,
                               PSA_ALG_ECDSA(PSA_ALG_SHA_256),
                               aHash->m8,
                               sizeof(aHash->m8),
                               aSignature->m8,
                               sizeof(aSignature->m8),
                               aIsHash);

    // Destroy the temp key (only reached when import succeeded).
    sl_sec_man_destroy_key(aKeyId);

    error = mapPsaStatusToOtError(status);

exit:
    return error;
}

otError otPlatCryptoHkdfInit(otCryptoContext *aContext)
{
    otError     error = OT_ERROR_NONE;
    sl_status_t status;
    size_t      contextSize;

    otEXPECT_ACTION(aContext != NULL, error = OT_ERROR_INVALID_ARGS);

    contextSize = sli_psa_context_get_size(SLI_PSA_CONTEXT_ENUM_NAME(psa_key_derivation_operation_t));
    status      = sli_ot_crypto_context_init(aContext, contextSize);
    otEXPECT_ACTION(status == SL_STATUS_OK, error = mapSlStatusToOtError(status));

exit:
    return error;
}

otError otPlatCryptoHkdfExtract(otCryptoContext   *aContext,
                                const uint8_t     *aSalt,
                                uint16_t           aSaltLength,
                                const otCryptoKey *aInputKey)
{
    otError                         error     = OT_ERROR_NONE;
    psa_status_t                    status    = PSA_SUCCESS;
    psa_key_derivation_operation_t *operation = NULL;
    otCryptoKeyRef                  keyRef    = PSA_KEY_ID_NULL;
    size_t                          keyLength = 0;
    uint8_t                         keyBuffer[HKDF_IKM_EXPORT_BUFFER_BYTES];
    psa_key_attributes_t            attributes = PSA_KEY_ATTRIBUTES_INIT;

    otEXPECT_ACTION(aContext != NULL, error = OT_ERROR_INVALID_ARGS);
    otEXPECT_ACTION(aContext->mContext != NULL, error = OT_ERROR_INVALID_ARGS);
    otEXPECT_ACTION(aInputKey != NULL, error = OT_ERROR_INVALID_ARGS);

    operation = (psa_key_derivation_operation_t *)aContext->mContext;

    status = sl_sec_man_export_key(aInputKey->mKeyRef, keyBuffer, sizeof(keyBuffer), &keyLength);
    otEXPECT_ACTION(status == PSA_SUCCESS, error = mapPsaStatusToOtError(status));

    psa_set_key_usage_flags(&attributes, getPsaKeyUsage(OT_CRYPTO_KEY_USAGE_DERIVE));
    psa_set_key_algorithm(&attributes, getPsaAlgorithm(OT_CRYPTO_KEY_ALG_HKDF_SHA256));
    psa_set_key_type(&attributes, getPsaKeyType(OT_CRYPTO_KEY_TYPE_DERIVE));
    psa_set_key_bits(&attributes, (8 * keyLength));
    psa_set_key_lifetime(&attributes, PSA_KEY_LIFETIME_VOLATILE);

    status = psa_import_key(&attributes, keyBuffer, keyLength, &keyRef);
    otEXPECT_ACTION(status == PSA_SUCCESS, error = mapPsaStatusToOtError(status));

    status = sl_sec_man_key_derivation_extract(operation, PSA_ALG_SHA_256, keyRef, aSalt, aSaltLength);
    otEXPECT_ACTION(status == PSA_SUCCESS, error = mapPsaStatusToOtError(status));

exit:
    psa_reset_key_attributes(&attributes);
    if (keyRef != PSA_KEY_ID_NULL)
    {
        psa_destroy_key(keyRef);
    }

    // Scrub exported IKM; plain memset() can be eliminated by the compiler.
    mbedtls_platform_zeroize(keyBuffer, sizeof(keyBuffer));

    return error;
}

otError otPlatCryptoHkdfExpand(otCryptoContext *aContext,
                               const uint8_t   *aInfo,
                               uint16_t         aInfoLength,
                               uint8_t         *aOutputKey,
                               uint16_t         aOutputKeyLength)
{
    otError                         error  = OT_ERROR_NONE;
    psa_status_t                    status = PSA_SUCCESS;
    psa_key_derivation_operation_t *operation;

    otEXPECT_ACTION(aContext != NULL, error = OT_ERROR_INVALID_ARGS);
    otEXPECT_ACTION(aContext->mContext != NULL, error = OT_ERROR_INVALID_ARGS);
    otEXPECT_ACTION(aOutputKey != NULL, error = OT_ERROR_INVALID_ARGS);
    otEXPECT_ACTION(aOutputKeyLength != 0, error = OT_ERROR_INVALID_ARGS);
    otEXPECT_ACTION(aInfo != NULL || aInfoLength == 0, error = OT_ERROR_INVALID_ARGS);

    operation = (psa_key_derivation_operation_t *)aContext->mContext;

    status = sl_sec_man_key_derivation_expand(operation, aInfo, aInfoLength, aOutputKey, aOutputKeyLength);
    otEXPECT_ACTION(status == PSA_SUCCESS, error = mapPsaStatusToOtError(status));

exit:
    return error;
}

otError otPlatCryptoHkdfDeinit(otCryptoContext *aContext)
{
    otError                         error = OT_ERROR_NONE;
    psa_status_t                    status;
    sl_status_t                     slstatus = SL_STATUS_OK;
    psa_key_derivation_operation_t *operation;

    otEXPECT_ACTION(aContext != NULL, error = OT_ERROR_INVALID_ARGS);
    otEXPECT_ACTION(aContext->mContext != NULL, error = OT_ERROR_INVALID_ARGS);

    operation = (psa_key_derivation_operation_t *)aContext->mContext;

    status = psa_key_derivation_abort(operation);
    otEXPECT_ACTION(status == PSA_SUCCESS, error = mapPsaStatusToOtError(status));

exit:
    slstatus = sli_ot_crypto_context_deinit(aContext);

    if (error == OT_ERROR_NONE && slstatus != SL_STATUS_OK)
    {
        // PSA abort already reported in `error', only override when abort succeeded.
        error = mapSlStatusToOtError(slstatus);
    }

    return error;
}

#endif // OPENTHREAD_CONFIG_CRYPTO_LIB == OPENTHREAD_CONFIG_CRYPTO_LIB_PSA
