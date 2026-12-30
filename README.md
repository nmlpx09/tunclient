# tunclient

Userspace client implementation of the encrypted UDP tunnel — the userspace counterpart to the kernel-module implementation in [tundriver](https://github.com/nmlpx09/tundriver).

Where `tundriver` implements the tunnel as a Linux kernel module (`tnet.ko`), this project implements the **client side entirely in userspace**: it creates a virtual TUN network interface and forwards IP traffic through an encrypted UDP connection to a remote server. No sessions, no handshakes — stateless and lightweight. No kernel module needs to be built or loaded on the client.

## How It Works

The client creates a virtual TUN network interface and forwards all IP traffic through an encrypted UDP connection to a remote server (the `tundriver` server). The server NATs outgoing traffic to the internet and relays responses back through the tunnel.

```
[ App on Client ] -> [ TUN ] -> [ encrypt (ChaCha20-Poly1305) ] -> [ UDP ] -> [ decrypt ] -> [ TUN ] -> [ Server NAT ] -> Internet
                                                                                                                    ^
                                                                                                                    |
[ App on Client ] <- [ TUN ] <- [ decrypt (ChaCha20-Poly1305) ] <- [ UDP ] <- [ encrypt ] <- [ TUN ] <- [ Server NAT ] <- Internet
```

Each encrypted packet format: `[IV(12)][tag(16)][ciphertext]`

The client runs two threads:
- **TX thread** — polls the TUN device, encrypts outgoing packets, sends via UDP
- **RX thread** — polls the UDP socket, decrypts incoming packets, writes to TUN

Only packets from the configured remote server IP:port are accepted.

## Features

- Authenticated encryption with random IV per packet (OpenSSL EVP)
- Authentication tag verifies packet integrity and authenticity
- TUN device with `IFF_NO_PI` — raw IP packets, no protocol header overhead
- Linux epoll-based I/O multiplexing
- Non-blocking UDP sockets
- Stateless — no sessions, handshakes, or connection state
- Pure userspace — no kernel module required on the client
- C++23 with `-O3` release builds
- Installable on Linux

## Requirements

- g++ 14.2.0+
- make
- libssl-dev (OpenSSL)

## Supported Systems

- Linux

## Build

```bash
make              # build client
make debug        # build with debug symbols
make clean        # remove build artifacts
```

## Install

### Linux

```bash
sudo make install_client   # install client to /usr/bin
sudo make uninstall        # remove
```

## Configuration

All configuration is done via environment variables:

| Variable       | Description                          |
|----------------|--------------------------------------|
| `TUN_DEVICE`   | TUN device name (e.g. `tun0`)       |
| `TUN_MTU`      | MTU size, max 1444                   |
| `REMOTE_IP`    | Server IP address                    |
| `REMOTE_PORT`  | Server UDP port                      |
| `KEYS_FILE`    | Path to file with the shared passphrase |

### Keys File

The keys file must contain the shared passphrase on the first line. The 256-bit
ChaCha20 key is derived from it as `SHA256(passphrase)` (the full 32-byte digest),
matching the `tundriver` server, so the same string is used on both sides:

```
<passphrase>
```

For example:

```bash
echo 'mysecretkey' > /etc/tunnel/keys
chmod 0600 /etc/tunnel/keys
```

Use the same passphrase on the client and the server (`options tnet key=...`
in `tnet.conf`).

## Usage

Before running, edit the variables in `client.sh` (set `REMOTE_IP`, ports, etc.).

### Start

```bash
sudo tun c
```

### Stop

```bash
sudo tun d
```

## Architecture

```
.
├── main.cpp    # Client entry point
├── client.sh   # Shell script
├── crypt/      # encryption/decryption (OpenSSL EVP)
├── log/        # Syslog logging
├── poll/       # epoll-based I/O multiplexing
├── socket/     # UDP socket handling
├── tun/        # TUN device interface (IFF_NO_PI)
├── utils/      # Utility functions (IPv4 validation, config, key loading)
├── configs.h   # Compile-time constants
├── errors.h    # Error codes and category
├── types.h     # Common types (TBuffer, TBufferView, TConf)
```

## License

This project is licensed under the [GNU General Public License v2](LICENSE).
