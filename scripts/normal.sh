#!/bin/bash
echo "Sending normal traffic on can0. Press Ctrl+C to stop."
while true; do
	cansend can0 100#0A1B || exit 1
	cansend can0 200#11223344 || exit 1
	cansend can0 300#01 || exit 1
	sleep 0.1
done
