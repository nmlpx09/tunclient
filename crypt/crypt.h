// SPDX-License-Identifier: GPL-2.0
/*
 * tunclient - userspace encrypted UDP tunnel client
 *
 * Copyright (c) 2026 nlmpx09 <nmlpx09@duck.com>
 */

#pragma once

#include <types.h>

#include <openssl/evp.h>

#include <cstdint>
#include <memory>
#include <string>
#include <system_error>

namespace NCrypt {

struct TCrypt {
public:
    TCrypt() = default;
    TCrypt(const TCrypt&) = delete;
    TCrypt(TCrypt&&) = delete;
    TCrypt& operator=(const TCrypt&) = delete;
    TCrypt& operator=(TCrypt&&) = delete;
    ~TCrypt();

    std::error_code Init(const std::string& key);

    TBufferView Encrypt(TBufferView buffer) noexcept;

    TBufferView Decrypt(TBufferView buffer) noexcept;

private:
    using TCipherCtxPtr = std::unique_ptr<EVP_CIPHER_CTX, decltype(&EVP_CIPHER_CTX_free)>;

    TCipherCtxPtr EncCtx = TCipherCtxPtr{EVP_CIPHER_CTX_new(), &EVP_CIPHER_CTX_free};
    TCipherCtxPtr DecCtx = TCipherCtxPtr{EVP_CIPHER_CTX_new(), &EVP_CIPHER_CTX_free};

    TBuffer EncBuffer;
    TBuffer DecBuffer;
};

using TCryptPtr = std::shared_ptr<TCrypt>;

}
