#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."

commit=2d293b6d0439c9a3d73c2e24b57943f9a6032162
base="https://bitbucket.org/brooke-lampe/can-train-and-test/raw/$commit/set_01"
known=test_01_known_vehicle_known_attack
unknown=test_03_known_vehicle_unknown_attack
files=(
	train_01/attack-free-1.csv
	train_01/attack-free-2.csv
	$known/DoS-3.csv
	$known/force-neutral-3.csv
	$known/rpm-3.csv
	$known/standstill-3.csv
	$unknown/double-3.csv
	$unknown/fuzzing-3.csv
	$unknown/interval-3.csv
	$unknown/speed-3.csv
	$unknown/systematic-3.csv
	$unknown/triple-3.csv
)

mkdir -p data results build
captures=()
pids=()
for file in "${files[@]}"; do
	name=$(basename "$file")
	if [ ! -f "data/$name" ]; then
		echo "Downloading $name"
		(curl -fsSL --retry 3 -o "data/$name.part" "$base/$file" && mv "data/$name.part" "data/$name") &
		pids+=($!)
	fi
	if [ "$name" != attack-free-1.csv ]; then
		captures+=("data/$name")
	fi
done
for pid in "${pids[@]}"; do
	wait "$pid"
done

gcc -O2 -Wall -Isrc tools/evaluate.c src/detector.c -lm -o build/evaluate
build/evaluate data/attack-free-1.csv "${captures[@]}" > results/evaluation.csv
awk -F, '{ printf "%-22s %15s %17s %15s %20s\n", $1, $2, $3, $4, $5 }' results/evaluation.csv
echo "Full results: results/evaluation.csv"
