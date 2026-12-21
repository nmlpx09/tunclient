#!/bin/bash
# SPDX-License-Identifier: GPL-2.0
#
# tunclient - userspace encrypted UDP tunnel client
#
# Copyright (c) 2026 nlmpx09 <nmlpx09@duck.com>

set -exu

REMOTE_IP=
REMOTE_PORT=69

TUN_DEVICE=tun0
TUN_IP=10.0.3.2
TUN_MTU=1444

TUN_TABLE=51821
TUN_FWMARK=0x6e74

BIN_NAME=tun0
PID_FILE=/run/$BIN_NAME.pid

KEYS_FILE=/etc/tunnel/keys

function get_lan_subnets {
    ip -o route show scope link | awk -v tundev="$TUN_DEVICE" '$3 != "lo" && $3 != tundev {print $1}'
}

function check_sudo {
    if [ $EUID -ne 0 ]; then
        echo "run on sudo"
        exit 1
    fi
}

function check_interface {
    ip link show $TUN_DEVICE &> /dev/null || return 1
    return 0
}

function add_rules {
    ip tuntap add mode tun $TUN_DEVICE
    ip address add $TUN_IP/24 dev $TUN_DEVICE
    ip link set dev $TUN_DEVICE mtu $TUN_MTU
    ip link set dev $TUN_DEVICE up

    for subnet in $(get_lan_subnets); do
        ip rule add to "$subnet" table main priority 100 || :
    done

    ip route add default dev "$TUN_DEVICE" table "$TUN_TABLE" || return 1
    ip rule add not fwmark "$TUN_FWMARK" table "$TUN_TABLE" priority 200 || return 1
}

function remove_rules {
    ip rule del not fwmark "$TUN_FWMARK" table "$TUN_TABLE" priority 200 || :
    ip route del default dev "$TUN_DEVICE" table "$TUN_TABLE" || :
    for subnet in $(get_lan_subnets); do
        ip rule del to "$subnet" table main priority 100 || :
    done
    ip link delete $TUN_DEVICE
}

function check_vars {
    local empty_vars=()

    [[ -z $REMOTE_IP ]]    && empty_vars+=(REMOTE_IP)
    [[ -z $REMOTE_PORT ]]  && empty_vars+=(REMOTE_PORT)
    [[ -z $TUN_DEVICE ]]   && empty_vars+=(TUN_DEVICE)
    [[ -z $TUN_IP ]]       && empty_vars+=(TUN_IP)
    [[ -z $TUN_MTU ]]      && empty_vars+=(TUN_MTU)
    [[ -z $KEYS_FILE ]]    && empty_vars+=(KEYS_FILE)
    [[ -z $TUN_TABLE ]]    && empty_vars+=(TUN_TABLE)
    [[ -z $TUN_FWMARK ]]   && empty_vars+=(TUN_FWMARK)

    if [[ ${#empty_vars[@]} -gt 0 ]]; then
        echo "empty vars: ${empty_vars[*]}"
        exit 1
    fi
}

check_sudo
check_vars

case $1 in
    "c")

        check_interface && echo "interface $TUN_DEVICE exists" && exit 1

        add_rules

        export REMOTE_IP=$REMOTE_IP
        export REMOTE_PORT=$REMOTE_PORT
        export TUN_DEVICE=$TUN_DEVICE
        export TUN_MTU=$TUN_MTU
        export KEYS_FILE=$KEYS_FILE

        start-stop-daemon --start --background \
            --make-pidfile --pidfile $PID_FILE \
            --nicelevel -15 \
            --exec /usr/bin/$BIN_NAME

        sleep 1

        if [ ! -f $PID_FILE ] || ! ps -p `cat $PID_FILE` > /dev/null ; then
            echo "tun not start"
            remove_rules
            exit 1
        fi
        ;;

    "d")
        ! check_interface && echo "interface $TUN_DEVICE not exists" && exit 1

        start-stop-daemon --stop --signal 2 \
            --pidfile $PID_FILE --remove-pidfile || :

        remove_rules || :
        ;;
    *)
        echo "Usage: $0 {c|d}"
        ;;
esac
