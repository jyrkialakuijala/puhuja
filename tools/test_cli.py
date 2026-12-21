"""CLI regressions for stdin, pronunciation and auxiliary output files."""
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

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
