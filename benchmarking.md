# Benchmarking puhuja

The owner, 2026-12-06: "we only use 11labs as a very mild reference through 4 samples of kennedy.txt being read
through them -- 11labs demo and kokoro should only be discussed in 'benchmarking.md' where the approach to compare is
outlined" and "kokoro and 11labs references should not be scattered all over the place, the same for whisper".

So this file is the one place that names the comparison tools and reference voices. Elsewhere, comments say "the
reference readings", "the word test" or "the dictionary test". Values there were set by the owner's ear, by physics,
or by fitting to reference readings, and the comments explain them in those terms.

## 1. Intelligibility: Whisper word tests

A speech recognizer listens to puhuja's renders: faster-whisper `medium.en` on the GPU (stt/venv, `--device`,
about 0.06 s per clip; runs share the GPU through `GPU_SLOTS=4 tools/gpu_slot.sh`). The recognizer gets no prompt
and no context. A word counts as right when the transcript is that word, by
spelling; `tools/gate_paired.py --homophones` also counts a homophone (the same `puhuja -g2p` pronunciation).

- **Dictionary test** (`tools/dict_rank.py`): ref/survey/words15k.txt, 14646 words in frequency order. Each word
  is rendered as its own line, `Word.`, in both voices. The list is shuffled with a seed (randomized order), and the
  words are concatenated into patches of 17 and 23 words, with 0.35 s of silence between words. Each patch is one
  clip. So every word is judged twice per voice (4 draws in all), and a total counts the words heard right.
- **Word-pairs test**: ref/survey/pairsA.txt, 5857 two-word items, judged the same way in patches of 9 and 12
  items. A pair counts only when both of its words are heard right. The pairs test joins (coarticulation across a
  word boundary) that isolated words do not.
- **Randomized order**: the same audio in a different order or patch gets a different verdict for 7-8 % of words.
  This is why every word is judged in two patch sizes and why checks are repeated with a new, unseeded word order.
- **Responsive words and pairs**: the items whose result follows the settings, chosen from past runs
  (ref/opt/gate/wordstats-dict-flips.tsv: 0.05 < mean right < 0.95, flip rate under 0.10 overall and under 0.30 over
  the last 40 runs). Words that are always right, never right, or flip at random add only noise. The knob searches
  score the 2490 responsive dictionary words and 724 responsive pairs.
- **Noise**: a single full run (dictionary + pairs) is noisy by about +-90 words; the average of two runs in
  different word orders by about +-65. About 13 % of the dictionary test's "errors" are homophones (2026-12-24: 41702
  of 58584 right by spelling is 43884 by sound, 42089 is 44321); more are spelling variants. A paired comparison of two binaries (`tools/gate_paired.py`, won / lost words) has sd = sqrt(won + lost).
- **Context errors** (`tools/context_errors.py`, tables in ref/whisper/ctx/): dictionary errors per 17-bit phoneme
  context. Excess errors (errors minus n x the reference voices' error rate on the same words) rank which phoneme
  and context to work on next.
- **Older tests**, kept for reference:
  - The phoneme survey (`tools/whisper_phonemes.py`): isolated words from both voices and from four reference
    voices. Target and heard pronunciations are aligned by edit distance, which gives per-phoneme error rates and
    confusions. Excess = puhuja's error rate minus the references' (even the references get short isolated words
    wrong often).
  - The Kennedy sentence test (`tools/knob_search.py`): kennedy.txt cut into its 19 sentences, word errors per
    voice (one seed: male about 58, female about 52, sd about 3.5), plus guard words (ref/survey/guard-ksB.txt).
  - The round-trip WER of the Kennedy reading (`tools/roundtrip.py`).

Pitfalls: slower speech pleases the recognizer (the duration cheat), so searches reject a candidate that changes
the reading's length by more than 1 % and keep timing knobs apart. Integer and threshold knobs flip a switch under a
small step and are left out of the search pool. The recognizer can improve while the sound gets worse (the
2026-11-15 regression): the owner's ear decides, and the word tests are a guard.

## 2. Similarity: Zimtohrli distance of the Kennedy reading

`tools/knob_sim.py` (with `tools/zimt_words.py`) measures how close puhuja's reading of kennedy.txt is to
reference readings of the same text, word by word:

- Every word of kennedy.txt is cut from puhuja's render (`-words` spans) and from each reference (its .words.tsv,
  words matched by spelling). Each cut has 10 ms of context and is level-normalised to -20 dB. It is padded with
  silence to at least 200 ms, because Zimtohrli corrupts memory on signals under about 75 ms. Zimtohrli (48 kHz) is
  the distance, and it aligns in time.
- Per word and voice:
  `d_word = mean of the distances to every reference voice of that sex` (W_GOLD = None): each voice counts the
  same, 1/8 for the male (two 11labs readings + six Kokoro voices), 1/7 for the female (one + six). Owner
  2026-12-06: "let's make each voice to account the same amount, that is likely better for the whole"; from knob
  308 of the second forced-choice pass on. Before: `W_GOLD x mean(11labs) + (1 - W_GOLD) x weighted best-3 of the
  Kokoro distances` with W_GOLD = 0.6 (best-3: the three smallest distances, linear weights 1 .. 0.01). A word
  counts only when both kinds of reference have it.
- 11labs (GOLD): male ref/kennedy/11labs1.wav and 11labs3.wav, female 11labs2.wav.
- Kokoro (KOKO): male am_adam, am_onyx, am_michael, am_eric, am_liam, bm_george; female af_heart, af_bella,
  af_nicole, af_sarah, af_aoede, bf_emma (ref/kokoro/kennedy-<voice>.wav with .words.tsv).
- Score = 1000 x mean d_word per voice, lower is closer. The search uses the male + female sum.

Zimtohrli measures closeness to the references' typical sound, not intelligibility: it once got worse while the word
test improved, and it can reward wobble. So it is a small term in the search score, not a target.

## 3. The reference readings

- **11labs**: the owner's "4 samples of kennedy.txt". Three full readings, ref/kennedy/11labs1.wav (174 s),
  11labs2.wav (185 s) and 11labs3.wav (184 s), plus ref/kennedy/ryan-ai.wav (42 s, the 11labs demo, the first
  sentences of kennedy.txt). They are a very mild reference. Only 11labs1-3 enter knob_sim.py's score. Their
  phoneme alignments (`.align.tsv`) give word and phone spans; their `.words.tsv` timestamps are 0.1-0.3 s off per
  word.
- **Google**: ref/kennedy/goog.wav (186 s), a separate full reading, used in early level and spectrum comparisons.
- **Kokoro**: 28 voices reading kennedy.txt (ref/kokoro/kennedy-<voice>.wav), and Kokoro renders of the survey word
  lists (ref/survey/w1k, w15k; new words with `tools/kokoro_voices.py`). These are the coverage reference, because
  Kokoro reads every dictionary word. Other uses:
  - per-phoneme formants against ten voices (`tools/formant_db.py`);
  - word and phone lengths by DTW against five or ten voices per sex (words1k / k1k);
  - nonsense VCVs (aXa, iXi, uXu) for a context-free view;
  - the reference error rates of the phoneme survey and the context tables;
  - word and syllable distances (`zimt_words.py --syllables`) and the simplex word optimizer (`tools/word_opt.py`).
- **Reference prosody profile** (`-prosody FILE`, prosody.h / prosody.cc, `-prosody-mode` for its layers rhythm,
  pitch and level): a JSON profile made from a reference reading (`tools/prosody_from_ref.py` for the labels layer,
  `tools/prosody_extract.py` for words and 5 ms tracks). It imposes that reading's phone lengths, pauses, pitch and
  level on puhuja's tokens. It is a comparison tool, for questions like "is it the voice or the tune?", and not
  the normal path. `tools/ref_align.py` lays puhuja's labels onto a reference by MFCC DTW, the weakest step of the
  chain.

All of these references are synthesizers too: the spread between voices is the tolerance, not any single voice.

## 4. How the knob searches use them

The forced-choice knob search (tools/knob_force.py) visits one knob at a time and renders both x STEP and / STEP
(1.02 in pass 1, 1.06 in pass 2) on the same new seed (PUHUJA_SEED restarts at every word, so an untouched word is
bit-identical on both sides). It then scores

    score = responsive dictionary words right + responsive pairs right - 100 x (m + f Kennedy Zimtohrli distance)

The pairs entered the score at knob 153 of pass 2. The current value is measured too: if both sides score 75 or more
under it, the knob stays, and otherwise the better side becomes the value. A side whose Kennedy length is more than
1 % off loses. A leash keeps each knob within +-15 % of its start. Every 100 knobs the position is checked against
the start on the full dictionary and pairs, two runs, each in a new word order.

## 5. Other languages (`-lang`)

The readers of langreader.cc (Italian, French, German) have their own dictionary test,
`tools/dict_rank_lang.py --lang it`: the 2000 most frequent words of dict/freq/it_50k.txt plus 500 drawn (seed 1)
from the ranks 10000-50000, one word per line, shuffled, both voices, patches of 17 and 23 words with 0.35 s gaps,
judged by the multilingual faster-whisper `medium` with `language="it"` (4 draws per word). A word is right when it
is heard as written or as a word with the same `puhuja -lang it -g2p` output; a "lenient" line also accepts a word
that differs only in stress or in open / close e o (Italian è / e). Renders run at most 4 processes (`--procs`),
Whisper through `GPU_SLOTS=4 tools/gpu_slot.sh`. `--words FILE` judges a list of one's own (a sound's words).

Pronunciation accuracy without listening: `tools/lang_build.py it` holds out 5 % of the dictionary words outside
the 20000 most frequent (seed 1) and prints the letter rules' accuracy on them.

Italian, 2026-12-07: the trilled r (its taps closing the line's constriction) took the frequent words from 57 % to
63 %, and the aspirated p t k (IT_ASPIRATE 1, not Italian phonetics: the recognizer prefers it) with ʎ's j-glide
release to 66.5 %; with the final tables (lang_build.py --gain 1) 65.4 % of the frequent words (lenient 66.3 %) and
41.0 % of the rarer ones. A run is noisy by about +-100 words of 8000 draws: changing the pronunciation of 100 rare
words changes every later word's waveform in its shard (the folds carry over). Pitfalls: Whisper writes the accented forms (sì, perché) and the unaccented ones (si, perche)
as it likes, hence the lenient line; whole patches of one hard sound (only ʎ words) make it hallucinate subtitles
credits, so a sound's list test only compares variants with each other.

French (`--lang fr`, `language="fr"`), 2026-12-07: `lang_build.py fr` holds out 89.7 % exact (stress place 96.0 %). The
first reader took 16.2 % of the frequent words and 9.8 % of the rarer ones: about half the patches came back empty
(the recognizer's "..."), and ʁ, a plain ʒ-like slit at the uvula, hissed louder than the vowels and was heard as ʃ s.
Variants were compared on the 576 most frequent words (`--words`, both voices, 2304 draws; noise about +-2.5 %): the
lowered ʁ̞ (a 3x wider slit, voiced, its noise low) 22 -> 36 %, e in ɪ's shape and a fronted y (FR_VOWELS 3) 35 ->
39 %; the final fall -3 st instead of -6 and the phrase-final long vowel helped a little; aspirated p t k (FR_ASPIRATE
1) made no difference beyond the noise, so French keeps them unaspirated; a tapped r, ɣ and rounder nasal vowels
(FR_NASAL_Q) were worse. Final tables and defaults: 42.6 % of the frequent words (male 46.2, female 38.9; lenient
43.8 %) and 27.4 % of the rarer ones. The weakest sounds then: ø (peu, peux heard as peau, beau), ɥ (lui as oui),
y, and the nasal vowels (bon as bois, temps as to). Single words in French are hard for the recognizer: sentences
are heard far better than the word list suggests.

German (`--lang de`), 2026-12-07: the builder's held-out words (5 % of the dictionary outside the 20000 most frequent)
are 70.3 % exact by the letter rules alone, 72.8 % through the whole reader (inflection from a known form, compounds
split on known words; glottal stops ignored). The dictionary test started at 36 % of the frequent words; the trilled r
before a vowel (DE_R_TRILL 2, the coda keeps ʁ / ɐ̯) and t͡s said as t + s (DE_TS_SPLIT 1) took it to 46.6 %, both
the trill everywhere (DE_R_TRILL 1: 41.2 % with the rest) and the approximant v (DE_V_APPROX 1: -4 points) were worse;
with ɐ fully toward a (LANG_SCHWA_A_MIX 1, LANG_NONSYL_LEN 1) and ü toward i (DE_Y_I_MIX 0.35) 49.6 % of the frequent
words (male 52.8 %, female 46.4 %; lenient 50.1 %) and 27.6 % of the rarer ones. The variant runs here compare the
2000 frequent words only (`--rare 0`); knobs reach the renders through GRID_PARAMS (the tool drops PUHUJA_PARAMS). After the merge with French, the coda ʁ as French's lowered ʁ̞ (DE_R_LOWERED 1) took the 2000 frequent words from 47.8 to 50.4 % (4032/8000 draws, every voice and patch size up, about 2 sd).

Settings checked again on frequent and rarer words, 2026-12-30, on d0492a8: `dict_rank_lang.py --lang xx --top 2000 --rare 1000
--seed 1` and `--seed 2` (--procs 4; the setting through GRID_PARAMS), so 16000 draws of frequent and 8000 of rarer words for
each variant. Arabic: `--words` with the 793 words of its two lists, seeds 1-4. The same words are compared with and without the
setting; the error is one standard error over the words, as a word's draws are not independent. Difference in points:

| Setting tried (default) | Frequent | Rarer |
|---|---|---|
| IT_ASPIRATE 0 (1) | +1.9 +- 0.5 | +2.6 +- 0.5 |
| FR_ASPIRATE 1 (0) | -5.4 +- 0.4 | -3.7 +- 0.5 |
| DE_R_TRILL 0 (2) | -2.8 +- 0.4 | -1.7 +- 0.4 |
| DE_R_LOWERED 0 (1) | +0.9 +- 0.3 | +1.3 +- 0.3 |
| AR_ASPIRATE 0 (1), both lists | +0.1 +- 0.2 | |

So the recognizer no longer prefers an aspirated Italian p t k; the default waits for a listening test. Arabic keeps its aspirated
t k for the phonetics, not for a score. The levels themselves have fallen since the 2026-12-08 figures in this file: German
frequent / rarer 33.9 / 18.2 %, French 35.6 / 19.9 %, Arabic about 6 % (Italian 66.7 / 41.0 % has not). The binary of 2026-12-08
still gets 50.7 % for German today, so it is the voice, not the test; German fell between 2026-12-10 (53.9 %) and 2026-12-19
(15.5 %). The cause is not found yet, and comparisons of settings may change when it is. A word that the reader has no sounds for
(German "ts") counts as not heard; before, it stopped the test.

Spanish and Portuguese (`--lang es`, `--lang pt`; rule readers, lang_iberian.cc), 2026-12-08: there is no
dict/freq list for them yet, so the test ran with `--words` on the 400 most frequent letter-only words of
hermitdave/FrequencyWords 2018 (es_50k.txt, pt_br_50k.txt; the lists are under the worktree's ref/lang_test/), both
voices, patches 17 and 23, `--batch 8`, `--procs 4` (1600 draws a run; noise about +-2.5 %). The tool now reads no
frequency file with `--words` and passes Whisper the code's language part (`es-es` -> `es`). Spanish (Latin
America) started at 59.2 % (lenient 60.0): d between vowels heard as l (nada nala, cada cala, verdad belal) and g as r
(amigo amiro) with the lowered approximants ð̞ ɣ̞; the fricatives ð ɣ (ES_APPROX 0, now the default) gave 66.1 %
(male 60.5 / 63.8 -> 66.5 / 70.2, female 54.8 / 58.0 -> 61.5 / 66.0; lenient 66.9 %). Aspirated p t k (ES_ASPIRATE 1, with ð̞ ɣ̞) 61.1 %: within the noise, so
Spanish keeps them unaspirated. Brazilian Portuguese: 42.1 % (male 45.0 / 48.5, female 37.5 / 37.5; lenient 43.9 %),
PT_ASPIRATE 1 43.1 % (noise). Most of its misses are empty transcriptions of short function words (não, de, e, eu,
com, ele), as French's were. European Portuguese and Spain's Spanish have not been run (the same rules but for the
variety's sounds).

Russian (`--lang ru`; rule reader, lang_russian.cc), 2026-12-08: `--words` with the 400 most frequent words of
hermitdave/FrequencyWords 2018 ru_50k.txt (Cyrillic letters only; under the worktree's ref/lang_test/), both voices,
patches 17 and 23, `--batch 8`, `--procs 3`. 53.5 % (856/1600; the first run, with a final -е after a soft consonant
as ə, 53.2 %). The stress comes from a word list for 246 of the 400 words (the list holds common words of speech, so
this test overstates the stress of running text), 51 have one vowel, 5 a written ё, and 98 go by the ending rules,
which put the stress right on 48 of them. Misses: х heard as ж ш (тех, их, всех, хочет); з heard as с before n
(знал снял, знаем сняем); short function words empty or heard as others (в, же, со, под, над). The hard х as h
(RU_X 1) 53.1 %: noise, so х stays the velar x.

Japanese and Mandarin (`--lang ja`, `--lang zh`; rule readers lang_ja.cc, lang_zh.cc), 2026-12-08, `--words`, both
voices, `--batch 8`, `--procs 3`. The tool now joins Chinese and Japanese heard words without spaces. Mandarin: the
400 most frequent all-hanzi words of hermitdave/FrequencyWords 2018 zh_cn_50k.txt (each in the reader's character
table; right also when heard as another character string with the same reading and tones): 19.1 % with patches 17,
23 (male 17.5 / 16.2, female 19.8 / 23.0); patches 5, 7 with 0.5 s gaps 15.5 %. The recognizer hallucinates on lists
of Chinese words (runs of one character, 要要要, 鵝鵝鵝, counting 一二 三四 五六), so the number is a floor, not a
measure of the sounds. Japanese: hermitdave's ja list is split into single kana, so the test used 249 common words
of our own in kana (ref/lang_test/ja_words.txt in the worktree: everyday words and katakana loanwords): 26.4 %
(male 27.3 / 28.5, female 24.9 / 24.9). 181 of the 996 answers are written in kanji, which the reader cannot check
(安 食べる 優しい 死ぬ: mostly right), and many carry the previous word's last kana (んわかる, りさん); counting a
heard word right that differs from the target by one kana at its start or end gives 30.9 %. Misses heard as such:
the word-final ん lost (しんぶ, みか), a final short vowel lost (やす), d heard as t (まと) and ŋ g as k.

Arabic and Hindi (`--lang ar-msa`, `ar`, `hi`; rule readers lang_arabic.cc, lang_hindi.cc), 2026-12-08: `--words`
on the most frequent letter-only words of hermitdave/FrequencyWords 2018 (ar_50k.txt, hi_full.txt; subtitle words;
the lists under the worktree's ref/lang_test/), both voices, patches 17 and 23, `--batch 8`, `--procs 3`; noise
about +-2.5 %. The tool now keeps a heard word's combining marks (Devanagari's matras had split every Hindi word
into letters). Arabic: the reader's lexicon holds most of the 396 frequent words (unmarked text has no vowels to
read), so the frequent list flatters it; ranks 3000-3400 (mostly the pattern rules) are the honest number. The
classical language (ar-msa) 18.8 %, with aspirated t k (AR_ASPIRATE 1, now the default; Arabic's are) 20.4 %; ħ
from h's breath instead of a low hiss (LINE_PHAR_H_PH 1) 18.2 % (noise, kept 0). Egypt's (ar, pajupilli's default:
q as ʔ, the jim g, th dh s z) 15.7 %, 17.6 % aspirated. The rarer ranks (ar-msa) 14.9 %. Misses: ħ and x heard as
ʃ (الحقيقة as ألشيكيكا, أخرى as أفرى: both are hisses at a narrowing), many near misses in spelling (إلى written
إلاء, الذي ألادي), hallucinated words on some patches. The emphatics' tongue (LINE_EMPH_MIX) is inert: the line
takes no shapeAs on s t d, so only the dark vowels beside them carry it. Hindi: 15.0 % with pajupilli's sounds
(ə, no length marks): the inherent a heard as i or u (कम कुम, कर कुर, कल किल) and aa as a (काम कम); ʌ for it
(HI_SCHWA 1) and ː on aa ii uu (HI_LONG 1) 24.0 % (now the defaults); ɐ 22.5 %; ʌ without the length marks 20.0 %;
aspiration 80 ms instead of 55 (LINE_ASP_MS) 16.5 % against 15.8 % (noise). Ranks 3000-3400 (loans, names) 7.4 %.
Misses: a final t heard as ʧ or ʈ, k as t (आपकी as आप्टी), r as l or d. Dental t̪ d̪ and the retroflex ʈ ɖ
(LINE_DENTAL_X, LINE_RETRO_*) are inert on the stops (the line's plosives keep their own place); ɳ ɽ change.

Estonian (`--lang et`, rule reader lang_et.cc), 2026-12-08: `--words` on the 400 most frequent words of
hermitdave/FrequencyWords 2018 et_50k.txt made only of Estonian letters (no c q w x y; ok, okei left out; the list is
ref/lang_test/et_top400.txt in the worktree), both voices, patches 17 and 23, `--batch 8`, `--procs 3` (1600 draws;
noise about +-2.5 %). Start 35.6 %: v (the Finnish ʋ) heard as l (väga klaka, vahel lael, võiks loeks), long vowels as
short (saaks saks, kaasa kasa, ees es), h lost (kahju kaju). The fricative v (ET_V 1) 39.9 %; the overlong vowel of
a one-syllable word with a doubled vowel (ET_OVERLONG 1, the third quantity degree) 41.9 %; aspirated p t k
(ET_ASPIRATE 1), voiced b d g instead of the short voiceless ones (ET_LENIS 0) and no palatalisation (ET_PALATAL 0)
within the noise; a frication gain of 4.5 (as the other readers) changed no render. After the merge of the trill fix (an r next
to a voiceless stop rolled on): 47.2 % (male 51.2 / 51.2, female 41.5 / 45.0). Misses: ä heard as a (täpselt
tapselt, räägid lägid), õ as ö / o, word-initial p k t heard with a consonant before them (kena piena, koht proks).

Latin (`--lang la`, `la-de`, `la-classical`; rule reader lang_la.cc), 2026-12-08: no frequency list; 217 common
words of one's own (ref/lang_test/la_words.txt: liturgy, numbers, basic nouns and verbs), Whisper `language="la"`,
868 draws a run. The recognizer's Latin is weak (it answers in Cyrillic for a fifth of the Italianate words: caput
капут, vita вита), so the numbers compare little: the Italian way 47.8 %, the German way 47.6 %, the restored
pronunciation 44.6 %.
