#!/usr/bin/env python3
"""Train the learned melody of the syllables (EN_SYLLABLE_MELODY, english.cc) and write syllable_melody_model.inc.

  syllable_melody_train.py read  DIR m|f:SHARD    puhuja reads 25 paragraphs a shard (model off) -> DIR/own/SEX/NNNN.wav, .lab, DIR/syllables/SEX/NNNN.tsv
  sound_length_train.py    align DIR SHARD        (the other tool's step) -> DIR/aligned/VOICE/NNNN.tsv
  syllable_melody_train.py pitch DIR VOICE:SHARD  50 paragraphs a shard: the pitch of every aligned sound -> DIR/pitch/VOICE-SS.npz
  syllable_melody_train.py data  DIR              pairs every planned syllable with its sung pitches -> DIR/syllables.npz
  syllable_melody_train.py fit   DIR [--out syllable_melody_model.inc] [--hidden 128 --emb 16 --epochs 40 --decay 0.2] [--device cuda]

DIR: as for sound_length_train.py (para.txt, readings/VOICE/NNNN.wav). A reading's name says its sex by the second letter ("am_...", "af_...");
puhuja's own are pu-m and pu-f. read, pitch and align do one shard and exit: run the shards as batch jobs.

Target: the mean of the readings of the same sex, each re its own middle pitch, minus the pitch that puhuja sang (at the last syllable, often
creaky and badly measured: minus the pitch it planned). Input: the plan of the phrase, its words and their places, and the phrase before;
nothing that comes later, so that text can be read as it arrives. Every seventh paragraph is held out and chooses the epoch.
"""
import argparse, collections, glob, os, subprocess, sys, time
import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from sound_length_train import ROOT, cap, match, paragraphs

VOWELS = "ɑæʌəɔaɛeɜɪioʊu"
CORE = 8  # features of one syllable that its neighbours see too


# ---- read

def read(d, item, binary):
    from scipy.io import wavfile
    from scipy.signal import resample_poly
    sex, shard = item.split(":")
    text, out, plan, t0 = paragraphs(d), f"{d}/own/{sex}", f"{d}/syllables/{sex}", time.time()
    os.makedirs(out, exist_ok=True)
    os.makedirs(plan, exist_ok=True)
    tmp = f"{out}/tmp{shard}.wav"
    for i in range(int(shard) * 25, min(int(shard) * 25 + 25, len(text))):
        env = dict(os.environ, ROOM_LEVEL="0", PUHUJA_SEED="1", EN_SYLLABLE_MELODY="0", PUHUJA_SYLLABLE_TRACE=f"{plan}/{i:04d}.tsv")
        subprocess.run([binary, "-en", *(["-female"] if sex == "f" else []), "-o", tmp, "-l", f"{out}/{i:04d}.lab"], input=text[i].encode(), env=env,
                       check=True, stderr=subprocess.DEVNULL)
        rate, x = wavfile.read(tmp)
        assert rate == 48000
        x = x if x.ndim == 1 else x[:, 0]
        wavfile.write(f"{out}/{i:04d}.wav", 16000, (np.clip(resample_poly(x.astype(float), 1, 3), -1, 1) * 32767).astype(np.int16))
    os.remove(tmp)
    print(sex, shard, "%.0f s" % (time.time() - t0))


# ---- pitch

class Tracker:
    """Pitch every 10 ms: a sum over ten harmonics less the gaps between them (64 ms window), and a smooth path through it."""
    RATE, WINDOW, HOP, FFT = 8000, 512, 80, 8192

    def __init__(self, female):
        self.hz = (130.0 if female else 65.0) * 2 ** np.arange(0, 1.7 if female else 1.9, 1 / 60)
        h = np.arange(1, 11)[:, None]
        at = lambda k: np.minimum(self.hz * k / self.RATE * self.FFT, self.FFT // 2).round().astype(int)
        self.on, self.off = at(h), at(h - 0.5)
        self.weight = ((self.hz * h < 3900) * 0.85 ** (h - 1)).astype(np.float32)
        self.jump = 0.25 * np.abs(np.arange(len(self.hz))[:, None] - np.arange(len(self.hz)))
        self.window = np.hanning(self.WINDOW).astype(np.float32)

    def __call__(self, x, rate):  # Hz and clarity (over 1: voiced)
        from scipy.signal import resample_poly
        g = np.gcd(rate, self.RATE)
        y = np.pad(resample_poly(x.astype(np.float32), self.RATE // g, rate // g), (self.WINDOW // 2,) * 2)
        frames, S = np.lib.stride_tricks.sliding_window_view(y, self.WINDOW)[::self.HOP], []
        for a in range(0, len(frames), 256):
            X = np.sqrt(np.abs(np.fft.rfft(frames[a:a + 256] * self.window, self.FFT, axis=1)))
            X /= X.max(1, keepdims=True) + 1e-9
            S.append(((X[:, self.on] - X[:, self.off]) * self.weight).sum(1))
        S = np.concatenate(S)
        best, back = S[0].copy(), np.zeros((len(S), len(self.hz)), np.int16)
        for k in range(1, len(S)):
            M = best - self.jump
            back[k] = M.argmax(1)
            best = M.max(1) + S[k]
        q = np.zeros(len(S), int)
        q[-1] = best.argmax()
        for k in range(len(S) - 1, 0, -1):
            q[k - 1] = back[k, q[k]]
        return self.hz[q], S[np.arange(len(q)), q]


def pitch(d, item):
    from scipy.io import wavfile
    voice, shard = item.split(":")
    shard, own, rows, t0 = int(shard), voice.startswith("pu-"), [], time.time()
    folder = f"{d}/own/{voice[3:]}" if own else f"{d}/readings/{voice}"
    track = Tracker(voice[3:] == "f" if own else voice[1] == "f")
    os.makedirs(d + "/pitch", exist_ok=True)
    for i in range(shard * 50, min(shard * 50 + 50, len(paragraphs(d)))):
        aligned = f"{d}/aligned/{voice}/{i:04d}.tsv"
        if not os.path.exists(aligned):
            continue
        rate, x = wavfile.read(f"{folder}/{i:04d}.wav")
        hz, clear = track(x, rate)
        for j, l in enumerate(l for l in open(aligned, encoding="utf-8") if l[0] != "#"):
            a, b = map(float, l.split("\t")[:2])  # the middle 60 % of the sound
            u = int((a + 0.2 * (b - a)) * 100)
            w = max(int(np.ceil((a + 0.8 * (b - a)) * 100)), u + 1)
            z, k = hz[u:w], clear[u:w]
            g = k > 1.0
            rows.append((i, j, a, b, np.median(z[g]) if g.any() and g.sum() * 2 >= len(g) else np.nan, k.mean() if len(k) else 0))
    np.savez(f"{d}/pitch/{voice}-{shard:02d}.npz", x=np.array(rows))
    print(voice, shard, len(rows), "%.0f s" % (time.time() - t0))


# ---- data

def data(d):
    voices, sung = ["pu-m", "pu-f"] + sorted(os.listdir(d + "/readings")), {}
    for v in voices:
        x = np.concatenate([np.load(f)["x"] for f in sorted(glob.glob(f"{d}/pitch/{v}-*.npz"))])
        x[:, 4] = 12 * np.log2(x[:, 4] / 100)
        x[:, 4] -= np.nanmedian(x[:, 4])
        x[np.abs(x[:, 4]) > 14, 4] = np.nan
        sung[v] = {i: x[x[:, 0] == i][:, 4] for i in np.unique(x[:, 0]).astype(int)}
    F, W, Y, K, P, count, phrase, total, lost = [], [], [], [], [], collections.Counter(), 0, 0, 0
    for sex in "mf":
        for f in sorted(glob.glob(f"{d}/syllables/{sex}/*.tsv")):
            i = int(os.path.basename(f)[:4])
            if any(i not in sung[v] for v in voices):
                continue
            sounds = [l.rstrip("\n").split("\t")[2] for l in open(f"{d}/aligned/pu-m/{i:04d}.tsv", encoding="utf-8") if l[0] != "#"]
            vowels, G = [k for k, s in enumerate(sounds) if s[0] in VOWELS], [sung[v][i] for v in voices]
            if len({len(g) for g in G} | {len(sounds)}) > 1:
                continue
            phrases = [[l.split("\t") for l in b.splitlines()] for b in open(f, encoding="utf-8").read().split("\n\n") if b.strip()]
            at, k = match([r[2] for b in phrases for r in b], [sounds[v] for v in vowels]), 0
            before_mean, before_words = 0.0, 0
            for b in phrases:
                # columns: word, its text, token, stress, accent, function word, repeat, contrast, pitch, its end (99: none), the phrase's
                # end mark, phrase in sentence, sentence in paragraph, words in the phrase
                n, words, w = len(b), int(b[0][13]), np.array([int(r[0]) for r in b])
                p, e = np.array([float(r[8]) for r in b]), np.array([float(r[9]) for r in b])
                e, mean, core = np.where(e > 90, 0, e - p), p.mean(), []
                for q, r in enumerate(b):
                    s = np.flatnonzero(w == w[q])
                    core.append([r[3] == "1", r[3] == "2", int(r[4]), int(r[5]), cap(q - s[0], 3), cap(s[-1] - q, 3), cap(len(s), 4), (p[q] - mean) / 4])
                there = lambda z: [*core[z], 1] if 0 <= z < n else [0] * (CORE + 1)
                text = {int(r[0]): r[1] for r in b}  # the words that have a vowel
                for q, r in enumerate(b):  # the same features in the same order as in EnglishReader::flushPhrase
                    mark = chr(int(r[10])) if int(r[10]) > 0 else " "
                    F.append([*there(q), *there(q - 1), *there(q - 2), *there(q + 1), *there(q + 2), int(r[6]) == 1, int(r[6]) == 2, int(r[7]),
                              cap(w[q], 7), cap(words - 1 - w[q], 7), cap(words, 16), q / max(n - 1, 1), cap(q, 4), cap(n - 1 - q, 4),
                              mark == ",", mark in ".!", mark == "?", mark in ";:", cap(int(r[11]), 3), cap(int(r[12]), 4), mean / 4, p[q] / 4,
                              e[q] / 4, before_mean / 4, cap(before_words, 16), sex == "f"])
                    W.append([r[1], text.get(w[q] - 1, ""), text.get(w[q] + 1, "")])
                    count[r[1]] += 1
                    j = at[k + q]
                    total += 1
                    lost += j < 0
                    Y.append([g[vowels[j]] if j >= 0 else np.nan for g in G])
                    K.append((i, phrase, q == n - 1, sex == "f"))
                    P.append(p[q])
                k += n
                phrase += 1
                before_mean, before_words = mean, words
    top = [a for a, _ in count.most_common(200)]
    ids = {a: i + 2 for i, a in enumerate(top)}  # 0: no word, 1: any other
    np.savez(d + "/syllables.npz", F=np.array(F, np.float32), I=np.array([[ids.get(a, 1) if a else 0 for a in w] for w in W]), Y=np.array(Y, np.float32),
             K=np.array(K, int), p=np.array(P, np.float32), words=np.array(["", "?"] + top), voices=np.array(voices))
    print("syllables", total, "unmatched", lost, "phrases", phrase)


# ---- fit

def fit(d, out, hidden, emb, epochs, decay, device):
    import torch
    torch.set_num_threads(1)
    torch.manual_seed(1)
    device = device or ("cuda" if torch.cuda.is_available() else "cpu")
    z = np.load(d + "/syllables.npz")
    X, I, Y, p, voices, words = z["F"], z["I"], z["Y"], z["p"], list(z["voices"]), list(z["words"])
    para, phrase, last, female = z["K"].T
    of = {s: [i for i, v in enumerate(voices) if i > 1 and v[1] == s] for s in "mf"}
    ref = np.where(female == 1, np.nanmean(Y[:, of["f"]], 1), np.nanmean(Y[:, of["m"]], 1))
    known = np.where(female == 1, np.isfinite(Y[:, of["f"]]).sum(1), np.isfinite(Y[:, of["m"]]).sum(1)) >= 2
    centre = np.array([np.median(p[female == s]) for s in (0, 1)])
    plan, sung = p - centre[female], np.where(female == 1, Y[:, 1], Y[:, 0])
    own = np.where(last == 1, plan, sung)
    ok, held = known & np.isfinite(own) & (np.abs(own - plan) < 6), para % 7 == 3
    target = np.clip(ref - own, -9, 9)
    train, test = np.flatnonzero(ok & ~held), ok & held
    print("train", len(train), "held out", test.sum(), "on", device)
    mu, sd = X[train].mean(0), X[train].std(0) + 0.05
    tx, ti = torch.tensor((X - mu) / sd, dtype=torch.float32, device=device), torch.tensor(I, device=device)
    ty = torch.tensor(np.nan_to_num(target), dtype=torch.float32, device=device)

    class Model(torch.nn.Module):
        def __init__(s):
            super().__init__()
            s.e, s.a = torch.nn.Embedding(len(words), emb), torch.nn.Linear(3 * emb + X.shape[1], hidden)
            s.b, s.c, s.d = torch.nn.Linear(hidden, hidden), torch.nn.Linear(hidden, 1), torch.nn.Dropout(0.2)

        def forward(s, i, x):
            return s.c(s.d(torch.tanh(s.b(s.d(torch.tanh(s.a(torch.cat([s.e(i).flatten(1), x], 1))))))))[:, 0]
    m, rng, best, t0 = Model().to(device), np.random.default_rng(1), (1e9,), time.time()
    opt = torch.optim.AdamW(m.parameters(), 2e-3, weight_decay=decay)
    schedule = torch.optim.lr_scheduler.CosineAnnealingLR(opt, epochs)
    for ep in range(epochs):
        m.train()
        rng.shuffle(train)
        order = torch.tensor(train, device=device)
        for b in order.split(256):
            loss = ((m(ti[b], tx[b]) - ty[b]) ** 2).mean()
            opt.zero_grad()
            loss.backward()
            opt.step()
        schedule.step()
        m.eval()
        with torch.no_grad():
            P = m(ti, tx).cpu().numpy()
        e = float(((P - target)[test] ** 2).mean())
        if e < best[0]:
            best = (e, ep, P, {k: v.cpu().numpy().copy() for k, v in m.state_dict().items()})
        if ep % 10 == 9:
            print("epoch", ep + 1, "of", epochs, "held-out error %.3f st" % e ** 0.5, "%.0f s" % (time.time() - t0), flush=True)
    e, ep, P, s = best

    def agree(y, sex):
        g = held & (female == sex) & np.isfinite(y) & np.isfinite(ref)
        return np.corrcoef(y[g], ref[g])[0, 1]
    r = [agree(sung, 0), agree(sung, 1), agree(own + P, 0), agree(own + P, 1)]
    print("best epoch", ep + 1, "held-out r with the readings, male and female: sung %.2f %.2f -> %.2f %.2f; error %.2f st" % (*r, e ** 0.5))

    def array(n, a):
        v = ["%.6g" % x for x in np.ravel(a)]
        return f"constexpr float {n}[{len(v)}] = {{" + ",".join(x + ("f" if "." in x or "e" in x else ".f") for x in v) + "};\n"
    with open(out, "w") as f:
        f.write("// Written by tools/syllable_melody_train.py: do not edit. The learned melody of the syllables (EN_SYLLABLE_MELODY): held-out r with\n"
                "// the reference readings %.2f male, %.2f female (before: %.2f, %.2f).\nnamespace syllable_melody {\n" % (r[2], r[3], r[0], r[1]))
        f.write(f"constexpr int kWords = {len(words)}, kEmb = {emb}, kHid = {hidden}, kFeatures = {len(mu)}, kIn = 3 * kEmb + kFeatures;\n")
        f.write("constexpr const char* kWord[kWords] = {" + ",".join(f'"{w}"' for w in words) + "};  // 0: none, 1: any other\n")
        for n, a in (("kCentre", centre), ("kMean", mu), ("kInvSd", 1 / sd), ("kEmbed", s["e.weight"]), ("kW1", s["a.weight"]), ("kB1", s["a.bias"]),
                     ("kW2", s["b.weight"]), ("kB2", s["b.bias"]), ("kW3", s["c.weight"]), ("kB3", s["c.bias"])):
            f.write(array(n, a))
        f.write("}  // namespace syllable_melody\n")


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("step", choices=("read", "pitch", "data", "fit"))
    ap.add_argument("dir")
    ap.add_argument("item", nargs="?")
    ap.add_argument("--bin", default=ROOT + "/puhuja")
    ap.add_argument("--out", default=ROOT + "/syllable_melody_model.inc")
    ap.add_argument("--hidden", type=int, default=128)
    ap.add_argument("--emb", type=int, default=16)
    ap.add_argument("--epochs", type=int, default=40)
    ap.add_argument("--decay", type=float, default=0.2)
    ap.add_argument("--device", default="")
    a = ap.parse_args()
    if a.step in ("read", "pitch") and not a.item:
        ap.error(a.step + " needs a shard")
    if a.step == "read":
        read(a.dir, a.item, a.bin)
    elif a.step == "pitch":
        pitch(a.dir, a.item)
    elif a.step == "data":
        data(a.dir)
    else:
        fit(a.dir, a.out, a.hidden, a.emb, a.epochs, a.decay, a.device)
