-- PLATFORM_HYD-9652: migrate ECDHE before TLS/DTLS removal, and migrate TLS
-- family selections in the same script so selection checks see the source
-- project state (mbedtls_ecdhe_key_exchange requires mbedtls_tls).
-- ECDHE-RSA auto-migration remains deferred.
local changeset = {}

-- Capture source selections before any removals in this changeset.
local had_ecdhe = slc.is_selected('mbedtls_ecdhe_key_exchange')
local had_ecdsa = slc.is_provided('psa_crypto_ecdsa')
local had_tls = slc.is_selected('mbedtls_tls')
local had_tls_server = slc.is_selected('mbedtls_tls_server')
local had_dtls = slc.is_selected('mbedtls_dtls')

if had_ecdhe then
    table.insert(changeset, {
        ['component'] = 'mbedtls_ecdhe_key_exchange',
        ['action'] = 'remove',
        ['status'] = 'user_verification',
        ['description'] = 'Replaced the deprecated ECDHE component. Verify TLS '
            .. 'ciphersuites and any SL_MBEDTLS_KEY_EXCHANGE_* overrides; '
            .. 'source/API migration must be completed separately. ECDHE-RSA '
            .. 'is not auto-migrated yet.'
    })
    table.insert(changeset, {
        ['component'] = 'mbedtls_key_exchange_ecdhe_psk',
        ['action'] = 'add'
    })
    -- The old wrapper enabled ECDHE-ECDSA only when psa_crypto_ecdsa was provided.
    if had_ecdsa then
        table.insert(changeset, {
            ['component'] = 'mbedtls_key_exchange_ecdhe_ecdsa',
            ['action'] = 'add'
        })
    end
end

if had_tls then
    table.insert(changeset, {
        ['component'] = 'mbedtls_tls',
        ['action'] = 'remove',
        ['status'] = 'user_verification',
        ['description'] = 'Replaced the deprecated TLS client component with '
            .. 'the individual TLS 1.2, SSL client and peer-certificate '
            .. 'components. Verify the selected protocol, ciphersuites, '
            .. 'handshake hash and certificate configuration. Mbed TLS 4 '
            .. 'source/API migration must be completed separately.'
    })
    table.insert(changeset, {
        ['component'] = 'mbedtls_ssl_tls',
        ['action'] = 'add'
    })
    table.insert(changeset, {
        ['component'] = 'mbedtls_ssl_proto_tls12',
        ['action'] = 'add'
    })
    table.insert(changeset, {
        ['component'] = 'mbedtls_ssl_client',
        ['action'] = 'add'
    })
    table.insert(changeset, {
        ['component'] = 'mbedtls_ssl_keep_peer_certificate',
        ['action'] = 'add'
    })
    table.insert(changeset, {
        ['component'] = 'mbedtls_ssl_server_name_indication',
        ['action'] = 'add'
    })
end

if had_tls_server then
    table.insert(changeset, {
        ['component'] = 'mbedtls_tls_server',
        ['action'] = 'remove',
        ['status'] = 'automatic',
        ['description'] = 'Replaced the deprecated TLS server component with '
            .. 'mbedtls_ssl_server and restored SSL client and '
            .. 'peer-certificate support previously pulled in by mbedtls_tls. '
            .. 'Mbed TLS 4 source/API migration must be completed separately.'
    })
    table.insert(changeset, {
        ['component'] = 'mbedtls_ssl_server',
        ['action'] = 'add'
    })
    table.insert(changeset, {
        ['component'] = 'mbedtls_ssl_client',
        ['action'] = 'add'
    })
    table.insert(changeset, {
        ['component'] = 'mbedtls_ssl_keep_peer_certificate',
        ['action'] = 'add'
    })
end

if had_dtls then
    table.insert(changeset, {
        ['component'] = 'mbedtls_dtls',
        ['action'] = 'remove',
        ['status'] = 'user_verification',
        ['description'] = 'Replaced the deprecated DTLS component with the '
            .. 'individual DTLS protocol, anti-replay, hello-verification and '
            .. 'cookie components, and restored SSL client and '
            .. 'peer-certificate support previously pulled in by mbedtls_tls. '
            .. 'Verify client/server roles, ciphersuites and cookie '
            .. 'configuration. Mbed TLS 4 source/API migration must be '
            .. 'completed separately.'
    })
    table.insert(changeset, {
        ['component'] = 'mbedtls_ssl_proto_dtls',
        ['action'] = 'add'
    })
    table.insert(changeset, {
        ['component'] = 'mbedtls_ssl_dtls_anti_replay',
        ['action'] = 'add'
    })
    table.insert(changeset, {
        ['component'] = 'mbedtls_ssl_dtls_hello_verify',
        ['action'] = 'add'
    })
    table.insert(changeset, {
        ['component'] = 'mbedtls_ssl_cookie',
        ['action'] = 'add'
    })
    table.insert(changeset, {
        ['component'] = 'mbedtls_ssl_client',
        ['action'] = 'add'
    })
    table.insert(changeset, {
        ['component'] = 'mbedtls_ssl_keep_peer_certificate',
        ['action'] = 'add'
    })
end

return changeset
