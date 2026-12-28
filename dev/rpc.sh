#!/bin/bash
# rpc.sh METHOD ['{"param":…}']: ask vphoned in the running boot (its methods: ~/vphone-linux/vphone-cli-2.13.4/Research/vphoned_http_api.md)
cd ~/ios-native; B=${2:-"{}"}; curl -sS -m ${T:-10} --unix-socket "${IOSRUN_DEVICE:-devices/duo}"/vsock.1339 -H 'Content-Type: application/json' -d "{\"method\":\"$1\",\"params\":$B}" http://localhost/v1/rpc; echo
