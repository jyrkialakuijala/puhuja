CXX ?= g++
CXXFLAGS ?= -O3 -march=native -fno-math-errno -fno-signed-zeros -fno-trapping-math -ffp-contract=off -std=c++17 -Wall -Wextra  # no -ffast-math: it defines __FAST_MATH__, which lets glibc swap exp/log/pow in vectorized loops for libmvec, so an unrelated code change (an inert knob) changed the rounding and the chaotic folds made it a different waveform (review dsp.md, 2026-11-11); without it an inert edit is bit-identical, and -O3 is faster (1.34 vs 1.70 s)

# One object per source in obj/ (make -j compiles them in parallel); -MMD -MP writes obj/*.d with the headers and .inc
# files each source includes, so editing one rebuilds only the objects that include it. Every object depends on the
# Makefile, so a change of CXXFLAGS rebuilds all.
SRCS = main.cc puhuja.cc prosody.cc larynx.cc grid.cc block.cc string.cc folds.cc line.cc tract.cc english.cc langreader.cc lang_iberian.cc lang_russian.cc lang_ja.cc lang_zh.cc lang_arabic.cc lang_hindi.cc lang_bantu.cc lang_westafrican.cc lang_et.cc lang_la.cc
OBJS = $(SRCS:%.cc=obj/%.o)
ASAN_OBJS = $(SRCS:%.cc=obj-asan/%.o)

# Tests and measurements hear the voice alone, without the default room (main.cc, ROOM_LEVEL).
export ROOM_LEVEL ?= 0

# Most checks and the English table's builder run on tools that only the owner's working copy has (.gitignore lets a few
# into git); in a clone without them the target stops with a word about it. $(call local,FILE)
local = @test -e $(1) || { echo "make $@: $(1) is not in git, only in the owner's working copy; nothing was checked or made"; exit 1; }

puhuja: $(OBJS)
	$(CXX) $(CXXFLAGS) -o $@.new $(OBJS) && mv $@.new $@  # atomic: a running search keeps the old binary

obj/%.o: %.cc Makefile | obj
	$(CXX) $(CXXFLAGS) -MMD -MP -c -o $@ $<
obj obj-asan:
	mkdir -p $@
-include $(OBJS:.o=.d) $(ASAN_OBJS:.o=.d)

# Transmission-line tract prototype (line.h): sustained vowels from area functions.
linevowel: linevowel.cc line.cc line.h tract.cc tract.h string.cc string.h fastmath.h folds.cc folds.h rng.h params.h
	$(CXX) $(CXXFLAGS) -o $@ linevowel.cc line.cc tract.cc string.cc folds.cc

# Fit the soft tract shapes of the English vowels on the line (ref/line/vowel_tract.txt).
linefit: linefit.cc line.cc line.h tract.cc tract.h string.cc string.h fastmath.h folds.cc folds.h rng.h params.h english_shape.inc
	$(CXX) $(CXXFLAGS) -O3 -march=native -o $@ linefit.cc line.cc tract.cc string.cc folds.cc

# Regenerate the English pronunciation tables from CMUdict.
english:
	$(call local,tools/english_build.py)
	python3 -I tools/english_build.py

clean:
	rm -f puhuja puhuja-asan out.wav
	rm -rf obj obj-asan

test: puhuja
	python3 -I tools/test_cli.py
	python3 -I tools/test_english.py
	@$(MAKE) -s chunktest

# Chunk invariance (tools/chunktest.sh): Kennedy's last two paragraphs and tests/finnish.txt read whole and fed in
# pieces of 1, 3, 7, 64 bytes and random sizes (-chunk-seed) must be the same samples, both voices, with no render-time
# state in the plan. It caught the learned air scale and the reader holding a sentence's last word back (2026-11-11);
# Finnish counts too since 2026-12-13 (any mismatch fails the target).
chunktest: puhuja
	@tools/chunktest.sh

# How close the string folds' glottal airflow is to the LF model in relaxed speech (a report).
lftest: puhuja
	$(call local,tools/test_lf.py)
	python3 -I tools/test_lf.py

# Snappiness of the transients at the places in tests/snaps.tsv (tools/snap.py; Jyrki 2026-11-10). A ratchet against
# tests/snaps_base.tsv: fails when a location goes over its limit or an already-over one gets > 1 dB worse.
# `make snapbase` accepts the current values as the new base (after a deploy).
snaptest: puhuja
	$(call local,tools/snap.py)
	tools/venv/bin/python -I tools/snap.py --check
snapbase: puhuja
	$(call local,tools/snap.py)
	tools/venv/bin/python -I tools/snap.py --update

# Chirps, slurps and pings at known places (tests/chirps.tsv; tools/chirps.py): a ratchet against tests/chirps_base.tsv,
# fails when a place got worse than its base (chirp 0.25 octave, slurp 6 dB, ping 4 dB, 12 kHz line 6 dB, slide 3
# sections, pitch jump 2 semitones, sweeps 5 of 11). Each place is the median of 21 seeds: one render's values swing
# with the seed (a 12 kHz line 9..35 dB). chirpbase accepts the current values. ~1 min.
chirptest: puhuja
	$(call local,tools/chirps.py)
	tools/venv/bin/python -I tools/chirps.py --check
chirpbase: puhuja
	$(call local,tools/chirps.py)
	tools/venv/bin/python -I tools/chirps.py --update

# Low thumps in silent closures at the places in tests/pops.tsv (tools/closure_pops.py): fails when a place's step is
# over its allowed maximum.
poptest: puhuja
	$(call local,tools/closure_pops.py)
	tools/venv/bin/python -I tools/closure_pops.py --check

# Alternate glottal cycles that differ (a rough voice) and the click at an m's lip closure (tools/fold_guard.py; both went
# through every other test in December 2026).
foldtest: puhuja
	$(call local,tools/fold_guard.py)
	tools/venv/bin/python -I tools/fold_guard.py --check

# Are the samples those of a reference binary (default: the newest ref/opt/blend/puhuja-deployedNN)? For changes meant
# to keep the sound (refactoring): "same" = no gate needed; "different" = a new sound, gate it (TUNING.md section 4).
# Kennedy and a Finnish line, both voices, default parameters. make bitcheck BITREF=path/to/other/puhuja
BITREF ?= $(shell ls ref/opt/blend/puhuja-deployed[0-9]* 2>/dev/null | sort -V | tail -1)
bitcheck: puhuja
	$(call local,tools/bitcheck.sh)
	@tools/bitcheck.sh "$(BITREF)"

# CPU time against a reference binary, in alternating pairs (tools/bench.py): make bench BITREF=path/to/other/puhuja
bench: puhuja
	python3 -I tools/bench.py "$(BITREF)"

# The transmission line's resonances against tube theory (tests/linetest.cc).
tests/linetest: tests/linetest.cc line.cc line.h tract.cc tract.h fastmath.h rng.h params.h Makefile
	$(CXX) $(CXXFLAGS) -o $@ tests/linetest.cc line.cc tract.cc
linetest: tests/linetest
	@PUHUJA_PARAMS=/dev/null tests/linetest

# Memory and undefined-behaviour check: an AddressSanitizer + UBSan build reads Kennedy's first paragraph (whole and 7 bytes at a time),
# a Finnish text and a word list through -g2p, both voices and the grid source, in parallel (~50x slower than
# ./puhuja: a few minutes). Any report fails the target.
SANFLAGS = -O1 -g -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=undefined
puhuja-asan: $(ASAN_OBJS)
	$(CXX) $(filter-out -O3,$(CXXFLAGS)) $(SANFLAGS) -o $@ $(ASAN_OBJS)
obj-asan/%.o: %.cc Makefile | obj-asan
	$(CXX) $(filter-out -O3,$(CXXFLAGS)) $(SANFLAGS) -MMD -MP -c -o $@ $<
ASAN = env PUHUJA_PARAMS=/dev/null ASAN_OPTIONS=detect_leaks=0 ./puhuja-asan -r
asan: puhuja-asan
	@pids=""; for v in "-en" "-en -female" "-en -chunk 7" "-en -w grid"; do \
	  ( sed -n 1p kennedy.txt | $(ASAN) $$v > /dev/null && echo "asan [$$v]: ok" || { echo "asan [$$v]: FAILED"; exit 1; } ) & pids="$$pids $$!"; done; \
	for v in "" "-female" "-chunk 3"; do \
	  ( $(ASAN) $$v < tests/finnish.txt > /dev/null && echo "asan fi [$$v]: ok" || { echo "asan fi [$$v]: FAILED"; exit 1; } ) & pids="$$pids $$!"; done; \
	( tr -cs "A-Za-z'" '\n' < kennedy.txt | PUHUJA_PARAMS=/dev/null ASAN_OPTIONS=detect_leaks=0 ./puhuja-asan -g2p > /dev/null && echo "asan -g2p: ok" || { echo "asan -g2p: FAILED"; exit 1; } ) & pids="$$pids $$!"; \
	bad=0; for p in $$pids; do wait $$p || bad=1; done; exit $$bad

# Every check in one table (tools/check.sh; ideas 277, 283), keeping going after a failure; logs in ref/check/.
# quick: under a minute, for every edit. check: minutes, before a deploy or a push of sound changes.
# bitcheck only when BITREF names the binary to compare with: after an accepted sound change an old one always differs.
GIVEN_BITCHECK = $(if $(filter command environment,$(firstword $(origin BITREF))),bitcheck)
quick: puhuja
	$(call local,tools/check.sh)
	@tools/check.sh test linetest $(GIVEN_BITCHECK)
check: puhuja
	$(call local,tools/check.sh)
	@tools/check.sh test linetest $(GIVEN_BITCHECK) snaptest chirptest poptest foldtest asan
