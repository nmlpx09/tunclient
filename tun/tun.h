// SPDX-License-Identifier: GPL-2.0
/*
 * tunclient - userspace encrypted UDP tunnel client
 *
 * Copyright (c) 2026 nlmpx09 <nmlpx09@duck.com>
 */

#pragma once

#include <types.h>

#include <cstdint>
#include <expected>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <system_error>

namespace NTun {

struct TTun {
public:
    TTun(std::size_t maxBufferSize);
    TTun(const TTun&) = delete;
    TTun(TTun&&) = delete;
    TTun& operator=(const TTun&) = delete;
    TTun& operator=(TTun&&) = delete;
    ~TTun();

    std::error_code Init(const std::string& deviceName) noexcept;
    std::int32_t GetFd() const;

    std::error_code Write(TBufferView buffer) const noexcept;

    std::expected<std::optional<TBufferView>, std::error_code> Read() noexcept;

private:
    std::int32_t Fd = -1;
    std::size_t MaxReadSize = 0;
    TBuffer Buffer;
};

using TTunPtr = std::shared_ptr<TTun>;

}
