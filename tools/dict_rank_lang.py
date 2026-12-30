"""Dictionary test for the -lang readers (Italian first): tools/dict_rank.py's method for another language.

The word list is shuffled with a seed, rendered once per voice (puhuja -lang xx, one word per line, in shards of at
most --procs processes), the words concatenated with --gap s of silence into patches of 17 and 23 words, and each
patch transcribed by multilingual Whisper (faster-whisper "medium", language=xx). A word is right when it is heard
as written, or as a word the reader pronounces the same (identical puhuja -lang xx -g2p output: homophones such as
Italian "ha" / "a").

  stt/venv/bin/python -I tools/dict_rank_lang.py --lang it [--top 2000] [--rare 500] [--out ref/lang/it/dict]
      [--bin ./puhuja] [--voices mf] [--patches 17,23] [--gap 0.35] [--seed 1] [--procs 4] [--model medium]

Words: the --top most frequent of dict/freq/<xx>_50k.txt (letters only) and --rare words drawn with the seed from
the ranks 10000-50000. Writes <out>-words.tsv (set, rank, word, voice, patch, heard, ok) and <out>.md (the shares
right per set, voice and patch, and the most frequent words never heard right). Whisper runs through
GPU_SLOTS=4 tools/gpu_slot.sh when that script exists.
"""
import argparse
import collections
import os
import random
import re
import shutil
import subprocess
import sys
import tempfile
import time
import unicodedata
import wave
from concurrent.futures import ThreadPoolExecutor

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, "..")
sys.path.insert(0, HERE)
sys.path.insert(1, "/home/jyrki/puhuja/tools")  # stt_device.py lives in the main checkout's tools
import stt_device  # noqa: E402

DICT = "/home/jyrki/puhuja/dict"


def read_wav(path):
    with wave.open(path, "rb") as w:
        rate, n, width = w.getframerate(), w.getnframes(), w.getsampwidth()
        raw = w.readframes(n)
    if width == 4:
        x = np.frombuffer(raw, np.float32)
    else:
        x = np.frombuffer(raw, np.int16).astype(np.float32) / 32768
    return x.copy(), rate


def read_puhuja_wav(path):
    # puhuja writes IEEE float WAV (format 3), which the wave module refuses: read the data chunk by hand.
    data = open(path, "rb").read()
    rate = int.from_bytes(data[24:28], "little")
    i = 12
    while i + 8 <= len(data):
        cid, size = data[i:i + 4], int.from_bytes(data[i + 4:i + 8], "little")
        if cid == b"data":
            end = len(data) if size == 0xffffffff or i + 8 + size > len(data) else i + 8 + size
            return np.frombuffer(data[i + 8:end - (end - i - 8) % 4], np.float32).copy(), rate
        i += 8 + size + (size & 1)
    raise RuntimeError(f"{path}: no data chunk")


def to16k(x, rate):
    if rate == 16000:
        return x.astype(np.float32)
    n = int(len(x) * 16000 / rate)
    t = np.arange(n) * (rate / 16000)
    return np.interp(t, np.arange(len(x)), x).astype(np.float32)


def norm_word(s):
    s = unicodedata.normalize("NFC", s.lower().replace("’", "'"))
    # (letters, their combining marks: Devanagari's matras, Arabic's harakat; not digits, _ or punctuation)
    s = "".join(c if (c.isalnum() and not c.isdigit()) or unicodedata.category(c)[0] == "M" or c in "' " else " "
                for c in s)
    return [w for w in s.split() if w.strip("'")]


def render(binary, lang, lines, sex, procs, tmp):
    n = len(lines)
    shards = max(1, min(procs, n))
    bounds = [(n * k // shards, n * (k + 1) // shards) for k in range(shards)]

    def one(k):
        a, b = bounds[k]
        txt = os.path.join(tmp, f"{sex}{k:02d}.txt")
        wav, spans = txt[:-4] + ".wav", txt[:-4] + ".words"
        with open(txt, "w", encoding="utf-8") as f:
            f.write("\n".join(lines[a:b]) + "\n")
        cmd = [binary, "-lang", lang, "-o", wav, "-words", spans] + (["-female"] if sex == "f" else [])
        env = {k2: v for k2, v in os.environ.items() if k2 not in ("PUHUJA_PARAMS",)}
        with open(txt) as f:
            subprocess.run(cmd, stdin=f, check=True, stdout=subprocess.DEVNULL, env=env)
        x, rate = read_puhuja_wav(wav)
        rows = [r.split("\t") for r in open(spans) if r.strip()]
        sp = [(float(r[0]), float(r[1])) for r in rows]
        if len(sp) != b - a:
            # A word the reader has no sounds for (German "ts") has no span: it is silent, so never heard right. The
            # third column is the word's number, which must still end at the last word or the lines do not match.
            at = {int(r[2]): t for r, t in zip(rows, sp)}
            if len(at) != len(sp) or max(at) != b - a:
                raise RuntimeError(f"shard {sex}{k}: {len(sp)} spans for {b - a} words")
            silent = [lines[a + i] for i in range(b - a) if i + 1 not in at]
            print(f"shard {sex}{k}: no sounds for {' '.join(silent)}", flush=True)
            sp = [at.get(i + 1) for i in range(b - a)]
        clips = []
        for span in sp:
            if span is None:
                clips.append(np.zeros(int(0.15 * 16000), np.float32))
                continue
            s0, s1 = span
            i, j = max(0, int((s0 - 0.05) * rate)), int((s1 + 0.10) * rate)
            c = to16k(x[i:j], rate)
            p = np.abs(c).max() if len(c) else 0
            clips.append(c * (0.5 / p) if p > 0 else c)
        return k, clips

    out = [None] * shards
    with ThreadPoolExecutor(max_workers=shards) as ex:
        for k, clips in ex.map(one, range(shards)):
            out[k] = clips
    return [c for clips in out for c in clips]


def patches(clips, patch, gap_s, max_s=28.0):
    gap = np.zeros(int(gap_s * 16000), np.float32)
    parts, starts, t = [gap], [], gap_s
    for c in clips:
        starts.append((t, t + len(c) / 16000))
        parts += [c, gap]
        t += len(c) / 16000 + gap_s
    chunks = []
    for k in range(0, len(clips), patch):
        e = min(k + patch, len(clips))
        a, b = starts[k][0] - gap_s / 2, starts[e - 1][1] + gap_s / 2
        if max_s > 0 and b - a > max_s and e - k > 1:
            m = k + (e - k + 1) // 2
            chunks.append({"start": a, "end": starts[m - 1][1] + gap_s / 2})
            chunks.append({"start": starts[m][0] - gap_s / 2, "end": b})
        else:
            chunks.append({"start": a, "end": b})
    return np.concatenate(parts), starts, chunks


def transcribe(pipe, lang, audio, starts, chunks, batch):
    segs, _ = pipe.transcribe(audio, language=lang, beam_size=5, temperature=0.0, batch_size=batch,
                              clip_timestamps=chunks, word_timestamps=True)
    heard = [""] * len(starts)
    mids = np.array([(a + b) / 2 for a, b in starts])
    for s in segs:
        for w in (s.words or []):
            mid = 0.5 * (w.start + w.end)
            j = int(np.argmin(np.abs(mids - mid)))
            sep = "" if lang in ("zh", "ja") else " "  # (no spaces between the words of Chinese and Japanese)
            heard[j] = (heard[j] + sep + sep.join(norm_word(w.word))).strip()
    return heard


def g2p(binary, lang, words):
    words = list(words)
    out = subprocess.run([binary, "-lang", lang, "-g2p"], input="\n".join(words) + "\n", capture_output=True,
                         text=True, check=True, encoding="utf-8").stdout.split("\n")
    return {w: o.strip() for w, o in zip(words, out)}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--lang", default="it")
    ap.add_argument("--top", type=int, default=2000)
    ap.add_argument("--rare", type=int, default=500)
    ap.add_argument("--words", default=None, help="a word list (one per line) instead of --top / --rare")
    ap.add_argument("--out", default=None)
    ap.add_argument("--bin", default=os.path.join(ROOT, "puhuja"))
    ap.add_argument("--voices", default="mf")
    ap.add_argument("--patches", default="17,23")
    ap.add_argument("--gap", type=float, default=0.35)
    ap.add_argument("--seed", type=int, default=1)
    ap.add_argument("--procs", type=int, default=4)
    ap.add_argument("--batch", type=int, default=16)
    ap.add_argument("--model", default="medium")
    ap.add_argument("--device", default="auto", choices=["auto", "cuda", "cpu"])
    args = ap.parse_args()
    out = args.out or os.path.join(ROOT, "ref", "lang", args.lang, "dict")
    os.makedirs(os.path.dirname(out), exist_ok=True)
    freq = [] if args.words else [l.split()[0] for l in open(os.path.join(DICT, "freq", f"{args.lang.split('-')[0]}_50k.txt"), encoding="utf-8") if l.split()]
    ok_word = re.compile(r"^[^\W\d_]+(?:'[^\W\d_]+)?$")
    ranked = [(i + 1, unicodedata.normalize("NFC", w.lower())) for i, w in enumerate(freq)]
    # (ª º: not letters to the reader; in the lists only in mis-decoded words such as tãªte)
    ranked = [(r, w) for r, w in ranked if ok_word.match(w) and not set(w) & set("ªº")]
    seen, uniq = set(), []
    for r, w in ranked:
        if w not in seen:
            seen.add(w)
            uniq.append((r, w))
    top = [("top", r, w) for r, w in uniq[:args.top]]
    rng = random.Random(args.seed)
    pool = [(r, w) for r, w in uniq if r >= 10000]
    rare = [("rare", r, w) for r, w in sorted(rng.sample(pool, min(args.rare, len(pool))))]
    items = top + rare
    if args.words:
        items = [("list", i + 1, unicodedata.normalize("NFC", l.strip().lower()))
                 for i, l in enumerate(open(args.words, encoding="utf-8")) if l.strip()]
        top, rare = items, []
    order = list(items)
    random.Random(args.seed).shuffle(order)
    words = [w for _, _, w in order]
    sizes = [int(p) for p in args.patches.split(",")]

    t0 = time.time()
    tmp = tempfile.mkdtemp(prefix="dict-lang-", dir=os.path.dirname(out))
    try:
        rendered = {sex: render(args.bin, args.lang, words, sex, args.procs, tmp) for sex in args.voices}
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    print(f"rendered {len(words)} words x {len(args.voices)} voices in {time.time() - t0:.0f} s", flush=True)

    from faster_whisper import WhisperModel, BatchedInferencePipeline
    device, ctype = stt_device.pick(args.device)
    model = WhisperModel(args.model, device=device, compute_type=ctype)
    pipe = BatchedInferencePipeline(model=model)
    heard = {}
    for sex in args.voices:
        for p in sizes:
            audio, starts, chunks = patches(rendered[sex], p, args.gap)
            heard[(sex, p)] = transcribe(pipe, args.lang.split("-")[0], audio, starts, chunks, args.batch)
    # Homophones: the heard word pronounced as the target by the reader.
    vocab = set(words)
    for h in heard.values():
        vocab |= {x for x in h if x and " " not in x and len(x) < 60}
    pron = g2p(args.bin, args.lang, sorted(vocab))

    def right(target, h):
        return h == target or (h and " " not in h and pron.get(h) == pron.get(target))

    def loosen(p):
        return None if p is None else p.replace("ˈ", "").replace("ɛ", "e").replace("ɔ", "o")

    rows = []
    stats = collections.defaultdict(lambda: [0, 0])
    per_word = collections.Counter()
    for (sex, p), h in heard.items():
        for (st, r, w), x in zip(order, h):
            ok = int(bool(right(w, x)))
            rows.append((st, r, w, sex, p, x, ok))
            stats[(st, sex, p)][0] += ok
            stats[(st, sex, p)][1] += 1
            stats[(st, "all", 0)][0] += ok
            stats[(st, "all", 0)][1] += 1
            per_word[(st, r, w)] += ok
            # lenient: also a word that differs only in stress or in open / close e o (Italian è / e)
            loose = ok or (x and " " not in x and loosen(pron.get(x)) == loosen(pron.get(w)))
            stats[(st + " lenient", "all", 0)][0] += int(bool(loose))
            stats[(st + " lenient", "all", 0)][1] += 1
    with open(out + "-words.tsv", "w", encoding="utf-8") as f:
        f.write("set\trank\tword\tvoice\tpatch\theard\tok\n")
        for r in rows:
            f.write("\t".join(map(str, r)) + "\n")
    md = [f"# Dictionary test, {args.lang}: {len(top)} most frequent words + {len(rare)} rarer (ranks 10000-50000), "
          f"seed {args.seed}, Whisper {args.model} (language={args.lang}), patches {sizes}, gap {args.gap} s", "",
          "| set | voice | patch | right | % |", "|---|---|---|---|---|"]
    for k in sorted(stats):
        a, n = stats[k]
        md.append(f"| {k[0]} | {k[1]} | {k[2] or 'all'} | {a}/{n} | {100 * a / n:.1f} |")
    nd = len(heard)
    md += ["", f"## The most frequent words never heard right ({nd} draws)", "", "| rank | word | g2p | heard |", "|---|---|---|---|"]
    never = sorted([k for k in per_word if per_word[k] == 0 and k[0] == "top"], key=lambda k: k[1])
    hmap = collections.defaultdict(list)
    for st, r, w, sex, p, x, ok in rows:
        hmap[w].append(x or "-")
    for st, r, w in never[:80]:
        md.append(f"| {r} | {w} | {pron.get(w, '')} | {', '.join(hmap[w])} |")
    with open(out + ".md", "w", encoding="utf-8") as f:
        f.write("\n".join(md) + "\n")
    print("\n".join(md[:2 + 3 + len(stats)]))


if __name__ == "__main__":
    main()
