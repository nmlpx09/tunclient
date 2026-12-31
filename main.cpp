// SPDX-License-Identifier: GPL-2.0
/*
 * tunclient - userspace encrypted UDP tunnel client
 *
 * Copyright (c) 2026 nlmpx09 <nmlpx09@duck.com>
 */

#include <configs.h>
#include <crypt/crypt.h>
#include <socket/socket.h>
#include <log/syslog.h>
#include <poll/poll.h>
#include <tun/tun.h>
#include <utils/utils.h>

#include <atomic>
#include <algorithm>
#include <csignal>
#include <memory>
#include <thread>

namespace {
    std::atomic_int signalStatus = 0;
}

void SignalHandler(int signal) {
    signalStatus.store(signal);
}

void tx(
    NLog::TLogPtr log,
    NPoll::TPollPtr poll,
    NTun::TTunPtr tun,
    NSocket::TSocketPtr socket,
    NCrypt::TCryptPtr crypt,
    TConf conf
) noexcept {
    while(!signalStatus.load()) {
        const auto result = poll->Wait();
        if (!result) {
            log->LogError("tun poll exit");
            signalStatus.store(1);
            break;
        } else if(!result.value()) {
            continue;
        }
        while(!signalStatus) {
            const auto result = tun->Read();
            if (!result) {
                log->LogErrorCode(result.error());
                break;
            }
            if (!result.value()) {
                break;
            }
            const auto buffer = result.value().value();
            if (buffer.empty()) {
                break;
            } else if (!NUtils::ValidIpv4Packet(buffer)) {
                log->LogError("not valid ipv4 packet");
                continue;
            }
            const auto encrBuffer = crypt->Encrypt(buffer);
            if (encrBuffer.empty()) {
                log->LogError("encrypt error");
                continue;
            }
            if (auto ec = socket->Write(encrBuffer, conf.RemoteIp, conf.RemotePort); ec) {
                log->LogErrorCode(ec);
            }
        }
    }
}

void rx(
    NLog::TLogPtr log,
    NPoll::TPollPtr poll,
    NTun::TTunPtr tun,
    NSocket::TSocketPtr socket,
    NCrypt::TCryptPtr crypt,
    TConf conf
) noexcept {
    while(!signalStatus.load()) {
        const auto result = poll->Wait();
        if (!result) {
            log->LogError("socket poll exit");
            signalStatus.store(1);
            break;
        } else if(!result.value()) {
            continue;
        }
        while(!signalStatus) {
            const auto result = socket->Read();
            if (!result) {
                log->LogErrorCode(result.error());
                break;
            }
            if (!result.value()) {
                break;
            }
            const auto [buffer, ip, port] = result.value().value();
            if (buffer.empty()) {
                continue;
            } else if (conf.RemoteIp != ip || conf.RemotePort != port) {
                continue;
            }
            const auto decrBuffer = crypt->Decrypt(buffer);
            if (decrBuffer.empty()) {
                log->LogError("decrypt error");
                continue;

            }
            if (!NUtils::ValidIpv4Packet(decrBuffer)) {
                log->LogError("not valid ipv4 packet");
                continue;
            }
            if (auto ec = tun->Write(decrBuffer); ec) {
                log->LogErrorCode(ec);
            }
        }
    }
}

int main() {
    const auto log = std::make_shared<const NLog::TLog>();
    try {
        const auto& [ec, conf] = NUtils::GetConf();

        if (ec) {
            log->LogErrorCode(ec);
            return 1;
        }

        const auto tun = std::make_shared<NTun::TTun>(MAX_DATA_SIZE);

        if (auto ec = tun->Init(conf.TunDevice); ec) {
            log->LogErrorCode(ec);
            return 2;
        }

        const auto socket = std::make_shared<NSocket::TSocket>(MAX_DATA_SIZE);

        if (auto ec = socket->Init(0, 0); ec) {
            log->LogErrorCode(ec);
            return 3;
        }

        auto pollTun = std::make_unique<NPoll::TPoll>(MAX_POLL_TIMEOUT_MS);

        if (auto ec = pollTun->Init(); ec) {
            log->LogErrorCode(ec);
            return 4;
        }

        if (auto ec = pollTun->RegisterFd(tun->GetFd()); ec) {
            log->LogErrorCode(ec);
            return 5;
        }

        auto pollSocket = std::make_unique<NPoll::TPoll>(MAX_POLL_TIMEOUT_MS);

        if (auto ec = pollSocket->Init(); ec) {
            log->LogErrorCode(ec);
            return 6;
        }

        if (auto ec = pollSocket->RegisterFd(socket->GetFd()); ec) {
            log->LogErrorCode(ec);
            return 7;
        }

        auto key = NUtils::LoadKey(conf.KeysFile);

        if (!key) {
            log->LogError("failed load key");
            return 8;
        }

        NCrypt::TCryptPtr encrypt = std::make_unique<NCrypt::TCrypt>();

        if (auto ec = encrypt->Init(key.value()); ec) {
            log->LogErrorCode(ec);
            return 9;
        }

        NCrypt::TCryptPtr decrypt = std::make_unique<NCrypt::TCrypt>();

        if (auto ec = decrypt->Init(key.value()); ec) {
            log->LogErrorCode(ec);
            return 10;
        }

        std::fill(key->begin(), key->end(), 0);

        signal(SIGINT, SignalHandler);
        signal(SIGTERM, SignalHandler);

        std::thread tTx(tx, log, std::move(pollTun), tun, socket, std::move(encrypt), conf);
        std::thread tRx(rx, log, std::move(pollSocket), tun, socket, std::move(decrypt), conf);

        log->LogInfo("run client");

        tTx.join();
        tRx.join();

        log->LogInfo("stop client");
    } catch(const std::exception& exc) {
        log->LogError(exc.what());
        return 11;
    }
}
