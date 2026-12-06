#!/usr/bin/env bash
# Builds one simulator binary per predictor configuration listed in
# Utils/Predictor_Sizes.csv. Binaries are written to simulator/build/ and named
# after the predictor and its configuration, for example:
#   bimodal_256B_idx10
#   gshare_1KiB_idx12_hist6
#   tage-sc-l_default
#
# Builds run one at a time because they all share simulator/cbp and simulator/lib.

set -euo pipefail

SIM_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CSV="$SIM_DIR/../Utils/Predictor_Sizes.csv"
BUILD_DIR="$SIM_DIR/build"

mkdir -p "$BUILD_DIR"
cd "$SIM_DIR"

build() {
    local name="$1"
    shift
    echo "==> $name"
    make "$@"
    cp cbp "$BUILD_DIR/$name"
}

build tage-sc-l_default PREDICTOR=tage-sc-l

# CSV columns (after the two header rows):
#   1 size, 2 bimodal index bits,
#   3 gshare index bits, 4 gshare history bits,
#   5 bi-mode index bits, 6 bi-mode history bits,
#   7 perceptron index bits, 8 perceptron history bits
# Spaces and CR characters are stripped so the padding in the CSV is ignored.
tail -n +3 "$CSV" | tr -d ' \r' | while IFS=, read -r size bm_idx gs_idx gs_hist bi_idx bi_hist pc_idx pc_hist _; do
    [[ -z "$size" ]] && continue

    build "bimodal_${size}_idx${bm_idx}" \
        PREDICTOR=bimodal INDEX_BITS="$bm_idx"

    build "gshare_${size}_idx${gs_idx}_hist${gs_hist}" \
        PREDICTOR=gshare INDEX_BITS="$gs_idx" HISTORY_LENGTH="$gs_hist"

    build "bi-mode_${size}_idx${bi_idx}_hist${bi_hist}" \
        PREDICTOR=bi-mode INDEX_BITS="$bi_idx" HISTORY_LENGTH="$bi_hist"

    build "perceptron_${size}_idx${pc_idx}_hist${pc_hist}" \
        PREDICTOR=perceptron INDEX_BITS="$pc_idx" HISTORY_LENGTH="$pc_hist"
done

echo "Built $(ls "$BUILD_DIR" | wc -l) binaries in $BUILD_DIR"
