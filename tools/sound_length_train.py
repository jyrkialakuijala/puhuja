#!/usr/bin/env python3
"""Train the learned sound lengths (EN_SOUND_LEN, english.cc) and write sound_length_model.inc.

  sound_length_train.py read  DIR m|f:SHARD     puhuja reads 25 paragraphs a shard (model off) -> DIR/own/SEX/NNNN.wav, .lab, .tsv (the plan)
  sound_length_train.py align DIR SHARD         50 paragraphs a shard: all voices aligned with puhuja's sounds -> DIR/aligned/VOICE/NNNN.tsv
  sound_length_train.py data  DIR               pairs every planned sound with its spoken lengths -> DIR/data.npz
  sound_length_train.py fit   DIR [--out sound_length_model.inc] [--hidden 128 --emb 16 --epochs 60]

DIR holds para.txt (one paragraph per line) and readings/VOICE/NNNN.wav (the reference readings of the paragraphs, by line from 0000).
read and align do one shard and exit: run the shards as batch jobs (batchli). align needs torch, transformers and the phoneme model
facebook/wav2vec2-lv-60-espeak-cv-ft in the local cache; read needs numpy and scipy.

Puhuja's own readings go through the same aligner as the references: its planned lengths against an aligner's differ by the aligner's own bias.
Target: log length of the references (mean over the voices) minus that of puhuja, both re the phrase's mean (the phrase keeps its time).
Model: vectors of the sound and two neighbours each side, 23 features of its place and the plan, two hidden layers, one number for each
of puhuja's voices. Every seventh paragraph is held out and chooses the epoch.
"""
import argparse, collections, glob, json, os, subprocess, sys, time
import numpy as np

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ALIGNER = "facebook/wav2vec2-lv-60-espeak-cv-ft"
FRAME = 0.02  # s, of the aligner

VOWELS = {"AA": "ɑ", "AE": "æ", "AH": "ʌə", "AO": "ɔ", "AW": "a", "AY": "a", "EH": "ɛe", "ER": "ɜə", "EY": "e", "IH": "ɪ", "IY": "i",
          "OW": "o", "OY": "ɔ", "UH": "ʊ", "UW": "u"}
CONSONANTS = {"B": "b", "CH": "ʧ", "D": "d", "DH": "ð", "F": "f", "G": "gɡ", "HH": "h", "JH": "ʤ", "K": "k", "L": "l", "M": "m", "N": "n",
              "NG": "ŋ", "P": "p", "R": "ɹ", "S": "s", "SH": "ʃ", "T": "td", "TH": "θ", "V": "v", "W": "w", "Y": "j", "Z": "z", "ZH": "ʒ"}
DIPHTHONGS = {("e", "ɪ"): "eɪ", ("a", "ɪ"): "aɪ", ("o", "ʊ"): "oʊ", ("a", "ʊ"): "aʊ", ("ɔ", "ɪ"): "ɔɪ", ("ɔː", "ɪ"): "ɔɪ"}
MODEL_SYMBOL = {"ʧ": "tʃ", "ʤ": "dʒ", "g": "ɡ"}


def paragraphs(d):
    return [l.strip() for l in open(d + "/para.txt", encoding="utf-8")]


# ---- read

def read(d, item, binary):
    from scipy.io import wavfile
    from scipy.signal import resample_poly
    sex, shard = item.split(":")
    text, out, t0 = paragraphs(d), f"{d}/own/{sex}", time.time()
    os.makedirs(out, exist_ok=True)
    tmp = f"{out}/tmp{shard}.wav"
    for i in range(int(shard) * 25, min(int(shard) * 25 + 25, len(text))):
        base = f"{out}/{i:04d}"
        env = dict(os.environ, ROOM_LEVEL="0", PUHUJA_SEED="1", EN_SOUND_LEN="0", PUHUJA_SOUND_LENGTH_TRACE=base + ".tsv")
        subprocess.run([binary, "-en", *(["-female"] if sex == "f" else []), "-o", tmp, "-l", base + ".lab"], input=text[i].encode(), env=env,
                       check=True, stderr=subprocess.DEVNULL)
        rate, x = wavfile.read(tmp)
        assert rate == 48000
        x = x if x.ndim == 1 else x[:, 0]
        wavfile.write(base + ".wav", 16000, (np.clip(resample_poly(x.astype(float), 1, 3), -1, 1) * 32767).astype(np.int16))
    os.remove(tmp)
    print(sex, shard, "%.0f s" % (time.time() - t0))


# ---- align

def units(lab, vocab):
    """The aligner's token and the symbols of each sound; a diphthong's two labels are one token."""
    sy = [(i, l.rstrip("\n").split("\t")[2]) for i, l in enumerate(open(lab, encoding="utf-8"))]
    sy = [(i, s) for i, s in sy if s != "_"]
    out, k = [], 0
    while k < len(sy):
        i, p = sy[k]
        if k + 1 < len(sy) and (p, sy[k + 1][1]) in DIPHTHONGS and sy[k + 1][0] == i + 1:
            out.append((DIPHTHONGS[p, sy[k + 1][1]], [p, sy[k + 1][1]]))
            k += 2
            continue
        q = next((c for c in (p, MODEL_SYMBOL.get(p, p), p.replace("ː", ""), MODEL_SYMBOL.get(p.replace("ː", ""), "")) if c in vocab), None)
        if q is None:
            raise ValueError("no aligner token for " + p)
        out.append((q, [p]))
        k += 1
    return out


def log_probabilities(model, wav, device):
    import torch
    from scipy.io import wavfile
    from scipy.signal import resample_poly
    rate, x = wavfile.read(wav)
    x = x.astype(np.float64)
    x = x.mean(1) if x.ndim > 1 else x
    g = np.gcd(rate, 16000)
    x = resample_poly(x, 16000 // g, rate // g)
    x = (x - x.mean()) / (x.std() + 1e-9)
    size, overlap, hop, outs = 16000 * 20, 16000 * 2, 320, []  # 20 s pieces, 2 s more on each side
    for pos in range(0, len(x), size):
        a, b = max(0, pos - overlap), min(len(x), pos + size + overlap)
        with torch.no_grad():
            lp = torch.log_softmax(model(torch.tensor(x[a:b], dtype=torch.float32, device=device)[None]).logits[0].float(), -1).cpu().numpy()
        f0 = (pos - a) // hop
        outs.append(lp[f0:f0 + (min(len(x), pos + size) - pos) // hop])
    return np.concatenate(outs)


def viterbi(lp, tok):
    """CTC forced alignment: the first and last frame of each token, and the path."""
    T, S = len(lp), 2 * len(tok) + 1
    ext = np.zeros(S, int)
    ext[1::2] = tok
    none = -1e30
    dp = np.full(S, none)
    dp[0], dp[1] = lp[0, 0], lp[0, ext[1]]
    back = np.zeros((T, S), np.int8)
    skip = np.zeros(S, bool)
    skip[3::2] = ext[3::2] != ext[1:-2:2]
    for t in range(1, T):
        st = np.stack([dp, np.concatenate([[none], dp[:-1]]), np.where(skip, np.concatenate([[none, none], dp[:-2]]), none)])
        back[t] = st.argmax(0)
        dp = st[back[t], np.arange(S)] + lp[t, ext]
    s = S - 1 if dp[S - 1] > dp[S - 2] else S - 2
    path = np.zeros(T, int)
    for t in range(T - 1, -1, -1):
        path[t] = s
        s -= int(back[t, s])
    first, last = np.full(len(tok), -1), np.full(len(tok), -1)
    for t in np.flatnonzero(path % 2 == 1):
        k = path[t] // 2
        first[k] = t if first[k] < 0 else first[k]
        last[k] = t
    return first, last, path


def align(d, shard):
    import torch
    from huggingface_hub import hf_hub_download
    from transformers import Wav2Vec2ForCTC
    torch.set_num_threads(1)
    device = "cuda" if torch.cuda.is_available() else "cpu"
    where = os.path.dirname(hf_hub_download(ALIGNER, "vocab.json", local_files_only=True))
    vocab = json.load(open(where + "/vocab.json", encoding="utf-8"))
    model = Wav2Vec2ForCTC.from_pretrained(where).to(device).eval()
    voices = [("pu-m", d + "/own/m"), ("pu-f", d + "/own/f")] + [(v, f"{d}/readings/{v}") for v in sorted(os.listdir(d + "/readings"))]
    left, t0, fit = 0, time.time(), collections.defaultdict(list)
    for v, folder in voices:
        os.makedirs(f"{d}/aligned/{v}", exist_ok=True)
        for i in range(shard * 50, min(shard * 50 + 50, len(paragraphs(d)))):
            if min(os.path.getsize(f"{d}/own/m/{i:04d}.wav"), os.path.getsize(f"{folder}/{i:04d}.wav")) < 16000:
                left += 1
                print(i, v, "(nearly) no sound")
                continue
            try:
                U = units(f"{d}/own/m/{i:04d}.lab", vocab)  # one sequence for all voices
            except ValueError as e:
                left += 1
                print(i, e)
                continue
            tok = np.array([vocab[u[0]] for u in U])
            lp = log_probabilities(model, f"{folder}/{i:04d}.wav", device)
            if len(lp) < len(tok) + 2:
                left += 1
                print(i, v, "shorter than its sounds")
                continue
            a, b, path = viterbi(lp, tok)
            fit[v].append(float(np.mean(lp[np.arange(len(lp)), np.where(path % 2 == 1, tok[np.minimum(path // 2, len(tok) - 1)], 0)])))
            with open(f"{d}/aligned/{v}/{i:04d}.tsv", "w", encoding="utf-8") as f:
                f.write(f"# {fit[v][-1]:.4f}\n")
                for k, (_, ps) in enumerate(U):  # half the blanks to each side, at most 3 frames
                    x, y = a[k], b[k] + 1
                    lo = x - min((x - (b[k - 1] + 1 if k else 0)) / 2, 3)
                    hi = y + min(((a[k + 1] if k + 1 < len(U) else len(lp)) - y) / 2, 3)
                    f.write(f"{lo * FRAME:.4f}\t{hi * FRAME:.4f}\t{' '.join(ps)}\n")
    print("shard", shard, "left out", left, "%.0f s" % (time.time() - t0), {v: round(float(np.mean(q)), 2) for v, q in fit.items()})


# ---- data

def match(tokens, sounds):
    """For each planned token its aligned sound, -1: none (edit distance, a vowel only with a vowel)."""
    def cost(t, u):
        b = t.rstrip("012")
        vowel = b in VOWELS
        if vowel != (u[0] in "ɑæʌəɔaɛeɜɪioʊu"):
            return 3.0
        return 0.0 if u[0] in (VOWELS if vowel else CONSONANTS)[b] else 0.9
    n, m = len(tokens), len(sounds)
    D, B = np.zeros((n + 1, m + 1)), np.zeros((n + 1, m + 1), int)
    D[:, 0], D[0] = np.arange(n + 1), np.arange(m + 1)
    for i in range(1, n + 1):
        for j in range(1, m + 1):
            c = (D[i - 1, j - 1] + cost(tokens[i - 1], sounds[j - 1]), D[i - 1, j] + 1, D[i, j - 1] + 1)
            B[i, j] = k = int(np.argmin(c))
            D[i, j] = c[k]
    out, i, j = np.full(n, -1), n, m
    while i and j:
        k = B[i, j]
        if k == 0:
            i, j = i - 1, j - 1
            out[i] = j if cost(tokens[i], sounds[j]) < 1 else -1
        elif k == 1:
            i -= 1
        else:
            j -= 1
    return out


def cap(x, c):
    return min(x, c) / c


def data(d):
    voices = ["pu-m", "pu-f"] + sorted(os.listdir(d + "/readings"))
    ids, R, total, lost, phrase = {}, collections.defaultdict(list), 0, 0, 0
    for plan in sorted(glob.glob(d + "/own/m/*.tsv")):
        i = int(os.path.basename(plan)[:4])
        files = [f"{d}/aligned/{v}/{i:04d}.tsv" for v in voices]
        if not all(map(os.path.exists, files)):
            continue
        G = [[l.rstrip("\n").split("\t") for l in open(a, encoding="utf-8") if l[0] != "#"] for a in files]
        if len({len(g) for g in G}) > 1:
            continue
        spoken = np.array([[np.log(max(float(r[1]) - float(r[0]), 0.01)) for r in g] for g in G])
        phrases = [[l.split("\t") for l in b.splitlines()] for b in open(plan, encoding="utf-8").read().split("\n\n") if b.strip()]
        at, k = match([r[4] for b in phrases for r in b], [r[2] for r in G[0]]), 0
        for b in phrases:  # columns: word, its text, accent, function word, token, planned ms, phrase in sentence, sentence in paragraph
            n, word = len(b), np.array([int(r[0]) for r in b])
            t = [ids.setdefault(r[4], len(ids) + 3) for r in b]  # 0: none (the phrase's edge), 1 and 2 spare
            ms, vowel, words = np.array([float(r[5]) for r in b]), np.array([r[4][-1] in "012" for r in b]), word[-1] + 1
            near = lambda z: t[z] if 0 <= z < n else 0
            for q in range(n):  # the same features in the same order as in EnglishReader::durations
                s = np.flatnonzero(word == word[q])
                last, vowels, earlier, w, j = s[-1], int(vowel[s].sum()), int(vowel[s[0]:q].sum()), word[q], at[k + q]
                total += 1
                lost += j < 0
                R["id"].append([near(q), near(q - 1), near(q - 2), near(q + 1), near(q + 2)])
                R["x"].append([q == s[0], q == last, cap(q - s[0], 5), cap(last - q, 5), cap(len(s), 10), cap(vowels, 4), cap(earlier, 3),
                               cap(vowels - earlier - int(vowel[q]), 3), int(b[q][2]), int(b[q][3]), w == 0, w == words - 1, w == words - 2,
                               cap(w, 7), cap(words - 1 - w, 7), cap(words, 16), cap(int(b[q][6]), 3), cap(int(b[q][7]), 4),
                               np.log(max(ms[q], 10) / 80), np.log(ms[s].sum() / 250), np.log(ms.mean() / 80),
                               np.log(max(ms[q - 1], 10) / 80) if q else 0, np.log(max(ms[q + 1], 10) / 80) if q + 1 < n else 0])
                R["y"].append(spoken[:, j] if j >= 0 else np.full(len(voices), np.nan))
                R["para"].append(i)
                R["phr"].append(phrase)
            k += n
            phrase += 1
    np.savez(d + "/data.npz", **{k: np.array(v, np.float32 if k in "xy" else int) for k, v in R.items()}, names=np.array([""] * 3 + list(ids)),
             voices=np.array(voices))
    print("sounds", total, "unmatched", lost, "phrases", phrase, "kinds", len(ids))


# ---- fit

def fit(d, out, hidden, emb, epochs):
    import torch
    torch.set_num_threads(1)
    torch.manual_seed(1)
    z = np.load(d + "/data.npz")
    I, X, Y, phr, names = z["id"], z["x"], z["y"], z["phr"], z["names"]
    ok, kinds, nv = np.isfinite(Y).all(1), len(names), Y.shape[1]

    def center(y):
        s, c = np.bincount(phr, np.where(ok, np.nan_to_num(y), 0), phr.max() + 1), np.maximum(np.bincount(phr, ok, phr.max() + 1), 1)
        return y - (s / c)[phr]
    C = np.stack([center(Y[:, j]) for j in range(nv)], 1)
    ref = C[:, 2:].mean(1)
    target = np.clip(np.stack([ref - C[:, 0], ref - C[:, 1]], 1), -1, 1)
    held = z["para"] % 7 == 3
    train, test = ok & ~held, ok & held
    print("train", train.sum(), "held out", test.sum())

    def score(p, k=ref):  # correlation of the lengths re each sound's own mean
        def dm(y):
            s, c = np.bincount(I[test, 0], y[test], kinds), np.maximum(np.bincount(I[test, 0], minlength=kinds), 1)
            return y[test] - (s / c)[I[test, 0]]
        return np.corrcoef(dm(p), dm(k))[0, 1]
    between = np.mean([score(C[:, j], C[:, [q for q in range(2, nv) if q != j]].mean(1)) for j in range(2, nv)]) if nv > 3 else float("nan")
    mu, sd = X[train].mean(0), X[train].std(0) + 1e-3
    tx, ti = torch.tensor((X - mu) / sd, dtype=torch.float32), torch.tensor(I)
    ty = torch.tensor(np.nan_to_num(target), dtype=torch.float32)

    class Model(torch.nn.Module):
        def __init__(s):
            super().__init__()
            s.e, s.a = torch.nn.Embedding(kinds, emb), torch.nn.Linear(5 * emb + X.shape[1], hidden)
            s.b, s.c, s.d = torch.nn.Linear(hidden, hidden), torch.nn.Linear(hidden, 2), torch.nn.Dropout(0.1)

        def forward(s, i, x):
            return s.c(s.d(torch.tanh(s.b(s.d(torch.tanh(s.a(torch.cat([s.e(i).flatten(1), x], 1))))))))
    m, rng, rows, best, t0 = Model(), np.random.default_rng(1), np.flatnonzero(train), (9,), time.time()
    opt = torch.optim.AdamW(m.parameters(), 3e-3, weight_decay=0.02)
    schedule = torch.optim.lr_scheduler.CosineAnnealingLR(opt, epochs)
    for ep in range(epochs):
        m.train()
        rng.shuffle(rows)
        for q in range(0, len(rows), 256):
            b = torch.tensor(rows[q:q + 256])
            loss = ((m(ti[b], tx[b]) - ty[b]) ** 2).mean()
            opt.zero_grad()
            loss.backward()
            opt.step()
        schedule.step()
        m.eval()
        with torch.no_grad():
            P = m(ti, tx).numpy()
        e = float(((P - target)[test] ** 2).mean())
        if e < best[0]:
            best = (e, ep, P, {k: v.clone().numpy() for k, v in m.state_dict().items()})
        if ep % 10 == 9:
            print("epoch", ep + 1, "of", epochs, "held-out error %.4f" % e ** 0.5, "%.0f s" % (time.time() - t0), flush=True)
    e, ep, P, s = best
    before, after = [score(C[:, j]) for j in (0, 1)], [score(center(C[:, j] + P[:, j])) for j in (0, 1)]
    print("best epoch", ep + 1, "held-out r, male and female: %.3f %.3f -> %.3f %.3f; one reading with the others %.3f" % (*before, *after, between))

    def array(n, a):
        v = ["%.6g" % x for x in np.ravel(a)]
        return f"constexpr float {n}[{len(v)}] = {{" + ",".join(x + ("f" if "." in x or "e" in x else ".f") for x in v) + "};\n"
    with open(out, "w") as f:
        f.write("// Written by tools/sound_length_train.py: do not edit. The learned length of each sound in its context (EN_SOUND_LEN): held-out r with\n"
                "// the reference readings %.3f male, %.3f female (the rules %.3f, %.3f; one reading with the others %.3f).\n" % (*after, *before, between))
        f.write(f"namespace sound_len {{\nconstexpr int kSounds = {kinds - 3}, kEmb = {emb}, kHid = {hidden}, kFeatures = {len(mu)}, kIn = 5 * kEmb + kFeatures;\n")
        f.write("constexpr const char* kNames[kSounds] = {" + ",".join(f'"{n}"' for n in names[3:]) + "};\n")
        for n, a in (("kMean", mu), ("kInvSd", 1 / sd), ("kEmbed", s["e.weight"]), ("kW1", s["a.weight"]), ("kB1", s["a.bias"]),
                     ("kW2", s["b.weight"]), ("kB2", s["b.bias"]), ("kW3", s["c.weight"]), ("kB3", s["c.bias"])):
            f.write(array(n, a))
        f.write("}  // namespace sound_len\n")


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("step", choices=("read", "align", "data", "fit"))
    ap.add_argument("dir")
    ap.add_argument("item", nargs="?")
    ap.add_argument("--bin", default=ROOT + "/puhuja")
    ap.add_argument("--out", default=ROOT + "/sound_length_model.inc")
    ap.add_argument("--hidden", type=int, default=128)
    ap.add_argument("--emb", type=int, default=16)
    ap.add_argument("--epochs", type=int, default=60)
    a = ap.parse_args()
    if a.step in ("read", "align") and not a.item:
        ap.error(a.step + " needs a shard")
    if a.step == "read":
        read(a.dir, a.item, a.bin)
    elif a.step == "align":
        align(a.dir, int(a.item))
    elif a.step == "data":
        data(a.dir)
    else:
        fit(a.dir, a.out, a.hidden, a.emb, a.epochs)
