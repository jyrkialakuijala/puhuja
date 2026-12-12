CXX ?= g++
CXXFLAGS ?= -O3 -march=native -fno-math-errno -fno-signed-zeros -fno-trapping-math -ffp-contract=off -std=c++17 -Wall -Wextra  # no -ffast-math: it defines __FAST_MATH__, which lets glibc swap exp/log/pow in vectorized loops for libmvec, so an unrelated code change (an inert knob) changed the rounding and the chaotic folds made it a different waveform (review dsp.md, 2026-11-11); without it an inert edit is bit-identical, and -O3 is faster (1.34 vs 1.70 s)

# One object per source in obj/ (make -j compiles them in parallel); -MMD -MP writes obj/*.d with the headers and .inc
# files each source includes, so editing one rebuilds only the objects that include it. Every object depends on the
# Makefile, so a change of CXXFLAGS rebuilds all.
SRCS = main.cc puhuja.cc prosody.cc larynx.cc grid.cc block.cc string.cc folds.cc line.cc tract.cc english.cc langreader.cc lang_iberian.cc lang_russian.cc lang_ja.cc lang_zh.cc lang_arabic.cc lang_hindi.cc lang_bantu.cc lang_westafrican.cc lang_et.cc lang_la.cc
OBJS = $(SRCS:%.cc=obj/%.o)
ASAN_OBJS = $(SRCS:%.cc=obj-asan/%.o)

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
	python3 -I tools/english_build.py

clean:
	rm -f puhuja puhuja-asan out.wav
	rm -rf obj obj-asan

test: puhuja
	python3 -I tools/test_english.py
	@$(MAKE) -s chunktest

# Chunk invariance: Kennedy's last two paragraphs read as whole lines and fed 7 bytes at a time must be the same
# samples, both voices, with no render-time state in the plan (PLAN_INVARIANT 1, the breath planner's air scale fixed
# at the 0.5 it learned). It caught the learned scale (pauses 45-255 ms apart) and the reader holding a sentence's last
# word back from the breath planner (review cpp.md B2, 2026-11-11). PUHUJA_PARAMS=/dev/null: no puhuja.params.
CHUNKTEST = env PUHUJA_PARAMS=/dev/null PLAN_INVARIANT=1 SYNTH_DRAIN_SCALE=0.5 ./puhuja -en -r
chunktest: puhuja
	@a=$$(sed -n 13,15p kennedy.txt | $(CHUNKTEST) | md5sum) && b=$$(sed -n 13,15p kennedy.txt | $(CHUNKTEST) -chunk 7 | md5sum) && \
	 c=$$(sed -n 13,15p kennedy.txt | $(CHUNKTEST) -female | md5sum) && d=$$(sed -n 13,15p kennedy.txt | $(CHUNKTEST) -female -chunk 7 | md5sum) && \
	 if [ "$$a" = "$$b" ] && [ "$$c" = "$$d" ]; then echo "chunk invariance: ok"; else echo "chunk invariance: FAILED (male $$a / $$b, female $$c / $$d)"; exit 1; fi

# How close the string folds' glottal airflow is to the LF model in relaxed speech (a report).
lftest: puhuja
	python3 -I tools/test_lf.py

# Snappiness of the transients at the places in tests/snaps.tsv (tools/snap.py; Jyrki 2026-11-10). A ratchet against
# tests/snaps_base.tsv: fails when a location goes over its limit or an already-over one gets > 1 dB worse.
# `make snapbase` accepts the current values as the new base (after a deploy).
snaptest: puhuja
	tools/venv/bin/python -I tools/snap.py --check
snapbase: puhuja
	tools/venv/bin/python -I tools/snap.py --update

# Chirps, slurps and pings at known places (tests/chirps.tsv; tools/chirps.py): a ratchet against tests/chirps_base.tsv,
# fails when a place got worse than its base (chirp 0.25 octave, slurp 6 dB, ping 4 dB, 12 kHz line 6 dB, slide 3
# sections, pitch jump 2 semitones, sweeps 5 of 11). Each place is the median of 21 seeds: one render's values swing
# with the seed (a 12 kHz line 9..35 dB). chirpbase accepts the current values. ~1 min.
chirptest: puhuja
	tools/venv/bin/python -I tools/chirps.py --check
chirpbase: puhuja
	tools/venv/bin/python -I tools/chirps.py --update

# Are the samples those of a reference binary (default: the newest ref/opt/blend/puhuja-deployedNN)? For changes meant
# to keep the sound (refactoring): "same" = no gate needed; "different" = a new sound, gate it (TUNING.md section 4).
# Kennedy and a Finnish line, both voices, default parameters. make bitcheck BITREF=path/to/other/puhuja
BITREF ?= $(shell ls ref/opt/blend/puhuja-deployed[0-9]* 2>/dev/null | sort -V | tail -1)
bitcheck: puhuja
	@tools/bitcheck.sh "$(BITREF)"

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
	( tr -cs "A-Za-z'" '\n' < kennedy.txt | PUHUJA_PARAMS=/dev/null ./puhuja-asan -g2p > /dev/null && echo "asan -g2p: ok" || { echo "asan -g2p: FAILED"; exit 1; } ) & pids="$$pids $$!"; \
	bad=0; for p in $$pids; do wait $$p || bad=1; done; exit $$bad
