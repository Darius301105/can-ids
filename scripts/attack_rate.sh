#!/bin/bash
echo "Sending a burst of ID 0x100 on can0."
for i in $(seq 300); do
	cansend can0 100#0A1B || exit 1
	sleep 0.005
done
echo "Done."
