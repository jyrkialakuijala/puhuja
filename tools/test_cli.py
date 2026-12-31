"""CLI regressions for stdin, pronunciation and auxiliary output files."""
import array
import os
from pathlib import Path
import subprocess
import tempfile
import unittest
os.environ.setdefault("ROOM_LEVEL", "0")  # measure the voice alone, without the default room

BIN = Path(__file__).resolve().parents[1] / "puhuja"


def output(*args, text=""):
    return subprocess.check_output([BIN, *args], input=text.encode())


class CliTests(unittest.TestCase):
    def test_word_alignment(self):
        with tempfile.TemporaryDirectory() as tmp:
            profile = Path(tmp) / "profile.json"
            profile.write_text('{"version":1,"words":[{"text":"hello","t":[0,1]}]}')
            opts = ["-en", "-r", "-prosody", profile]
            expected = output(*opts, "hello")
            self.assertNotEqual(expected, output("-en", "-r", "hello"))
            self.assertEqual(expected, output(*opts, text="hello"))
            self.assertEqual(expected, output(*opts, "-chunk", "1", text="hello"))

    def test_vowel_onsets_after_pauses(self):
        # The last "Off" could lose its whole vowel while the folds stalled.
        with tempfile.TemporaryDirectory() as tmp:
            labels = Path(tmp) / "labels"
            for voice in ([], ["-female"]):
                raw = subprocess.check_output(
                    [BIN, "-en", "-r", *voice, "-l", labels, "Off. Life. Off. Life. Off."],
                    env=dict(os.environ, PUHUJA_SEED="0", PUHUJA_PARAMS=os.devnull))
                samples = array.array("f", raw)
                vowels = [(float(a), float(b)) for a, b, symbol in
                          map(str.split, labels.read_text(encoding="utf-8").splitlines())
                          if symbol == "ɔː"]
                self.assertEqual(len(vowels), 3)
                for start, end in vowels:
                    with self.subTest(voice=voice, start=start):
                        quarter = (end - start) / 4
                        mid = samples[round((start + quarter) * 48000):round((end - quarter) * 48000)]
                        self.assertTrue(mid)
                        self.assertGreater(sum(x*x for x in mid) / len(mid), 1e-6)  # -60 dBFS

    def test_closed_glottis(self):
        with tempfile.TemporaryDirectory() as tmp:
            trace = Path(tmp) / "flow.tsv"
            env = dict(os.environ, PUHUJA_STRING_TRACE=str(trace), STRING_CLOSEMS="0")
            subprocess.run([BIN, "-r", "aaaaaaaa"], env=env, stdout=subprocess.DEVNULL, check=True)
            rows = [line.split() for line in trace.read_text().splitlines()]
            self.assertTrue(any(int(count) > 0 and float(flow) != 0 for _, count, flow in rows))
            closed = [float(flow) for _, count, flow in rows if int(count) == 0]
            self.assertTrue(closed)
            self.assertEqual(max(map(abs, closed)), 0.0)

    def test_long_lines(self):
        for flag in ("-g2p", "-g2p-raw"):
            self.assertEqual(len(output(flag, text="a" * 255 + "\n").splitlines()), 1)
        opts = ["-lang", "it", "-ipa"]
        self.assertEqual(output(*opts, text="è bello\n"),
                         output(*opts, text=" " * 4094 + "è bello\r\n"))

    def test_invalid_enum_option_values(self):
        # A mistyped -w/-t/-m value must fail loudly, not fall through to a
        # default (which for -w bogus used to mean the silent triangle).
        for args in (["-w", "bogus"], ["-t", "bogus"], ["-m", "bogus"]):
            with self.subTest(args=args):
                result = subprocess.run([BIN, "-en", "-r", *args, "hello"],
                                        capture_output=True)
                self.assertEqual(result.returncode, 2)
                self.assertIn(b"bogus", result.stderr)

    def test_practice_mode_slows_articulation(self):
        # A deliberate practice mode is not the natural slow-speech rate: at
        # 2x or 3x, sounds and pauses alike stretch so the articulation can
        # be followed. It accepts exactly those two factors and cannot be
        # combined with -rate, whose slower-speech timing means another thing.
        import math
        text = "She showed Tom three short shirts at the shore."
        with tempfile.TemporaryDirectory() as tmp:
            labels = Path(tmp) / "labels"

            def labelled_seconds(*args):
                raw = subprocess.check_output(
                    [BIN, *args, "-r", "-l", labels, text],
                    env=dict(os.environ, PUHUJA_PARAMS=os.devnull))
                samples = array.array("f", raw)
                self.assertTrue(samples)
                self.assertTrue(all(map(math.isfinite, samples)))
                self.assertLess(max(map(abs, samples)), 1.0)
                rows = [line.split("\t") for line in labels.read_text(encoding="utf-8").splitlines()]
                parts = [(symbol, float(end) - float(start)) for start, end, symbol in rows]
                return samples, float(rows[-1][1]) - float(rows[0][0]), parts

            base_samples, base_seconds, base_parts = labelled_seconds("-en")
            for factor in (2, 3):
                with self.subTest(factor=factor):
                    samples, seconds, parts = labelled_seconds("-en", "-practice", str(factor))
                    self.assertAlmostEqual(seconds / base_seconds, factor, delta=0.12 * factor)
                    self.assertEqual([symbol for symbol, _ in parts], [symbol for symbol, _ in base_parts])
                    for (_, duration), (_, base_duration) in zip(parts, base_parts):
                        if base_duration > 0:
                            self.assertAlmostEqual(duration / base_duration, factor, delta=0.18 * factor)
                    finnish = output("-r", "-practice", str(factor), "Hyvää huomenta.")
                    self.assertAlmostEqual(len(finnish) / len(output("-r", "Hyvää huomenta.")), factor, delta=0.2 * factor)

        for args in (["-practice", "1"], ["-practice", "4"], ["-practice", "2.5"],
                     ["-practice", "bogus"], ["-practice", "2", "-rate", "0.8"]):
            with self.subTest(args=args):
                result = subprocess.run([BIN, "-en", "-r", *args, "hello"], capture_output=True)
                self.assertEqual(result.returncode, 2)
                self.assertIn(b"-practice", result.stderr)

    def test_voice_sources_audible_with_default_tract(self):
        # Every documented -w source must make sound with the default
        # (line) tract: glottal/triangle/square/shaped used to render at
        # about -48 dB (their larynx never drove the line) with rc 0.
        import math
        for source in ("string", "physical", "grid", "block", "shaped",
                       "glottal", "triangle", "square"):
            with self.subTest(source=source):
                raw = output("-en", "-r", "-w", source,
                             "Hello, this is a test of the voice source.")
                samples = array.array("f", raw)
                self.assertTrue(samples)
                self.assertTrue(all(map(math.isfinite, samples)))
                rms = math.sqrt(sum(x * x for x in samples) / len(samples))
                self.assertGreater(rms, 0.002)
                self.assertLess(max(map(abs, samples)), 1.0)

    def test_voice_source_levels_comparable(self):
        # Switching the voice source must not act as a large gain switch:
        # grid/block used to run 20+ dB over string on the same text.
        import math
        levels = {}
        for source in ("string", "physical", "grid", "block", "shaped",
                       "glottal", "triangle", "square"):
            raw = output("-en", "-r", "-w", source,
                         "Hello, this is a test of the voice source.")
            samples = array.array("f", raw)
            levels[source] = math.sqrt(sum(x * x for x in samples) / len(samples))
        ratio = max(levels.values()) / min(levels.values())
        self.assertLess(ratio, 4.0, levels)

    def test_g2p_ignores_sentence_punctuation(self):
        # -g2p used to feed "Hello." to the word rules whole, dropping the
        # last phoneme (HH EH1 L AH0); a final period is not part of a word.
        plain = output("-g2p", text="Hello\nThe\nThis\nflower\n")
        dotted = output("-g2p", text="Hello.\nThe.\nThis.\nflower.\n")
        self.assertEqual(plain, dotted)
        self.assertEqual(plain.splitlines()[0], b"HH AH0 L OW1")

    def test_unknown_params_knob_warns(self):
        # A misspelled knob in a params file is a no-op intervention: it
        # must be reported, while a knob the render actually read is not.
        with tempfile.TemporaryDirectory() as tmp:
            params = Path(tmp) / "p.params"
            params.write_text("LINE_ROOM_TONE 0.038\nTOTALLY_MISSPELLED_KNOB 999\n")
            result = subprocess.run(
                [BIN, "-en", "-r", "Hello."],
                capture_output=True,
                env=dict(os.environ, PUHUJA_PARAMS=str(params)))
            self.assertEqual(result.returncode, 0)
            self.assertIn(b"TOTALLY_MISSPELLED_KNOB", result.stderr)
            self.assertNotIn(b"LINE_ROOM_TONE", result.stderr)

    def run_cli(self, *args, text="", **env):
        return subprocess.run([BIN, *args], input=text.encode(), capture_output=True,
                              env=dict(os.environ, **{"PUHUJA_PARAMS": os.devnull, **env}))

    def test_unusable_params_are_reported(self):
        # An unreadable file or a line that is no "NAME value" used to render the defaults without a word.
        result = self.run_cli("-en", "-r", "Hello.", PUHUJA_PARAMS="/nonexistent/p.params")
        self.assertEqual(result.returncode, 2)
        self.assertIn(b"/nonexistent/p.params", result.stderr)
        self.assertEqual(result.stdout, b"")
        plain = self.run_cli("-en", "-r", "Hello.")
        self.assertEqual((plain.returncode, plain.stderr), (0, b""))
        with tempfile.TemporaryDirectory() as tmp:
            params = Path(tmp) / "p.params"
            for line in ("kMasterGain = 1", "kMasterGain 0.5x", "kMasterGain", "kMasterGain nan", "kMasterGain inf", "kMasterGain 1e999"):
                with self.subTest(line=line):
                    params.write_text(f"# a comment\n\n{line}\n")
                    result = self.run_cli("-en", "-r", "Hello.", PUHUJA_PARAMS=str(params))
                    self.assertIn(line.encode(), result.stderr)
                    self.assertEqual(result.stdout, plain.stdout)
        result = self.run_cli("-en", "-r", "Hello.", kMasterGain="loud")
        self.assertIn(b"kMasterGain=loud", result.stderr)
        self.assertEqual(result.stderr.count(b"kMasterGain"), 1)
        self.assertEqual(result.stdout, plain.stdout)

        self.assertEqual(self.run_cli("-en", "-r", "Hello.", kMasterGain="nan").stdout, plain.stdout)

    def test_live_params_file_is_named(self):
        # puhuja.params in the working directory changes the voice: never without a word.
        env = {k: v for k, v in os.environ.items() if k not in ("PUHUJA_PARAMS", "GRID_PARAMS")}
        with tempfile.TemporaryDirectory() as tmp:
            (Path(tmp) / "puhuja.params").write_text("kMasterGain 1\n")
            result = subprocess.run([BIN, "-en", "-r", "Hello."], capture_output=True, env=env, cwd=tmp)
            self.assertEqual(result.returncode, 0)
            self.assertIn(b"knobs from puhuja.params", result.stderr)

    def test_long_pinyin_run(self):
        # One level of recursion per syllable overflowed the stack at 50000 letters.
        result = self.run_cli("-lang", "zh", "-ipa", text="a" * 200000 + "\n")
        self.assertEqual(result.returncode, 0)
        self.assertGreaterEqual(result.stdout.count("a".encode()), 200000)
        # The longest first syllable after which the rest still divides.
        one, two = (self.run_cli("-lang", "zh", "-ipa", text=t).stdout for t in ("fangan\n", "fang an\n"))
        self.assertEqual(one.replace(b" ", b"").replace(b".", b""), two.replace(b" ", b"").replace(b".", b""))

    def test_hostile_prosody_profile(self):
        with tempfile.TemporaryDirectory() as tmp:
            profile = Path(tmp) / "profile.json"
            label = '{"version":1,"labels":[{"sym":"h","ms":%s,"f0":[%s,0]}]}'
            for text, told in (("[" * 1000000, b"nested too deeply"), ('{"a":' * 1000000, b"nested too deeply"),
                               (label % ("1e5", "0"), b"labels[0].ms"), (label % ("-1", "0"), b"labels[0].ms"),
                               (label % ("80", "1e30"), b"labels[0].f0"),
                               ('{"version":1,"words":[{"text":"hello","t":[0,1],"level":1e30}]}', b"words[0].level"),
                               ('{"version":1,"tracks":{"hop":0.005,"f0_st":[null,1e30]}}', b"tracks.f0_st[1]"),
                               ('{"version":1,"tracks":{"hop":0.005,"energy_db":[1e30]}}', b"tracks.energy_db[0]")):
                with self.subTest(told=told, text=text[:60]):
                    profile.write_text(text)
                    result = self.run_cli("-en", "-r", "-prosody", str(profile), "Hello.")
                    self.assertEqual(result.returncode, 2)
                    self.assertIn(told, result.stderr)
                    self.assertEqual(result.stdout, b"")

    def test_invalid_numbers(self):
        for args, env in ((["-chunk", "x"], {}), (["-chunk", "-3"], {}), (["-chunk-seed", "1x"], {}), ([], {"PUHUJA_SEED": "one"}),
                          ([], {"PUHUJA_NOSE": "big"}), ([], {"PUHUJA_STOP_AFTER": "soon"})):
            with self.subTest(args=args, env=env):
                self.assertEqual(self.run_cli("-en", "-r", *args, text="Hello.", **env).returncode, 2)

    def test_side_file_failure_keeps_the_audio(self):
        with tempfile.TemporaryDirectory() as tmp:
            wav = Path(tmp) / "a.wav"
            for flag in ("-a", "-l", "-words"):
                with self.subTest(flag=flag):
                    result = self.run_cli("-en", "-o", wav, flag, "/nonexistent/side", "Hello.")
                    self.assertEqual(result.returncode, 1)
                    self.assertIn(b"/nonexistent/side", result.stderr)
                    data = wav.read_bytes()
                    self.assertEqual(int.from_bytes(data[54:58], "little"), len(data) - 58)

    def test_duet_is_the_two_voices_summed(self):
        first, second = "Good morning.", "How are you?"
        for voice, other in (([], ["-female"]), (["-female"], [])):
            with self.subTest(voice=voice):
                a, b, both = (array.array("f", self.run_cli("-en", "-r", *args).stdout) for args in
                              ([*voice, first], [*other, second], [*voice, "-duet", second, first]))
                self.assertEqual(len(both), max(len(a), len(b)))
                a.extend([0.0] * (len(both) - len(a)))
                b.extend([0.0] * (len(both) - len(b)))
                self.assertLess(max(abs(x + y - z) for x, y, z in zip(a, b, both)), 1e-6)

    @unittest.skipUnless(Path("/dev/full").is_char_device(), "requires /dev/full")
    def test_pronunciation_write_failure(self):
        for args in (["-g2p"], ["-lang", "it", "-ipa"]):
            with self.subTest(args=args), open("/dev/full", "wb") as full:
                result = subprocess.run([BIN, *args], input=b"hello\n", stdout=full, stderr=subprocess.PIPE)
                self.assertEqual(result.returncode, 1)

    def test_finnish_numbers(self):
        # Digits are read as the words are, also when the text comes in pieces.
        for digits, words in (("Vuonna 2024 satoi.", "Vuonna kaksituhatta kaksikymmentäneljä satoi."), ("Hinta oli 10 000.", "Hinta oli kymmenentuhatta."),
                              ("Se on 3,14 nyt.", "Se on kolme pilkku yksi neljä nyt."), ("Tuli 1, 2 ja 115", "Tuli yksi, kaksi ja sataviisitoista"),
                              ("0 007 1 000 000", "nolla nolla nolla seitsemän miljoona")):
            with self.subTest(digits=digits):
                want = self.run_cli("-r", text=words).stdout
                self.assertEqual(self.run_cli("-r", text=digits).stdout, want)
                self.assertEqual(self.run_cli("-r", "-chunk", "1", text=digits).stdout, want)

    def test_final_voicing_vowel_duration(self):
        # The vowel before a final voiced stop is longer than before the
        # voiceless one (human ratio about 1.3-1.5); puhuja gave 1.10 and
        # inverted dog/dock. Read the durations from the -l labels.
        with tempfile.TemporaryDirectory() as tmp:
            labels = Path(tmp) / "labels"

            def vowel_ms(word, vowel):
                subprocess.run([BIN, "-en", "-r", "-l", labels, word + "."],
                               stdout=subprocess.DEVNULL, check=True,
                               env=dict(os.environ, PUHUJA_PARAMS=os.devnull))
                for line in labels.read_text(encoding="utf-8").splitlines():
                    a, b, symbol = line.split("\t")
                    if symbol == vowel:
                        return (float(b) - float(a)) * 1000
                raise AssertionError(f"no {vowel} in {word}")

            for voiced, voiceless, vowel in (("cab", "cap", "æ"),
                                             ("bad", "bat", "æ"),
                                             ("bag", "back", "æ")):
                with self.subTest(pair=(voiced, voiceless)):
                    ratio = vowel_ms(voiced, vowel) / vowel_ms(voiceless, vowel)
                    self.assertGreater(ratio, 1.25)

    def test_dental_fricatives_audible(self):
        # The word test lost the initial dental fricatives (Think -> ink,
        # This -> is): theta's hiss band sat 35-50 dB under the vowel and
        # the initial dh was 48 ms. Guard both numbers without it:
        # theta's high-passed level and dh's duration in "Think. This."
        import math
        with tempfile.TemporaryDirectory() as tmp:
            labels = Path(tmp) / "labels"
            raw = subprocess.run(
                [BIN, "-en", "-r", "-l", labels, "Think. This. They."],
                stdout=subprocess.PIPE, check=True,
                env=dict(os.environ, PUHUJA_PARAMS=os.devnull)).stdout
            rows = [line.split("\t") for line in labels.read_text(encoding="utf-8").splitlines()]
        samples = array.array("f", raw)

        def rms(a, b, highpass=False):
            seg = samples[int(float(a) * 48000):int(float(b) * 48000)]
            if highpass:
                seg = array.array("f", (seg[i] - seg[i - 1] for i in range(1, len(seg))))
            return math.sqrt(sum(x * x for x in seg) / len(seg)) if seg else 0.0

        vowels = "æɛɪɔʊʌɑːeiouɜə"
        vowel_rms = next(rms(a, b) for a, b, s in rows if any(c in s for c in vowels))
        theta = next((a, b) for a, b, s in rows if s == "θ")
        self.assertGreater(20 * math.log10(rms(*theta, highpass=True) / vowel_rms), -42.0)
        dh_durations = [(float(b) - float(a)) * 1000 for a, b, s in rows if s == "ð"]
        self.assertTrue(dh_durations)
        self.assertGreater(min(dh_durations), 52.0)

    def test_sibilant_place_separation(self):
        # The ʃ used to sit at 6.6-7.0 kHz centroid, in s territory (the
        # word test heard She as see). Guard the separation without
        # Whisper: DFT band centroid of ʃ in "She." under 6.2 kHz and of
        # s in "See." over 7.5 kHz.
        import cmath
        import math

        def centroid(word, target):
            with tempfile.TemporaryDirectory() as tmp:
                labels = Path(tmp) / "labels"
                raw = subprocess.run(
                    [BIN, "-en", "-r", "-l", labels, word + "."],
                    stdout=subprocess.PIPE, check=True,
                    env=dict(os.environ, PUHUJA_PARAMS=os.devnull)).stdout
                rows = [line.split("\t") for line in labels.read_text(encoding="utf-8").splitlines()]
            samples = array.array("f", raw)
            a, b = next((float(x), float(y)) for x, y, s in rows if s == target)
            seg = samples[int(a * 48000):int(b * 48000)]
            n = len(seg)
            win = [0.5 - 0.5 * math.cos(2 * math.pi * i / (n - 1)) for i in range(n)]
            freqs = list(range(1000, 12001, 500))
            energies = []
            for f in freqs:
                acc = 0j
                step = cmath.exp(-2j * math.pi * f / 48000)
                w = 1 + 0j
                for x, h in zip(seg, win):
                    acc += x * h * w
                    w *= step
                energies.append(abs(acc))
            return sum(f * e for f, e in zip(freqs, energies)) / sum(energies)

        self.assertLess(centroid("She", "ʃ"), 6200)
        self.assertGreater(centroid("See", "s"), 7500)

    def test_pitch_follows_phrase_not_word_class(self):
        # The hand rules (EN_MELODY 0) put content words 2.1-2.4 st over
        # function words (the reference readers: 0.3-1.1), a word-class
        # seesaw. The default, the learned melody, must not have it. The older
        # remedy (EN_FUNC_LIFT_ST + MEL_RANGE compression) is off by default;
        # with the hand rules it must close the male gap without inverting
        # the already-balanced female voice.
        import math
        import re
        import statistics
        func_words = set(
            "a an the and or but nor if of to in on at by for with from as into onto than that this these those "
            "is are was were be been am do does did have has had i you he she it we they me him her us them my "
            "your his its our their can could will would shall should may might must so there then just who "
            "whom whose which where when what while because about through over being having".split())
        text = ("The world is very different now, and the people of the world are asking "
                "what it means for them and for their children.")
        words = re.findall(r"[A-Za-z']+", text)
        with tempfile.TemporaryDirectory() as tmp:
            wpath, apath = str(Path(tmp) / "w"), str(Path(tmp) / "a")
            remedy = {"EN_SYLLABLE_MELODY": "0", "EN_MELODY": "0", "EN_FUNC_LIFT_ST": "0.7", "MEL_RANGE_M": "0.88", "MEL_RANGE_F": "0.82"}
            for voice, knobs in (([], remedy), (["-female"], remedy), ([], {}), (["-female"], {})):
                with self.subTest(voice=voice, knobs=knobs):
                    subprocess.run([BIN, "-en", "-r", *voice, "-words", wpath, "-a", apath, text],
                                   stdout=subprocess.DEVNULL, check=True,
                                   env=dict(os.environ, PUHUJA_PARAMS=os.devnull, **knobs))
                    spans = []
                    for line in Path(wpath).read_text().splitlines():
                        a, b, num = line.split("\t")
                        spans.append((float(a), float(b), int(num)))
                    f0 = []
                    for line in Path(apath).read_text().splitlines():
                        if line.startswith("#"):
                            continue
                        parts = line.split("\t")
                        f0.append((float(parts[0]), float(parts[1])))

                    def median_f0(a, b):
                        vals = [f for t, f in f0 if a <= t < b and f > 40]
                        return statistics.median(vals) if len(vals) >= 3 else None

                    content, func = [], []
                    for a, b, num in spans:
                        if num - 1 >= len(words):
                            continue
                        f = median_f0(a, b)
                        if f is not None:
                            (func if words[num - 1].lower() in func_words else content).append(f)
                    base = statistics.median(content + func)
                    gap = (statistics.median([12 * math.log2(f / base) for f in content])
                           - statistics.median([12 * math.log2(f / base) for f in func]))
                    if not knobs and voice:
                        self.assertLess(abs(gap), 1.1)
                    elif not knobs:
                        # The male reference readings of this sentence: 1.3, 2.0 and 2.6 st (the female: -2.3 to 0.6).
                        self.assertGreater(gap, -0.5)
                        self.assertLess(gap, 2.0)
                    elif voice:
                        self.assertLess(abs(gap), 0.9)
                    else:
                        self.assertGreater(gap, 0.3)
                        self.assertLess(gap, 2.0)

    @unittest.skipUnless(Path("/dev/full").is_char_device(), "requires /dev/full")
    def test_output_failure(self):
        for flag in ("-a", "-l", "-words"):
            with self.subTest(flag=flag):
                result = subprocess.run([BIN, "-o", os.devnull, flag, "/dev/full", "-en", "hello"],
                                        capture_output=True)
                self.assertEqual(result.returncode, 1)
                self.assertIn(b"/dev/full", result.stderr)


if __name__ == "__main__":
    unittest.main()
