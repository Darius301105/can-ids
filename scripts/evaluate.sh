#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."

car=${1:-impala}
base=https://bitbucket.org/brooke-lampe/can-train-and-test/raw/2d293b6d0439c9a3d73c2e24b57943f9a6032162
known=test_01_known_vehicle_known_attack
unknown=test_03_known_vehicle_unknown_attack

case "$car" in
impala)
	set_dir=set_01
	learn=attack-free-1.csv
	clean=attack-free-2.csv
	run=3
	known_attacks="DoS force-neutral rpm standstill"
	unknown_attacks="double fuzzing interval speed systematic triple"
	;;
silverado)
	set_dir=set_03
	learn=attack-free-3.csv
	clean=attack-free-4.csv
	run=1
	known_attacks="DoS double force-neutral fuzzing triple"
	unknown_attacks="interval rpm speed standstill systematic"
	;;
*)
	echo "Usage: $0 [impala|silverado]"
	exit 1
	;;
esac

files=("train_01/$learn" "train_01/$clean")
for attack in $known_attacks; do
	files+=("$known/$attack-$run.csv")
done
for attack in $unknown_attacks; do
	files+=("$unknown/$attack-$run.csv")
done

data=data/$car
output=results/$car.csv
mkdir -p "$data" results build
captures=()
pids=()
for file in "${files[@]}"; do
	name=$(basename "$file")
	if [ ! -f "$data/$name" ]; then
		echo "Downloading $name"
		(curl -fsSL --retry 3 -o "$data/$name.part" "$base/$set_dir/$file" && mv "$data/$name.part" "$data/$name") &
		pids+=($!)
	fi
	if [ "$name" != "$learn" ]; then
		captures+=("$data/$name")
	fi
done
for pid in "${pids[@]}"; do
	wait "$pid"
done

gcc -O2 -Wall -Isrc tools/evaluate.c src/detector.c -lm -o build/evaluate
build/evaluate "$data/$learn" "${captures[@]}" > "$output"
awk -F, '{ printf "%-22s %15s %17s %15s %20s\n", $1, $2, $3, $4, $5 }' "$output"
echo "Full results: $output"
