"""Build puhuja's pronunciation data for a language read by langreader.cc.

  python3 -I tools/lang_build.py it [--gain G] [--top N] [--holdout F] [--no-make]

The method of tools/english_build.py, generalized:

1. Pick one pronunciation per word from Wiktionary (dict/kaikki/<Language>.tsv: word TAB IPA TAB part of speech
   TAB tags): /phonemic/ before [phonetic], untagged or "standard" before regional or dialectal, else the first.
   The IPA is cut into phoneme tokens (t͡s, aː, ɛ̃ are one token each); a stress mark ˈ makes the next vowel a
   stressed vowel token (ˈa), ˌ and syllable dots are dropped. A word is lower-cased (German nouns).
2. Align the letters of every word with its tokens (each letter gives none, one or two tokens) by hard EM.
3. Learn letter-to-sound rules: for each letter, its output in growing contexts of neighbouring letters, kept only
   when better than the shorter context by --gain words' letters. The rules also learn the stressed vowels, so
   they predict the stress; a word gets exactly one stress (fix_stress: LANGS[...]['stress']).
4. Run the program's own rule engine (./puhuja -lang xx -g2p-raw) on every word and store an edit script from its
   candidate to the dictionary pronunciation for each word that needs one, among the words of the frequency list
   (dict/freq/<xx>_50k.txt; --top: only the N most frequent, 0 = all of them).

Held out (--holdout, default 5 %): a deterministic sample of the dictionary words outside the 20000 most frequent is
kept out of the rules and the exceptions, and the rules' accuracy on it is printed.

Writes <xx>_data.inc (tokens, letters, rules and exceptions as compact byte strings). Inputs are untrusted downloads,
read as data only. To add a language: an entry in LANGS (and its reader settings in langreader.cc).
"""
import argparse
import collections
import math
import multiprocessing
import os
import random
import subprocess
import sys
import unicodedata
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, "..")
DICT = "/home/jyrki/puhuja/dict"  # the main checkout's (gitignored) downloads

# Per language: the Wiktionary file, the frequency list, the letters of its words (beyond a-z), the default stress
# (where a word without a stressed vowel gets one: 'penult', 'final', 'initial'), IPA rewrites before tokenizing
# (the dictionary's variant spellings of one phoneme), and the tags that mark a pronunciation as not the standard one.
LANGS = {
    "it": dict(name="Italian", kaikki="Italian.tsv", freq="it_50k.txt", letters="àèéìíòóùúîï'",
               stress="penult", rewrite=[("ɾ", "r"), ("g", "ɡ"), ("ʤ", "d͡ʒ"), ("ʧ", "t͡ʃ"), ("ʦ", "t͡s"), ("ʣ", "d͡z"),
                                          ("tʃ", "t͡ʃ"), ("dʒ", "d͡ʒ"), ("ts", "t͡s"), ("dz", "d͡z")],
               bad_tags=["regional", "dialectal", "Milan", "Italy,Northern", "Central-and-Southern-Italy",
                         "Tuscany", "nonstandard", "proscribed", "traditional", "letter,name"]),
    "fr": dict(name="French", kaikki="French.tsv", freq="fr_50k.txt", letters="àâæçéèêëîïôœùûüÿ'",
               stress="final", rewrite=[("g", "ɡ"), ("r", "ʁ"), ("ɾ", "ʁ"), ("tʃ", "t͡ʃ"), ("dʒ", "d͡ʒ")],
               bad_tags=["Canada", "Quebec", "Belgium", "Switzerland", "regional", "dialectal", "dated", "Africa",
                         "Louisiana", "Acadia", "Southern-France", "Meridional", "letter,name", "archaic"],
               # French: optional sounds (p(ə)tit) said, as in a careful reading of a single word; a written stress
               # mark is no sign of the standard entry (French has none); the verb's est, not the noun's; ca (ça written
               # without its cedilla) as ça; no other unaccented spellings (the e of travaille is not travaillé's).
               optional="keep", stress_bonus=False, accent_aliases=False, prefer={"est": "/ɛ/", "ca": "/sa/"}),
    "de": dict(name="German", kaikki="German.tsv", freq="de_50k.txt", letters="äöüß",
               stress="initial", rewrite=[("c\u0327", "ç"), ("\u030d", "\u0329"), ("ˑ", ""), ("\u032f\u032f", "\u032f"),
                                          ("\u0329\u0329", "\u0329"), ("ɮ", "l"), ("ʋ", "v"), ("ɹ", "ʁ"),
                                          ("g", "ɡ"), ("r", "ʁ"), ("ʀ", "ʁ"), ("tʃ", "t͡ʃ"), ("pf", "p͡f"), ("ts", "t͡s")],
               bad_tags=["Austria", "Switzerland", "Southern-Germany", "regional", "dialectal", "colloquial",
                         "Bavaria", "letter,name"],
               pre=[("(ʔ)", ""), ("(ː)", ""), ("(ˌ)", ""), ("(t)", ""), ("(p)", ""), ("(k)", ""), ("(d)", ""),
                    ("(ə)", "ə"), ("(ɐ̯)", "ɐ̯")],
               good_tags=["Standard-German", "Germany"], fix="de", known=True, case_bonus=3),
}

# German tokens the synth reads (strict IPA), without stress and length marks.
DE_TOKENS = set(("a e i o u y ø œ ɛ ɔ ə ɐ ɪ ʊ ʏ ɑ ɪ̯ ʊ̯ ʏ̯ ɐ̯ i̯ u̯ ɑ̃ ɔ̃ ɛ̃ œ̃ o\u0303 a\u0303 p b t d k ɡ m n ŋ f v s z ʃ ʒ ç x χ h j l "
                 "ʁ ʔ p͡f t͡s t͡ʃ d͡ʒ w θ").split())


def fix_de(toks):
    """One spelling for each German sound: a schwa + r before a consonant or the word's end is ɐ (Vater, verstehen),
    an r after a long vowel or ɛ there the offglide ɐ̯ (der, Uhr, verstehen); syllabic n l m ŋ (written or not:
    Kirchen /ˈkɪʁçn/) as schwa + the consonant; the ach-sound χ after a, x after the other vowels; a non-syllabic i
    before a vowel j; no word-initial glottal stop (the reader puts one before every vowel-initial word). None: a
    sound the synth lacks."""
    obstruents = {"p", "b", "t", "d", "k", "ɡ", "f", "v", "s", "z", "ʃ", "ʒ", "ç", "x", "χ", "p͡f", "t͡s", "t͡ʃ", "d͡ʒ"}
    out = []
    for i, t in enumerate(toks):
        if i == 0 and t == "ʔ":
            continue
        nxt = toks[i + 1] if i + 1 < len(toks) else None
        if t in ("n", "l", "m") and out and out[-1] in obstruents and (nxt is None or not is_vowel_token(nxt)):
            out.append("ə")
        if t in ("x", "χ"):
            t = "χ" if out and base(out[-1]).rstrip("ː") == "a" else "x"
        if t == "i̯" and nxt is not None and is_vowel_token(nxt):
            t = "j"
        out.append(t)
    res = []
    for i, t in enumerate(out):
        if t in ("n̩", "l̩", "m̩", "ŋ̩"):
            res += ["ə", t[0]]
            continue
        nxt = out[i + 1] if i + 1 < len(out) else None
        coda = nxt is None or not is_vowel_token(nxt)
        if t == "ʁ" and coda and res and is_vowel_token(res[-1]):
            prev = res[-1]
            if base(prev) == "ə" or (prev == "a" and nxt is None and any(is_vowel_token(x) for x in res[:-1])):  # (/aɪ̯nar/: einer)
                res[-1] = prev[:-1] + "ɐ"
                continue
            if "ː" in prev or base(prev) == "ɛ":
                res.append("ɐ̯")
                continue
        res.append(t)
    # Diphthongs written without their non-syllabic mark (heraus [hɛˈʁaus]) and eu as ɔʏ̯ throughout.
    for i in range(1, len(res)):
        p, t = base(res[i - 1]), res[i]
        if p == "a" and t in ("u", "ʊ"):
            res[i] = "ʊ̯"
        elif p == "a" and t in ("i", "ɪ", "i̯", "ɛ̯", "e̯"):
            res[i] = "ɪ̯"
        elif p == "ɔ" and t in ("ɪ̯", "ʏ", "y", "i", "ɪ", "i̯", "y̯", "ø̯"):
            res[i] = "ʏ̯"
    for t in res:
        if base(t).replace("ː", "") not in DE_TOKENS:
            return None
    return tuple(res) if res else None


FIXES = {"de": fix_de}

VOWELS = set("aeiouyøœɛɔəɐɪʊʏɑæɜɒʌɨɯɶɤɵʉ")
# Combining marks kept on a token: nasal (◌̃), syllabic (◌̩), non-syllabic (◌̯); others are dropped.
KEEP_MARKS = {"̃", "̩", "̯"}
TIE = "͡"
LADDER = [(0, 0), (0, 1), (1, 1), (1, 2), (2, 2), (2, 3), (3, 3), (3, 4), (4, 4)]
PAD = 4


def is_vowel_token(t):
    t = t.lstrip("ˈ")
    return bool(t) and t[0] in VOWELS and "̯" not in t


def tokenize(ipa, rewrite, optional=None, pre=()):
    """IPA -> tuple of tokens, or None if the entry is unusable (optional parts, spaces, unknown symbols).
    optional="keep": an optional part in parentheses is kept (p(ə)tit -> pətit).
    pre: rewrites before the check for optional parts (German /(ʔ)aˈlaɪn/)."""
    s = ipa.strip()
    if len(s) < 3 or s[0] not in "/[" or s[-1] not in "/]":
        return None
    s = unicodedata.normalize("NFD", s[1:-1])
    for a, b in pre:
        s = s.replace(unicodedata.normalize("NFD", a), unicodedata.normalize("NFD", b))
    if optional == "keep" and "(" in s:
        s = s.replace("(", "").replace(")", "")
    if any(c in s for c in "() ‿-|~,"):
        return None
    s = s.replace("\u035c", TIE)  # tie below
    for a, b in rewrite:
        s = s.replace(a, b)
    s = s.replace(TIE + TIE, TIE)
    toks, stressed = [], set()  # stressed: token indices a stress mark stands before
    i = 0
    while i < len(s):
        c = s[i]
        i += 1
        if c == "ˈ":
            stressed.add(len(toks))
        elif c in "ˌ." or c in "ʰʲʷ̚'’":
            pass
        elif c == TIE:
            if toks and i < len(s):
                toks[-1] += TIE + s[i]
                i += 1
        elif unicodedata.combining(c):
            if c in KEEP_MARKS and toks:
                toks[-1] += c
        elif c == "ː":
            if toks:
                toks[-1] += "ː"
        elif c.isalpha() or c == "ʔ":
            toks.append(c)
        else:
            return None
    if not toks:
        return None
    # The stress mark stands before a syllable (its onset): it belongs to the syllable's vowel.
    out, pending = [], False
    for idx, t in enumerate(toks):
        if idx in stressed:
            pending = True
        if pending and is_vowel_token(t):
            t = "ˈ" + t
            pending = False
        out.append(t)
    return tuple(out)


def entry_score(ipa, pos, tags, bad_tags, stress_bonus=True, good_tags=()):
    sc = 0
    if any(g in tags for g in good_tags):
        sc += 2
    if stress_bonus and "ˈ" in ipa and sum(c in VOWELS for c in ipa) >= 2:
        sc += 1  # a word of two or more syllables: its own stress written out
    if pos in ("character", "letter", "symbol", "prefix", "suffix", "infix", "abbrev", "name"):
        sc -= 6  # a letter's name, an affix, a proper name: not the word
    if ipa.startswith("/"):
        sc += 4
    if not tags or tags == "standard" or tags == "Standard":
        sc += 2
    if any(b in tags for b in bad_tags):
        sc -= 8
    return sc


def load_lexicon(cfg):
    letters = set("abcdefghijklmnopqrstuvwxyz") | set(cfg["letters"])
    best = {}
    for n, line in enumerate(open(os.path.join(DICT, "kaikki", cfg["kaikki"]), encoding="utf-8", errors="replace")):
        parts = line.rstrip("\n").split("\t")
        if len(parts) < 2:
            continue
        word, ipa = parts[0], parts[1]
        tags = parts[3] if len(parts) > 3 else ""
        w = unicodedata.normalize("NFC", word).lower()
        if not w or not set(w) <= letters or len(w) > 30 or w.startswith("'"):
            continue
        toks = tokenize(ipa, cfg["rewrite"], cfg.get("optional"), cfg.get("pre", ()))
        if toks is not None and cfg.get("fix"):
            toks = FIXES[cfg["fix"]](toks)
        if toks is None or len(toks) > 2 * len(w) + 2:
            continue
        sc = entry_score(ipa, parts[2] if len(parts) > 2 else "", tags, cfg["bad_tags"], cfg.get("stress_bonus", True),
                         cfg.get("good_tags", ())) + (cfg.get("case_bonus", 1) if word == w else 0)  # the lower-case spelling first
        if w not in best or sc > best[w][0]:
            best[w] = (sc, n, toks)
    out = {w: v[2] for w, v in best.items()}
    for w, ipa in cfg.get("prefer", {}).items():  # the entry to use where the scoring picks another
        toks = tokenize(ipa, cfg["rewrite"], cfg.get("optional"), cfg.get("pre", ()))
        if toks is not None and cfg.get("fix"):
            toks = FIXES[cfg["fix"]](toks)
        assert toks is not None, (w, ipa)
        out[w] = toks
    return out


def load_ranks(path):
    ranks = {}
    for i, line in enumerate(open(path, encoding="utf-8", errors="replace")):
        w = unicodedata.normalize("NFC", line.split()[0]).lower() if line.split() else ""
        if w:
            ranks.setdefault(w, i)
    return ranks


def base(p):
    return p.lstrip("ˈ")


# ---------------------------------------------------------------- alignment (as english_build.py)

def align_word(args):
    word, ph, logp = args
    n, m = len(word), len(ph)
    NEG = -1e30
    D = [[NEG] * (m + 1) for _ in range(n + 1)]
    B = [[0] * (m + 1) for _ in range(n + 1)]
    D[0][0] = 0.0
    for i in range(n):
        li = word[i]
        for j in range(m + 1):
            d = D[i][j]
            if d == NEG:
                continue
            for k in (0, 1, 2):
                if j + k > m:
                    break
                key = (li, " ".join(base(p) for p in ph[j:j + k]))
                s = d + logp.get(key, -20.0)
                if s > D[i + 1][j + k]:
                    D[i + 1][j + k] = s
                    B[i + 1][j + k] = k
    if D[n][m] == NEG:
        return None
    out, j = [], m
    for i in range(n, 0, -1):
        k = B[i][j]
        out.append(ph[j - k:j])
        j -= k
    return out[::-1]


def initial_logp(words):
    c = collections.Counter()
    for w, ph in words.items():
        n, m = len(w), len(ph)
        for i, l in enumerate(w):
            c[(l, "")] += 0.3
            for j, p in enumerate(ph):
                if abs((i + 0.5) / n - (j + 0.5) / m) < 0.25:
                    c[(l, base(p))] += 1
            for j in range(m - 1):
                if abs((i + 0.5) / n - (j + 1) / m) < 0.15:
                    c[(l, base(ph[j]) + " " + base(ph[j + 1]))] += 0.05
    return to_logp(c)


def to_logp(c):
    tot = collections.Counter()
    for (l, _), v in c.items():
        tot[l] += v
    return {k: math.log(v / tot[k[0]]) for k, v in c.items()}


def align_all(words, pool, iters=5):
    logp = initial_logp(words)
    items = list(words.items())
    for it in range(iters):
        res = pool.map(align_word, [(w, ph, logp) for w, ph in items], chunksize=500)
        c = collections.Counter()
        for (w, ph), a in zip(items, res):
            if a is None:
                continue
            for l, o in zip(w, a):
                c[(l, " ".join(base(p) for p in o))] += 1
        logp = to_logp({k: v + 0.1 for k, v in c.items()})
        print(f"  alignment pass {it + 1}: {sum(r is not None for r in res)} words", file=sys.stderr)
    return {w: a for (w, _), a in zip(items, res) if a is not None}


# ---------------------------------------------------------------- rules

def context(padded, i, level):
    lft, rgt = LADDER[level]
    return chr(0x31 + level) + padded[i - lft:i] + padded[i] + padded[i + 1:i + 1 + rgt]


def learn_rules(aligned, gain):
    counts = [collections.defaultdict(collections.Counter) for _ in LADDER]
    for w, a in aligned.items():
        padded = "#" * PAD + w + "#" * PAD
        for i, o in enumerate(a):
            for lv in range(len(LADDER)):
                counts[lv][context(padded, i + PAD, lv)][o] += 1
    rules, eff = {}, {}
    for lv in range(len(LADDER)):
        for ctx, cnt in counts[lv].items():
            maj, mc = cnt.most_common(1)[0]
            if lv == 0:
                rules[ctx] = eff[ctx] = maj
                continue
            lft, rgt = LADDER[lv]
            plft, prgt = LADDER[lv - 1]
            core = ctx[1:]
            parent = chr(0x30 + lv) + core[lft - plft: len(core) - (rgt - prgt)]
            pe = eff[parent]
            if maj != pe and mc - cnt.get(pe, 0) >= gain:
                rules[ctx] = eff[ctx] = maj
            else:
                eff[ctx] = pe
    return rules


def fix_stress(ph, mode):
    """At most one stressed vowel; a word of two or more vowels gets one (langreader.cc fixStress does the same):
    several: the last ('penult', 'final') or the first ('initial') stays; none: the default place."""
    ph = list(ph)
    vow = [i for i, p in enumerate(ph) if is_vowel_token(p)]
    prim = [i for i in vow if ph[i].startswith("ˈ")]
    if len(prim) > 1:
        keep = prim[0] if mode == "initial" else prim[-1]
        for i in prim:
            if i != keep:
                ph[i] = base(ph[i])
    elif not prim and len(vow) >= 2:
        full = [i for i in vow if base(ph[i]) != "ə"] or vow  # final: the last full vowel (French prendre)
        pick = vow[0] if mode == "initial" else full[-1] if mode == "final" else vow[-2]
        ph[pick] = "ˈ" + ph[pick]
    return tuple(ph)


# ---------------------------------------------------------------- encoding (as english_build.py)

def front_code(entries):
    out = bytearray()
    prev = b""
    for k, v in entries:
        p = 0
        while p < min(len(prev), len(k), 255) and prev[p] == k[p]:
            p += 1
        out.append(p)
        out += k[p:] + v + b"\x00"
        prev = k
    return bytes(out)


def edit_script(cand, target, code):
    """Bytes turning cand into target: 0x01-0x1f copy n, 0x20 delete, 0x21 t insert t, t (>= 0x80) replace."""
    n, m = len(cand), len(target)
    D = [[0] * (m + 1) for _ in range(n + 1)]
    for i in range(n + 1):
        D[i][0] = i
    for j in range(m + 1):
        D[0][j] = 2 * j
    for i in range(1, n + 1):
        for j in range(1, m + 1):
            D[i][j] = min(D[i - 1][j - 1] + (0 if cand[i - 1] == target[j - 1] else 1),
                          D[i - 1][j] + 1, D[i][j - 1] + 2)
    ops, i, j = [], n, m
    while i or j:
        if i and j and D[i][j] == D[i - 1][j - 1] + (0 if cand[i - 1] == target[j - 1] else 1):
            ops.append(("c",) if cand[i - 1] == target[j - 1] else ("r", target[j - 1]))
            i, j = i - 1, j - 1
        elif i and D[i][j] == D[i - 1][j] + 1:
            ops.append(("d",))
            i -= 1
        else:
            ops.append(("i", target[j - 1]))
            j -= 1
    ops.reverse()
    while ops and ops[-1] == ("c",):
        ops.pop()
    out = bytearray()
    run = 0
    for op in ops:
        if op[0] == "c":
            run += 1
            if run == 31:
                out.append(31)
                run = 0
            continue
        if run:
            out.append(run)
            run = 0
        if op[0] == "d":
            out.append(0x20)
        elif op[0] == "i":
            out += bytes([0x21, code[op[1]]])
        else:
            out.append(code[op[1]])
    return bytes(out)


def apply_edit(cand, script, tokens):
    out, i, k = [], 0, 0
    while k < len(script):
        b = script[k]
        k += 1
        if b < 0x20:
            out += cand[i:i + b]
            i += b
        elif b == 0x20:
            i += 1
        elif b == 0x21:
            out.append(tokens[script[k] - 0x80])
            k += 1
        else:
            out.append(tokens[b - 0x80])
            i += 1
    return tuple(out + list(cand[i:]))


def c_bytes(name, data):
    lines = [f"static const unsigned char {name}[{max(len(data), 1)}] = {{"]
    for i in range(0, len(data), 24):
        lines.append("  " + ",".join(str(b) for b in data[i:i + 24]) + ",")
    if not data:
        lines.append("  0,")
    lines.append("};")
    return "\n".join(lines) + "\n"


def deflate(data):
    c = zlib.compressobj(9, zlib.DEFLATED, -15)  # raw deflate, inflated by inflate.h
    return c.compress(data) + c.flush()


def c_str(s):
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'


def write_inc(path, lang, cfg, tokens, letter_map, rules_blob, dict_blob, known_blob=None):
    p = lang.capitalize()
    with open(path, "w", encoding="utf-8") as f:
        f.write(f"// Generated by tools/lang_build.py {lang} from Wiktionary ({cfg['name']}). Do not edit.\n")
        f.write("// Token t is byte 0x80 + its index here; a stressed vowel is written with its mark (\"ˈa\").\n")
        f.write(f"static const char* const k{p}Tokens[] = {{" + ", ".join(c_str(t) for t in tokens) + "};\n")
        f.write(f"// Letters beyond a-z (UTF-8) and the byte each stands for in the rules' keys.\n")
        f.write(f"static const char* const k{p}Letters[][2] = {{"
                + ", ".join(f"{{{c_str(a)}, {c_str(b)}}}" for a, b in letter_map) + "};\n")
        f.write(f"// Both tables are raw-deflate compressed; sizes are the inflated ones.\n")
        f.write(f"static const size_t k{p}RulesSize = {len(rules_blob)};\n")
        f.write(c_bytes(f"k{p}Rules", deflate(rules_blob)))
        f.write(f"static const size_t k{p}ExceptionsSize = {len(dict_blob)};\n")
        f.write(c_bytes(f"k{p}Exceptions", deflate(dict_blob)))
        f.write(f"static const LangTables k{p}Tables = {{\n  {c_str(lang)}, {c_str(cfg['stress'])}, k{p}Tokens, "
                f"sizeof(k{p}Tokens) / sizeof(k{p}Tokens[0]),\n  k{p}Letters, sizeof(k{p}Letters) / sizeof(k{p}Letters[0]), "
                f"k{p}Rules, sizeof(k{p}Rules), k{p}RulesSize, k{p}Exceptions, sizeof(k{p}Exceptions), "
                f"k{p}ExceptionsSize}};\n")
        if cfg.get("known"):
            # The words of the frequency list the tables pronounce as the dictionary does (keys, front-coded as above
            # with empty values): the reader splits a compound on them.
            f.write(f"static const size_t k{p}KnownSize = {len(known_blob or b'')};\n")
            f.write(c_bytes(f"k{p}Known", deflate(known_blob or b"")))


def program_g2p(lang, words, raw):
    res = subprocess.run([os.path.join(ROOT, "puhuja"), "-lang", lang, "-g2p-raw" if raw else "-g2p"],
                         input="\n".join(words) + "\n", capture_output=True, text=True, check=True, encoding="utf-8")
    lines = res.stdout.split("\n")
    return {w: tuple(l.split()) for w, l in zip(words, lines)}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("lang", choices=sorted(LANGS))
    ap.add_argument("--gain", type=int, default=1)
    ap.add_argument("--top", type=int, default=0, help="exceptions only for the N most frequent words (0: all in the list)")
    ap.add_argument("--holdout", type=float, default=0.05, help="share of the rarer dictionary words held out")
    ap.add_argument("--min-token", type=int, default=5, help="tokens seen fewer times: their words are dropped")
    args = ap.parse_args()
    cfg = LANGS[args.lang]
    out_path = os.path.join(ROOT, f"{args.lang}_data.inc")

    lex = load_lexicon(cfg)
    ranks = load_ranks(os.path.join(DICT, "freq", cfg["freq"]))
    tc = collections.Counter(t for ph in lex.values() for t in ph)
    rare = {t for t, n in tc.items() if n < args.min_token}
    lex = {w: ph for w, ph in lex.items() if not set(ph) & rare}
    lex = {w: fix_stress(ph, cfg["stress"]) for w, ph in lex.items()}
    tokens = sorted({t for ph in lex.values() for t in ph}, key=lambda t: (base(t), t))
    assert len(tokens) <= 127, len(tokens)
    code = {t: 0x80 + i for i, t in enumerate(tokens)}
    extra = [c for c in cfg["letters"] if c != "'"]
    assert len(extra) <= 26
    letter_map = [(c, chr(ord("A") + i)) for i, c in enumerate(extra)]
    lmap = dict(letter_map)

    def key(w):
        return "".join(lmap.get(c, c) for c in w)

    print(f"{len(lex)} {cfg['name']} words, {len(tokens)} tokens: {' '.join(tokens)}", file=sys.stderr)
    rng = random.Random(1)
    rarer = sorted(w for w in lex if ranks.get(w, 1 << 30) >= 20000)
    held = set(rng.sample(rarer, int(args.holdout * len(rarer)))) if args.holdout > 0 else set()
    train = {key(w): lex[w] for w in lex if w not in held}
    # Words of the frequency list written without their accent (Italian "perche", "piu", "cosi" in subtitles): the
    # accented word's pronunciation, stored as an exception only (the rules do not learn from them).
    accents = {"a": "àá", "e": "èé", "i": "ìí", "o": "òó", "u": "ùú"} if cfg.get("accent_aliases", True) else {}
    letters = set("abcdefghijklmnopqrstuvwxyz") | set(cfg["letters"])
    aliases = {}
    for w in ranks:
        if w in lex or not set(w) <= letters or not w or w[-1] not in accents:
            continue
        for acc in accents[w[-1]]:
            if w[:-1] + acc in lex:
                aliases[w] = lex[w[:-1] + acc]
                break
    lex.update(aliases)
    print(f"{len(aliases)} unaccented spellings of accented words, e.g. {' '.join(list(aliases)[:8])}", file=sys.stderr)
    with multiprocessing.Pool(min(8, os.cpu_count() or 1)) as pool:
        aligned = align_all(train, pool)
    rules = learn_rules(aligned, args.gain)
    rules_blob = front_code(sorted((k.encode("latin-1"), bytes(code[t] for t in v)) for k, v in rules.items()))

    write_inc(out_path, args.lang, cfg, tokens, letter_map, rules_blob, b"")
    subprocess.run(["make", "-s", "-C", ROOT, "puhuja"], check=True)
    order = sorted(lex, key=lambda w: (ranks.get(w, 1 << 30), w))
    cand = program_g2p(args.lang, order, raw=True)
    top = args.top or len(ranks)
    keep = [w for w in order if w not in held and ranks.get(w, 1 << 30) < top]
    exc = []
    for w in keep:
        c, t = cand[w], lex[w]
        if c == t:
            continue
        e = edit_script(c, t, code)
        assert apply_edit(c, e, tokens) == t, (w, c, t)
        exc.append((key(w).encode("latin-1"), e))
    dict_blob = front_code(sorted(exc))
    known_blob = front_code(sorted((key(w).encode("latin-1"), b"") for w in keep if len(w) >= 3)) if cfg.get("known") else None
    write_inc(out_path, args.lang, cfg, tokens, letter_map, rules_blob, dict_blob, known_blob)
    subprocess.run(["make", "-s", "-C", ROOT, "puhuja"], check=True)
    final = program_g2p(args.lang, order, raw=False)
    bad = [w for w in keep if final[w] != lex[w]]
    print(f"stored words the program still gets wrong: {len(bad)} {' '.join(bad[:10])}", file=sys.stderr)

    def stress_pos(ph):
        v = [p for p in ph if is_vowel_token(p)]
        return [i for i, p in enumerate(v) if p.startswith("ˈ")]

    def tok_err(a, b):
        n, m = len(a), len(b)
        D = list(range(m + 1))
        for i in range(1, n + 1):
            prev, D[0] = D[0], i
            for j in range(1, m + 1):
                cur = min(D[j] + 1, D[j - 1] + 1, prev + (a[i - 1] != b[j - 1]))
                prev, D[j] = D[j], cur
        return D[m]

    rule_ok = sum(cand[w] == lex[w] for w in order if w not in held)
    print(f"rules: {len(rules)} ({len(rules_blob)} bytes, {len(zlib.compress(rules_blob, 9))} deflated)")
    print(f"rule-only word accuracy (training words): {rule_ok / max(1, len(order) - len(held)):.1%}")
    if held:
        hw = sorted(held)
        ok = sum(cand[w] == lex[w] for w in hw)
        base_ok = sum(tuple(map(base, cand[w])) == tuple(map(base, lex[w])) for w in hw)
        st_ok = sum(stress_pos(cand[w]) == stress_pos(lex[w]) for w in hw)
        terr = sum(tok_err(cand[w], lex[w]) for w in hw) / sum(len(lex[w]) for w in hw)
        print(f"held-out words ({len(hw)}): exact {ok / len(hw):.1%}, phonemes right ignoring stress "
              f"{base_ok / len(hw):.1%}, stress place right {st_ok / len(hw):.1%}, token error rate {terr:.2%}")
    print(f"exceptions: {len(exc)} words ({len(dict_blob)} bytes, {len(zlib.compress(dict_blob, 9))} deflated)")
    tot = okw = okr = 0.0
    for w in order:
        if w in ranks and w not in held:
            wt = 1.0 / (ranks[w] + 10)
            tot += wt
            okw += wt * (final[w] == lex[w])
            okr += wt * (cand[w] == lex[w])
    print(f"running-text accuracy of the dictionary's words (frequency weighted): rules alone {okr / tot:.1%}, "
          f"with exceptions {okw / tot:.2%}")


if __name__ == "__main__":
    main()
