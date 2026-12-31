#!/bin/bash
if ! ip link show can0 up 2>/dev/null | grep -q can0; then
	echo "can0 is down. Run: sudo ip link set can0 up type can bitrate 500000"
	exit 1
fi
echo "Sending normal traffic on can0. Press Ctrl+C to stop."
while true; do
	cansend can0 100#0A1B 2>/dev/null
	cansend can0 200#11223344 2>/dev/null
	cansend can0 300#01 2>/dev/null
	sleep 0.1
done
