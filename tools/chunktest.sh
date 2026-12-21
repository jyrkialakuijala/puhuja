#!/bin/bash
# Chunk invariance (ideas 88 / 281): a text read whole and fed in pieces must give the same samples. Kennedy's last
# two paragraphs (English) and tests/finnish.txt, both voices, pieces of 1, 3, 7 and 64 bytes and two random-size
# streams (-chunk-seed: 1-16 bytes from the project's Rng). Plan-time state that depends on where the input was cut
# (the learned air scale, a word held back from the breath planner, 2026-11-11 / 11-25) shows up as a mismatch.
# Renders run in parallel; prints one line per case and fails on any mismatch (Finnish too since 2026-12-13).
#   tools/chunktest.sh [./puhuja]
BIN=${1:-$(dirname "$0")/../puhuja}
BIN=$(realpath "$BIN" 2>/dev/null || printf '%s' "$BIN")
cd "$(dirname "$0")/.." || exit 1
[ -x "$BIN" ] || { echo "chunktest: binary not executable: $BIN" >&2; exit 1; }
TMP=$(mktemp -d "${TMPDIR:-/tmp}/chunktest.XXXXXX") || exit 1
trap 'rm -rf "$TMP"' EXIT
RUN=(env PUHUJA_PARAMS=/dev/null PLAN_INVARIANT=1 SYNTH_DRAIN_SCALE=0.5 "$BIN" -r)
sed -n 13,15p kennedy.txt > "$TMP/en.txt"
cp tests/finnish.txt "$TMP/fi.txt"
CUTS=("" "-chunk 1" "-chunk 3" "-chunk 7" "-chunk 64" "-chunk-seed 1" "-chunk-seed 2")
for lang in en fi; do
  langflag=""; [ "$lang" = en ] && langflag="-en"
  for voice in "" "-female"; do
    for i in "${!CUTS[@]}"; do
      out="$TMP/$lang${voice:+-f}-$i.md5"
      raw="$TMP/$lang${voice:+-f}-$i.raw"
      read -r -a cut_args <<< "${CUTS[$i]}"
      (
        "${RUN[@]}" ${langflag:+"$langflag"} ${voice:+"$voice"} "${cut_args[@]}" < "$TMP/$lang.txt" > "$raw" \
          && [ -s "$raw" ] \
          && md5sum < "$raw" > "$out"
        rm -f "$raw"
      ) &
      # at most 14 renders at a time (the machine's background-process limit)
      while [ "$(jobs -rp | wc -l)" -ge 14 ]; do wait -n || true; done
    done
  done
done
wait
bad=0
for lang in en fi; do
  for voice in "" "-female"; do
    ref="$TMP/$lang${voice:+-f}-0.md5"
    for i in $(seq 1 $((${#CUTS[@]} - 1))); do
      cur="$TMP/$lang${voice:+-f}-$i.md5"
      if [ -s "$ref" ] && [ -s "$cur" ] && cmp -s "$ref" "$cur"; then r=ok
      else r=FAILED; bad=1; fi
      printf 'chunk invariance %s%s [%s]: %s\n' "$lang" "${voice:+ female}" "${CUTS[$i]}" "$r"
    done
  done
done
exit $bad
