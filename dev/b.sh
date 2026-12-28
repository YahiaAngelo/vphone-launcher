#!/bin/sh
cd ~/ios-native && ninja -C build 2>&1 | grep -E 'error|FAILED' | head -20
