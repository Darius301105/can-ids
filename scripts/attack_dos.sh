#!/bin/bash
echo "Flooding can0 with ID 0x000 for 5 seconds."
timeout 5 cangen can0 -g 0 -p 10 -I 000 -L 8 -D 0000000000000000
echo "Done."
