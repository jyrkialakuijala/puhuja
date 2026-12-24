# puhuja

A streaming speech synthesizer that computes the vocal folds and the vocal
tract as physics, written in C++17. It reads Finnish (or IPA), English and
some twenty other languages and varieties (`-lang`) and writes mono float32
audio at 48 kHz.

- Voice source: physical vocal-fold models (two-mass, grid, block and
  string folds, plus a drawn pulse on the two-mass folds), or simpler
  glottal, triangle and square carriers.
- Vocal tract: by default a transmission-line tube (glottis to lips, with
  a coupled nasal line) driven by the folds' flow, with turbulence noise
  at the constriction and breath noise at the glottis. A formant-resonator
  cascade (`-t formant`) is the alternative tract.
- English: on-the-fly grapheme-to-phoneme conversion (a compressed table
  built from CMUdict plus letter rules), text normalisation (numbers,
  currency, dates, abbreviations) and rule-based prosody.
- Your own pronunciations: `-dict FILE`, or `[[HH AH0 L OW1]]` in the text.
- Two voices at once (`-duet`), a reference reading's rhythm, pitch and
  level (`-prosody`), and a small room around the voice (`-dry`: none).
- Streaming: text can be fed in pieces; audio comes out as it is ready.

## Build

    make

## Use

    ./puhuja -en -o hello.wav "Hello, how are you?"
    ./puhuja -en -r "Hello." | aplay -f FLOAT_LE -r 48000 -c 1
    ./puhuja "Hyvää huomenta."
    ./puhuja -en -o kennedy.wav < kennedy.txt

`./puhuja -h` lists the options (female voice, pitch, rate, voice source,
phoneme timings).

## Test

    make test       # command line, English, streaming in pieces
    make linetest   # the vocal tract against tube theory
    make asan       # memory and undefined behaviour

## License

Apache License 2.0; see `LICENSE`.

## Credits

The English pronunciation table (`english_data.inc`) is derived from the
CMU Pronouncing Dictionary, Copyright (C) 1993-2015 Carnegie Mellon
University; see `LICENSE-CMUDICT`.
