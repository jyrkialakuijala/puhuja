"""Regression tests of the English reader (text normalisation and G2P).

  python3 -I tools/test_english.py        (or: make test)

Golden cases: the phonemes puhuja says for a text (from -l labels; "|" is a
pause). G2P: share of the Kennedy text's words pronounced as in CMUdict.
Streaming: the same text given as an argument and on stdin must say the
same phonemes.
"""
import atexit
import gzip
import os
import re
import shutil
import subprocess
import sys
import tempfile
os.environ.setdefault("ROOM_LEVEL", "0")  # measure the voice alone, without the default room

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
PUHUJA = os.path.join(ROOT, "puhuja")
# PUHUJA_TEST_ARGS="-w grid": extra options for the rendering runs (another voice source).
EXTRA = os.environ.get("PUHUJA_TEST_ARGS", "").split()
# The defaults are what is tested: no puhuja.params left by a search, no PUHUJA_PARAMS of the shell
# (PUHUJA_TEST_PARAMS=file to test a candidate).
os.environ["PUHUJA_PARAMS"] = os.environ.get("PUHUJA_TEST_PARAMS", "/dev/null")
TMP = tempfile.mkdtemp(prefix="puhuja-test-")
atexit.register(shutil.rmtree, TMP, ignore_errors=True)  # no leftovers in /tmp

GOLDEN = [
    # contractions, homographs
    ("Don't go.", "doʊnt ɡoʊ"),
    ("People who live there.", "piːpl huː lɪv ðɛɹ"),  # syllabic l
    ("As I close.", "æz aɪ kloʊz"),  # phrase-initial "as": full form
    ("I have read it.", "aɪ həv ɹɛd ɪt"),  # weak "have"
    ("I like to read.", "aɪ laɪk tə ɹiːd"),  # weak "to"
    ("Where are you from?", "fɹʌm"),  # a stranded preposition keeps its full form
    ("Hands the power.", "hændz ðə paʊwɜ"),  # plural z kept; w glide into the r-coloured -er (EN_INNER_GLIDE), no ɹ segment before a pause
    ("Around the world.", "ðə wɜːld"),  # the final d stays voiced (EN_FINAL_DEVOICE 0, 2026-11-09)
    ("We are the heirs.", "ðijɛɹz"),  # "the" before a vowel sound, linked by j
    ("The union.", "ðə juːnjən"),
    ("Workers this year.", "kɜz ðɪs"),  # plural kept after -er
    ("Our neighbors have a big dog.", "hæv"),  # main verb have: full form
    ("They have been here.", "həv bɪn"),  # auxiliary: weak
    ("The wind blew.", "wɪn bluː"),
    ("A new world.", "njuː"),  # Jyrki 2026-11-07: a short j in "new", not "noo"
    ("The city is better.", "sɪdi jɪz bɛdɜ"),  # no American flap since 2026-11-02 (kFlapping 0): the readers make a full t
    ("$3.50 in the 1990s.", "θɹiː dɑlɜz ən fɪfti sɛnts ɪn ðə naɪntiːnːaɪntiz"),
    ("At -5 and 3/4.", "maɪnəs faɪv ən θɹiː kwɔːɹdɜz"),
    ("To assure the survival.", "tuː wəʃʊɹ"),  # w linking (heard as "to show" without it)
    # foreign phrases
    ('"Ich bin ein Berliner."', "ɪʃ bɪn aɪn bɛɹliːnɜ"),
    # abbreviations, initials, decimals
    ("Mr. Smith met Dr. Jones.", "mɪstɜ smɪθ mɛt dɑktɜ ʤoʊnz"),
    ("John F. Kennedy.", "ʤɑːn ɛf kɛnədi"),
    ("It is 3.14 now.", "ɪd ɪð θɹiː pɔɪnt wʌn fɔːɹ naʊ"),  # z dental before θ
    # numbers
    ("In 1963.", "ɪnːaɪntiːn sɪksti θɹiː"),  # n + n across the words: one long n
    ("The 26th.", "ðə twɛnti sɪkθ"),  # s merges into θ
    ("$5 and 10%.", "faɪv dɑlɜz ən tɛn pɜsɛnt"),
    ("At 10:30 today.", "ætːɛn θɜːdi"),  # t + t: one long t  # times
    ("At 9:00 am.", "naɪn eɪ jɛm"),
    ("At 9:05 pm.", "naɪn oʊ faɪv piː jɛm"),
    ("It costs £3.50.", "θɹiː paʊndz ən fɪfti pɛns"),
    ("It costs €20.", "twɛnti juːɹoʊz"),
    ("Mail info@example.com today.", "ɪnfoʊ wəd ɪgzæmpl dɑːt kɑːm"),
    ("It is 5 km away.", "faɪv kəlɑmʌdɜz"),
    ("It is 20 °C.", "dɪgɹiːz sɛlsiəs"),
    ("During COVID.", "koʊv"),  # read as a word, not spelled
    # diacritics, spelling
    ("Schöneberg.", "ʃoʊnbɜg"),
    ("The NSA.", "ði jɛn ɛs eɪ"),
]


def say(text, stdin=False, chunk=0, extra=()):
    wav, lab = os.path.join(TMP, "t.wav"), os.path.join(TMP, "t.lab")
    args = [PUHUJA, "-en", "-o", wav, "-l", lab] + EXTRA + list(extra) + (["-chunk", str(chunk)] if chunk else [])
    if stdin:
        subprocess.run(args, input=text.encode(), check=True)
    else:
        subprocess.run(args + [text], check=True)
    out = []
    for line in open(lab, encoding="utf-8"):
        s = line.rstrip("\n").split("\t")[2]
        out.append(" " if s == "_" else s)
    return re.sub(" +", " ", "".join(out)).strip()


def squash(s):
    return s.replace(" ", "").replace("ɡ", "g")


def read_wav(path):
    """puhuja's 32-bit float WAV as a float array (the data chunk, wherever it is)."""
    import numpy as np
    data = open(path, "rb").read()
    pos = 12
    while pos + 8 <= len(data):
        cid, size = data[pos:pos + 4], int.from_bytes(data[pos + 4:pos + 8], "little")
        if cid == b"data":
            return np.frombuffer(data[pos + 8:pos + 8 + size - size % 4], "<f4").astype(float)
        pos += 8 + size + (size & 1)
    raise ValueError("no data chunk in " + path)


def jh_frication(text="the generosity of the state"):
    """The ʤ of "generosity" (Jyrki 2026-11-07: "'the generosity' sounds like 'the
    denerosity' -- the g must have some z in it, more like dzenerosity"; "add a
    unit test about dz in generosity, this is a recurring theme"). Renders the
    text, takes the ʤ label and the word's s, band-passes 2.5-8 kHz and measures
    the frication in 5 ms frames: how many frames of the ʤ are within 10 dB of
    its loudest frame (its length, ms), and that loudest frame re the s.
    Kokoro's am_onyx: ~50 ms of frication rising to about +5 dB re the s;
    puhuja before the fix: 10-15 ms at -7 dB."""
    import numpy as np
    from scipy.signal import butter, sosfiltfilt
    wav, lab = os.path.join(TMP, "jh.wav"), os.path.join(TMP, "jh.lab")
    subprocess.run([PUHUJA, "-en", "-o", wav, "-l", lab] + EXTRA + [text], check=True, stdin=subprocess.DEVNULL)
    rows = []
    for line in open(lab, encoding="utf-8"):
        c = line.rstrip("\n").split("\t")
        if len(c) >= 3:
            try:
                rows.append((float(c[0]), float(c[1]), c[2]))
            except ValueError:
                pass
    syms = [r[2] for r in rows]
    j = syms.index("ʤ")
    s = rows[[k for k in range(j, len(rows)) if syms[k] == "s"][0]]
    x = read_wav(wav)
    fs = 48000
    h = sosfiltfilt(butter(4, [2500, 8000], btype="band", fs=fs, output="sos"), x)
    lvl = lambda seg: 20 * np.log10(np.sqrt(np.mean(seg ** 2)) + 1e-12)
    sl = lvl(h[int(s[0] * fs):int(s[1] * fs)])
    a, b = int(rows[j][0] * fs), int(rows[j][1] * fs)
    env = np.array([lvl(h[k:k + 240]) - sl for k in range(a, b - 240 + 1, 240)])
    # The voiced ʤ Jyrki chose (2026-11-07, "pledge-l20vr5.wav is the best") hisses
    # in pulses: count the 5 ms frames within 20 dB of the s, not of the peak.
    hot_ms = 5 * int((env > -20).sum())
    peak = float(env.max()) if len(env) else -120.0
    return hot_ms, peak, (rows[j][1] - rows[j][0]) * 1000


def _read_wav_floats(path):
    import array
    data = open(path, "rb").read()
    pos = 12
    while pos + 8 <= len(data):
        cid, size = data[pos:pos + 4], int.from_bytes(data[pos + 4:pos + 8], "little")
        if cid == b"data":
            arr = array.array("f")
            arr.frombytes(data[pos + 8:pos + 8 + size - size % 4])
            if sys.byteorder != "little":
                arr.byteswap()
            return arr
        pos += 8 + size + (size & 1)
    raise ValueError("no data chunk in " + path)


def audio_sanity():
    """The samples of a Kennedy passage and a Finnish sentence, both voices: all finite, not clipped (float WAV:
    |x| < 1), not silent, no DC. Returns the failures as strings."""
    import math
    en = open(os.path.join(ROOT, "tests", "kennedy-berlin.txt"), encoding="utf-8").read()[:600]
    bad = []
    for name, opts, text in (("en m", ["-en"], en), ("en f", ["-en", "-female"], en),
                             ("fi m", [], "Hyvää huomenta, mitä kuuluu? Kaksikymmentäkolme öistä yötä."),
                             ("fi f", ["-female"], "Hyvää huomenta, mitä kuuluu? Kaksikymmentäkolme öistä yötä.")):
        wav = os.path.join(TMP, "sanity.wav")
        subprocess.run([PUHUJA, "-o", wav] + opts + EXTRA + [text], check=True, stdin=subprocess.DEVNULL)
        x = _read_wav_floats(wav)
        if not x or not all(math.isfinite(v) for v in x):
            bad.append(f"{name}: empty or not finite")
            continue
        peak = max(abs(v) for v in x)
        rms = math.sqrt(sum(v * v for v in x) / len(x))
        dc = abs(sum(x) / len(x))
        if peak >= 1.0:
            bad.append(f"{name}: clipped (peak {peak:.2f})")
        if rms < 0.003:
            bad.append(f"{name}: silent (rms {rms:.5f})")
        if dc > 0.01:
            bad.append(f"{name}: DC {dc:.4f}")
    return bad


def main():
    fails = 0
    try:
        hot_ms, peak_db, dur = jh_frication()
        ok = hot_ms >= 25 and peak_db >= -5
        fails += not ok
        print(f"{'ok  ' if ok else 'FAIL'} ʤ of \"generosity\": {hot_ms} ms of frication within 20 dB of the s, peak {peak_db:+.1f} dB re the s, ʤ {dur:.0f} ms (want >= 25 ms and >= -5 dB)")
    except ImportError:
        print("skip ʤ frication test (numpy/scipy missing)")
    for text, want in GOLDEN:
        got = say(text)
        ok = squash(want) in squash(got)
        fails += not ok
        print(f"{'ok  ' if ok else 'FAIL'} {text!r}: {got}" + ("" if ok else f"   (want {want})"))
    # The g2p regression list (tests/g2p.tsv, idea 180): text, phonemes, optional extra options (-dict FILE).
    for line in open(os.path.join(ROOT, "tests", "g2p.tsv"), encoding="utf-8"):
        line = line.split("#")[0].rstrip()
        if not line.strip():
            continue
        text, want, *opts = line.split("\t")
        extra = [os.path.join(ROOT, a) if a.startswith("tests/") else a for o in opts for a in o.split()]
        got = say(text, extra=extra)
        ok = squash(want) in squash(got)
        fails += not ok
        print(f"{'ok  ' if ok else 'FAIL'} g2p.tsv {text!r}{' ' + ' '.join(opts) if opts else ''}: {got}" + ("" if ok else f"   (want {want})"))
    # G2P against CMUdict on the Kennedy text
    # CMUdict (LICENSE-CMUDICT), in count_1w frequency order for the
    # first 60000 matches, followed by the remaining Berlin speech words.
    cmu = {}
    ranked = []
    with gzip.open(os.path.join(ROOT, "tests", "cmudict-ranked.tsv.gz"), "rt", encoding="utf-8") as f:
        for line in f:
            w, *variants = line.rstrip("\n").split("\t")
            cmu[w] = set(variants)
            if len(ranked) < 60000:
                ranked.append(w)
    if len(ranked) != 60000:
        raise ValueError("Incomplete CMUdict fixture")
    words = re.findall(r"[a-z']+", open(os.path.join(ROOT, "tests", "kennedy-berlin.txt"),
                                         encoding="utf-8").read().lower())
    words = [w.strip("'") for w in words if w.strip("'") in cmu]
    res = subprocess.run([PUHUJA, "-g2p"], input="\n".join(words) + "\n", capture_output=True,
                         text=True, check=True).stdout.splitlines()
    acc = sum(r.strip() in cmu[w] for w, r in zip(words, res)) / len(words)
    ok = acc >= 0.99
    fails += not ok
    print(f"{'ok  ' if ok else 'FAIL'} G2P on the Kennedy text: {acc:.1%} of {len(words)} words (>= 99%)")
    # The stored corrections apply to the candidate (rules, prefixes,
    # suffixes): a change there must not silently break stored words. And the
    # unstored words must not get worse.
    res = subprocess.run([PUHUJA, "-g2p"], input="\n".join(ranked) + "\n", capture_output=True,
                         text=True, check=True).stdout.splitlines()
    got = [r.strip() for r in res]
    top = sum(g in cmu[w] for w, g in zip(ranked[:20000], got[:20000])) / 20000
    held = sum(g in cmu[w] for w, g in zip(ranked[20000:], got[20000:])) / max(len(ranked) - 20000, 1)
    ok = top >= 0.995
    fails += not ok
    print(f"{'ok  ' if ok else 'FAIL'} stored words (top 20000) as in CMUdict: {top:.2%} (>= 99.5%)")
    ok = held >= 0.58
    fails += not ok
    print(f"{'ok  ' if ok else 'FAIL'} unstored words (ranks 20000-60000) as in CMUdict: {held:.1%} (>= 58%)")
    # streaming in small pieces: the same phonemes as whole lines
    sample = 'On the 21st, 1,000 people paid $3.50 -- "really" in the 1990s, at -5, 1/2 of it. Mr. Smith left.\n'
    whole = say(sample, stdin=True)
    for n in (1, 2, 3, 7):
        piece = say(sample, stdin=True, chunk=n)
        ok = squash(piece) == squash(whole)
        fails += not ok
        print(f"{'ok  ' if ok else 'FAIL'} fed {n} bytes at a time" + ("" if ok else f": {piece}   (whole: {whole})"))
    # streaming: argument vs stdin
    text = open(os.path.join(ROOT, "tests", "kennedy-berlin.txt"), encoding="utf-8").read()[:1500]
    a, b = say(text), say(text, stdin=True)
    ok = squash(a) == squash(b)
    fails += not ok
    print(f"{'ok  ' if ok else 'FAIL'} argument and stdin say the same phonemes")
    # Finnish and English: two runs give the same samples (no uninitialised state, no clock in the sound).
    for name, opts, text in (("Finnish", [], "Hyvää huomenta, mitä kuuluu?"), ("English", ["-en"], "Good morning, how are you?")):
        h = [subprocess.run([PUHUJA, "-r"] + opts + EXTRA + [text], check=True, capture_output=True,
                            stdin=subprocess.DEVNULL).stdout for _ in range(2)]
        ok = len(h[0]) > 4 * 24000 and h[0] == h[1]
        fails += not ok
        print(f"{'ok  ' if ok else 'FAIL'} {name}: two runs give the same samples")
    bad = audio_sanity()
    fails += len(bad)
    print(f"{'ok  ' if not bad else 'FAIL'} audio finite, not clipped, not silent (en, fi; both voices)"
          + "".join("\n     " + b for b in bad))
    print(f"{fails} failure(s)")
    sys.exit(1 if fails else 0)


if __name__ == "__main__":
    main()
