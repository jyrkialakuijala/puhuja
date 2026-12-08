// A language the text reader (langreader.h) reads: its pronunciation (the Wiktionary tables of
// tools/lang_build.py, or the language's own spelling rules), numbers, abbreviations, letter names and settings.
// Internal to the reader and the files of the rule-based languages (lang_iberian.cc ...); see langreader.h's
// "Adding a language".
#ifndef PUHUJA_LANGUAGE_H_
#define PUHUJA_LANGUAGE_H_

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "puhuja.h"

namespace puhuja {

struct LangTables;  // langreader.cc (<lang>_data.inc)

struct Language {
  const char* code;
  const LangTables* tables;  // the lexicon's tables (nullptr: a rule-based language, `rules` below)
  // Cardinal number n as words (each pronounced as a word of the language).
  void (*spell)(unsigned long long n, std::vector<std::string>& out);
  const char* decimalWord;  // the decimal separator read out ("virgola")
  char decimalSep, groupSep;  // written: 3,5 and 1.000.000 (Italian, French, German)
  const char* const (*abbrev)[2];  // abbreviation (lower case, without its period) -> words
  size_t abbrevCount;
  const char* const* letterNames;  // a-z, for acronyms without vowels
  // Elided clitics (l'anno, c'è, dov'è): the clitic is said unstressed with its host as one word, as the word it
  // was cut from with this vowel (Italian "e": c' as in "ce", dov' as in "dove") less that vowel.
  const char* elidedVowel;
  bool raddoppiamento;  // Italian: a word-initial consonant after a stressed final vowel or a trigger word is long
  const char* const* rsTriggers;  // the trigger words (besides words ending in a stressed vowel)
  const char* const* unstressed;  // function words said without stress (articles, prepositions, clitics)
  bool longStressed;    // a stressed vowel in an open non-final syllable is long (Italian)
  void (*setup)(Synth& synth);
  // French (the defaults: none of it).
  const char* elidedIpa = nullptr;  // the elided vowel as the clitic's IPA ends in it ("ə"; nullptr: elidedVowel)
  const char* const* clitics = nullptr;  // the clitics that elide (l' qu'); other words with ' are words of their own
  // Liaison: word -> the consonant said before a vowel-initial next word, as that word's onset; a leading '-' drops
  // the word's own last sound first (six: sis -> siz), '~' takes the nasality off its last vowel (bon: bɔ̃ -> bɔn).
  const char* const (*liaison)[2] = nullptr;
  size_t liaisonCount = 0;
  const char* const* noLiaison = nullptr;  // vowel-initial words that take no liaison (h aspiré: héros, huit, onze)
  const char* const (*compounds)[2] = nullptr;  // hyphenated words said as one, their IPA (est-ce -> ɛs)
  size_t compoundCount = 0;
  const char* const (*symbols)[2] = nullptr;  // symbol (UTF-8) -> words (% -> pour cent)
  size_t symbolCount = 0;
  const char* const* whWords = nullptr;  // question words: a question starting with one falls
  void (*ordinal)(unsigned long long n, const std::string& suffix, std::vector<std::string>& out) = nullptr;  // 1er 2e
  bool groupSpace = false;  // 1 000 000: digit groups apart by spaces
  bool schwaDrop = false;   // a mute e after a single consonant is dropped in connected speech (French)
  bool finalStress = false;  // phrase-final melody: a rise on each accentual phrase's last syllable (French)
  // German (the defaults: none of it). A word the tables do not know is split into known words (compounds),
  // the first part stressed: the known words' keys (front-coded, raw-deflate compressed, as the tables).
  const unsigned char* known = nullptr;
  size_t knownZ = 0, knownSize = 0;
  bool glottalOnset = false;        // a vowel-initial word starts with ʔ (German)
  bool stressMonosyllables = false;  // a stressed one-vowel word gets the stress mark (its accent in the melody)
  bool fracDigits = false;           // the decimals read digit by digit (German drei Komma eins vier)
  bool ordinalDot = false;           // "3. Mai": an ordinal (German)
  const char* percentWords = "per cento";
  const char* andWord = "e";
  const char* plusWord = "più";
  const char* const (*multiAbbrev)[2] = nullptr;  // abbreviations of several letters with periods (z. B.), keys
  size_t multiAbbrevCount = 0;                     // without spaces, lower case
  const char* const* whFall = nullptr;  // (German) a question that starts with one of these falls
  void (*spellYear)(unsigned long long n, std::vector<std::string>& out) = nullptr;  // 1100-1999 written as 4 digits
  bool risingContinuation = false;       // a comma's phrase ends rising (LANG_CONT_RISE_ST)
  bool germanSounds = false;             // the DE_* sound choices (German)
  // A rule-based language (tables nullptr): the word's pronunciation by the language's spelling rules. word: as
  // written (UTF-8, any case, letters and maybe an apostrophe); prev: the word before it in the phrase as written
  // ("" at the phrase's start). Returns the IPA sounds, one a token, the stressed vowel with its mark ("ˈa"), as
  // langPronounce gives them; a word said alone (as after a pause and before one: the sounds across words are
  // `sandhi`'s).
  std::vector<std::string> (*rules)(std::string_view word, std::string_view prev) = nullptr;
  // The sounds across the words of a phrase (optional): each word's sounds (splitIpa of what the reader made of
  // it, the stress mark "ˈ" a sound of its own before the stressed syllable), in order, before the melody. The
  // function may change, drop or add sounds (a stop softened after a vowel, a final s voiced before a voiced
  // sound, two vowels into one syllable); not the number of words.
  void (*sandhi)(std::vector<std::vector<std::string>>& words) = nullptr;
  bool sOnset = true;  // s + consonant may begin the stressed syllable (Italian sˈtrada); false: the s closes the
                       // syllable before it (Spanish esˈtas)
  // Another script's letters (kana, hanzi): besides the Latin ones (isLetterCp), these code points are letters of a
  // word; a run of them without spaces is one word for `rules` (which divides it into its syllables). nullptr: none.
  bool (*extraLetter)(uint32_t cp) = nullptr;
  bool toneDigits = false;  // a digit 1-5 right after letters is part of the word (pinyin's tone numbers: ni3hao3)
  // Tones (langreader.h, "Tones"): the phrase's last tone ends level in a statement and LANG_QUESTION_ST higher in a
  // question (the stress melody's ending; Yoruba); false: LANG_TONE_FINAL_ST, LANG_TONE_QUESTION_ST (Mandarin).
  bool toneQuestionRise = false;
};

// Helpers for the rule-based languages (langreader.cc).
// A word's letters as code points, lower case (ASCII, Latin-1, Latin Extended-A, Greek, Cyrillic, Latin Extended
// Additional).
std::u32string lowerLetters(std::string_view utf8);
std::string toUtf8(std::u32string_view s);
// IPA text as its sounds: a base letter with its combining marks (◌̃ ◌̯ ◌̞), length marks (ː ˑ) and a tie bar's
// second letter (t͡s); the stress marks ˈ ˌ each a sound of their own.
std::vector<std::string> splitIpa(std::string_view ipa);
// Whether a sound (a token, maybe with its stress mark) is a syllable's vowel (not a glide i̯).
bool ipaVowel(std::string_view sound);

// The rule-based languages (each in its own file).
Language spanishLanguage(const char* code, bool spain);        // lang_iberian.cc: es (seseo), es-es (θ)
Language portugueseLanguage(const char* code, bool portugal);  // lang_iberian.cc: pt / pt-br, pt-pt
Language russianLanguage(const char* code, bool church);       // lang_russian.cc: ru, cu (Church Slavonic)
Language japaneseLanguage(const char* code);                   // lang_ja.cc: ja
Language mandarinLanguage(const char* code);                   // lang_zh.cc: zh
// lang_arabic.cc: dialect 0 Egypt (ar, ar-eg), 1 fusha (ar-fus, ar-msa), 2 Levant (ar-lev)
Language arabicLanguage(const char* code, int dialect);
Language hindiLanguage(const char* code);        // lang_hindi.cc: hi
Language bantuLanguage(const char* code);        // lang_bantu.cc: sw (Swahili), zu (Zulu), xh (Xhosa), st (Sotho)
Language westAfricanLanguage(const char* code);  // lang_westafrican.cc: yo (Yoruba), bm (Bambara), wo (Wolof)
Language estonianLanguage(const char* code);     // lang_et.cc: et
// lang_la.cc: diction 0 the Italian way (la), 1 the German way (la-de), 2 restored (la-classical)
Language latinLanguage(const char* code, int diction);

}  // namespace puhuja

#endif  // PUHUJA_LANGUAGE_H_
