#!/bin/bash
#
# Renders one shard of the regression scenes with the build under test (head) once, and with
# each older build twice, and compares head with each older build.
#
# Usage:  regression-shard.sh <head program> <shard> <output folder> <name>=<program>...
#
#   shard          a file with the names of the shard's scenes, one per line
#                  (--regression-scenes), K/N for shard K of N in turn (--regression-shard),
#                  or all for every scene
#   name=program   an older build to compare with, such as previous=run-previous/bin/mandelbulber2
#
# Writes <output folder>/head, and <output folder>/<name>/before and <name>/comparison (with
# report.txt) for each older build. Exits with 0 when every scene of the shard passes every
# comparison, and 1 when one differs or the head build doesn't render all of them.
#
# Each render step may take at most RENDER_TIMEOUT (default 90m), so that a build that hangs
# on a scene fails the shard's scenes instead of holding the runner for hours.

set -u
timeout="${RENDER_TIMEOUT:-90m}"

# runs a render step and returns its exit code; reports when it was stopped by the time limit
render() {
	timeout --kill-after=1m "$timeout" "$@"
	local status=$?
	if [ $status -eq 124 ] || [ $status -eq 137 ]; then
		echo "::error::A render step ran longer than $timeout and was stopped: $*"
	fi
	return $status
}
head_program="$1"
shard="$2"
if [ "$shard" = all ]; then
	selection=()
elif [ -f "$shard" ]; then
	selection=(--regression-scenes "$shard")
	echo "Shard of $(grep -c . "$shard") scenes from $shard"
else
	selection=(--regression-shard "$shard")
fi
out="$(mkdir -p "$3" && cd "$3" && pwd)"
shift 3

status=0
echo "Shard ${shard##*/}: rendering with the head build"
render "$head_program" --nogui "${selection[@]}" --regression-once --regression-render "$out/head"
head_status=$?
# the comparisons still run, they show which scenes are missing
if [ $head_status -ne 0 ]; then
	echo "::error::The head build didn't render every scene (exit code $head_status)"
	status=1
fi

for pair in "$@"; do
	name="${pair%%=*}"
	program="${pair#*=}"
	echo "Shard ${shard##*/}: rendering with the $name build"
	# what an older build can't render is not the fault of head; the comparison reports it
	render "$program" --nogui "${selection[@]}" --regression-render "$out/$name/before"
	echo "Shard ${shard##*/}: comparing with the $name build"
	"$head_program" --nogui "${selection[@]}" \
		--regression-compare "$out/$name/before" "$out/head" --output "$out/$name/comparison" || status=1
done
exit $status
