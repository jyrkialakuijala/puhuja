# The ideas, decided

2026-12-25. Every one of the 703 items of IDEAS_COMBINED.md has one decision, made against the code and the records of today. Made by
ref/ideas/triage/build.py. Measured claims are Kennedy, three seeds, both voices, unless the row says otherwise.

| decision | items |
|---|---|
| already done | 291 |
| accepted and fixed | 44 |
| built, waits for the ear | 0 |
| accepted, postponed | 200 |
| refuted | 135 |
| no task | 33 |

# Fixed in this round

- **P163** "can't live", "won't use it", "excuse me", "have not read", "not close", subject, perfect, survey, separate, estimate: the reading follows the words around it.
- **P164, R246** "$5 million", "24/7", "9/11", ".5 percent", "1914-1918", "5G" are read as they are said.
- **P174** HANDS, GIRLS, HENRY in capitals are words again; NSA, FBI stay spelled.
- **P165** No. 5, Capt., Lt., Col., Sgt., Inc., Ltd., Corp., Ph.D., "5 oz. of" no longer end the sentence; "etc. Then" does.
- **P179** & + = × # − ½ ¼ ¾ and km/h are spoken.
- **P170, R244** 'cause, 'em; "used to" with a t (but "is used to cut" with a d).
- **P161** Accented Latin letters (Dvořák, Łódź, Erdoğan) fold to plain ones instead of cutting the word.
- **S25** Finnish digits are read as numbers (without case endings), also when the text comes in pieces (finnish_numbers.h).
- **T25** An unreadable parameter file, a number that is no number and a failed read or write are reported and change the exit code.
- **P49** The folds take their substep count from the line, so the two cannot drift apart.
- **P16, P98, P288, T32** tests/linetest.cc: resonances of a uniform tube within 4 % of theory, energy dies out, a moving narrow constriction stays stable. A counter for zeroed branches is left out.
- **P277** make quick and check run the tube test, and the sameness check only against a named reference binary.
- **P285** A test holds the duet to the sum of its two voices.
- **P286, T37** make bench: processor time of two binaries in alternating pairs.
- **T28** README says what the program is today.
- **P250, P109** tools/cutlisten.py cuts a before / after pair with the place 2 s in and prints the lines to paste.
- **P248** The pause click is now in fold_guard.py (0.4 per 10 s today, 5-6 with the old fault put back). The sweep scan stays where it is.
- **T4** gate_paired.py --homophones; benchmarking.md corrected (41702 right by spelling is 43884 by sound, 42089 is 44321).
- **P257** Both knob searches refuse a value that lowers harmonicity by more than 2 dB.
- **R299** The verdicts of 12-12 to 12-24 are in ref/ear/verdicts.tsv.
- **S16, P82** Chirp and snap limits measured again on the accepted sound, with three places for m into a vowel. The old failures are kept in ref/ideas/triage/log.
- **P123, R169** Accepted by ear, on: t before w, l, n is a soft touch (LINE_T_GLOT_CS 2, LINE_T_GLOT_AC 0.05); it dips 19-22 dB instead of 51-56 (references 18).
- **P73, R172** Accepted by ear, on: a t instead of a tap in written, button, certain (EN_FLAP_TEN 0).
- **R86** Accepted by ear, on: r before a vowel 88 -> 70 ms (EN_ONSET_R_MIN_MS_CS 70; references 68 / 59).
- **P173** Accepted by ear, on: "(in Oslo)." ends its sentence, brackets are lower and quieter (EN_PAREN_END 1, EN_TAG_AFTER_PERIOD 0).
- **R26, P31, R127, R132** On at the strength the owner chose, a tenth of what matches the readings: at a phrase end the folds loosen (CREAK_END_SLACK 0.02) and their cycles turn irregular (CREAK_END_JIT, _SHIM). The soft female voice needed her cycles noticed first (larynx.cc).
- **P1, P3, R208, R209, R270** LINE_LEN_GLIDE 1 is on since 7cdf525: the length glides between shapes. The mean over the 46 chirp places did not show it (10.1 dB either way); the owner agreed on later measurements.

# Postponed: the order I would take them in

1. **T40** Backups. Whether the untracked files (tests, tools, documents, ref/) are backed up ...: deja-dup periodic = false, last-backup empty; no crontab or user backup timer; INPUT.md, LEARNINGS.md, most of tools/ are in no commit. The most serious open item here. Waits for the owner to name a destination; start with the text files, tools/, tests/ and ref/ear (small), then selected ref/ data.
2. **S6** One sliding constriction (memo #3, #21, #22). A narrow constriction with air through ...: Measured: LINE_MULTI_CONSTR 1 nearly ends the sliding slit (3.1 -> 0.35 sections) and quiets chirps 6 dB, but adds release pops (loudest peak +4 to +7 dB, snaps 5.5 -> 8.8 dB). Cure its releases first.
3. **R112** Lip radiation area: larger lip opening in open vowels.: lens50 C: male ɑː F1 -4.1 st from the reference median; not refitted by 05f34db (iː æ only). Refit male ɑː and ʊ (LINE_VQ_14_*, LINE_VQ_11_*) with ref/review/lens50/male-vowels/fit.py, lips and pharynx free. Waits for renders and the owner's go.
4. **S9** Final j heard as t (found 2026-11-25). Since the brighter j (e4637e1), a word-final j ...: lens50b-cand dictionary: words in -dge / -age 52 % right in both voices, all words 74 / 71 %; "Gage" -> gates. Still real. Cause per HISS_END.md: no voice in the final closure. Start with voice in that closure (LINE_FINAL_VSTOP_PRESS family for ʤ), then a pair; waits for renders.
5. **O11** One constriction against one per organ. Today one constriction slides between places; ...: A three-articulator option exists, off (LINE_MULTI_CONSTR, puhuja.cc:14049); lens50 D 24: 3 of 28 cross-organ pairs overlap. Waits for the S6 test. If better by ear, make it the default and retire the LINE_X_ARTIC_* join rules one by one.
6. **P115** The jaw as an articulator carrying lips and tongue tip: No jaw channel; lens50 D 21: F1 context slope 0.15 / 0.11, all 15 references 0.40-0.82, wrong sign before voiced obstruents. Banked 2026-12-23. Start with lens D proposal 3: mouth area closing inside the vowel before b d g v z, off by default; waits for an ear slot.
7. **S12** Initial g about a third right (LEARNINGS.md).: lens50b-cand dictionary: g before a o u: male 83 %, female 57 % (64 % before 2026-12-23). Solved for the male. Female gap: compare her g F2 / F3 pinch with his, start with per-voice @f values of the LINE_G_* knobs.
8. **S14** Male f and voiceless th (memo #25). The male f peaks at 3.6 kHz (references 5.2-8.3 ...: level fixed: LINE_F_FILL 10, LINE_TH_FRIC 3.5; colour not measured since the dipole; θ-initial words 57 / 54 %. Measure the f and θ peaks today (work/E/fz.py). θ is among the weakest initials: start with LINE_TH_FRIC and its band.
9. **S18** The aʊ nucleus is too closed (F1 about 650 Hz against about 1000 in the references) ...: lens50 D: diphthongs not reached; knobs LINE_AW_START_E / _AE 0; LEARNINGS F1 650 against 1000 is from 2026-11. Measure the aʊ and aɪ nucleus with vowels/meas.py first; if still closed, refit the start with LINE_AW_START_* or an own row. Gate words in -own, -ound: 84 % m, 71 % f.
10. **P36** Spectral tilt from effort: Effort in the voice source: measure again on the refitted vowels first.
11. **R25** Male jitter/shimmer to reference levels (reference vowels are less periodic than ...: Halving the male jitter knob changes measured jitter 1.29 -> 1.20 % and the noise between harmonics not at all: the roughness has another source; find it first.
12. **T12** Blind A/B tool (memo #11): random order, hidden labels, an occasional identical pair.: lens50: "blind protocol: the owner's decision"; 78 % new, 1.4 % base, no identical controls. Waits for his yes: neutral names, random order, one identical pair in five. A 40-line script.
13. **P276** Commit or whitelist the new test files in .gitignore: The test tools the Makefile calls are not in git. Needs the owner's word; two files name reference voices and must be cleaned first.
14. **R51** Emphatic accents on contrastive words (lists: "friend and foe").: kOpposites table on (english.cc:2848); other contrasts missed in 2 sentences (lens50 F 37), banked 12-23. Needs about 20 sentences with contrast first; then lens F proposal 5 behind a knob.
15. **R65** Stressed syllable lengthening relative to unstressed (ratio ~1.5-2) — check against ...: lens50 F 33: stressed-vowel length pattern r 0.27-0.34 (0.74-0.83); EN_TIMING scales whole words only. Extend the timing model to syllables; waits for trustworthy phone times in the reference corpus.
16. **P181** Finnish vowel lengths and gemination: kDoubledConsonantFactor 1.4, long vowels from one reader (puhuja.cc:2103); no half-long second vowel. Waits for the owner's native ear and aligned Finnish readings. Start with a knob for the second vowel of kala, default 1.
17. **T6** A continuous score (memo #4). Teacher-forced log-probability of the target text ...: no log-probability score in tools/ (grep). Best route to a sharper judge. Start with the noise measurement on two seeds of the same binary; needs a free GPU.
18. **P238** A pitch-naturalness measure: f0 derivative distributions: A limit on pitch speed and range: make a tool of the measuring script when the melody is next touched.

# Every item

Titles are shortened; the full text is in IDEAS_COMBINED.md under the same number.

## 1.1 Grid, length and area glides

| ID | idea | decision | why |
|---|---|---|---|
| P1 | Update section areas every substep | accepted and fixed | LINE_LEN_GLIDE 1 is on since 7cdf525: the length glides between shapes. The mean over the 46 chirp places did not show it (10.1 dB either way); the owner agreed on later measurements. |
| P2 | Interpolate areas linearly across the substeps | already done | line.cc setAreas: geometric 16-substep glide, static_assert(kGlide == 16). Done in the better (log) form. |
| P3 | Make LINE_LEN_GLIDE the default | accepted and fixed | LINE_LEN_GLIDE 1 is on since 7cdf525: the length glides between shapes. The mean over the 46 chirp places did not show it (10.1 dB either way); the owner agreed on later measurements. |
| R208 | Smooth area function changes (no stepwise substeps) — similar to the velum glide, for ... | accepted and fixed | LINE_LEN_GLIDE 1 is on since 7cdf525: the length glides between shapes. The mean over the 46 chirp places did not show it (10.1 dB either way); the owner agreed on later measurements. |
| R209 | Tract length glide when larynx height changes. | accepted and fixed | LINE_LEN_GLIDE 1 is on since 7cdf525: the length glides between shapes. The mean over the 46 chirp places did not show it (10.1 dB either way); the owner agreed on later measurements. |
| R270 | Velum and length glides for all area changes (LINE_LEN_GLIDE, LINE_HUMP2 evaluate). | accepted and fixed | LINE_LEN_GLIDE 1 is on since 7cdf525: the length glides between shapes. The mean over the 46 chirp places did not show it (10.1 dB either way); the owner agreed on later measurements. |
| P5 | Length-adaptive grid (constant dx) | refuted | kBlock layout and the Courant guard assume fixed n (line.cc init, setLength). Adding or removing a section is itself a discontinuity; gliding dx does the job. |
| P6 | Fractional-delay lip end | refuted | length clamps and glide in setShapeAreas (line.cc:1146-1155); LINE_LEN_GLIDE. The continuous length comes from P3; nothing audible is left for a fractional end section. |

## 1.2 Losses, walls and radiation

| ID | idea | decision | why |
|---|---|---|---|
| P7 | Per-region wall vibration | already done | LINE_WALL_SPATIAL 1: five wall regions, setOralWallProfile (line.cc). Regions exist. Per-event wall tension was the untested extra; no evidence that asks for it. |
| P8 | Frequency-dependent wall loss | already done | mass-damper-spring wall (LINE_WALL_M / _B / _K) plus LINE_SQRT_LOSS 1 (default via PHYS_UPGRADE). The wall loss is frequency dependent by construction. Its constants: see R104. |
| P9 | Area-dependent viscous and thermal losses | already done | LINE_SQRT_LOSS and LINE_THERMAL_LOSS on: g1k ~ sqrt(A)/A per section, two-pole sqrt(s) (line.cc hfLoss, thermalLoss). Done, both area and frequency dependent. |
| R104 | Wall constants toward Ishizaka values (now overdamped; radiated ×9.67) — likely adds ... | refuted | INPUT.md:2463: LINE_WALL_B x0.5 / x0.25 WIDEN the 1.1-2.8 kHz hole by 2 / 4 dB; radiation already 9.67 -> 3 (b8737a3). The claimed benefit was measured with the opposite sign. |
| R263 | Wall constants toward Ishizaka; recheck the ×9.67 radiation. | refuted | = R104; the x9.67 radiation is 3 today. |
| R262 | Wall loss scaled with lossMul_ consistently. | already done | line.cc coefficients(): wA_ uses lossMul_[k]. Done. |
| R261 | f² loss at full bandwidth as documented, then test enabling it. | already done | setHfF2 / hfLoss: d = 2 pi B dt / w^2, i.e. B Hz at 8 kHz; LINE_HF_F2_BW 0; SH.md:194 "not needed". Formula is right. No reason to enable: the owner chose NARROWER high formants for the male (LINE_HF_BW@m 300 at 8 kHz). |
| R16 | Check that LINE_HF_BW_F 191 vs 107.5 (male) is not over-damping female high formants. | refuted | REPORT.md, closing round: narrower F2/F3 for the female: 21 bad chirp places against 15; her dullness is mostly the source (C.md). Tried, pings; the dullness was met with her source shelf. |
| R17 | Lower female wall damping only (smaller tract, stiffer walls in reality). | refuted | = R16; LINE_ORAL_WALL_X_F exists (-1); walls change iː F3 bandwidth only 283 -> 275 Hz (C.md lens 14). Walls are not what limits her formants. |
| R92 | Narrow F2 bandwidth (lower wall loss in that range) so F2 peaks stand out. | already done | LINE_HF_BW@m 300, LINE_HF_FC@m 8000, LINE_PIRIFORM_Q@m 12 (tuned_defaults.h), by ear 2026-12-22. Done for the male; refuted for the female (R16). |
| R101 | Increase formant bandwidths at F1 slightly if reference vowels are less peaky (more ... | refuted | C.md lens 14: F1 bandwidth no gap; male F2/F3 were 2-4 times too WIDE. Wrong direction. |
| P13 | Lip radiation depending on lip area | already done | line.cc coefficients(): Flanagan rr, lr from aLip; LINE_TUSTIN_RAD on. Done. |
| P14 | Head-baffle radiation (a sphere) | refuted | item itself: a fixed linear shelf, equal to EQ; broadband balance has since been set by ear (shelves, 2026-12-23). An output EQ under a physics name. C.md notes head diffraction was never tested in audio. |
| R102 | Radiation characteristic: check +6 dB/oct; the output droop -1.3 dB at 10 k, -4.6 at ... | refuted | = R103 |

## 1.3 Side branches and cavities

| ID | idea | decision | why |
|---|---|---|---|
| P10 | Piriform sinuses as side branches | already done | LINE_PIRIFORM_HZ 4300 / 4800 on; owner 2026-12-12 "I like the piriform" (INPUT.md:3732). Done. |
| R105 | Retune piriform notch (4300 / 4800) depth if it eats too much 4-5 kHz brightness. | already done | LINE_PIRIFORM_Q 4 -> 12 male, by ear 2026-12-22 (INPUT.md:3788). Done for the male; female kept at Q 4 (narrower: pings). |
| P11 | Vallecula side branch | refuted | piriform branch at the same region, on (line.cc movePiriform). A second small zero next to the first; no listener evidence for it. |
| P12 | Interdental side branch for θ / ð | refuted | teeth, vestibule and dipole source on; f v th levels handled by LINE_*_FILL and LINE_TH_FRIC (2026-12-22/23). θ is flat because nothing resonates in front of it; a branch adds structure where none belongs. |
| P19 | Hypopharynx area from tongue-root position | accepted, postponed | = P18 |
| R4 | Lower LINE_HYPO_MUL_F (2.79) so the female hypopharynx is smaller; check F1/F2 rise. | refuted | LINE_HYPO_MUL_F 2.789; female iː uː æ ɛ were refitted on top of it and accepted (2972c88). Moving it now would undo the accepted refit. |
| P18 | Volume-preserving tongue | accepted, postponed | LINE_CAV_VOL, LINE_CAV_HYPO_A, LINE_CAV_FRONT_A all 0; the search steps by a factor, so it can never leave 0. Owner's own theory, built, unheard. Waits for a refit of the per-phoneme colours with the coupling on (else counted twice). Start: LINE_CAV_VOL 0.5, linefit the LINE_CAV_<n>_* to today's F1/F2, then one pair. |
| P20 | Teeth as a fixed obstacle | already done | LINE_TEETH 1, LINE_TEETH_KARAL 1, LINE_TEETH_OBSTACLE 1 (line.cc applyTeeth, teethObsK_). Done with jet-to-obstacle distance. |
| P21 | Sublingual cavity for ʃ / ʒ | accepted, postponed | LINE_SUBLINGUAL serves only ɹ ɝ (puhuja.cc:5422, tuned 3.05 kHz); darker ʃ shipped another way (05f34db). Waits for a complaint about ʃ after 05f34db. Start: let isSublingual take SH ZH CH JH with an own volume and frequency behind a knob. |
| P22 | Trachea with subglottal resonances | already done | LINE_SUB_RES 1: 18 / 15.6 cm trachea with flaring bronchi (line.cc setSubglottalGeom). Done. |
| R30 | Male subglottal resonance coupling: check F2 region dips vs the reference. | already done | C.md lens 15: source-tract interaction, no gap; LINE_SUB_RES 1. Coupling exists and measures in range. |

## 1.4 Numerics, stability and energy

| ID | idea | decision | why |
|---|---|---|---|
| R93 | Fix the min-area inertance (line.cc:172, harmonic mean) then retune vowel targets; F1 ... | already done | LINE_IFACE_HMEAN 1 (9895baf), owner "take new for both". Done; vowels have been refitted since. |
| R256 | Harmonic-mean interface inertance (line.cc:172) + retune. | already done | = R93 |
| P15 | Local substepping in narrow constrictions | refuted | orifice, viscous and sqrt(s) losses are implicit (line.cc substep, hfLoss). The FDTD limit depends on dx, not on the area. |
| P16 | Energy-conservation test of the junctions | accepted and fixed | tests/linetest.cc: resonances of a uniform tube within 4 % of theory, energy dies out, a moving narrow constriction stays stable. A counter for zeroed branches is left out. |
| P17 | 2-D cross-modes above 5 kHz | refuted | C.md lens 17: above 4 kHz male no gap, female a level gap from the source. Cross modes are not what is missing. |
| P23 | Interactive glottis-tract coupling everywhere | already done | larynx.cc FoldLarynx::step per-substep p1_, LINE_SCHUR_GLOTTIS on. Done. |
| P24 | Left/right tract asymmetry | refuted | lateral pocket for l on (LINE_LATERAL_POCKET), nose split on (LINE_NASAL_SPLIT 1). Roughness belongs to the source, and it is being reduced, not added. |
| P97 | Damp the tract's highest mode numerically | refuted | 4th-order Butterworth at 18 kHz before decimation (line.cc:1058) puts a 65 kHz grid mode about 45 dB down; H.md lens 44 numerics: no gap. Nothing left to damp; a spatial filter would dull s. |
| P98 | FDTD stability at the narrowest constriction and highest pressure | accepted and fixed | tests/linetest.cc: resonances of a uniform tube within 4 % of theory, energy dies out, a moving narrow constriction stays stable. A counter for zeroed branches is left out. |

## 2.1 Fold model and closure

| ID | idea | decision | why |
|---|---|---|---|
| P26 | Fit the open quotient against LF per pitch and loudness | accepted, postponed | B.md: open quotient "not done"; C.md: OQ 0.61-0.65 in every vowel and both voices, "suspiciously constant". Measurement first. Waits for the jitter pair (R25). Start: tools/test_lf.py binned by f0 and lung pressure. |
| P28 | Mucosal wave phase (bottom-to-top closure) | already done | two shear-coupled layers; STRING_POISEUILLE 1, STRING_PELORSON_SEP 1.15 (string.cc). The viscous slit term the item asks for is in; STRING_CLOSEMS 0, STRING_ROUND small. |
| P43 | Collision force shaping the high harmonics | already done | string.cc: Bl = B (0.65 + 0.85 / (1 + a / 0.002)), area-dependent inertance; STRING_BULGE 1, collision 2.96. Done. |
| R120 | Faster glottal closure (sharper flow derivative) for brightness. | already done | STRING_SHEAR@f 3.5, STRING_BULGE 1, shelves; female shelf 7.46 dB (all by ear). Done; the male's 5.2 was chosen by ear and lower values are refuted in REPORT.md. |
| R121 | Vary closing speed with stress: stressed syllables sharper closure. | accepted, postponed | Effort in the voice source: measure again on the refitted vowels first. |
| R135 | Fold collision model softer to remove buzzy harmonics above 4 kHz if the reference has ... | refuted | C.md lens 17: male above 4 kHz no gap, the female was too weak there. Premise is false for both voices. |
| R119 | Restore reverse glottal flow (string.cc:304, 323 sign) — more realistic closing phase. | already done | STRING_REVFLOW 1 (9895baf). Done. |
| R258 | Reverse glottal flow (string.cc). | already done | = R119 |
| R124 | Sub-sample pulse timing (larynx.cc:391) — less pitch jitter noise of the wrong kind, ... | already done | LARYNX_CYCLE_INTERP 1 (larynx.cc). Done; nearly inert in speech, see P33. |
| R259 | Sub-sample closure timing (larynx.cc:391, closeFrac always 1). | already done | = R124 |
| P48 | The block folds as default again | refuted | Carrier::String default; every ear choice since (SHEAR, CD, BULGE) is on it. A switch voids the tuning and a dozen accepted pairs. |
| R137 | Check that 2x16 String is the right carrier vs 4x8 grid for the reference-like timbre ... | refuted | = P48 |
| P47 | Fit the grid folds' parameters per voice | refuted | grid is not the default; the string has per-voice knobs (STRING_SHEAR@f, STRING_BULGE_HZ@f). Wrong target. |
| P49 | The larynx at its own rate | accepted and fixed | The folds take their substep count from the line, so the two cannot drift apart. |
| P50 | Smooth mass and stiffness with the f0 target | already done | LarynxControl foldMass, thin, shearX, tensionPrior (larynx.cc step). Singing interfaces are in; speech does not span registers. The rest belongs to pajupilli. |
| R8 | Shorten female fold length in the String model (2x16) to match 175 Hz without extreme ... | accepted, postponed | string.cc kLength 1.4 for both voices; B.md lens 13: "she is the male fold tightened to pitch". She is steady since SHEAR@f 3.5, so no urgency. Start: per-voice length and mass through VoiceKnob, refit with tools/lf_fit.py, guard with make foldtest. |
| R7 | Retune female fold mass/tension pairs to the new f0 so the source stays in its ... | already done | STRING_SHEAR@f 3.5, STRING_BULGE_HZ@f 2400; half-harmonics 18 % -> 3.7 % (REPORT.md). The unstable register is gone. |
| R265 | Grid stiffness accounting for mass detuning. | refuted | grid carrier only (grid.cc). Not the default carrier. |
| R266 | STRING_F0 vs natural frequency reconciled so f0 knobs mean what they say. | accepted, postponed | B.md: realised pitch is 0.89 (f) and 0.91 (m) of the command; PITCH_NATURAL_F0 131.7. Real, but his ear set the pitch as it sounds. Start: PITCH_NATURAL_F0 x0.90 with kMaleF0 / kFemaleF0 x0.90; must be the same sound, only honest numbers (-f0 too). Waits for a quiet moment in tuning. |
| P42 | Ventricular resonance | already done | LINE_VENTRICLE 1: ventricle and false folds in the area function (line.cc setShapeAreas). Done. |

## 2.2 Breathiness, open quotient and aspiration in the voice

| ID | idea | decision | why |
|---|---|---|---|
| P30 | Breathy posterior chink by loudness and voice | accepted, postponed | LARYNX_GAP 0, _F -1; owner on breath: "strange whistling sounds and erratic breathy sound", 100 % breathy ends "terrible". Do the effort axis without breath first (P36); a chink on soft syllables only if that pair is liked. |
| R9 | Add a female glottal chink (posterior gap) at a modest level: breathier, brighter H1-H2. | accepted, postponed | B.md: stable female H1-H2 -1.5 dB, references 0.1-5.8; LARYNX_GAP_F -1; B.md does not propose a chink. Measured gap, risky means. Waits for P36. Start: LARYNX_GAP_F 0.003, make foldtest, then a pair. |
| R264 | Chink area scaled like rest area before using chink (9). | refuted | string.cc restW_[kLast] += gap / kSeg is unscaled, but CREAK_END_GAP 0.016 / 0.032 were accepted by ear on it. Rescaling changes an accepted sound for a nicer unit; just keep new gap values small. |
| R10 | Raise female open quotient (OQ ~0.6-0.7) → stronger H1, softer, younger quality. | already done | C.md lens 15: open quotient 0.61-0.65 in every vowel, both voices. Already in the asked range; the H1-H2 part is R9. |
| R24 | Male H1-H2 vs the reference: compare and adjust open quotient. | accepted, postponed | INPUT.md:1829: male H1-H2 -1.8 against +2.3 in November; not measured on today's folds. Re-measure after R25; lever is LARYNX_REST_X (0.977). |
| P27 | Slow open-quotient drift (2-4 Hz) | refuted | owner heard slow fold variation as "an old woman's tremor" (puhuja.cc:2150); kBlockMicroScale 0 at his request. Speech vowels are too short for it; held notes are pajupilli's. |
| P38 | Pulsed aspiration noise | already done | noise driven by the per-substep glottal flow (line.cc substep, Re^2 of u0); B.md lens 10: depth and phase of the female in range. Male phase is off only through his cycle jitter (0.17 -> 0.03 without it): see R25. |
| R118 | Aspiration noise mixed into voicing (HNR ~20 dB in vowels, lower at phrase ends). | already done | LINE_ASP_VOICED 1.04 / 0.14; breathy ends CREAK_END_GAP; harmonics-to-noise 15-19 dB (BEAUTY_METRIC.md 3.1). Done; more breath in the voice was refused by ear. |
| R140 | Source noise band-limited and pulsed with glottal opening (modulated aspiration). | already done | = P38 |
| P61 | Breathy noise floor in phrase-final vowels | already done | CREAK_END_GAP 0.016 / _F 0.032, owner: 8 % "the new is good", 100 % "terrible". Done at the level he accepts. |

## 2.3 Source tilt, effort and top-band noise

| ID | idea | decision | why |
|---|---|---|---|
| P36 | Spectral tilt from effort | accepted, postponed | Effort in the voice source: measure again on the refitted vowels first. |
| P29 | Pitch-dependent tension curve | already done | LarynxControl restX (Synth::setAdduction), tensionPrior, squeeze (larynx.cc). Singing controls exist; the use belongs to pajupilli. |
| R129 | Source spectral tilt follows f0 (higher f0 → steeper in female). | refuted | B.md lens 8: slopes of tilt on level and f0 inside the reference spread, no gap. Nothing to correct. |
| R138 | Lower H1 dominance in male if reference male is pressed. | accepted, postponed | = R24 |
| R29 | Male source shelf (+7.5 dB, 32d1b90): re-measure tilt against the reference after ... | already done | B.md lens 8 and C.md lens 17: male tilt and top no gap; LARYNX_SRC_SHELF_DB 7.46 + SHELF2 6 dB. Re-measured in the 50-lens review. |
| R117 | Give the female a source shelf (LARYNX_SRC_SHELF_F_DB, now 0 by choice) and A/B 3, 5, ... | already done | LARYNX_SRC_SHELF_F_DB 7.46 at 1875 Hz, by ear 2026-12-23 (b112ffc). Done. |
| P39 | Lower the male voice's top-band noise | accepted, postponed | Halving the male jitter knob changes measured jitter 1.29 -> 1.20 % and the noise between harmonics not at all: the roughness has another source; find it first. |
| R239 | Remove high-frequency hiss floor during vowels if the reference's is lower. | already done | LINE_ROOM_TONE 0.0399 -> 0.008, female aspiration LINE_ASP_VOICED_F 0.14. Done; the rest of the male's is R25. |
| R235 | Smooth spectral tilt per frame to avoid frame-to-frame brightness jumps. | refuted | LARYNX_SRC_SHELF_OPEN_MS 8 already eases the shelf; B.md lens 8: tilt varies LESS than in the references. Smoothing would widen the measured gap. |

## 2.4 Jitter, shimmer, tremor and slow drift

| ID | idea | decision | why |
|---|---|---|---|
| P34 | Physical jitter and shimmer | already done | LARYNX_CYCLE_JITTER 0.00636, _SHIMMER 0.028. Exists; the male has too much, see R25. |
| R116 | Add jitter ~0.5-1 % and shimmer ~3-5 % matched to reference measures. | refuted | references 0.28-0.68 % (m), 0.20-0.54 % (f) (B.md lens 9); INPUT.md:35 "do not add noise or jitter". The asked 0.5-1 % is above what the readings have. |
| R25 | Male jitter/shimmer to reference levels (reference vowels are less periodic than ... | accepted, postponed | Halving the male jitter knob changes measured jitter 1.29 -> 1.20 % and the noise between harmonics not at all: the roughness has another source; find it first. |
| R139 | Shimmer seeded by rng.h per sentence, deterministic. | already done | drawn from the synth's Rng (larynx.cc cycleS_, rng.h). Done, deterministic by seed. |
| R134 | Per-period amplitude modulation tied to pitch (the reference shows small correlation). | refuted | B.md lens 8: covariation slopes no gap; no figure given for the claimed small correlation. No evidence of a defect. |
| R136 | Fold mass detuning (left-right asymmetry) small, for natural irregularity. | refuted | alternating cycles were the December defect (REPORT.md action 1); string folds assume symmetry. Detuning feeds the very irregularity just removed. |
| R269 | Drift per time not per cycle (pitch/voice drift independent of f0). | accepted, postponed | puhuja.cc:14027: drift_ follows once per cycle, so her drift is about twice as fast as his. True but tiny. Start: follow = 1 - exp(-1 / (tau f0)), tau matched at the male's f0. Waits for a pitch-life listening round. |
| P35 | Physiological tremor (5-7 Hz) | refuted | puhuja.cc:2150: "an old woman's tremor"; INPUT.md:73. Rejected by ear. |
| P32 | Diplophonia guard | already done | tools/fold_guard.py, make foldtest in make check: half-harmonics, both voices. Built, and the cause found and fixed. |
| P100 | Fold limit cycles at very low pressure | accepted, postponed | half-harmonics are measured in vowels over 60 ms (fold_guard.py), not at phrase ends; stall guard c7dd240. Waits for a measurement: run fold_guard's half-harmonics on the last 100 ms before pauses. |
| R57 | Tiny random f0 drift (from rng.h) 1/f-like, 0.3 st, for naturalness. | already done | kPitchDrift 0.012, leaky per-cycle drift (puhuja.cc:163, 14027). Exists as a leaky integrator of noise; learned melody adds the large-scale variation. |
| P253 | A metric for "life": slow variation in pitch, loudness and timbre | accepted, postponed | BEAUTY_METRIC.md section 3: "must sit in a range"; REPORT.md lens 7: no automatic judge agrees with the ear above chance. Waits for verdict pairs with identical-file controls (lens 50). |

## 2.5 Onsets, offsets, glottal stops and creak

| ID | idea | decision | why |
|---|---|---|---|
| S19 | Voice onsets and offsets (memo #30). Onsets after a pause are uniformly slow (91-98 ... | already done | B.md lens 11: onsets after pause f 15 ms (7-13), m 38 ms (12-33), after p t k no gap; phrase-end decay 72 ms (87-134), then room on. Was 91-98 ms. Only 10-11 tokens, male perhaps still a little slow. |
| P44 | Voicing onset built over 2-3 periods | refuted | item's own lab result: low-band-first onsets heard as b/d; ed77bbc "a phrase starts at full strength", owner ok. Would bring back phantom consonants. |
| R130 | Voicing onset after voiceless stop: f0 high and breathy for first 2-3 periods. | accepted, postponed | LINE_VON_F0_DROP -1; REPORT.md banked "obstruent dips": small or probably inaudible. Reopen with F.md lens 35 (microprosody small gap). Start with an f0 offset over the first 30 ms after p t k in the plan. |
| P45 | Voicing offset with abduction and a breathy tail | already done | 911c139 breathy ends, CREAK_END_OFF_MS 20, room 0.5; decay 72 ms before the room. Done; the room moved the falls into range (H.md lens 45). |
| R131 | Voicing offset: gradual abduction at phrase ends, not abrupt. | already done | = P45 |
| R222 | Pause onset: let voicing decay naturally over 30-60 ms. | already done | = P45 |
| P40 | Glottal stop or creaky onset for vowel-initial words | already done | glottalOnset(), LINE_VON_GONSET 1. Exists; heavier presses were heard as consonants. |
| R126 | Glottal stop before vowel-initial stressed words after pauses. | already done | = P40 |
| R125 | Breathy onsets on vowel-initial words after pauses (soft attack) vs glottal stop where ... | refuted | CREAK_ON_GAP / _ASP / _PS 0 since ed77bbc: owner preferred phrases starting at full strength. Rejected in effect by the accepted opposite. |
| P46 | Source warm-up at utterance start | refuted | = the opposite of ed77bbc (phrase starts at full strength, accepted). A rough or low first syllable goes against the accepted phrase dynamics. |
| P31 | Vocal-fry mode for phrase ends | accepted and fixed | On at the strength the owner chose, a tenth of what matches the readings: at a phrase end the folds loosen (CREAK_END_SLACK 0.02) and their cycles turn irregular (CREAK_END_JIT, _SHIM). The soft female voice needed her cycles noticed first (larynx.cc). |
| R127 | Phrase-final breathiness and creak. | accepted and fixed | On at the strength the owner chose, a tenth of what matches the readings: at a phrase end the folds loosen (CREAK_END_SLACK 0.02) and their cycles turn irregular (CREAK_END_JIT, _SHIM). The soft female voice needed her cycles noticed first (larynx.cc). |
| R132 | Vocal fry at very low f0 (male final). | accepted and fixed | On at the strength the owner chose, a tenth of what matches the readings: at a phrase end the folds loosen (CREAK_END_SLACK 0.02) and their cycles turn irregular (CREAK_END_JIT, _SHIM). The soft female voice needed her cycles noticed first (larynx.cc). |
| R26 | Male creak only at phrase ends, as reference male voices do, instead of none or ... | accepted and fixed | On at the strength the owner chose, a tenth of what matches the readings: at a phrase end the folds loosen (CREAK_END_SLACK 0.02) and their cycles turn irregular (CREAK_END_JIT, _SHIM). The soft female voice needed her cycles noticed first (larynx.cc). |

## 2.6 Lungs, pressure and loudness

| ID | idea | decision | why |
|---|---|---|---|
| P33 | Pitch rising with subglottal pressure | already done | 9895baf, B.md: the controller never learns for the female and in 1 % of male cycles (kPitchLearnVib 102 cm3/s, flow swing 65-79). Pressure already moves f0 freely. |
| R122 | Make the lungs actually drain (kLungMax sized to ~50 cm³/s) so loudness and brightness ... | already done | LUNG_DRAIN_MUL 2.4 (9895baf). Done. |
| R257 | Lung drain (kLungMax) + re-search kLungPressureSpent. | already done | = R122 |
| R123 | Then re-search kLungPressureSpent (inert today). | already done | kLungPressureSpent 0.774 acts since LUNG_DRAIN_MUL; G.md lens 42: level, no gap, slope -2.5 / -2.2 dB/s. No re-search needed; the phrase slope measures in range. |
| R218 | Loudness contour per phrase: louder start, softer end (needs lung drain, 122). | already done | ed77bbc phrase arc, owner ok; G.md lens 42 no gap. Done. |
| R133 | LINE_LUNG_R 7.58 → physiological 1.5-3; then refit pressure. | accepted, postponed | LINE_LUNG_R 7.58, found by the search; -30 % costs 1.1 % (INPUT.md:2148). Physically high, but the folds' level is tuned on it. Start: 3.0 with kLungPressure refitted to the same subglottal mean. Waits for a fold refit (R8). |
| R268 | Breathing resistance physiological (133). | accepted, postponed | = R133 |
| R128 | Lower subglottal pressure in unstressed syllables. | already done | EN_FUNC_WORD_DB -0.5, unstressed and post-nuclear dB act on lung pressure (english.cc:4323). Done; level range no gap (G.md lens 42). |
| P145 | Loudness contour together with pitch | already done | EN_ACCENT_DB 1.40 as lung-pressure factor. Done. |
| R219 | Stressed syllables +2-3 dB. | already done | = P145; G.md lens 42: content-word range 8.7 / 9.0 dB (references 3.7-10.3). Contrast is in range. |
| R220 | Normalize phrase loudness like the reference (less variation between sentences). | already done | G.md lens 42 level: no gap. Need gone. |
| S22 | Soft group-initial words (memo #32). 4.5-5.2 dB soft; EN_PINIT_DB is -1.5 although its ... | already done | EN_PINIT_DB is +0.5 today (english.cc:4327); CREAK_ON_PS 0. Sign corrected; phrase openers at full strength. |

## 3.1 Formant targets

| ID | idea | decision | why |
|---|---|---|---|
| P25 | MRI area tables as knob priors | refuted | vowels fitted to the readings' formants (04a720b, 05f34db, 2972c88: +1.3..1.5 % words); ref/mri holds only 4 pictures. Targets now come from measured formants, which judge the model's own acoustics; an anatomical prior would pull away from them and no area table exists here. |
| P133 | Fit targets to EMA/MRI data | refuted | = P25: the formant refit does this job; MRI areas in a 1-D model with other losses need the same refit anyway. |
| R19 | Try the first female reference voice's own formant tracks as targets for the female ... | already done | 2972c88: LINE_VQF_2/4/6/10_* refitted to the female readings, "after is better". Female iː uː æ ɛ are fitted to the readings; other female vowels were inside the range (lens50 C lens 19). |
| R23 | Male vowel centroid vs the reference: fill the 1-2 kHz hole (see E). | already done | lens50 C lens 18: male 1-2 kHz -19.5 dB, references -20..-11, median -17.7; LINE_HF_BW@m 300 since. Male is inside the reference range at 1-2 kHz; narrower F2/F3 then added 1.0-1.4 dB at 1-3 kHz. |
| R94 | Front vowels: raise F2 toward reference means (fit per vowel from formant DB). | already done | 05f34db male iː æ, 2972c88 female iː uː æ ɛ. Front vowels refitted per vowel and accepted by ear. |
| R95 | Back vowels: lower F2 by more lip rounding. | refuted | lens50 C lens 19: male ʊ F2 already 5.2 st below the reference median, female uː was 4.6 st below. Wrong direction: the back vowels' F2 is too low, more rounding makes it worse. |
| R96 | Schwa targets centralized like the reference (F1 ~500, F2 ~1500 male). | already done | LINE_V8_* schwa fit (INPUT.md:1444), LINE_SCHWA_FINAL_MIX, RED_*; lens50 D: schwa context slope 0.64 (refs 0.96). Schwa fitted to a reference and coloured by context; no schwa outlier in the review. |
| R108 | Per-vowel LTAS: fit each vowel's centroid separately to find which vowels are dullest. | already done | lens50 C lens 18/19 tables; ref/review/lens50/vowels/meas.py. The per-vowel measurement exists; it led to the vowel refits and the female source shelf. |
| R112 | Lip radiation area: larger lip opening in open vowels. | accepted, postponed | lens50 C: male ɑː F1 -4.1 st from the reference median; not refitted by 05f34db (iː æ only). Refit male ɑː and ʊ (LINE_VQ_14_*, LINE_VQ_11_*) with ref/review/lens50/male-vowels/fit.py, lips and pharynx free. Waits for renders and the owner's go. |
| R113 | Jaw opening per vowel: more open for /a/ (higher F1). | accepted, postponed | = R112: one refit of male ɑː and ʊ covers it. |
| R114 | Tongue root advancement for tense vowels. | already done | per-row aPharynx in the shape table; LINE_VQ_2_APH, LINE_VQF_2_APH 0.45. Pharynx width is a fitted dimension of every vowel. |
| R34 | Male laryngeal height per vowel (larynx lowers for /u/, rises for /i/) → formant ... | already done | per-row length and aLarynx, LINE_CAV_<n>_HA/_HL, LINE_VQ_*_LEN. Tract length and larynx cavity are per vowel and were fitted; no separate rule needed. |
| P120 | r-colouring of vowels before ɹ | already done | RED_FULL@m 0.5, @f 0.5 (ede19e3, b112ffc), LINE_RCOLOR_*, LINE_ER*. Built and accepted by ear in both voices. |
| R98 | r-colored vowels: lower F3 to ~1700 (male) in er. | already done | lens50 E lens 28: ɹ F3 within 1 dB / range; LINE_SUBLINGUAL branch (99c9751). ɹ measured in range. The ɜ vowel itself was not measured separately. |

## 3.2 Diphthongs and movement inside vowels

| ID | idea | decision | why |
|---|---|---|---|
| S18 | The aʊ nucleus is too closed (F1 about 650 Hz against about 1000 in the references) ... | accepted, postponed | lens50 D: diphthongs not reached; knobs LINE_AW_START_E / _AE 0; LEARNINGS F1 650 against 1000 is from 2026-11. Measure the aʊ and aɪ nucleus with vowels/meas.py first; if still closed, refit the start with LINE_AW_START_* or an own row. Gate words in -own, -ound: 84 % m, 71 % f. |
| R99 | Diphthong trajectories (aɪ, aʊ, eɪ, oʊ) fitted to reference endpoints. | accepted, postponed | = S18: measure start and end points against the readings, then fit. |
| R97 | Vowel inherent spectral change: glide formants within monophthongs (American English). | already done | lens50 D lens 20: F2 still 19-20 % of the vowel (refs 16-28), plateau share 0.55-0.57 (0.50-0.67). Movement inside vowels is in the reference range. |
| R83 | Diphthong durations: longer than monophthongs, with the glide portion timed late. | already done | EN_TIMING 1 (f330668), kDiphthongLength 0.88, LINE_AW_GLIDE_FROM 0.416. Lengths are learned from readings, glide timing chosen by ear. |

## 3.3 Vowel brightness and the 1-2 kHz hole

| ID | idea | decision | why |
|---|---|---|---|
| R91 | Fill the 1-2 kHz hole: find whether it's source (tilt) or tract (formant bandwidths of ... | already done | lens50 C lens 14/18: wide male F2/F3 (fixed: LINE_HF_BW@m), female source (fixed: LARYNX_SRC_SHELF_F_DB 7.46). The question is answered and both causes are fixed. |
| R106 | Add a gentle presence boost 2-4 kHz in vowels only (source tilt per phoneme class). | already done | LARYNX_SRC_SHELF_DB 7.46, _SHELF2_DB 6, _SHELF_F_DB 7.46 (b112ffc). Done at the source for each voice, not per phoneme class. |
| R107 | Fit long-term average spectrum (LTAS) of voiced frames to the reference with a smooth EQ. | refuted | LINE_EQ_SHELF_DB / _PEAK_DB 0 exist, unused; causes fixed at source and tract. An output equaliser is a patch; the project prefers the physical cause, which was found. |
| R115 | Vowel spectral tilt per stress: stressed vowels brighter (the reference does this). | refuted | lens50 B lens 8: "no gap in slopes" of flow and tilt with effort. Brightness already follows effort; no measured gap to fix. |

## 4.1 Noise source physics

| ID | idea | decision | why |
|---|---|---|---|
| P51 | Frication at the obstacle, per phoneme | already done | LINE_TEETH_OBSTACLE 1 (line.cc:82, 1832-1849; 99c9751). A fixed edge source at the teeth, 0.55 of the drive, gated by the jet's distance. The main source still moves with the hump (see P55). |
| P52 | Noise amplitude continuous in Reynolds number | refuted | line.cc:1637: gain is (re^2 - reC^2) * invReC2, zero at the threshold. Wrong premise: the aspiration gate is already continuous, so there is no step to remove; the constriction noise uses the soft law. |
| R150 | Frication amplitude follows constriction area continuously (Reynolds number). | already done | LINE_NOISE_SOFT 1, kFricA0..kFricA1 log-area fade (line.cc:1651-1658). Frication follows Re and area continuously. |
| R148 | Frication source as dipole (current monopole drifts ±1 dB with tract length). | already done | LINE_NOISE_DIPOLE 1 (f4b942d), dx normalisation line.cc:1826. Dipole source with length normalisation is on. |
| R267 | Frication dipole source (148). | already done | = R148. |
| R154 | Fricative noise spectrum shaped by front cavity only (less back-cavity coloring). | refuted | SH.md: the ʃ comb comes from the groove shape, not the source; the channel prototype lost words (SH.md addendum). The tract itself decides the back-cavity share; s has no comb. The ʃ remedy was tried and cost 40-60 of 800 words. |
| P57 | Jet direction: onto the teeth (s) vs past them (θ) | accepted, postponed | Teeth as a weaker source for ð. After S6, which moves the same places. |
| P64 | Noise only through the project's Rng (line.cc white()) | already done | line.cc:759-762 noise() = nextNoise(rng_), rng_ is Rng (line.h:491). Home-made generator removed, output in [-1, 1). |
| R157 | Fricative noise generator: use rng.h with proper spectral shaping, not filtered ... | already done | = P64. |
| P70 | High-frequency lip noise in loud speech | refuted | z v f fills already cap added hiss; owner rejects hiss (INPUT.md 2026-11-05 "excessively bright"). Noise on loud vowels is the wrong direction; brightness follows the source. |
| R149 | Frication onset/offset ramps 10-20 ms, not abrupt. | already done | LINE_NOISE_SOFT_ATT_MS 1, _DEC_MS 10, LINE_F_RAMP_MS 40, LINE_SH_ON_MS 25, LINE_FRIC_PAUSE_FADE_MS. Each fricative has its own onset and offset time. |
| P53 | Glottal modulation of frication in z v ð | accepted, postponed | LINE_NOISE_SOFT_MOD 0.5, _TROUGH 0.7 on; no measure of the depth exists. Measure the f0 modulation depth of 3-8 kHz in z v ð against readings (extend work/E/fz.py). Do it when a voiced-fricative complaint returns. |
| R144 | z: voicing through the frication; reduce frication energy during strong voicing. | refuted | lens50 E lens 27: z 15 dB too weak; LINE_Z_FILL 4 accepted by ear 2026-12-23. Opposite of the measured gap: z needed more hiss, not less. |
| R160 | Check the noise gain knob vs vowel level jointly: the reference's consonant-vowel ratio. | already done | lens50 E levels re vowels; LINE_F_FILL 10, LINE_V_FILL 100, LINE_Z_FILL 4 (b112ffc). Consonant-vowel level compared per phoneme and corrected. |
| R156 | Fit fricative level per phoneme to the reference's per-phone RMS table (already measured). | already done | = R160. |

## 4.2 Sibilants and affricates

| ID | idea | decision | why |
|---|---|---|---|
| P54 | Remove the s noise-corner sweep into vowels | refuted | Measured: a fixed jet moves the peak of s only 10.4 -> 10.1 kHz (male), 12.5 -> 12.2 (female) and the wander not at all. LINE_S_JET_D stays 0. |
| P55 | Fixed hiss band while the slit moves away (s -> p) | accepted, postponed | Measured: LINE_MULTI_CONSTR 1 nearly ends the sliding slit (3.1 -> 0.35 sections) and quiets chirps 6 dB, but adds release pops (loudest peak +4 to +7 dB, snaps 5.5 -> 8.8 dB). Cure its releases first. |
| P56 | s shaped by a high-shelf from teeth distance, not a moving band-pass | refuted | LINE_NOISE_ST 0 drops the Strouhal bands accepted 2026-11 and used by f v ʃ ʒ ʤ settings. A global fixed corner would undo tuned bands of other sounds. The fixed jet for s alone (P54) gives the same steadiness. |
| P67 | ʃ with more lip rounding and a lower peak | already done | LINE_POST_JET_D 0.092 -> 0.30 (05f34db): centroid 6.6-7.0 -> 5.1-5.8 kHz, ʃ words 46 -> 52 m, 42 -> 45 f of 58; LINE_POST_LIP 1.58. Lower ʃ peak is in. ʃ-initial words were still the weak class before it (60 / 50 %): recheck at the next gate. |
| R147 | ʃ lower centroid (~3.5-4 kHz) and rounder. | already done | = P67 (centroid 5.1-5.8 kHz, not yet 4). |
| R204 | Lip protrusion timing in ʃ, ɹ, w. | already done | a965c89 anticipatory rounding on coronals; LINE_LIP_CAP_GLIDE_MS 10; LINE_W_PRE_SHAPE_MS 60. Lip timing has its own glide and lead. |
| R141 | Lower female s/z level 3-6 dB toward the reference. | refuted | lens50 E lens 27: s -9 dB female, references -19..-4. Her s level is inside the range. |
| R142 | Move female s peak down (reference female s centroid) — less "hissy". | refuted | Measured: a fixed jet moves the peak of s only 10.4 -> 10.1 kHz (male), 12.5 -> 12.2 (female) and the wander not at all. LINE_S_JET_D stays 0. |
| R158 | Reduce HF bandwidth knob for female fricatives separate from vowels. | refuted | LINE_S_NOISE_LP_FEMALE and @f knobs exist; REPORT: narrower female F2/F3 pings (21 bad places against 15). Separate female control exists; bandwidth is not the lever for s. |
| R143 | Shorten s and z by ~20 %. | refuted | EN_FRIC_CLUSTER_LEN 0.70 for clusters; DUR_CS_VLFRIC 1.148 searched upwards; EN_TIMING 1 learned lengths. No measurement says a single s or z is long; a blanket cut goes against the learned lengths. |
| R159 | Cluster fricatives (st, sk, sp) shorter s. | already done | EN_FRIC_CLUSTER_LEN 0.70 (english.cc:1197, "G is good" 2026-11-08). Cluster fricatives are shortened. |
| R155 | Sibilant level per position: onset louder than coda. | accepted, postponed | lens50 E: s colour the same in every word (spread 0.3 against 0.8 kHz); LINE_FINAL_S_FRIC 1.0 exists. After P54: measure s level by position with fric.py, then try LINE_FINAL_S_FRIC 0.8 as a pair. |
| P68 | Affricates as one gesture (stop + slit opening) | already done | HISS_END.md parts 1 and 3 (bdb2bdf, 07b3f6e): the slit opens steadily from the closure, "much better than base". The audible part, one opening gesture, is in. Folding the LINE_JH_* knobs would be a large rewrite without a sound gain. |
| S15 | sh and ch against the new j (memo #26). The j was brightened by ear on 2026-11-25; sh ... | already done | 05f34db: ʃ matched by its own jet; ʃ is now meant to be darker than s, ʧ ʤ measured unchanged. The brightness question was settled the other way: ʃ needed darkening. Final ʤ stays under S9. |
| S9 | Final j heard as t (found 2026-11-25). Since the brighter j (e4637e1), a word-final j ... | accepted, postponed | lens50b-cand dictionary: words in -dge / -age 52 % right in both voices, all words 74 / 71 %; "Gage" -> gates. Still real. Cause per HISS_END.md: no voice in the final closure. Start with voice in that closure (LINE_FINAL_VSTOP_PRESS family for ʤ), then a pair; waits for renders. |

## 4.3 f, θ, v, ð and h

| ID | idea | decision | why |
|---|---|---|---|
| S14 | Male f and voiceless th (memo #25). The male f peaks at 3.6 kHz (references 5.2-8.3 ... | accepted, postponed | level fixed: LINE_F_FILL 10, LINE_TH_FRIC 3.5; colour not measured since the dipole; θ-initial words 57 / 54 %. Measure the f and θ peaks today (work/E/fz.py). θ is among the weakest initials: start with LINE_TH_FRIC and its band. |
| R22 | Male f: brighten (review: male f is dark) — raise labiodental noise filter center. | accepted, postponed | = S14: measure first, brightening goes against an earlier verdict. |
| R145 | Brighten male f (raise noise filter center to ~7 kHz, flat spectrum). | accepted, postponed | = S14. |
| P69 | θ / f stay weak | accepted, postponed | tools/guards.py has no consonant level range; f is now -38 / -33 dB against -30, so still weak, not loud. The feared drift did not happen. Add a range for f v θ ð z s from fric.py when the knob search restarts (owner postponed it 2026-12-23). |
| R146 | θ quieter and flatter than f. | refuted | 024d47f: LINE_TH_FRIC 0.30 -> 3.5 because initial θ was lost in the word test. A quieter θ is what was just repaired. |
| R153 | v: mostly voiced approximant-like in intervocalic position. | refuted | lens50 E: v 18-20 dB under the references; LINE_V_FILL 100 accepted by ear. v was already too much like an approximant; the hiss was added back. |
| R63 | Shorten fricatives f, z, v to ×0.67 of now. | refuted | EN_V_LEN 1.2, EN_F_LEN_UNSTR 0.75, EN_TIMING 1; longer v cut errors 208 -> 118 (INPUT.md:2849). A x0.67 cut contradicts the accepted lengths. |
| R176 | Lower ð by ~5 dB and shorten; often realized as a weak dental approximant. | accepted, postponed | lens50 E: ð after a vowel -4 / 0 dB (refs -15), after a stop -20 / -23 (-44); REPORT banks "ð by context". First P57 (teeth source off for ð). Then context gains FRIC_CS_THE_C_*; guard isolated ð, which needed length 1.08. |
| R152 | Word-final z devoicing partial (the reference), not full. | accepted, postponed | lens50 E: z token spread 9.9 dB against 2.4 ("is" hissed, "always" a buzz), before LINE_Z_FILL. Repeat the spread measurement with the fill on. If still uneven, even out the glottis by context (FRIC_CS_Z_AG costs 7 dB of voicing). |
| P65 | h as a breathy copy of the next vowel | already done | LINE_H_TAKES_VOWEL 1, LINE_H_VOICED_CTX 2; dictionary h-initial words 77 / 74 % against 74 / 71 % overall. h has the next vowel's shape and is no longer a weak class. |
| R151 | h as the referenceed next vowel, quieter, shorter. | already done | = P65. |
| R87 | Duration of /h/ shorter, more coarticulated. | refuted | EN_H_LEN 2 (41 -> 82 ms) chosen by ear, "hg-HD is best" (INPUT.md:1905). Coarticulation is done; shortening it would undo the owner's pick. |
| R191 | Intervocalic h voiced (ahead). | already done | LINE_H_VOICED_CTX 2 (puhuja.cc:942). h between voiced sounds is voiced. |

## 4.4 Stops: bursts, closures and aspiration

| ID | idea | decision | why |
|---|---|---|---|
| S13 | Bursts and aspiration (memo #31). A broadband transient for labial and voiced-stop ... | accepted, postponed | t hold 65 ms (05f34db); p and k at 65 "flat or worse"; d release -30..-39 dB, refs -9..-18, b -44 / -46 (-20) (E). p part refuted by the word lists. Open: weak d and b releases, banked 2026-12-23. Start with LINE_D_BURST_CS and LINE_B_REL knobs in a pair after the P123 change. |
| P58 | Bursts from the pressure release, not a pop sample | already done | puhuja.cc:14900 area: with the line tract y = line_.output() * kLineGain overwrites glottal + pop, so popScale_ is never heard. The audit asked for is done by reading: the line's release comes only from hump area and cavity pressure. |
| P60 | Burst strength from the built pressure | refuted | lens50 E lens 26: d b k releases are 10-24 dB too weak. Scaling gains down with pressure would weaken releases that are already too weak; the flow follows the pressure anyway. |
| R161 | Stronger release burst for b d g (+3-6 dB) with short (5-10 ms) burst. | accepted, postponed | = S13. |
| R173 | Burst amplitude relative to following vowel: fit to the reference. | accepted, postponed | = S13. |
| R162 | Burst spectrum per place: b flat-low, d high 4 kHz+, g compact mid (velar pinch). | already done | per-place slits and jets: LINE_K_SLIT_*, LINE_K_X_FRONT 0.72, LINE_P_JET_D, LINE_T_JET_D. Place-specific bursts exist. Their spectra were not measured in the review. |
| R166 | Release speed: faster articulator release in stops (sharper transient). | refuted | kHump release 6 ms to 2 cm^2; LEARNINGS: burst ideas within noise or worse, movement wins. Screened with 14 burst and pressure knobs: nothing beyond seed noise. |
| P59 | Aspiration colour after p t k | accepted, postponed | lens50 E "Not reached: VOT and burst spectra"; t puff changed since (LINE_T_VOT_HOLD_MS 65). Measure puff spectra of p t k, 0.3-2.5 against 2.5-8 kHz, on renders of today against the readings. Waits for render time. |
| R165 | Aspirated p t k: aspiration noise shaped by following vowel formants. | already done | line.cc:1638 drives noise at section 1 through the opening tract. Physically shaped by the next vowel. |
| R78 | Aspiration (VOT) durations per place: p 55, t 70, k 80 ms; reference. | already done | LINE_T_VOT_HOLD_MS 65 (05f34db); p and k tested at 65: flat or worse. Per-place times were tested against word lists. |
| R163 | Voiced stops: voice bar in closure at the reference's level (LINE_VSTOP_VBAR_). | already done | INPUT.md:3439: b d g voiced throughout, bar -10..-20 dB; LINE_EXPAND_PHYS wall yielding. The bar comes from the yielding wall; LINE_VSTOP_VBAR_* stay off. |
| R164 | Prevoicing only intervocalic; word-initial b d g voiceless unaspirated (short VOT ... | refuted | LEARNINGS.md: VOT and voice-bar ideas "within noise or worse" for b d g. A voiced initial stop is legitimate English and no gain was measured. |
| R77 | Stop closure durations fitted to the reference per place and voicing. | already done | DUR_CS_VLSTOP / _VDSTOP, taps 23 / 16 ms (refs 25), EN_TIMING 1. Closures are set per class and context; the one large misfit (taps) was fixed. |
| R170 | Closure duration fit per place (see 77). | already done | = R77. |
| R171 | Formant transitions into/out of stops 30-50 ms with correct loci (d locus 1800 Hz). | already done | lens50 D lens 21: labial, velar and t d locus slopes inside the reference range. Transitions fit; only the alveolars as a whole are a little low. |
| R174 | Velar fronting before front vowels (key vs cool). | already done | LINE_K_X_FRONT 0.72, LINE_KV_X_FRONT 0.735. k is fronted before front vowels. |
| S12 | Initial g about a third right (LEARNINGS.md). | accepted, postponed | lens50b-cand dictionary: g before a o u: male 83 %, female 57 % (64 % before 2026-12-23). Solved for the male. Female gap: compare her g F2 / F3 pinch with his, start with per-voice @f values of the LINE_G_* knobs. |
| P66 | Voiceless sonorants (l̥ in "play", "clean") | already done | LINE_P_LIQ_ASP, LINE_PL_REL_FRIC 2.12, LINE_PL_VOT 0.94. p and k before l r are voiceless and hissing, tuned by ear and gate. |

## 4.5 Stop variants: flap, glottal, unreleased, nasal and lateral release

| ID | idea | decision | why |
|---|---|---|---|
| P122 | Flapping of t/d between vowels | already done | EN_FLAP_CS 1, EN_FLAP_D 1, EN_FLAP_LINK 2 (ede19e3), accepted by ear. Taps in and across words. One wrong context remains: see P73. |
| R167 | Flapping of t/d between vowels (butter, water) as the reference does. | already done | = P122. |
| P123 | Glottal reinforcement of final t | accepted and fixed | Accepted by ear, on: t before w, l, n is a soft touch (LINE_T_GLOT_CS 2, LINE_T_GLOT_AC 0.05); it dips 19-22 dB instead of 51-56 (references 18). |
| R169 | Glottalized final t (t̚ʔ) before consonants. | accepted and fixed | Accepted by ear, on: t before w, l, n is a soft touch (LINE_T_GLOT_CS 2, LINE_T_GLOT_AC 0.05); it dips 19-22 dB instead of 51-56 (references 18). |
| P124 | t-glottalling as an optional style | refuted | dialect style; owner's reader is a default American voice; the "button" case is P73. No user wish and a known loss of t's in the word test. |
| R168 | Unreleased final stops in clusters (that time). | already done | puhuja.cc:10860: before another plosive the first is not released. "that time" is unreleased today. |
| P73 | Nasal release of stops ("button", "hidden") | accepted and fixed | Accepted by ear, on: a t instead of a tap in written, button, certain (EN_FLAP_TEN 0). |
| R172 | Nasal release (sudden-ly) and lateral release (little). | accepted and fixed | Accepted by ear, on: a t instead of a tap in written, button, certain (EN_FLAP_TEN 0). |
| P74 | Lateral release ("little", "bottle") | already done | EN_FLAP_SYLLABIC_L 1: t d before syllabic l are taps ("little", "mortal"). The American voice taps here; a lateral release is a British variant. |
| R187 | Syllabic n and l (button, little). | refuted | syllabic l exists (english.cc:3005); syllabic n after t d s z: 96 errors against 34 (english.cc:2977). l is done; n was tried and the n was lost. Only the tap before ən needs fixing (P73). |

## 4.6 Approximants and l

| ID | idea | decision | why |
|---|---|---|---|
| P121 | Dark vs clear l by position | accepted, postponed | onset minus coda l F2 0.7-0.9 st, refs 2.8-3.8 (E); LINE_L_CODA_MIX 0; REPORT banks "darker coda l"; "feel it" already gets the onset shape. Pair with LINE_L_CODA_MIX 0.3 (row ɑ), male first, guard word "help". Banked yesterday, so only when the owner wants l work. |
| R179 | Dark l in codas (low F2 ~900), light l in onsets. | accepted, postponed | = P121. |
| R193 | l-vocalization partial in "milk"-type coda clusters. | refuted | no code or complaint; owner on "help": too much movement (INPUT.md:158). A dialect detail with a risk to l words and no evidence of a gap. |
| R178 | Lower l ɹ w j by 1-4 dB (fit each). | already done | lens50 E lens 28: l ɹ w j levels within 1 dB of the references' range. Levels fit. |
| R79 | Duration of l, r, w, j shorter (they are also too loud). | already done | DUR_CS_M_LIQ 0.5, DUR_CS_M_GLIDE 0.5, EN_TIMING 1. Liquids and glides are shortened in connected speech. |
| R189 | Approximants with less frication noise (check none is added). | already done | LINE_FRIC_A1 0.224 cm^2: silent above it, approximants 0.25-0.55. No frication in approximants by design. |
| R190 | Approximant constriction area slightly larger → weaker, more vowel-like. | already done | = R178; LINE_L_AC 1.63, LINE_J_AC 0.33, LINE_R_AC 0.55. Areas tuned, levels in range. |
| R180 | ɹ: bunched, F3 low, lip rounding. | already done | LINE_R_X 0.645, LINE_SUBLINGUAL, LIQ_R_APH 0.6; F3 in range (E lens 28). Bunched ɹ with pharynx narrowing and low F3 exists. |
| R181 | w: faster glide, quicker transition into vowel. | refuted | INPUT.md:2857: owner found "way" / "how" too fast; w snap slowed (LINE_W_PRE_SHAPE_MS 60). A faster w was the complaint. |
| R182 | j: short, F2 high glide. | already done | LINE_J_X 0.618, LINE_J_AC 0.326, DUR_CS_M_GLIDE 0.5; level in range. j is short with a high F2. |
| R195 | Fit sonorant durations along with levels. | already done | = R79, R178. Levels and durations both handled. |

## 5.1 Velum and nose coupling

| ID | idea | decision | why |
|---|---|---|---|
| P4 | Glide the velum port every substep | already done | LINE_VELUM_GLIDE 1 (4238f46, owner "sounds good"). In since 2026-12-12. |
| P76 | The velum on its own slow time constant | refuted | lens50 C lens 16: vowel nasalisation NO GAP; LINE_VELUM_GLIDE 1. Timing already matches the readings; a velum follower would force a retune of all accepted nasal knobs for no measured gain. |
| R186 | Velum glide (now on) timing: velum lowers earlier before coda nasal. | already done | LINE_ANTICIP_NASAL 0.41, LINE_NASAL_LEAD_MS 40; lens 16 no gap. Early velum lowering exists at the right amount. |
| P72 | Nasal coarticulation from the vowel's middle | already done | LINE_ANTICIP_NASAL 0.41; lens50 C lens 16 no gap. Vowels before nasals are nasalised at the reference amount. |
| R185 | Vowel nasalization before coda nasals (anticipatory), reference amount. | already done | = P72. |
| P78 | A slight constant nasal leak in relaxed speech | refuted | lens 16: no gap in nasalisation; port floor 1e-3 cm^2 (line.cc:1454). A leak adds nasality nobody asked for. |
| R110 | Check velum resting opening in oral vowels (should be ~0). | already done | line.cc:1454 anT = max(an * scale, 1e-3) cm^2. Port is shut to 0.001 cm^2 in oral vowels. |
| R109 | Nasalization leakage in vowels near nasals: reduce if it causes the 1-2 kHz dip (nasal ... | refuted | lens 16 no gap; male 1-2 kHz in range (lens 18); the hole came from F2/F3 bandwidth. Leakage is not the cause of the dip. |
| R28 | Male nasal coupling level vs reference nasals. | already done | lens50 E lens 29: m n ŋ level and tilt inside the reference range. Level fits. |
| P82 | m -> vowel slurps | accepted and fixed | Chirp and snap limits measured again on the accepted sound, with three places for m into a vowel. The old failures are kept in ref/ideas/triage/log. |
| P81 | Nasal vowels (French, Portuguese) at a natural velum rate | already done | d64219d: nasal vowel after a plosive keeps its port, "fr new are good"; LINE_VELUM_GLIDE 1. Port rate is glided and the French and Portuguese case was accepted. |

## 5.2 Nose resonances and nasal murmur

| ID | idea | decision | why |
|---|---|---|---|
| P71 | Sinuses tuned per voice | already done | LINE_NASAL_SCALE_F 1.11 (puhuja.cc:2761), LINE_SPHENOID, seeded nose. Per-voice nose length plus seeded anatomy exist. |
| R111 | Sinus/paranasal resonances: verify they do not create dips in oral vowels. | already done | sinuses hang on the nasal line behind a port of 0.001 cm^2 in oral vowels (line.cc:1454). They cannot act in oral vowels. Inferred from the code, not measured. |
| P75 | Nasal murmur antiresonance from the closed mouth | accepted, postponed | lens50 C: murmur at 1-2 kHz 5 dB under the range; oral side branch is physical; no zero-frequency tool. Write a tool that gives the murmur zero per m n ŋ from the area function. Of use if nasal place errors get attention (P77). |
| R183 | Nasals: murmur level and antiformant fit to the reference. | accepted, postponed | = P75; level part is done. |
| P77 | ŋ's oral cavity against m / n | refuted | port 0.8 cm (m) / 0.7 cm (f) behind the ŋ centre: my estimate leaves about 1.6 / 0.6 cm^2 there, not shut; LINE_NG_X_KG 0.5-1: "no gain" (NG agent 3). No geometric bug, and the homorganic ŋ was tried. Female final ŋ words 71 % against 86 % is a separate female gap. |
| R188 | ŋ distinct: velar pinch in adjacent vowel. | already done | LINE_NG_PRE_SHAPE 0.92, _PRE_MS 60, _PRE_X 0.72. The velar pinch before ŋ is built. |
| R184 | Nasal place transitions in the adjacent vowel formants. | already done | LINE_N_PRE_MIX 0.62, LINE_N_REL_MIX 0.56, LINE_NG_PRE_*, LINE_M_APPROACH_MS 50. Place transitions exist for all three nasals. |
| P79 | Each voice its own nose, picked for timbre | already done | Synth::setNoseSeed, PUHUJA_NOSE; seed chosen by ear 2026-12-10. Done; a described nose is not needed. |
| P84 | Nasal honk at female f0 | accepted, postponed | no nasal measure in tools/voiced.py; no owner complaint found in INPUT.md. Measure peak-to-neighbour harmonics at 200-400 Hz in her nasals across f0; fix with LINE_NASAL_LOSS@f only if a peak shows. |
| P85 | Nasal coupling in the beauty metric | accepted, postponed | tools/guards.py checks snaps, artefacts, formant speed; nothing nasal. Search postponed by the owner 2026-12-23. Add together with P69 before the search restarts. |
| P83 | Voiceless nasals (Welsh, Burmese) | refuted | no Welsh or Burmese reader; LINE_NASAL_NOISE 1 already gives nasal flow noise. No language needs it. |

## 6.1 Lazy formants and critical articulators

| ID | idea | decision | why |
|---|---|---|---|
| P111 | Critical-only control: build only the formants each phoneme needs | refuted | lens50 D lens 22: SPLAN_NONCRIT_W built, at 0.2 / 0.02 context slopes change <= 0.01, F2 median 2 cents. Built and measured without effect: the vowels' own demands fix the path. What works is moving the vowel's target (RED_FULL, on). |
| R202 | Lazy formants (owner's theory): only build the critical formants per phoneme. | refuted | = P111 |
| P112 | Let non-critical articulators drift to the neighbours' targets | refuted | = P111; free channels already coast on SPLAN_REL (puhuja.cc:1921). |

## 6.2 Organs, gestures and their speeds

| ID | idea | decision | why |
|---|---|---|---|
| S6 | One sliding constriction (memo #3, #21, #22). A narrow constriction with air through ... | accepted, postponed | Measured: LINE_MULTI_CONSTR 1 nearly ends the sliding slit (3.1 -> 0.35 sections) and quiets chirps 6 dB, but adds release pops (loudest peak +4 to +7 dB, snaps 5.5 -> 8.8 dB). Cure its releases first. |
| O11 | One constriction against one per organ. Today one constriction slides between places; ... | accepted, postponed | A three-articulator option exists, off (LINE_MULTI_CONSTR, puhuja.cc:14049); lens50 D 24: 3 of 28 cross-organ pairs overlap. Waits for the S6 test. If better by ear, make it the default and retire the LINE_X_ARTIC_* join rules one by one. |
| O12 | Gestures instead of phoneme targets. Speech is overlapping gestures (articulatory ... | accepted, postponed | Planner is still per phoneme (addShapeDemand, puhuja.cc:15497); lens 24: audibility of missing overlap not shown. Waits for S6 / O11 to show that overlap is audible; then per-organ timing in the demands. |
| P114 | Own mass and speed limits per articulator | already done | puhuja.cc:15650 TRANS_VEL_ / _ACC_ / _VMAX_ TONGUE, LIP, BODY; lens50 D 20: kinematics no gap. Nothing to do. |
| R199 | Gesture time constants per articulator: tongue tip fast, tongue body slower, jaw slowest. | already done | = P114 |
| P115 | The jaw as an articulator carrying lips and tongue tip | accepted, postponed | No jaw channel; lens50 D 21: F1 context slope 0.15 / 0.11, all 15 references 0.40-0.82, wrong sign before voiced obstruents. Banked 2026-12-23. Start with lens D proposal 3: mouth area closing inside the vowel before b d g v z, off by default; waits for an ear slot. |
| R203 | Jaw coupling: jaw carries tongue and lips; lowers in open vowels. | accepted, postponed | = P115 |
| P113 | Asymmetric transitions: fast closing, slow opening | refuted | lens50 D 20: F2 speed, plateau, peak / mean speed at or near the references; 'the October finding is out of date'. No measured gap left; the review advises against more work on speeds. |
| R212 | Consonant-vowel transitions asymmetric: release faster than closure. | refuted | DESIGN_formant_planning.md 7c: approach and departure speeds equal within 15 %; lens50 D 20 no gap. Premise wrong: the asymmetry is valley against peak, not direction. |
| R210 | Velocity profiles bell-shaped (minimum jerk) for all gestures. | refuted | TRANS_JERK (puhuja.cc:15654) exists, 0; Gesture is a raised cosine; lens50 D 20 no gap, proposal 4: leave jerk alone. Knob exists, no gap to close. |
| R214 | Tongue tip and body independent: d in "dee" vs "doo" differ. | already done | lens50 D 21: t d locus slope inside the references; TRANS_ANT_* (puhuja.cc:7665). Nothing to do. |
| R201 | Fit formant transition durations to the reference (the review measured slow releases ... | already done | lens50 D 20: median F2 speed 3.2 / 3.6 oct/s (2.3-4.0, 2.2-4.5). Transition speeds are inside the references. |
| R200 | Fix Gesture::tick fractional-length shortfall (puhuja.cc:2387) — clean closures. | already done | GESTURE_SNAP = 1 (puhuja.cc:2499), 2026-12-13. Fixed: a fractional length ends at t = 1. |
| R260 | Gesture fractional length (puhuja.cc:2387). | already done | = R200 |
| P102 | Cross-fade between tract configurations when unreachable | refuted | Two tracts summed are unphysical; route rules LINE_X_ARTIC_* do the job (puhuja.cc:14040 ff.). Against the physical-mechanism rule, at double the cost of the line. |

## 6.3 Lip rounding and vowels across consonants

| ID | idea | decision | why |
|---|---|---|---|
| P119 | Anticipatory lip rounding over several phonemes | already done | shapeNeeds: lips 0.15 in d t n s z th dh (puhuja.cc:15470 ff.). Lips already anticipate across these consonants. |
| R196 | Longer anticipatory coarticulation of lip rounding (up to 2-3 phones ahead). | already done | = P119 |
| P118 | Vowel-to-vowel coarticulation across consonants (VCV) | refuted | Its mechanism is P111 (no effect, lens50 D 22); labial locus slope 0.87 / 0.93 is inside the references. Labials already take the vowel's shape; carry-over has no consistent sign even in the references. |
| R197 | Tongue body moves continuously across consonants (VCV) instead of returning to neutral. | refuted | = P118 |
| R205 | Cross-word coarticulation (no reset at word boundaries inside a phrase). | already done | planShapes plans a whole phrase; no reset at words (english.cc:4564 planSentence per phrase). Nothing to do. |
| P131 | Continuous plans across sentence boundaries without a pause | refuted | Every sentence end gets a pause (english.cc:5290 ff.) and the pause takes the new phrase's pitch (puhuja.cc:8500-8516). The case does not arise in reading; the profile mode replaces f0 by its own track. |

## 6.4 Undershoot, speaking rate and emphasis

| ID | idea | decision | why |
|---|---|---|---|
| P116 | Undershoot in fast speech | accepted, postponed | lens50 D 23: at -rate 1.2 the vowel space keeps 98-100 % of its spread: undershoot does NOT emerge, against the item's claim. Waits for reference readings at a second rate; then a target mix by duration as in RED_*. |
| R211 | Target undershoot depends on duration (Lindblom), fitted to reference reduction. | accepted, postponed | = P116 |
| R100 | Reduce formant undershoot in fast speech less aggressively (the reference keeps targets). | refuted | lens50 D 23: vowel space keeps 98-100 % of its spread at rate 1.2. Premise wrong: there is hardly any undershoot to reduce. |
| P134 | Speaking-rate-dependent targets | accepted, postponed | = P116; matters for -rate users only. |
| R198 | Gesture overlap increased in fast, unstressed stretches. | accepted, postponed | = P116 |
| P135 | Hyperarticulation on focus words | refuted | Proposed lever is the demand weight; lens50 D 22: weights and tolerance move vowel centres <= 3 cents. The mechanism cannot work. A target change on focus words would be a new idea. |

## 6.5 Joins between words

| ID | idea | decision | why |
|---|---|---|---|
| S4 | Single words are close to saturated; connected speech and speech in noise are where ... | no task | lens50 gate 2026-12-22: words 42089 of 58584, pairs 8277 (both runs). Statement of where the gap is; still true. |
| S5 | Stop + voiced th ("needed these", "and the"). The worst join class in the pair test: ... | accepted, postponed | LINE_STOP_DH_* on (puhuja.cc:12677); 41 of 144 right in Nov, not re-counted for this join since nd elision and taps. First recount the stop + th join from the current word-pair result; then work on the release if still worst. |
| R177 | ð after n/l assimilated (in the → [n̪n̪ə]). | accepted, postponed | No rule found; lens50 E 27: voiced th does not vary with context; banked 2026-12-23 (th by context). Waits for a pair test (in the, on this, all the); start as a knob in the english.cc phrase pass, off. |
| R194 | ð in "the" before vowels vs consonants (thee/thuh). | already done | english.cc:2819: 'the' before a vowel is thee. Nothing to do. |
| S7 | Word boundary at a final stop + vowel (memo #29). "at issue" is heard as "a tissue"; a ... | already done | EN_LINK_STOP_LEN 1.3 (english.cc:1057, owner: link 'much much better than pause'); taps EN_FLAP_LINK 2. Linking chosen by ear; a pause there was rejected. Remaining errors belong to the pair test. |
| S8 | Vowel + vowel across a word boundary. "Ma art" is heard as "mart". Some merging is ... | accepted, postponed | Glottal onset only at a phrase start (english.cc:3780); 'thee' covers the article (2819). Waits for a pair-test count of vowel + vowel joins; then a weak glottal onset for accented second words, off. |
| R213 | Vowel-to-vowel hiatus with a glide (the apple → j glide). | already done | english.cc:2819 (thee before a vowel: the glide comes from i); EN_TO_VOWEL 0: rounded 'to' rejected by ear. Nothing to do. |
| P126 | Place assimilation across words ("ten men") | accepted, postponed | No rule found; needs a lip closure overlapping the n. Waits for S6 (separate articulators make the overlap possible). |
| R206 | Assimilation of place across words (ten boys → tem boys) lightly. | accepted, postponed | = P126 |
| P125 | Palatalization across word boundaries ("did you") | accepted, postponed | No rule in english.cc; no evidence of the references' share on record. Count 'did you / would you' in reference readings first; if most palatalise, a knob in the phrase pass, off. |
| P127 | Linking and intrusive r as dialect options | refuted | English reader is American, rhotic only. No voice to apply it to. |
| R192 | Linking r (American always rhotic) consistent. | already done | Rhotic lexicon; no r dropping. Nothing to do. |
| R76 | Geminate across word boundary (this sound) one long s, not two. | already done | puhuja.cc:3558 sameAcross / wordJoin: same consonant across words is one long sound. Nothing to do. |

## 6.6 Articulation data and transitions to fit

| ID | idea | decision | why |
|---|---|---|---|
| P132 | Visualize trajectories from the articulation file vs EMA | refuted | lens50 D 20: trajectory kinematics have no gap; PUHUJA_SPLAN_TRACE and -a give the paths. It was to diagnose P111 / P113, both refuted. |
| R215 | Locus equations fit to the reference per place. | accepted, postponed | lens50 D 21: locus slopes inside but alveolars together 0.71 / 0.72 (0.87-1.00 m, 0.79-0.93 f). Left: s z n l targets nearer the vowel; waits for an ear slot, with the word gate as guard. |

## 7.1 Tempo and rhythm

| ID | idea | decision | why |
|---|---|---|---|
| R61 | Global tempo: shorten mid-phrase words ×0.80-0.85 so articulation rate reaches ~210 wpm. | refuted | b44ace3, owner on shorter vowels: 'dur1 and dur2 are rushed'; 20 % of it accepted. Faster speech was rejected by ear. |
| P149 | Rhythm: stress timing in English, syllable timing in Finnish | accepted, postponed | lens50 G 38: nPVI 25.8 / 22.0 by aligner, 44.5 / 38.8 by own labels, references 34.6-39.1: unclear. Waits for an aligner that does not compress durations. |
| R84 | Rhythm metric targets: %V, ΔC, nPVI from the reference; fit duration knobs to them. | accepted, postponed | = P149 |
| R73 | Speaking rate accelerates in long phrases, decelerates at the end. | accepted, postponed | lens50 G 41: phrase tempo sd 0.080 / 0.073 (0.090-0.145), neighbour correlation 0.03 (0.11-0.25). EN_TIMING keeps a phrase's time. Re-measure after it, then train a phrase-tempo output on the same corpus. |
| R65 | Stressed syllable lengthening relative to unstressed (ratio ~1.5-2) — check against ... | accepted, postponed | lens50 F 33: stressed-vowel length pattern r 0.27-0.34 (0.74-0.83); EN_TIMING scales whole words only. Extend the timing model to syllables; waits for trustworthy phone times in the reference corpus. |
| R85 | Use the duration ratio stressed/unstressed of each reference voice as a min/max envelope. | accepted, postponed | = R65 |
| R64 | Unstressed vowel reduction in duration (schwa 40-60 ms). | already done | EN_SCHWA_LEN 0.98 (english.cc:695), b44ace3. Shorter was rushed by ear (x0.85 rejected). |
| R72 | Function words very short (the, a, of, to: ~60-100 ms). | already done | EN_TIMING 1 scales function words too (english.cc:1684); EN_FUNC_STR_LEN 0.97 by ear. Lens G: no case for shortening function words as a class. |
| S23 | Rushed function words (168 ms against about 260 ms in the references) and noun/verb ... | already done | lens50 G 38: function words 1.09-1.10 x the references, not rushed; record / object / present in kHomographs. Premise out of date. |
| R70 | Polysyllabic shortening: syllables shorter in longer words. | already done | lens50 G 38: polysyllabic shortening 0.95 / 0.94, references 0.87-0.97. No gap. |
| R69 | Closed-syllable shortening. | already done | EN_TIMING has the coda size as an input (english.cc:1712); lens50 G 38 found 0.91 before it. Covered by the learned word lengths. |
| R71 | Clusters compress: each consonant shorter in a cluster. | already done | Klatt cluster rules, english.cc:604 and 980 ff.; EN_FRIC_CLUSTER_LEN 0.70. Nothing to do. |
| R90 | Do not lengthen every accented word equally; only the nuclear accent gets the big boost. | already done | EN_TIMING 1, EN_MELODY 1 grade words one by one (english.cc:1684, 3524). Accents are no longer lengthened alike. |

## 7.2 Duration models

| ID | idea | decision | why |
|---|---|---|---|
| P128 | Duration model by syllable structure and stress | already done | EN_TIMING 1 (f330668): held-out r 0.02 -> 0.81; Kennedy 0.41 -> 0.60 / 0.43 -> 0.62. Done at word level; the part inside the word is R65. |
| R66 | Fit a duration model per phone class from the reference's phones.tsv (already ... | accepted, postponed | = R65; waits for reliable phone times. |
| R82 | Check EN_UNSTR_VOWEL_MW and EN_VSTOP_LEN against reference distributions. | accepted, postponed | = R65 |
| R86 | Remove any fixed minimum phone duration that keeps short phones too long. | accepted and fixed | Accepted by ear, on: r before a vowel 88 -> 70 ms (EN_ONSET_R_MIN_MS_CS 70; references 68 / 59). |
| R80 | Nasal duration in codas vs onsets. | accepted, postponed | = R65 |
| R81 | Word-initial lengthening of the first consonant (slight). | accepted, postponed | = R65 |

## 7.3 Final lengthening

| ID | idea | decision | why |
|---|---|---|---|
| P130 | Final lengthening at phrase ends | already done | kFinalLengthSentence 1.3, EN_CFINAL / SFINAL; lens50 G 39: no gap in amount. Nothing to do. |
| R62 | Add phrase-final lengthening: last syllable rhyme ×1.4-1.6, nucleus and coda. | already done | = P130 |
| R88 | Sentence-final word slowdown matched to the reference's ~1.3 ×. | already done | = P130 |
| R67 | Pre-boundary lengthening graded: last word of the phrase also slightly longer before ... | refuted | lens50 G 39: six reference voices SHORTEN the vowel before the last one (0.87-0.97). Premise wrong. |

## 7.4 Word endings and voicing of finals

| ID | idea | decision | why |
|---|---|---|---|
| S10 | Final voicing (memo #5, #24). The vowel before a final voiced consonant is no longer ... | already done | EN_PRE_FORTIS_WHOLE 0.83, EN_PRE_LENIS_WHOLE 1.09 (english.cc:805); EN_FINAL_DEVOICE 0 (024d47f). Vowel length part is on, also across r l n m. Voicing in final th z zh stays with the consonant items. |
| P129 | Pre-fortis clipping | already done | english.cc:805 EN_PRE_FORTIS_WHOLE 0.83 / _LENIS_ 1.09, across a sonorant too (024d47f). Built as proposed. |
| R68 | Vowel length before voiced codas longer than before voiceless (bead > beat), ratio ~1.3. | already done | = P129 |
| S11 | Final p b g k near 0 % right in isolation (LEARNINGS.md). | accepted, postponed | LINE_FINAL_T_ASP 2 and clearer final k on (1aabb01); no count by position found since. First a per-position count of final p b g k in the current dictionary result; then the worst one. |

## 8.1 Phrase contour

| ID | idea | decision | why |
|---|---|---|---|
| P136 | Phrase-level pitch model with declination and resets | already done | EN_DECLINATION, EN_BG_START_ST 5.46; lens50 F 34: -1.7 / -1.4 st/s (-1.2..-3.1), no gap. Nothing to do. |
| R50 | f0 declination over the breath group by time, not by syllable count. | already done | = P136 |
| R46 | Pitch reset at each new sentence to the reference's reset size. | already done | lens50 F 34: reset 4.1 / 3.2 st, references 2.5-7.2. Nothing to do. |
| P92 | Phrase-start pitch jumps | already done | puhuja.cc:8500-8516: the pause takes the new phrase's pitch, 1 st below; f0 speed p99 170 / 221 st/s (REPORT). The jump's cause is handled; P238 would keep it so. |
| P155 | No pitch jump at phrase starts | refuted | lens50 F 34: resets 4.1 / 3.2 st inside the references 2.5-7.2. Starting from the last phrase's end would remove a reset that readers make. = P92 for the jump itself. |
| R55 | Phrase-initial onset at mid range, not at the top. | refuted | lens50 F 34: phrase start 0.8-1.2 st m, 0.1 f over the median; references 1.1-3.3. Premise wrong: starts are low, not at the top. EN_MELODY now lifts openers. |
| P144 | Downstep (EN_DOWNSTEP): tune by ear | already done | EN_DOWNSTEP 0.85 by ear (230d64d, 'down-new is ok'). Nothing to do. |
| R38 | Fit EN_DOWNSTEP (now 0.85) to the reference's per-accent step ratio. | already done | = P144 |
| P141 | Final fall depth by sentence type and speaker | already done | EN_FINAL_LOW, MEL_FIN 2.125, EN_LAST_V_START 0.9 by ear (52bb867). Nothing to do. |
| R39 | Add a final low boundary tone (L-L%) depth matched to reference statements. | already done | = P141 |
| R33 | Male final-word lowering to the reference's typical floor (~85-95 Hz). | already done | = P141 |
| R59 | Fit f0 at phrase-final syllable: the reference falls within the last syllable, not ... | refuted | 52bb867: fall inside the last vowel 5.1 / 4.2 st, references 1.3-2.4; owner chose the earlier fall. Premise opposite to the measurement and to the ear. |
| P158 | Hat pattern for neutral statements | refuted | english.cc:3199 ff. keeps the line between accents; EN_GACC_MIX 1.09; lens50 F 32 / 36: shapes and variety no gap. The plateau exists in effect and EN_MELODY now chooses word heights. |
| R56 | Pitch range per sentence varies with length (long sentences start higher). | accepted, postponed | decline by syllable count exists (english.cc:3088); start height by length not measured. Regress phrase-start pitch on phrase length in the melody corpus (cheap); add only if the readers show it. |
| R58 | Avoid flat stretches longer than 300 ms in voiced speech. | refuted | lens50 F 32 / 36: contour clusters and variety inside the references. No sign of flat stretches as a defect. |
| P156 | f0 range per voice vs human ranges | already done | lens50 F 32: excursion 6.2 / 5.6 st (4.2-8.3); next/melscore.py prints range and speed against 14 readings. Measured, no gap. |

## 8.2 Accents

| ID | idea | decision | why |
|---|---|---|---|
| S20 | Pitch follows word class, not phrase position (memo #28). Content words sit 2-3.7 ... | already done | fd754ad shallower dips by ear; EN_MELODY 1: r 0.42 -> 0.65 / 0.37 -> 0.61; EN_FUNC_LIFT_ST heard as neutral. Solved by the learned word melody. |
| R44 | Function words unaccented and lower in pitch. | already done | isFunctionWord unaccented (english.cc:432.); EN_MELODY grades them. Going lower is the wrong direction (S20). |
| P137 | Accent shapes: rises and falls, not only peaks | refuted | lens50 F 32: accent shapes no gap (entropy 2.65 / 2.38 bits, references 2.56-2.86). No gap to close; placement was the gap and is learned now. |
| R54 | Pitch accent shape library from the reference (H, L+H, H+!H) as templates. | refuted | = P137 |
| R45 | Accent peak alignment: late peaks in rising accents (peak in the following syllable ... | refuted | = P137 |
| R42 | Nuclear accent on the last content word, strongest in the phrase. | already done | kNuclearMin 8, EN_GACC_NUC 0.93, then EN_MELODY. Nothing to do. |
| R43 | Deaccent given/repeated words (the reference does this a lot). | refuted | lens50 F 33: given / new has no consistent effect in the references (-0.58..+0.63 st); kGivenScale 0.7 exists. Premise wrong. |
| R51 | Emphatic accents on contrastive words (lists: "friend and foe"). | accepted, postponed | kOpposites table on (english.cc:2848); other contrasts missed in 2 sentences (lens50 F 37), banked 12-23. Needs about 20 sentences with contrast first; then lens F proposal 5 behind a knob. |
| P150 | Focus from markup (*word*) | accepted, postponed | *word* emphasis needs the learned melody to make room for it. |
| R249 | Focus words given by a small heuristic (contrast, negation, "only"). | accepted, postponed | = R51 |
| R60 | Check pitch accent placement against the dictionary stress for compound words. | accepted, postponed | No compound rule found; lens50 F 33: 99 % of content words accented. EN_MELODY covers common pairs. Collect 30 compounds and count wrong ones before writing a rule. |
| R31 | Male pitch range per accent vs one male reference voice. | already done | lens50 F 32: male excursion 6.2 st (4.2-8.3). No gap. |
| R6 | Female-specific accent height: peaks +4-6 st above baseline instead of the male's ratio. | refuted | lens50 F 32: female excursion 5.6 st, inside 4.2-8.3. No sign that her accents are too small. |
| P157 | Female pitch movements proportionally larger | refuted | MEL_RANGE_F exists (english.cc:3425); lens50 F 32 no gap; 0.82 with the lift was heard 'didn't get worse or better'. Nothing to gain. |
| R36 | Compare puhuja and the reference f0 per word in Kennedy; list the 20 largest contour ... | already done | next/melscore.py: Kennedy word pitch against 14 readings, r 0.65 / 0.61 (references 0.72). Comparison made and used. |

## 8.3 Questions, lists and continuation

| ID | idea | decision | why |
|---|---|---|---|
| P138 | Question intonation | already done | kQuestionHigh 6, wh and either / or falls (english.cc:3240 ff.); lens50 F 37: +3.5 / +9.4 st, mostly no gap. Works. One wh-question ended at the median: too little evidence. |
| R41 | Question rise for yes/no questions; wh-questions fall. | already done | = P138 |
| R250 | Sentence-type detection (statement, question, exclamation) drives contour. | already done | english.cc:3240-3271; end marks are inputs of EN_MELODY too. Nothing to do. |
| P139 | List intonation (rising non-final items) | refuted | lens50 F 37: lists fall at the end, no gap; MEL_CONT 1.5 raises all comma ends; commaRun_ pauses. No measured need for a separate rise. |
| R52 | List intonation: each item rises, last falls. | refuted | = P139 |
| P140 | Continuation rises before commas | already done | MEL_CONT_M / _F 1.5 by ear (230d64d, 'comma is ok'). Nothing to do. |
| R40 | Continuation rise (MEL_CONT_, 1.5): fit its size and timing to reference commas. | already done | = P140 |
| R53 | Parenthetical phrases lower and compressed. | accepted, postponed | Relative clauses lower: belongs to the next melody training. |

## 8.4 Microprosody and smooth pitch

| ID | idea | decision | why |
|---|---|---|---|
| P142 | Microprosody through voiceless consonants | already done | kOnsetRiseVoiceless 1.047, kOnsetDipVoiced 0.971 (puhuja.cc:2053, 8587), F0_DIP_*. Exists; the dip inside voiced obstruents is R47. |
| R47 | Microprosody: f0 dips in voiced obstruents, raises after voiceless ones (the reference ... | accepted, postponed | lens50 F 35: f0 in voiced obstruents m +0.1..+0.2 st, references about -0.66; banked 12-23 'small or probably inaudible'. Waits for an ear slot. Start: -0.7 st in the middle of b d g v z dh, knob off. |
| P143 | Intrinsic f0 by vowel height | accepted, postponed | lens50 F 35: high minus low vowels -0.3..+0.1 st, 14 references all positive +0.3..+1.4; banked 12-23. Build with R47 as one pair: +-0.4 st where the vowel's pitch is set (puhuja.cc:8501), not in singing. |
| R48 | Intrinsic f0: high vowels slightly higher. | accepted, postponed | = P143 |
| P107 | Detect and smooth f0 stair-steps | refuted | lens50 F 35: planned and realised pitch agree, slope 0.87, lag 10 ms; 3 ms follower on a 5 ms plan (puhuja.cc:1906). No sign of steps; the folds' own control smooths further. |
| R49 | Smooth f0 with a critically damped 2nd-order filter (no corners) — compare jerk ... | refuted | = P107 |

## 8.5 Prosody from readings

| ID | idea | decision | why |
|---|---|---|---|
| S24 | Copy-prosody experiment (memo #41). Drive puhuja with a reader's prosody (a reference ... | already done | Copied-rhythm pair heard 2026-12-23: 'all afterwards was better'; led to EN_TIMING. Experiment made and acted on. |
| P154 | Prosody prior from human readings | already done | melody_model.inc, timing_model.inc: 9 voices x 1332 paragraphs; EN_MELODY, EN_TIMING on. Built as learned models. Level has no gap (lens50 G 42). |
| R37 | Use the existing reference mode (-prosody profile) as a fitting target for the ... | already done | tools/melody_train.py fits offline; no profile at run time. Done with a better method. |
| R294 | Contour clustering: which accent shapes the reference uses most; implement those first. | refuted | lens50 F 32: 8 contour clusters, use inside the references. Clustering was done; no shape is missing. |
| P160 | Prosody metric vs distributions | already done | next/melscore.py, timscore.py score against 14 readings, not one. Exists; making it a standing guard is P238. |
| P238 | A pitch-naturalness measure: f0 derivative distributions | accepted, postponed | A limit on pitch speed and range: make a tool of the measuring script when the melody is next touched. |
| P239 | A rhythm measure: syllable rate variability | accepted, postponed | = P149; add to the P238 tool once labels are comparable. |
| P159 | Prosody visualiser | accepted, postponed | No such plot; PUHUJA_MELODY_TRACE / _TIMING_TRACE and -words exist. Convenience only. Build it with the next prosody question that needs looking at. |

## 9.1 Where to break and how long to pause

| ID | idea | decision | why |
|---|---|---|---|
| P148 | A small dependency parse for phrase breaks | refuted | lens50 F 34: break agreement 0.83, reference with reference 0.74-0.85; G 40: 4 places only, references disagree. No measured gap; wrong breaks cost more. |
| R241 | Phrase breaks from syntax where the reference breaks without punctuation (long subjects). | refuted | = P148 |
| R242 | Don't break at every comma where the reference runs through. | refuted | lens50 G 40: comma pauses 245 / 230 ms inside 78-428; F 34 no gap. No measured need. |
| R75 | Remove micro-pauses inside phrases where the reference has none. | refuted | lens50 G 40: at unpunctuated reference pauses puhuja pauses at 1 of 4. Premise wrong: too few, not too many. |
| R253 | Long sentences: intermediate phrases with partial resets. | already done | planBreaths groups, EN_BG_* and EN_GACC_* per group (english.cc:3096, 3328). Nothing to do. |
| S21 | Pause hierarchy (memo #27). Sentence pauses barely longer than comma pauses (ratio ... | already done | EN_SENT_COMMA_RATIO 2.2 by ear (ede19e3): sentence 450 / 414 ms. Nothing to do. |
| P146 | Pause durations by punctuation and syntax depth | accepted, postponed | Pause grows with the phrase just said (english.cc:5262), not with the next one. Low value now. Regress pause on the next phrase's length in the melody corpus first. |
| R74 | Pause duration by punctuation fitted to the reference (comma, period, semicolon). | already done | lens50 G 40; EN_SENT_COMMA_RATIO 2.2, EN_PAUSE_COMMA_SCALE 0.7. Commas inside the references; sentences fixed. |
| P173 | Punctuation for prosody | accepted and fixed | Accepted by ear, on: "(in Oslo)." ends its sentence, brackets are lower and quieter (EN_PAREN_END 1, EN_TAG_AFTER_PERIOD 0). |

## 9.2 Pauses and breathing

| ID | idea | decision | why |
|---|---|---|---|
| P147 | Breath groups where the reader would breathe | already done | planBreaths (english.cc:2437). Nothing to do. |
| P62 | Inhalation noise between breath groups | already done | kInhaleNoise x LINE_INHALE_GAIN 0.06 by ear (puhuja.cc:14902). Nothing to do. |
| R217 | Keep audible breaths only at long pauses (sentence ends), softer. | already done | LINE_INHALE_GAIN 0.06: about -46 dB (ede19e3). Softer breaths accepted by ear. |
| R216 | Pauses silent or near silent (the reference) — lower LINE_INHALE_GAIN 0.81 toward 0.2 ... | already done | LINE_INHALE_GAIN 0.81 then, 0.06 now (puhuja.cc:14902). Gone further than asked. |
| R297 | Don't copy the reference's silence where human readers breathe, unless the owner ... | already done | Breaths kept, about -46 dB, by ear 2026-12-22. Principle followed. |
| R221 | Remove fade tails after phrase ends. | refuted | lens50 B 11: phrase-end decay slightly SHORT; breathy ends chosen by ear (911c139). Premise wrong. |
| R223 | Pause offset: onset of speech without a click or pre-breath noise. | already done | CREAK_END_OFF_MS 20 (puhuja.cc:2041): pause clicks 6-7 -> 0 per 24 s. Nothing to do. |
| R89 | Shorten phrase-initial silence/onset ramp. | already done | LINE_VON_ONSET_MS 40, CREAK_ON_PS 0 (ed77bbc); lens50 B 11: f 15 ms (7-13), m 38 (12-33). Close to the references on 10 tokens. |

## 10.1 Styles, emotion, markup and effort

| ID | idea | decision | why |
|---|---|---|---|
| P151 | SSML-like tags | accepted, postponed | english.cc:4925 [[ ]] lexer exists; no tag lexer. Waits for an application that needs it. Start in pushRead beside [[ ]] with break, rate and emphasis mapped to pauseScaled, rate_ and Word::contrast. |
| P152 | Speaking styles | accepted, postponed | -story exists, off (STORY_MODE; english.cc:3484, puhuja.cc:14612); no verdict on it found in verdicts.tsv or INPUT.md. Waits for the owner's ear on -story against the default; a second style (conversational) after that, as offsets measured between readings. |
| P153 | Emotion presets | accepted, postponed | no emotion presets; -story is the only style. Waits for P152 and P222; begin from source settings (setAdduction, press), not from melody. |
| P222 | Shouting and soft speech as physical effort | accepted, postponed | Expr::press, squeeze, setAdduction exist (puhuja.h:402); no single effort setting for speech. Waits for a use. Start: one effort number onto the lungs' pressure, adduction and level compensation; each effort needs its own word test. |
| P63 | Lip-smack and tongue-click micro-sounds | refuted | REPORT.md snaps / chirps rounds remove such sounds; owner 2026-12-22: "reduce snaps". The owner hears clicks as defects; adding them works against the click work. |
| P223 | Speaking with a smile | accepted, postponed | grep: no LINE_LIP_SETTING; LINE_VQF_*_LLIP are per-vowel female offsets only. Low value for reading. Waits for a wish for styles; start as one signed lip-length and lip-area offset, rounded vowels exempt. |
| P221 | the reference mode | accepted, postponed | grep: no the reference mode in puhuja.cc / puhuja.h. Waits for a use. Start: folds held open without vibration, glottal noise into the line; also a test of the h noise colour. |
| P224 | A rough / hoarse voice option | already done | Expr::fry, Expr::grit (puhuja.h:415,421), setDiplo, setCycleVariation (puhuja.h:301). The controls exist, off for speech; one combined setter only if a use appears. |
| R254 | Quoted speech with pitch register change. | already done | kQuoteLift 1 st, kSpeechTagDrop -2 st, accents x 0.4 (english.cc:484, 534, 3061). Quotations start higher, speech tags lower. |

## 11.1 Dictionary and letter-to-sound

| ID | idea | decision | why |
|---|---|---|---|
| P161 | Dictionary for proper names and recent words | accepted and fixed | Accented Latin letters (Dvořák, Łódź, Erdoğan) fold to plain ones instead of cutting the word. |
| P162 | Better letter-to-sound | accepted, postponed | test_english.py floor for unstored words is 58 % (ranks 20000-60000). Real but rare in read text. Start: lower --gain or raise --top in english_build.py and read the held-out share and the data size. |
| P171 | Inline phonemes | already done | english.cc:4925, inlineTokens; 69aeb10; tests/g2p.tsv. In use. |
| P172 | User exception dictionary file | already done | -dict FILE, loadEnglishDictionary (english.cc:2202); 69aeb10. In use. |
| P175 | British vs American | accepted, postponed | no en-gb switch; ɒ has a shape (Ph::OH). All tuning is on American readings; waits for a wish. Start with a token pass: coda R dropped, BATH list, LOT to ɒ. |
| P176 | Syllabification for duration and stress | accepted, postponed | onsetPair (english.cc:348) and syl[] in sayPhrase stay separate. Refactoring value only; learned lengths (EN_TIMING 1) now carry most of the effect. |
| R252 | Syllabification consistent with ambisyllabic consonants (flap rule). | already done | EN_FLAP_CS 1, EN_FLAP_D 1, EN_FLAP_LINK 2 (english.cc:3622, 3653). Taps within and across words accepted by ear on 2026-12-22. |
| P177 | Morpheme boundaries for allophones | accepted, postponed | suffixCandidate splits words but keeps no boundary; stress decides aspiration and flaps. Small effect. Waits for a word heard wrong; then carry a boundary mask in Word as flaps does. |
| P178 | Reader vs a large word list | already done | test_english.py: top 20000 >= 99.5 %, ranks 20000-60000 >= 58 % against cmudict-ranked.tsv.gz. Already in make test. |
| P180 | g2p regression list | already done | tests/g2p.tsv, read by tools/test_english.py. In use; the fixes of this triage add their lines there. |
| R251 | Dictionary pronunciation variants: pick American forms the reference uses. | already done | kReadings (english.cc:1961), OVERRIDES in english_build.py (every, different, because, new). Mechanism in place; wrong readings that depend on context are P163. |
| T27 | g2p reads a final period as part of the word ("This." → TH IH1 S, "The." → TH); the ... | already done | main.cc:422-446 splits the line at punctuation. Fixed: the period no longer reaches the rules. |

## 11.2 Numbers, abbreviations and symbols

| ID | idea | decision | why |
|---|---|---|---|
| S25 | These change only the affected inputs (memo #33-#36): a single newline read as a ... | accepted and fixed | Finnish digits are read as numbers (without case endings), also when the text comes in pieces (finnish_numbers.h). |
| P164 | Numbers, dates, times, currencies | accepted and fixed | "$5 million", "24/7", "9/11", ".5 percent", "1914-1918", "5G" are read as they are said. |
| P165 | Abbreviations and acronyms | accepted and fixed | No. 5, Capt., Lt., Col., Sgt., Inc., Ltd., Corp., Ph.D., "5 oz. of" no longer end the sentence; "etc. Then" does. |
| R246 | Numbers and abbreviations read the way the reference does. | accepted and fixed | "$5 million", "24/7", "9/11", ".5 percent", "1914-1918", "5G" are read as they are said. |
| P166 | URLs, emails, file names | accepted, postponed | "dot" and "at" exist (english.cc:5080-5090); https:// and paths do not. Rare in the texts read. Start with scheme and www. dropped and '/' as slash inside an address. |
| P174 | All-caps | accepted and fixed | HANDS, GIRLS, HENRY in capitals are words again; NSA, FBI stay spelled. |
| P179 | Symbols | accepted and fixed | & + = × # − ½ ¼ ¾ and km/h are spoken. |

## 11.3 Weak forms and stress in context

| ID | idea | decision | why |
|---|---|---|---|
| P163 | Homographs by part of speech | accepted and fixed | "can't live", "won't use it", "excuse me", "have not read", "not close", subject, perfect, survey, separate, estimate: the reading follows the words around it. |
| P168 | Weak forms of function words | already done | kWeakForms (english.cc:2262), applied in sayPhrase to unaccented inner words. Built, with strong forms at phrase ends and for contrast. |
| P117 | Stronger reduction of function words | already done | kFunctionWordVowel 0.83, EN_FUNC_WORD_DB -0.5; b44ace3 (by ear); EN_TIMING 1, EN_MELODY 1. Function words were shortened by ear and their lengths and pitch are now learned; no further pair needed. |
| R243 | Weak forms of function words (to → tə, and → ən, for → fɚ). | already done | = P168 |
| R248 | Clitic groups: the + noun as one prosodic word. | already done | weak the / ði before vowels with linking j (english.cc, sayPhrase); isNoSplitAfter; EN_TIMING 1. The article leans on its noun: no split after it, reduced, linked, length learned. |
| R207 | Reduce/elide schwa in fast unstressed syllables (family → fam'ly). | accepted, postponed | CMUdict family F AE1 M AH0 L IY0, camera K AE1 M ER0 AH0; only "every" is shortened. Waits for the owner's ear. Start with a list (family, camera, several, different) behind a knob. |
| R255 | Vowel reduction in unstressed prefixes (re-, de-, be-). | already done | CMUdict: before B IH0, return R IH0, believe B IH0; RED_FULL 0.5. The dictionary already has the reduced prefix. |
| P170 | Contractions | accepted and fixed | 'cause, 'em; "used to" with a t (but "is used to cut" with a d). |
| R244 | Contractions pronounced reduced. | accepted and fixed | 'cause, 'em; "used to" with a t (but "is used to cut" with a d). |
| P167 | Compound stress | accepted, postponed | grep: no compound rule in english.cc; the last content word takes the nucleus. EN_MELODY may cover part, not measured. Start with about 100 frequent noun pairs and compare syllable pitch with the readings. |
| R245 | Stress of compounds (WHITE house vs white HOUSE). | accepted, postponed | = P167 |
| P169 | Stress shift ("thirteen men") | accepted, postponed | grep: no clash rule in english.cc. Small effect. Start: swap primary and secondary stress before a stressed first syllable (thirteen men), knob off. |
| R247 | Secondary stress realized lightly. | already done | EN_SEC_VOWEL_LEN 0.55 (273c099, by ear); kSecondaryDb -4.3. Secondary stress is shorter and quieter. |

## 12.1 Finnish and its neighbours

| ID | idea | decision | why |
|---|---|---|---|
| P181 | Finnish vowel lengths and gemination | accepted, postponed | kDoubledConsonantFactor 1.4, long vowels from one reader (puhuja.cc:2103); no half-long second vowel. Waits for the owner's native ear and aligned Finnish readings. Start with a knob for the second vowel of kala, default 1. |
| P182 | Vowel harmony in coarticulation | accepted, postponed | grep: no harmony setting. Subtle. Waits for P181. |
| P183 | Final h and boundary gemination | accepted, postponed | grep: no boundary gemination; Token.wordJoin exists for English only (puhuja.cc:3563). Needs the word at its end while text streams, and a trigger list; waits for the owner's ear. Do with P181. |
| P184 | Estonian quantity with pitch | accepted, postponed | ET_OVERLONG 1 gives length only (lang_et.cc:83). Waits for an Estonian listener or a dict_rank_lang et gain. Start: early fall on overlong vowels through pitchEnd. |

## 12.2 Other languages and mixing them

| ID | idea | decision | why |
|---|---|---|---|
| P185 | Japanese pitch accent and mora timing | accepted, postponed | lang_ja.cc:26: accents "not known without a lexicon"; morae and JA_TONE built. Waits for an accent lexicon with a usable licence. |
| P186 | Mandarin tones and sandhi | already done | ZH_BU_YI 1 (lang_zh.cc:330), ZH_TONE_SANDHI 1 with half third (380). The rules asked for are built; tone carryover only if a listener asks. |
| P187 | Arabic pharyngeals and emphatics | already done | LINE_EMPH_MIX 0.5, LINE_EMPH_VOWEL_MIX 0.3 (puhuja.cc:3230, 3249); dark vowels lang_arabic.cc:656. Emphatics colour the neighbouring vowels. |
| P188 | Hindi breathy-voiced stops and retroflexes | accepted, postponed | retroflexes and ʱ murmur built (puhuja.cc:3174, 3273), "approximated". Remaining: murmur in the next vowel's onset, F3 dip before retroflexes. Waits for a Hindi listener or dict_rank_lang hi. |
| P189 | Bantu tones, prenasalized stops, real clicks | accepted, postponed | clicks are stand-ins (puhuja.cc:3334, LINE_CLICK_*). Small audience. Start with a sealed front cavity that grows, in line.cc. |
| P190 | French liaison, nasal vowels, uvular r | already done | FR_LIAISON 1 (langreader.cc:393, 1262), FR_R 3, nasal vowels by Shape::nasal. All three parts are built. |
| P191 | German final devoicing, ich/ach, uvular r | already done | coda r vocalised to ɐ̯ (langreader.cc:782); DE_R_TRILL 2; devoicing and ç / x in de_data.inc readings. Built; not checked by ear here. |
| P192 | Spanish/Portuguese taps, trills, reduction | already done | lang_iberian.cc: t d before i as ʧ ʤ in Brazil (596), Portugal's reduced ɨ ɐ u, taps and trills. Built as described. |
| P193 | Russian palatalization and reduction | already done | RU_REDUCE 2, RU_SOFT_GLIDE 1, RU_SOFT_ASSIM 1 (lang_russian.cc:315, 525, 447). Reduction and the glide out of soft consonants are built. |
| P194 | Per-language word test | accepted, postponed | tools/dict_rank_lang.py exists; ref/lang holds dict runs for it, fr, de only. Waits for processor time beside alasin. Start: record a baseline for each language on the present binary. |
| P195 | Code-switching | accepted, postponed | applyForeign covers ten German and three Latin words (english.cc:2136). Waits for a use. Start with a {de:...} span handed to LangReader on the same Synth. |

## 13.1 Singing interface and score input

| ID | idea | decision | why |
|---|---|---|---|
| P196 | Singing API | refuted | setPitch, setExpression, setLarynx ... (puhuja.h:273-465); notes live in pajupilli singer.cc. The note layer belongs to pajupilli; a second one would split the work. |
| P212 | MIDI / MusicXML input for melody and lyrics | refuted | pajupilli/src/midifile.cc and musicxml.cc exist. Belongs to pajupilli and is there. |
| P211 | Dynamics per phrase through subglottal pressure | already done | Expr::press along setExpression (puhuja.h:402). Exists. |
| P204 | Consonants placed before the beat | already done | pajupilli jazzsinger.cc:6538: "its first consonant before the beat". Belongs to pajupilli; nothing for puhuja. |
| P210 | Harmony voice generation from a melody line | refuted | outside a voice's job; pajupilli has choir.cc. Harmony is the arranger's decision. |

## 13.2 Voice qualities of singing

| ID | idea | decision | why |
|---|---|---|---|
| P197 | Vowel modification by pitch | accepted, postponed | Expr::open, cover exist; pajupilli PJ_SINGER_FTUNE 0 (sing_formant.cc:138), evenness plan used instead. Waits for the owner's ear, in pajupilli. |
| P201 | Formant tuning: F1 tracks the harmonic in high soprano notes | already done | Expr::open (puhuja.h:402); aims in pajupilli sing_formant.cc. puhuja's mechanism is complete; switching it on is P197. |
| P200 | Singer's formant | already done | setSingTract (epiArea, hypoArea; puhuja.h:332), Expr::ring; pajupilli PJ_SINGER_EPI_A 0.45. The physical route is built and used by pajupilli. |
| P202 | Head resonance amount by style | accepted, postponed | setHeadResonance exists; pajupilli jazzsinger.cc:4819 uses one amount (1) for all styles. puhuja is done. Open in pajupilli: a column in its style table; the owner asked for less in blues and folk (2026-12-08). |
| P206 | Register transitions with smooth passaggio | already done | Expr::thin, squeeze (puhuja.h:406); e2bc7f8, 94177ed. Ported. |
| P207 | Belting: higher closed quotient, louder, brighter | already done | Expr::squeeze, press, open, tilt (puhuja.h:402-406). Controls exist; a belting preset is a row in pajupilli. |
| P208 | Falsetto as a separate fold mode | refuted | Expr::thin 0..1 with squeeze (puhuja.h:404). A separate fold model would duplicate thin = 1. |
| P41 | False folds for effort and growl | already done | LINE_VENTRICLE 1 (line.cc:76: ventricle and false folds); Expr::grit "the false folds' growl". Static narrowing is on, the growl is approximated by alternating cycles; vibrating false folds only if asked. |
| P80 | The nose seed in singing | already done | nose seed 2 chosen by ear (b64fa38); pajupilli gives each singer a nose (jazzsinger.cc:4851). The question is gone: singers do not share one seed. |

## 13.3 Vibrato, note joins and styles

| ID | idea | decision | why |
|---|---|---|---|
| P198 | Natural vibrato | already done | setVibratoOrganic (puhuja.h:436); pajupilli wanders the rate itself (jazzsinger.cc:5321). Exists on both sides; pajupilli does not call puhuja's setter. |
| P199 | Portamento and scoops | accepted, postponed | scoops exist (stressScoopSt, scoopMostC in pajupilli singerstyle_data.h); no fall-off column. Belongs to pajupilli: note-end falls through Expr::cents. |
| P203 | Breath noise and onsets by style | already done | setOnsetStyle, Expr::adduct, setFirstBreath (puhuja.h:287, 446); releaseS in pajupilli's styles. Controls exist; the style values are pajupilli's. |
| P215 | Blues/folk style presets | already done | pajupilli/src/singerstyle_data.h has folk, jazz, ballad rows. In pajupilli. |

## 13.4 Measuring singing

| ID | idea | decision | why |
|---|---|---|---|
| P205 | A held-vowel test (the voiced test, slowed) | accepted, postponed | voiced.py options: no --held. Useful to pajupilli first. Start: a small driver on setPitch + setExpression, drift and settling time from the f0 track. |
| P213 | Pitch accuracy test: rendered f0 vs score, in cents | accepted, postponed | grep: no pitch_cents tool in puhuja/tools. Waits for the driver of P205. |
| P214 | Singing beauty test: harmonicity, vibrato regularity, no rings | accepted, postponed | = P205. Merge into P205; ranges by style need human sung notes. |
| P247 | Measure beauty on singing separately from speech | accepted, postponed | = P205 |

## 14.1 Female voice

| ID | idea | decision | why |
|---|---|---|---|
| S17 | Female voice pitch (memo #4, #23). Base pitch 135 Hz, set by an optimiser; the design ... | already done | kFemaleF0 215 (puhuja.cc:2142); help text 215 (main.cc); LARYNX_SRC_SHELF_F_DB 7.46. Pitch, help and her source shelf are done. |
| R1 | Raise kFemaleF0 from 127.5 toward 175 Hz (puhuja.cc:2034); one knob, the largest gap. | already done | = S17 |
| R20 | A/B the female at 160, 175, 190 Hz to find the owner's preferred identity, then refit ... | already done | = S17 |
| R13 | Fix main.cc help text (says 166) to whatever kFemaleF0 becomes. | already done | main.cc usage: "105 Hz male, 215 Hz female". Fixed. |
| R2 | Shorten the female tract: scale it /1.20 instead of /1.11 so formants rise ~1.5 st. | already done | LINE_TRACT_F 1.19 (puhuja.cc:14170). Her tract is the male's / 1.19. |
| R3 | Scale female pharynx more than oral cavity (women's pharynx is relatively shorter, ... | refuted | lens50 reports/C.md:74: a shorter pharynx at equal length lowers iː F2 2368 -> 2302, 2190. Measured: moves the vowels the wrong way. |
| R15 | Raise female F3/F4 via shorter front cavity; test the "brightness" centroid 1846 → 2200+. | already done | LARYNX_SRC_SHELF_F_DB 7.46: her 4-6 kHz -44.7 -> -40.4 dB; owner accepted 2026-12-23. Her dullness was mostly the source, not F3 / F4 (C.md lens 18). |
| P228 | Check the female voice's formant scaling (pharynx ratio) | refuted | = R3 (C.md:74, "refuted for this model"). The vowel refit 2972c88 solved the part that was real. |
| R5 | Give the female a wider f0 range (reference female semitone span is larger), not just ... | already done | F.md:16: median excursion 5.6 st, references 4.2-8.3; EN_MELODY 1 trained for each voice. In range before the learned melody, which now sets it. |
| R14 | Separate female breath-group declination from male (women decline less in Hz terms). | already done | F.md:32: declination -1.4 st/s, references -1.2..-3.1; EN_MELODY 1 per voice. No gap measured. |
| R11 | Narrow the female lip aperture slightly in rounded vowels to keep F2 shifts proportional. | already done | LINE_VQF_4 offsets for her uː; 2972c88: F1 0.0, F2 -1.6 st from the readings. Solved by fitting the vowel itself. |
| R12 | Make female vowel space larger (more peripheral targets) as female speakers typically do. | already done | 2972c88: iː uː æ ɛ refitted, owner: "after is better". Done for the four vowels that were outside the references. |
| P37 | Separate the male and female sources more | already done | any knob takes @m / @f: STRING_SHEAR@f 3.5, male 5.2 (ede19e3). The per-voice mechanism asked for exists. |
| R18 | Female vocal-tract-length perturbation per phrase ±1 % for liveliness. | refuted | H.md lens 46: "NO GAP over time" in the voice's colour (drift 0.52 dB, references 0.37-0.73). The measured lack is variation between contexts, not random change of tract length. |

## 14.2 Male voice

| ID | idea | decision | why |
|---|---|---|---|
| R21 | Add a gentle male f0 rise only if measured below the reference's male median; check ... | refuted | kMaleF0 105.3; F.md finds no gap in the male's melody or range. Condition not met by any record found; male reference medians in Hz were not found, so that part is unverified. |
| R27 | Male tract length: compare F4 (length-sensitive) against the male reference voices; ... | accepted, postponed | C.md lens 17: male above 4 kHz no gap; no F4 comparison found. Start: median F4 of front vowels, male against the readings, from existing trackers. |
| R32 | Male voice warmth: slight 150-300 Hz emphasis if reference male has more chest. | refuted | C.md lens 18: male spectrum within range, "near the dark side". More low end would move him out of the range. |
| R35 | A/B male against two reference males to avoid fitting one speaker's idiosyncrasy. | already done | lens50 used 15 reference readings, both sexes. Comparison with one speaker is no longer the practice. |

## 14.3 Voice design, new voices and blending

| ID | idea | decision | why |
|---|---|---|---|
| P216 | A voice design space: a few sliders | accepted, postponed | setVoiceBlend, setLarynx, setFoldMass, seedNose exist; no CLI flag but PUHUJA_NOSE. Waits for a wish for more voices. Start with -woman x and -nose n in main.cc. |
| P217 | Child voice | accepted, postponed | setVoiceBlend clamps to 0..1 (puhuja.cc:2856) against its own header (puhuja.h:268, "1.1 a little past her"). Waits for P216 and for the clamp to go; then judge blend 1.4 with light folds at 250 Hz. |
| P218 | Older voice | accepted, postponed | setCycleVariation, setPitchDrift exist; no age setting. Waits for P216. |
| P219 | A voice fitted to a short reference recording | accepted, postponed | speaker_stats.py, formant_fit.py exist; no VoiceSpec. Waits for P216. Copying a real person's voice stays a non-goal. |
| P220 | Keep voices consistent across languages | accepted, postponed | langreader setups change frication gain and aspiration, no per-language measure found. Start: voiced.py on one vowel run for each language, compare f0, tilt and harmonics-to-noise. |
| P225 | Reproducible voices from a seed | accepted, postponed | seedNoise and seedNose are separate (puhuja.h:696-700); streams already tagged (puhuja.cc:13553). Waits for voices or choirs that need one number. Start: seedVoice deriving both with tags. |
| P226 | Voice morphing between two voice settings over time | refuted | setVoice recomputes filters and line at once (puhuja.cc:2810-2935). An effect without a use; high cost and click risk. |
| P227 | Per-voice knob sets extended to every new voice | accepted, postponed | OUT_* corners and nasal scale interpolate (puhuja.cc:2890); larynx and LINE_*_F knobs still switch at 0.5. Do with P216, when blends become real voices. |
| P229 | A deep bass voice for singing | accepted, postponed | OUT_HP_HZ 64 fixed; blend below 0 is clamped away (puhuja.cc:2856). pajupilli's bass asks for woman -0.1 (jazzsinger.cc:98) and gets 0. Decide there whether the clamp goes; then let the high-pass follow f0. |
| P209 | Choir: several voices with detuning and timing spread | refuted | pajupilli/src/choir.cc; seedNose, seedNoise, per-voice Switches here. Belongs to pajupilli; puhuja's part is done. |
| P230 | A voice gallery page | accepted, postponed | no gallery tool; ref/voices_demo holds reference readings. Waits for P216; the fault half could be cut from tests/chirps.tsv, snaps.tsv, pops.tsv. |

## 15.1 Clicks, pops and rings: causes

| ID | idea | decision | why |
|---|---|---|---|
| P86 | Fade every switched quantity that stores air or flow | already done | LINE_VELUM_GLIDE 1, LINE_LIP_CAP_GLIDE_MS 10, LINE_EXPAND_OFF_MS 5, CREAK_END_OFF_MS 20; rule in CLICKS.md section 6. The audible steps are faded one by one. Only the tract length still steps (LINE_LEN_GLIDE 0, see P3); a shared helper class would add no known fix. |
| P87 | Audit plan-time setters | already done | puhuja.cc:2762-2907 (voice setup) and 13618-14672 (event apply / tick) hold every line_.set call; tools/chunktest.sh sizes 1,3,7,64,random. No planner call to a line_ setter is left; the chunk test with random cuts catches new ones. |
| P95 | Detect DC steps and remove their cause | refuted | rng.h:41 uniform in [-1,1), line.cc:760 (the DC source is gone); outputs high-passed (OUT_HP_HZ 64 / 109); closure_pops.py measures steps. Its named DC source is fixed and area steps in closures are already caught by the pop check; a second detector finds nothing new. |
| P101 | Unreleased stop into a fricative: open the slit over 5-10 ms | already done | snap list 12-23: And foe f 3.3 / 4.0 dB (limit 8; was 6.6 / 14.1); EN_ND_ELIDE 2. The listed failure is gone, mainly for lack of a d after n. A d after a vowel before f (good food) reads step 0.04 in the pop list. |
| P91 | The b -> ɹ release ring at its cause | already done | round2/chirp3.log and vowels/chirp.log: "break the bonds" b ping 17.9 m, 12.5 f dB (a ring is 28-45, voiced harmonics 7-20). The ring is no longer measurable at the listed place. |
| P99 | Pings in vowel middles (p99 22 dB) | already done | lens50 #10: male F2/F3 bandwidth accepted by ear: LINE_HF_BW@m 300, LINE_HF_FC@m 8000, LINE_PIRIFORM_Q@m 12. The cause proposed (too narrow bandwidths) was found and changed for the male. The vowel p99 ring was not measured again by me. |
| S16 | Clicks and snaps. The snap test still fails at 4-5 locations (mean about 8.5 dB); ... | accepted and fixed | Chirp and snap limits measured again on the accepted sound, with three places for m into a vowel. The old failures are kept in ref/ideas/triage/log. |
| R175 | Remove closure pops below the release (closure_pops.py remaining 25/18 over limit). | accepted, postponed | all limited places of tests/pops.tsv pass (0.00-0.05); CLICKS.md 6b: Kennedy b d g over 0.15: 25 f, 18 m. The remainder are b d g releases into vowels, perhaps plain bursts. Waits for the owner to hear the top of closure_pops.py --scan; clicks have low priority. |

## 15.2 Chirps and sweeps

| ID | idea | decision | why |
|---|---|---|---|
| P103 | s -> p: close the slit at a fixed place | accepted, postponed | The owner calls the chirps gone; S6 would replace it. |
| P104 | "No sweep while hiss" as a planner constraint | accepted, postponed | LINE_MULTI_CONSTR (e301afb, default off, line.cc:1230, puhuja.cc:14049) gives lips, tip and dorsum their own channels. Waits for P103 and for a chirp-list run and pair with the existing LINE_MULTI_CONSTR 1, which would replace the four place rules; no record of it being judged. |
| P90 | The 12 kHz line at "bitter peace" (female, every seed) | already done | round2/chirp3.log: line12 at bitter peace b 0.0 m, 9.1 f dB; mean over 46 places 9.8, maximum about 15 (base file: up to 55). The 12 kHz line is gone from the whole list; the cause of the cure was not isolated. |
| P105 | Check "of God", "the globe", "friend and foe" after each structural change | already done | tests/chirps.tsv, snaps.tsv and pops.tsv hold the rows; make check runs all three. "friend and foe" left the lists on 12-23 because its d is no longer made. |

## 15.3 Finding and testing artefacts

| ID | idea | decision | why |
|---|---|---|---|
| P89 | A sentence alone vs in context | accepted, postponed | no such tool; seeds.py gives the statistics. Statistical test with small expected yield. Start from seeds.py and per-phoneme band levels when a context-dependent start is reported. |
| P93 | Seed medians for snaptest | already done | tools/snap.py --seeds 1-21, tools/seeds.py. Done 2026-12-12. |
| P94 | Seed medians for the closure-pop check | already done | tools/closure_pops.py --seeds 1-21; and today f 0.01. Done 2026-12-12; the open failure was a cause and is fixed. |
| P96 | A high-band step monitor in debug builds | accepted, postponed | traces exist (PUHUJA_LINE_TRACE, _ENERGY_TRACE, _EVENT_TRACE) but no step monitor. Its three customers (P90, P91, P99) are gone. Build it at the next click whose event the traces do not show. |
| P106 | Spectrogram diff tool with phoneme labels | already done | tools/sono_diff.py (regions by phoneme and band, --set mode). Done 2026-12-12. |
| P109 | Every artifact test reports its worst event's time and phoneme | accepted and fixed | tools/cutlisten.py cuts a before / after pair with the place 2 s in and prints the lines to paste. |
| P250 | Report where each metric's worst moment is | accepted and fixed | tools/cutlisten.py cuts a before / after pair with the place 2 s in and prints the lines to paste. |
| P110 | One regression list of every owner-reported artifact, with audio snippets | accepted, postponed | ref/regress and tests/owner.tsv absent; the reports with dates are in three tests/*.tsv lists. Waits for the brought-up-to-date ledger (R299) and P250; then render its rows into one playlist. |
| P108 | Make detectors ignore the reference readings' fixed lines | accepted, postponed | chirps.py --wav has no filter for fixed lines; no reference reading feeds a detector limit today. Only needed with P252; start with a median-spectrum notch in chirps.read_wav. |
| P252 | Calibrate the chirp, ping and snap thresholds to human readings' rates | accepted, postponed | only the isolated spikes have a human range (6-14 per 10 s, lens50 Snaps); BEAUTY_METRIC 3: the glide count does not separate the readings. Waits for P248 (measures that do not follow noise). Then run them over the 15 readings and store p50 / p99. |
| P235 | A ring measure for decays after releases | accepted, postponed | chirps.py ping measures height, not decay time; no open ring at the listed places. Add a decay fit when a ring is reported again; human range from the readings. |
| P249 | Weight artifacts by audibility (masking) | accepted, postponed | no auditory.py; detectors use raw dB. Worth it, but no verdict set can validate it (163 new, 3 base). Waits for blind verdicts (T12). |
| R284 | Check each change with closure_pops.py and the intelligibility guard. | already done | Makefile: check runs poptest; tools/deploy_gate2.sh runs dictionary and pairs. In force; note that ref/check does not exist, so make check has not been run in this checkout. |

## 16.1 Output level and spectrum

| ID | idea | decision | why |
|---|---|---|---|
| R226 | Matching EQ: fit a 1/3-octave LTAS correction to the reference mean (separate per sex) ... | refuted | REPORT.md: balance fixed at the source by ear (shelves, fills); INPUT.md: pulling to reference averages "has been unsuccessful". An output patch over physics. |
| R103 | Compensate the output filtering with a matching high shelf. | refuted | droop is real: my calculation from line.cc:1058, 2117-2124 gives -1.3 dB at 10 kHz, -4.6 at 16; C.md lens 17 male top no gap. Hiss brightness was set by ear through this filter, and the owner's complaint is too much top. Cost small, benefit none. |
| R227 | Compensate the -4.6 dB at 16 kHz output droop. | refuted | = R103 |
| R229 | DC removal and very low-frequency cleanup (<60 Hz). | already done | OUT_LOWCUT_HZ 45.9 / 95.4, OUT_HP_HZ 64.4 / 109.4. Done. |
| R230 | Remove any residual aliasing above 10 kHz. | already done | Butterworth 18 kHz at 192 kHz (line.cc:1058); H.md lens 44 numerics: no gap. Done. |
| R234 | De-ess for female only (simple dynamic band) as a stopgap for 141. | refuted | her s ʃ lost 10-20 dB below 5 kHz with the dipole; REPORT.md raises f v z instead. Stopgap for a problem that has reversed. |
| R224 | Overall loudness: match LUFS to the reference for fair listening. | already done | voices level matched (kFemaleGain 2.9308), pairs matched in level (REPORT.md method lessons). A rule of the listening pairs, not of the synth. |
| R225 | Dynamic range compression gentle (reference output is fairly compressed). | refuted | G.md lens 42: level range in the references' range. Compression would raise breaths and noise with no level gap to close. |
| R233 | Per-voice output gain to equalize sexes. | already done | kFemaleGain 2.9308, readjusted at each source change. Done. |
| R240 | Final limiter only to prevent clipping, not shaping. | already done | no limiter in main.cc; float32 output; Kennedy peaks 0.15-0.21 (B.md, H.md). Nothing clips, so nothing is needed. |
| R232 | Check phase/polarity of output vs the reference (perceptually minor but for ... | refuted | polarity is inaudible here and no gate depends on it (not checked in every tool). No value. |
| R231 | Slight room tone? the reference is dry; keep puhuja dry. | already done | ROOM_LEVEL 0.5 accepted 2026-12-22: "new are better". Decided the other way by ear: a faint room. |

## 16.2 Sample rates and room

| ID | idea | decision | why |
|---|---|---|---|
| P298 | Output at 24 kHz and 16 kHz with proper anti-aliasing | accepted, postponed | no -sr option in main.cc; VocalTractLine scales with fs since 4223921. Waits for a user who needs it. Start: a polyphase decimator after pull(), 48 kHz path untouched. |
| R228 | Sample-rate: render at the reference's 24 kHz to compare like for like. | refuted | the tools resample for their judges (fold_guard.py resample_poly). Rendering at another rate would compare a different synth. |
| R237 | Static sample-rate coefficient captures made per instance (latent bug) to allow 24 kHz ... | already done | 4223921 "scale tract filtering with sample rate"; grep finds no static initialised from fs_. Done as far as grep shows; not rendered at 24 kHz. |
| P299 | A model of room and microphone as presets | already done | -room, -warm-room (proximity), -dry, ROOM_LEVEL (main.cc Room). The two useful presets exist; phone and hall have no user. |

## 17.1 Goals and targets of judging

| ID | idea | decision | why |
|---|---|---|---|
| O27 | The ear decides, the judge filters. The owner's ear has the final word; the ... | no task | standing rule (KNOB_SEARCH.md, benchmarking.md). Principle. |
| O28 | Goodhart's law. The search overfitted the 900 tune words (tune half up, held-out half ... | no task | principle; the tasks are T8, T10, T12. Principle. |
| O29 | Whose voice is the target. The reference readings are synthetic voices ... | no task | benchmarking.md: references are mild, for benchmarking only. Policy question already settled by the owner. |
| O30 | Intelligibility in noise is where the gap to the readers is largest and where a ... | no task | the task is T7. Opinion about the headline measure. |
| S3 | / measure / puhuja / reference / | no task | old numbers; 12-23: 42343 of 58584 words right = 72.3 % by spelling. Status table, out of date. |
| R296 | Separate "naturalness" from "reference-likeness": keep human-reader references to ... | no task | owner 12-06: "only ... a very mild reference". Principle. |
| R283 | Avoid fitting one female reference voice only: use the 6-voice median as target, the ... | already done | lens50 uses 8 male and 7 female readings with ranges. Current practice. |

## 17.2 Measures of beauty and naturalness

| ID | idea | decision | why |
|---|---|---|---|
| P231 | Validate voiced harmonicity against past verdicts | already done | lens50 A, lens 7: near chance; his pick in the female CD series had the worst harmonicity of six. Answered: the measure does not predict his ear. Consequence: use it as a veto against collapse, not as a reward (P257). |
| P232 | Human ranges for harmonicity, jitter, shimmer | accepted, postponed | ranges exist for jitter and half-harmonics (lens50 B.md, fold_guard.py LIMITS), not for hnr or shimmer in voiced.py. Run voiced.py --wav on the readings' vowel middles. Waits for the search to resume; P257 does not need it. |
| P233 | A roughness measure (30-150 Hz modulation) | already done | tools/fold_guard.py (half-harmonics) in make foldtest; roughness measured in lens 47. The roughness that occurred (period doubling) has a guard with limits. |
| P234 | A sharpness measure for harsh s and bright vowels | already done | lens50 H.md:52: sharpness m 8.8 (readings 7.7-12.5), f 8.2 (10.4-13.2): not harsh, the female is duller. Measured; no sharpness excess. The hiss levels per class were handled by the F / V / Z fills. |
| P236 | A continuity measure: flux at joins vs within phonemes | accepted, postponed | tools/boundary_flux.py and flux.py exist; no human ranges. Add ranges per class pair from aligned readings when transitions are next worked on. |
| P237 | A level-jump measure across phoneme boundaries | accepted, postponed | = P236 (a second column of the same table). |
| P240 | A combined beauty score fitted to the verdicts | accepted, postponed | tools/beauty_bt.py can fit; no model file; verdicts 163 new to 3 base "cannot calibrate a judge" (lens50 A.md). Waits for blind verdicts with real base wins (T12). |
| P241 | A noise floor for each component (seed spread) | already done | snap.py and closure_pops.py print the median, sd and seeds over; chirps.py medians of 21; voiced.py --harm. Done for the tests that gate; a just-heard step per measure is still unknown. |
| P242 | An anti-gaming check | accepted, postponed | no such script; no beauty score is optimised now. Needed only if a beauty number becomes a reward; the known exploit is covered by P257. |
| P245 | An auditory model front end for all measures | accepted, postponed | no auditory.py. Waits for P249. |
| P246 | A perceptual metric per phoneme class | refuted | lens50 A.md lens 7: the reference agreed with 11 of 22 of his choices; references as a target failed (INPUT.md 12-13). Similarity to readings does not predict his ear, per class or per utterance; the class gaps are already known from lens 26-29. |
| P248 | Measure on many texts (scan mode, event rates per minute) | accepted and fixed | The pause click is now in fold_guard.py (0.4 per 10 s today, 5-6 with the old fault put back). The sweep scan stays where it is. |
| P251 | A daily dashboard of metric trends over commits | accepted, postponed | no ref/trends.tsv. One row per deployed binary from make check. Waits for S16 and P248, else it plots stale limits. |
| P254 | A metric for breath integration: aspiration noise correlated with the glottal cycle | accepted, postponed | lens50 B.md:62: the measure "cannot separate noise from irregularity". Retry now that the female period doubling is gone; report only. |

## 17.3 Intelligibility judges

| ID | idea | decision | why |
|---|---|---|---|
| T3 | The knob search stopped producing validated gains around run123 (memo summary 1): ... | no task | owner resumed with forced choice 12-01; postponed again 2026-12-23. History; the judge items are T4-T10. |
| T4 | Score pronunciation, not spelling (memo #1). A heard word with the target's phonemes ... | accepted and fixed | gate_paired.py --homophones; benchmarking.md corrected (41702 right by spelling is 43884 by sound, 42089 is 44321). |
| T5 | Shuffled word orders (memo #2). The same audio in another order disagrees on 7-8 % of ... | already done | dict_rank.py --seed, patches 17 / 23; gate_paired.py z per draw; knob_fast.py shuffles each visit. In use; checks are run in two unseen orders. |
| T6 | A continuous score (memo #4). Teacher-forced log-probability of the target text ... | accepted, postponed | no log-probability score in tools/ (grep). Best route to a sharper judge. Start with the noise measurement on two seeds of the same binary; needs a free GPU. |
| T7 | Scoring in noise (memo #3). Clean / 10 / 5 / 0 dB with the readers as the ceiling: ... | accepted, postponed | tools/noise_prosody_eval.py has --snrs clean,10,5,0 and --transcribe; not used by a gate. Run it once on today's defaults against a reading, then decide on a place in the gate. Needs the GPU. |
| T8 | A locked test set (memo #6) that no search or gate reads; every current set has been ... | accepted, postponed | knob_fast.py --holdout-pairs exists; no list in ref/survey and fast7.sh does not pass it. Draw a new list from words never used, keep it sealed, read it only at deploys. Best done just before the next search. |
| T9 | Per-row results cached by audio md5 (memo #7). The gates now keep their per-word rows; ... | accepted, postponed | knob_fast.py caches by md5 and context_errors.py ranks contexts; no report by word and join of a gate pair. Extend gate_paired.py after T4 with wins and losses per phoneme context. |
| T10 | A second judge at deploy time (memo #8): a larger speech recogniser now, a phoneme ... | accepted, postponed | stt/models holds large-v3; dict_rank.py has --model; deploy_gate2.sh runs one model. Add an optional second run to the gate when the GPU is free (an earlier gate died of memory). |
| T13 | Re-align the readers independently (memo #12): their alignments are puhuja's own ... | already done | ref/review/vowstr/ctc.py: independent CTC alignment, used by lens50. Done; the DTW labels remain only in old tools. |
| T14 | The word-pair test as a guard. tools/pair_list.py → ref/survey/pairsA.txt (5857 pairs, ... | already done | deploy_gate2.sh prints pairs with z; lens50 gate: pairs 7939 -> 8277. Runs in every gate and is read in decisions. |

## 17.4 Listening tests and verdicts

| ID | idea | decision | why |
|---|---|---|---|
| P244 | A table of every listening verdict | already done | ref/ear/verdicts.tsv (214 rows), README.md, tools/verdicts_backfill.py. Built 2026-12-12; stale since, see R299. |
| T11 | A verdict ledger (memo #9): the owner's ear verdicts against the judge's numbers, as a ... | already done | = P244 |
| R299 | Record each owner verdict in INPUT.md and the distance tables. | accepted and fixed | The verdicts of 12-12 to 12-24 are in ref/ear/verdicts.tsv. |
| P243 | A listening helper that picks the most informative pairs | accepted, postponed | no metric agrees with his ear above chance (lens 7), so disagreement is uninformative now. Waits for T12 and a validated measure. |
| T12 | Blind A/B tool (memo #11): random order, hidden labels, an occasional identical pair. | accepted, postponed | lens50: "blind protocol: the owner's decision"; 78 % new, 1.4 % base, no identical controls. Waits for his yes: neutral names, random order, one identical pair in five. A 40-line script. |
| P255 | Treat the owner's "unsure / 1 % better" verdicts as ties in validation | already done | choice column has tie and unsure (ref/ear/README.md). The ledger separates them; any future fit must leave them out. |
| O32 | The owner's time is the scarce resource. Batch listening tests, make them blind and ... | no task | standing practice. Principle. |
| R286 | Listening panel: owner A/B with the reference as the third file (base / new / reference). | refuted | owner rule: pairs A vs B or A/B1/B2; references only a "very mild reference", in benchmarking only. A reference in every listening set steers to likeness, which failed (INPUT.md 12-13). |
| R279 | One knob family at a time, owner ear check after each family. | already done | lens50: "the accepted changes were heard one at a time", then together. Current practice. |
| R281 | Short 2-5 s clips for search, 10-40 s A/B cuts for the ear. | already done | owner's standing rule on file lengths. Current practice. |

## 17.5 Distance to the reference readings

| ID | idea | decision | why |
|---|---|---|---|
| R271 | Build one "reference distance" report per render: f0 stats, rate, LTAS, per-phone RMS ... | refuted | INPUT.md 12-13: "pulling puhuja towards them has been unsuccessful"; lens 7: his picks nearer the readings' brightness in 3 of 22. A distance report invites tuning to medians that failed; lens50 gives per-context diagnostics instead. |
| R272 | Make it a regression gate (tools/) that prints which dimensions moved toward/away. | refuted | = R271: as a gate it would reject changes he prefers. |
| R293 | Regression test that female identity metrics (f0, F1-F3) stay in reference range. | refuted | = R271; drift of her pitch and tract is T24. |
| R273 | Per-phone class tables from the phones.tsv files as fixed targets (no reference at ... | refuted | = R271; duration now comes from the learned timing model. |
| R285 | Track history of reference distance per commit (plot). | refuted | = R271 |
| R278 | Weight the objective by the largest gaps (pitch, rate, tilt first). | refuted | = R271 |
| R287 | Formant DB comparisons per vowel per voice (existing fdb tools in the folder of the ... | already done | tools/formant_db.py; vowel refits 2972c88 (f), 05f34db (m) used readings per vowel. Done and used. |
| R288 | MCD / mel-cepstral distance aligned by DTW as a coarse objective. | refuted | the search already has a word-by-word similarity term (knob_sim.py); it agrees with his ear 11 of 22. A coarser distance of the same kind adds nothing. |
| R289 | Per-word similarity ranking: find the 50 words most unlike the reference and inspect them. | already done | tools/zimt_words.py --worst N. Exists. |
| R290 | Spectrogram side-by-side pages (like the consonant atlas) for those words. | already done | tools/sonogram_compare.py, tools/sonograms.py. Exists. |
| R291 | Measure jitter/shimmer/HNR on the reference and puhuja with the same tool. | already done | lens50 B.md: jitter, shimmer and harmonicity table with one tool. Done; the excess it found was fixed by STRING_SHEAR@f 3.5. |
| R292 | Measure speech rate excluding pauses separately from pause durations. | already done | lens50 G.md: lenses 40 (pauses) and 41 (tempo) measured apart. Done. |
| R236 | Pre-emphasis consistency between analysis tools and synth. | refuted | the tools run the same analysis on both sides; the synthesizer has no pre-emphasis stage. A constant filter on both sides cancels in every comparison used. |
| R295 | Ablations: turn off one module (microprosody, coarticulation) to see its ... | already done | each new knob has an off value checked bit for bit (lens50 combined/off.params); swap tests in lens 1-2. Ablation is the normal method. |
| R298 | Re-run the 2026-12-13 review after each family to confirm gaps closed. | already done | ref/review/lens50/REPORT.md, updated to 12-24. The 50-lens review superseded it. |
| R300 | Document all of this only in benchmarking.md terms; code and commits stay ... | already done | benchmarking.md:1-9, the owner's rule. In force. |

## 18.1 Guards and limits of the search

| ID | idea | decision | why |
|---|---|---|---|
| P256 | Add the chirp test as a guard in the knob search | accepted, postponed | no chirp term in knob_fast.py; under LINE_NOISE_DIPOLE the list follows random wandering (lens50 Chirps). Waits for P248 and for the search, postponed by the owner on 12-23. |
| P257 | Add the voiced test's harmonicity to the search as a range penalty, not only a reward | accepted and fixed | Both knob searches refuse a value that lowers harmonicity by more than 2 dB. |
| P258 | Add English vowel runs to the voiced test so English vowel knobs are seen | accepted, postponed | voiced.py TEXTS and knob_fast.py VTEXTS: two texts, no English vowels. Add at the start of the next search: it changes the score's scale and the base. |
| T24 | Keep speaker identity out of optimisers (memo #19). The female pitch drifted to 135 Hz ... | accepted, postponed | PITCH_NATURAL_F0 and STRING_F0 are in ref/opt/greedy/g1.dims.tsv; knob_fast.py takes that list as it is. Take pitch and tract-length knobs out of the list, or give them a 1 % leash, before the next search. Waits for the search. |
| P267 | Hold-out word sets to detect overfitting to the training words | accepted, postponed | Held-out words in the search report: when the search resumes. |
| P268 | Re-check accepted knobs periodically: revert those whose gain vanished | accepted, postponed | no ablation tool; sweeps revisit knobs. Start with knob_stats.py z-tests on batches; waits for the search. |
| P269 | A "listening gate" every 100 knobs | accepted, postponed | no clips made at check(); batches went out without a listen. At each check write a 20 s before / after pair. Waits for the search; the veto of P257 is the first protection. |
| P271 | Track the search's cumulative effect on artifact tests per deploy | accepted, postponed | = P251 |
| P270 | A multi-objective front (words, beauty, artifacts) for the owner to pick on | accepted, postponed | k*.tsv keep words, similarity and harmonicity per side. Replay is possible; waits for the search and for T12. |

## 18.2 Search methods

| ID | idea | decision | why |
|---|---|---|---|
| P259 | Use more seeds for the word test where gaps are close to the noise | accepted, postponed | knob_fast.py --min-z exists (default 0); fast7.sh does not use it. Offer the owner --min-z 2 for the next search; he chose the forced move on 12-01, so it is his decision. |
| P260 | Use paired seeds for all candidates in a visit | already done | knob_fast.py: one draw per sweep, the same seeds on every side. In place. |
| P261 | Adaptive step size per knob | accepted, postponed | fixed --step 1.06. Waits for the search; judge gains with P267 first. |
| P262 | Drop knobs that never changed any output in 1000 visits from the search | already done | knob_fast.py reach: a knob that changes no sample hears nothing (visit 1294: 0 lines); OUT.reach.json. Dead knobs cost one reach pass per new output name, then nothing. |
| P263 | Group correlated knobs and search their joint directions | accepted, postponed | the word noise hides pairwise effects. Waits for a sharper judge (T6). |
| P264 | A Bayesian surrogate model over knobs to propose steps | refuted | about 1230 knobs, sd about 55-90 words. Too many dimensions for the noise; the 3-10 knob case is T17. |
| T17 | Bayesian optimisation for 3-10 knobs of one mechanism, once a continuous score exists ... | accepted, postponed | tools/simplex.py exists; no continuous score. Waits for T6. |
| P265 | CMA-ES on a small set of high-impact knobs | accepted, postponed | = T17 |
| P266 | Search per phoneme class with its own word set | accepted, postponed | knob_fast.py --flips and --knobs accept filtered lists; context_errors.py ranks contexts. Cheap to try at the next search with the weakest class; the full check stays the guard. |
| P274 | Search structural switches separately from continuous knobs | accepted, postponed | ref/opt/fast/switch.sh and ksearch/switch19-23.sh tried switches by hand. Waits for the owner's ear; PUHUJA_PARAM_SCHEMA now lists the switches. |
| P275 | Each search decision and its reason in a browsable table | refuted | k*.log and k*.tsv hold every visit in readable lines. A page over a paused search is below its cost. |

## 18.3 Search speed and running it

| ID | idea | decision | why |
|---|---|---|---|
| T15 | Time its stages (memo #42). 27-40 s per candidate where renders alone allow one per ... | already done | KNOB_SEARCH.md, "what one knob really costs" (2026-12-12/13). Measured and used for knob_fast.py. |
| T16 | Worker count against the CPU quota (memo #43). The unit was throttled in 26 % of ... | already done | tools/ks_cpu.sh 1400 % day and night; since 12-14 one render process. Solved; the timers are gone, which matters only if a wide search runs again. |
| T18 | Temp folders of killed runs. knob_search.py and dict_rank.py leave ks- / dict-rank- ... | accepted, postponed | 60 leftover folders, 6.4 GB: deleting them needs the owner's word; the clean-up helper goes with it. |
| P272 | Use the GPU for rendering batches | refuted | SPEED.md; CPU time x 0.62 since ef84fe5; the GPU is full with other jobs. Porting a branchy planner for a part of the render; the GPU is the scarcer resource. |
| P273 | Cache renders by (params hash, text, seed) | already done | knob_fast.py: exact reach by md5, base units kept, scores cached by md5. Done. |
| R280 | Search on CPU with 14 single-thread workers, or GPU int8 recogniser, once the budget ... | already done | owner 12-16: recogniser on the GPU, one render process. Settled. |

## 18.4 Fitting to the reference readings

| ID | idea | decision | why |
|---|---|---|---|
| R274 | Fit duration knobs by least squares to reference phone durations in Kennedy (aligned). | already done | EN_TIMING 1 (f330668), EN_WORD_CONTEXT_LEN 1. Solved better by the learned timing model. |
| R275 | Fit level knobs per phone class similarly. | refuted | lens50 A.md: a level fix by medians, "expect little"; medians as targets failed. Level differences left are about context, not class means. |
| R276 | Fit melody knobs to f0 contours with DTW alignment. | already done | EN_MELODY on for both voices (b112ffc). Solved by the learned melody. |
| R277 | Use perceptual similarity to the reference pool as the knob-search objective alongside ... | already done | knob_fast.py --sim 100 (knob_sim.py). Already in the score; it is a weak judge. |
| R282 | Male and female fitted separately (different targets). | already done | NAME@m / NAME@f defaults; separate vowel refits 05f34db, 2972c88. Current practice. |

## 18.5 A differentiable synthesizer

| ID | idea | decision | why |
|---|---|---|---|
| O16 | Why: the knob search is a noisy black-box search over hundreds of knobs. With ... | no task | introduction. Motivation. |
| O17 | What stands in the way: | no task | heading. Heading. |
| O18 | Chaotic folds. Gradients through a chaotic oscillator explode over long spans. ... | no task | obstacle, no task. Background for O23. |
| O19 | Discrete decisions. Events, switches, clamps and if-branches in the planner and the ... | no task | obstacle, no task. Background for O23. |
| O20 | Noise sources. Turbulence and aspiration noise: fix the noise draw ... | no task | obstacle, no task. Background for O23. |
| O21 | Long sequences. 48 kHz with substeps: backpropagation through seconds of audio needs ... | no task | obstacle, no task. Background for O23. |
| O22 | Possible routes, smallest first: | no task | heading. Heading. |
| O23 | 1. The tract alone. Port the transmission line (a few hundred lines) to JAX or ... | accepted, postponed | no differentiable tract in the tree; vowels are fitted by linefit.cc and hand refits. Start with a static area function to spectrum in frequency domain for one vowel; pays off for the female vowels that remain. |
| O24 | 2. A differentiable loss on the existing synth. Keep C++; use the gradient of a ... | accepted, postponed | no gradient tool; the recogniser in use gives no input gradients as installed. After T6: needs a framework with gradients. |
| O25 | 3. A neural controller over the physics. Learn the planner (targets, timing, pitch) ... | accepted, postponed | two parts are in: melody_model.inc (EN_MELODY) and timing_model.inc (EN_TIMING). Next controls would be level and vowel colour by context; waits for pairs showing that hand rules (RED_FULL) fall short. |
| O26 | First step: route 1 on one vowel and one fricative, against the reference readers. | accepted, postponed | = O23 |

## 19.1 Tests, checks and tools

| ID | idea | decision | why |
|---|---|---|---|
| P88 | Chunk invariance with sizes 1, 3, 7, 64, random | already done | tools/chunktest.sh: pieces 1, 3, 7, 64 and -chunk-seed 1, 2; en + fi, both voices; ebd3340. Built. Nothing left. |
| P277 | One `make check` that runs all ratchets with seed medians | accepted and fixed | make quick and check run the tube test, and the sameness check only against a named reference binary. |
| P278 | A CI job (local systemd timer) on every commit | accepted, postponed | no ref/ci, no post-commit hook, no puhuja unit in ~/.config/systemd/user. Waits for P277 (a check that can pass) and for a rule on load beside alasin. Start with a queue file plus a clean detached worktree. |
| T19 | A changed-set report before every sound-changing commit (memo #13): render a fixed ... | already done | tools/sono_diff.py --set BASEDIR NEWDIR (changed / unchanged items, ref/ideas/progress.md, idea 106); ref/rootcause/words/changed.py. The tool exists. Running it before sound commits is habit, not enforced. |
| T20 | A join scan as a standing test (memo #14): flag any narrow constriction that moves ... | accepted, postponed | tools/chirps.py measures slide (narrowest section moving with air) but only at the places in tests/chirps.tsv. Start from the slide measure over the word-pair list ref/survey/pairsA.txt (5857 pairs over all joins); needs a judged threshold. |
| T32 | A physics bench in make test (memo #38): formant bandwidths, closed-tract resonance, ... | accepted and fixed | tests/linetest.cc: resonances of a uniform tube within 4 % of theory, energy dies out, a moving narrow constriction stays stable. A counter for zeroed branches is left out. |
| P288 | Unit tests for TransmissionLine on known tubes | accepted and fixed | tests/linetest.cc: resonances of a uniform tube within 4 % of theory, energy dies out, a moving narrow constriction stays stable. A counter for zeroed branches is left out. |
| P289 | Golden spectra for a few vowels, to catch accidental tract changes | accepted, postponed | no tests/vowel_formants_base.tsv; vowel shapes changed on purpose 12-24 (05f34db, 2972c88). Waits for P288 and for the vowel refits to settle. Start with -w glottal vowels and tools/formant_fit.py, 3 % limit. |
| P282 | A determinism test across compilers and -march settings | accepted, postponed | Makefile uses -march=native; ldd: libm.so.6 is dynamic; no archcheck target. Waits for a real second platform. Start with an x86-64-v3 object directory and tools/bitcheck.sh between the two. |
| O14 | Chaos in the folds. The fold model is chaotic: one changed bit gives a different ... | already done | SPEED.md section 5; make bitcheck (same bits) and 21-seed medians in tools/seeds.py, chirps.py. Settled in practice: same binary gives same bits; sound-keeping changes must be bit-identical; everything else is judged on seed medians. |
| P283 | A sanitizer build (ASan/UBSan) in the test set | already done | Makefile: asan target, listed in check. Wired in. A tsan twin is not there; see P285. |
| P284 | Fuzz the text readers with random Unicode input | accepted, postponed | no tests/fuzz_reader.cc; asan covers Kennedy, tests/finnish.txt and -g2p only. Worth it for the -lang readers, which have no sanitizer run. Start by adding one short text per -lang code to make asan, then a seeded random generator (rng.h). |
| P285 | A thread-safety test for several voices at once | accepted and fixed | A test holds the duet to the sum of its two voices. |
| P287 | A streaming latency test: time from text to first sample | accepted, postponed | no latency option in main.cc. Waits for P294 (no budget defined, no interactive user). |
| P290 | A small Python binding for experiments | refuted | knobs are read once per process (params.h, static const); -r already gives float32 on a pipe. A binding could not change knobs between renders. The pipe with numpy does the job. |
| T25 | main.cc silent failures (memo #20): unchecked writes, unknown options spoken as text, ... | accepted and fixed | An unreadable parameter file, a number that is no number and a failed read or write are reported and change the exit code. |
| R238 | smoothstep NaN guard (a == b). | already done | filters.h:16: if (a == b) return x < a ? 0 : 1. Guard is in. |

## 19.2 Structure of the code

| ID | idea | decision | why |
|---|---|---|---|
| P280 | Split puhuja.cc (14 500 lines) into modules | accepted, postponed | puhuja.cc is 15757 lines (13 000 when written). Pure moves proved by bitcheck, right after a pajupilli sync (one was merged 12-24, be47967). Start with the breath planner and line control. |
| T30 | Split puhuja.cc (memo #40) in steps proved by cmp (emit is 5,351 lines, emitPlosive ... | accepted, postponed | = P280 |
| O13 | Planner and sample loop. Decisions belong in the planner as explicit events; the ... | accepted, postponed | = T31 |
| T31 | Decisions in the planner, not in the per-sample code (memo #39). The lineXShut event ... | accepted, postponed | the boundary is documented and tested, but control logic still sits in the per-sample code (puhuja.cc from about 13600). Go family by family, whenever one is edited anyway; each step bit-identical. |
| P281 | Document the event pipeline (plan time vs render time) with the chunk-invariance trap | already done | puhuja.h:102-120 comment block; chunktest with Finnish (ec3d117). Written and tested. |
| O15 | The formant tract as a second mode. It is now skipped in Line mode. Keep it as a fast, ... | accepted, postponed | = T29 |
| T29 | The formant cascade and the parallel noise branch are dead weight in Line mode. Since ... | accepted, postponed | -t formant still works and is listed in README and usage; skipped in Line mode since 351d315. Costs no render time now. Waits for the owner's word: keep as an option, or remove together with P280. |
| T28 | The README describes a formant cascade; the default tract is the transmission line ... | accepted and fixed | README says what the program is today. |
| P279 | Remove knobs whose default made them dead code | accepted, postponed | 5e38ba7 removed 50 rejected knobs bit-identically; blocks like VOWW_MIX 0.0 (puhuja.cc:307) remain. Worth another round per family. Waits for a list of off-by-default features the owner has settled; new knobs awaiting his ear must stay. |
| T23 | A knob registry (memo #18): warn on unknown knob names (a misspelling is silently ... | accepted, postponed | params.h reportUnusedParams warns for files, with a test; PUHUJA_PARAM_LOG lists knobs read; misspelt NAME=value in the environment is silent. A registry needs every knob declared in one place. The cheap parts are in T25; frozen lists stay by hand until then. |

## 19.3 Speed

| ID | idea | decision | why |
|---|---|---|---|
| T33 | Kennedy (male) at 1c7d9da: 266.7 G instructions. Main, byte-identical: 246.3 G (-7.7 ... | no task | numbers superseded: ef84fe5 gives CPU time x 0.625 male, x 0.615 female. Historical measurement. |
| T34 | Merge the bit-identical opt commits (memo #44, owner). | already done | REPORT.md Speed: "Of the old opt branch the rest is in main or no longer applies". Nothing left to merge. |
| T35 | One combined new baseline (memo #45, owner): the area glide by four square roots ... | already done | line.cc:365 uses four square roots; noise pow remains at line.cc:1761, 1766. The main part is in. The two noise pows change last bits for about 1 %: only with another new baseline. |
| T36 | What is left: the fold model (StringFolds::step) is 28 % of the time, the tract ... | already done | ef84fe5: fold tables cached (string.cc), wall losses vectorised (line.cc). The profile is out of date and its hotspots were treated; left are ntree loops under 6 %. |
| P286 | Speed benchmarks in the test set, with a budget per second of audio | accepted and fixed | make bench: processor time of two binaries in alternating pairs. |
| T37 | make bench (memo #46) on user-mode instructions (repeatable under load, unlike wall ... | accepted and fixed | make bench: processor time of two binaries in alternating pairs. |
| P291 | Vectorise the tract substeps across sections (AVX-512) and across voices | already done | ef84fe5: line.cc hfLoss and thermalLoss without a branch, now vector code. Done within a voice, same samples. Lanes across voices only serve choirs, which belong in pajupilli. |
| P292 | Precompute reciprocals of knob divisors in all busy loops | already done | kLungRInv, kWallMassInv (line.cc:24-25), kRoundInv (string.cc:109), kMovingInv (string.cc:234). Main loops have them. The few divisions left in line.cc are mostly control rate or optional branches. |
| P293 | Float vs double audit | accepted, postponed | double count: puhuja.cc 282 lines, line.cc 33, string.cc and folds.cc 0; times are already double (Event::t). Little speed to win and last bits change. Only together with another new baseline. |

## 19.4 Git, backups and working together

| ID | idea | decision | why |
|---|---|---|---|
| P276 | Commit or whitelist the new test files in .gitignore | accepted, postponed | The test tools the Makefile calls are not in git. Needs the owner's word; two files name reference voices and must be cleaned first. |
| T21 | Track tests, tools and documents in git; tag deployed states (memo #15, owner). Only ... | accepted, postponed | The test tools the Makefile calls are not in git. Needs the owner's word; two files name reference voices and must be cleaned first. |
| T22 | One worktree per session (memo #16). Two sessions share one dirty working tree; every ... | already done | git worktree list: 132 lines; TUNING.md:29 "Larger work goes in its own worktree". The practice is in use. The reverse problem now: about 130 old worktrees to clean up (T39). |
| O31 | Two sessions on one tree. Two sessions (the search and the artefacts work) share one ... | already done | = T22 |
| O33 | Write down what was decided and why. INPUT.md, LOG.md and the long commit messages are ... | already done | ref/ear/verdicts.tsv (214 rows) with README; INPUT.md "Standing rules"; REPORT.md refuted / banked tables. The decision index exists for sound. None for architecture, no sign it is missed. |
| T26 | Short commit subjects with fixed trailers (memo #17). Subjects average 451 characters. | already done | git log -40: median subject 81 characters; commits of 12-21 to 12-24 are one short line. The knob-search commits were the long ones. |
| T38 | Link libm statically and record the toolchain (memo #47): stored reference binaries ... | accepted, postponed | ldd puhuja: libm.so.6 dynamic; binaries in ref/opt/blend depend on it. Matters at the next glibc upgrade. Start by writing the glibc and compiler versions beside each stored binary; static libm only if bits then differ. |
| T39 | Disk. The root file system is at 92 % (212 GB free of 2.7 TB) after removing 76 GB of ... | accepted, postponed | df: / at 93 %, 200 GB free of 2.7 TB; about 130 old worktrees under ref/ and beside the repository. Waits for the owner's word on deleting. Start by listing sizes per ref/ directory and worktrees without uncommitted changes. |
| T40 | Backups. Whether the untracked files (tests, tools, documents, ref/) are backed up ... | accepted, postponed | deja-dup periodic = false, last-backup empty; no crontab or user backup timer; INPUT.md, LEARNINGS.md, most of tools/ are in no commit. The most serious open item here. Waits for the owner to name a destination; start with the text files, tools/, tests/ and ref/ear (small), then selected ref/ data. |

## 20.1 What puhuja is for

| ID | idea | decision | why |
|---|---|---|---|
| O3 | The TTS reviewer's point (REVIEW_MEMO.md): eSpeak NG is smaller and faster, and neural ... | no task | README describes the physical model. Statement of purpose. |
| O4 | Teaching phonetics and articulation. Show what the lips, tongue and folds do for each ... | no task | -a file (articulation) and tools/talking_head.py exist. A possible use, no task. |
| O5 | Speech therapy and clinical demonstration. Synthesise a specific error (a fronted k, a ... | no task | -practice 2/3 exists (05f34db). A possible use, no task. |
| O6 | Speech science. Test an articulatory hypothesis by building it: the "lazy formants" ... | no task | DESIGN_*.md hold such hypotheses. A possible use, no task. |
| O7 | Small and offline. A few MB, no model weights, streaming, deterministic: embedded ... | no task | binary 4.7 MB, streaming, no model files. A description. |
| O8 | Languages without data. Finnish and English share the physics; a new language needs ... | no task | 20 or so -lang codes in main.cc usage. A description; largely shown. |
| O9 | Voice design and singing. Age, sex, effort and voice quality as physical parameters, ... | no task | singing interfaces merged be47967; singing application is pajupilli's. A possible use, no task. |
| O10 | First step: pick one or two of these as the stated purpose; it decides what "better" ... | accepted, postponed | no stated purpose in README beyond the description. Only the owner can choose. If he does, one sentence in README (with T28). |

## 20.2 Products and openness

| ID | idea | decision | why |
|---|---|---|---|
| P294 | A real-time mode with a fixed lookahead and a latency budget | accepted, postponed | no setLookahead in puhuja.h. No interactive user, and it trades away phrase planning, which the learned melody and timing now depend on. |
| P295 | A WebAssembly build for a browser demo | accepted, postponed | paramVoiceFemale reads /proc/self/cmdline (params.h). Waits for P296's explicit configuration and for P300 with prerendered sound. |
| P296 | A C API and a stable library ABI for embedding | accepted, postponed | voice of plain knobs comes from the command line; params files read once per process (params.h). Waits for an outside user; pajupilli keeps a source copy. Start with an explicit configuration object. |
| P297 | Phoneme and word timing callbacks for lip-sync | accepted, postponed | only labels() (puhuja.h:736), written after the render. Small and safe, but no user is waiting. Start with labelsSince(cursor) bounded by the samples pulled. |
| P300 | A demo page: speech in each language, singing, voice presets, with the source text | accepted, postponed | no tools/demo.py, no ref/demo. Waits for the owner's wish to show it, and for the learned melody and timing to settle. Start with one page of fixed texts per language. |
| O34 | Apache-2.0 code with a CMUdict-derived table. Publishing the measurement tools ... | accepted, postponed | repository has no measuring tools beyond test and knob scripts. The guard tools come with P276. The rest name reference voices and need cleaning first; owner decides. |
| O35 | A write-up of the physical model and its measured gaps against neural and formant ... | accepted, postponed | benchmarking.md holds the comparisons. Waits for the owner; start from benchmarking.md and DESIGN_folds_physics.md. |

## 21.1 Suggested orders

| ID | idea | decision | why |
|---|---|---|---|
| S26 | 1. Quick listens with large expected effects: the uncovered slides (memo #22), the ... | no task | suggested order of 11-25; pauses since done (EN_SENT_COMMA_RATIO 2.2). An order of work; its items are judged in their own parts. |
| S27 | 2. The connected-speech joins (section 1), measured with the word-pair test, which ... | no task | = S26 |
| S28 | 3. Final voicing (section 2), then prosody (section 5) after the copy-prosody ... | no task | = S26 |

## 22.1 Their opening paragraphs

| ID | idea | decision | why |
|---|---|---|---|
| O1 | 2026-11-25. Topics without a quick test: what puhuja is for, how it should be built, ... | no task | introduction. Not a task. |
| O2 | Companion documents: OPEN_SPEECH.md (how it sounds) and OPEN_TECHNICAL.md ... | no task | introduction. Not a task. |
| S1 | 2026-11-25. What to work on next for how puhuja sounds and how well it is understood. ... | no task | introduction. Not a task. |
| S2 | Companion documents: OPEN_TECHNICAL.md (measurement, tools, code, speed) and ... | no task | introduction. Not a task. |
| T1 | 2026-11-25. Measurement, the search, regressions, code, speed and infrastructure. ... | no task | introduction. Not a task. |
| T2 | Companion documents: OPEN_SPEECH.md (how it sounds) and OPEN_IDEAS.md (architecture, ... | no task | introduction. Not a task. |
