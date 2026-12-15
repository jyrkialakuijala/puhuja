// Russian and Church Slavonic for the text reader (langreader.h): pronunciation by the spelling rules (no lexicon),
// ported from pajupilli's singer (src/lyrics_russian.cc, 2026-12-08) without its singing parts (syllables on notes,
// the music's stress, the language guess), the unstressed vowels as spoken rather than as sung.
//   Letters: Cyrillic, or a transliteration (zh kh ts ch sh shch ya yu yo ye, y for ы and й, ' for ь; the
//     scholar's č š ž c j ʹ), turned to Cyrillic first. An acute (U+0301) after a vowel marks the stress.
//   Russian (ru): a consonant soft (ʲ) before е ё и ю я ь, ж ш ц always hard (и after them ɨ), ч щ always soft;
//     с з т д н soft before a soft т д н, н before ч щ; the hard л dark (ɫ); ы ɨ; щ ɕ (long); ч ʧ; ц ʦ; a soft
//     consonant before a o u lets go through a short j (j̆); the final b d g v z ʒ unvoiced, a run of obstruents
//     voiced or unvoiced by its last (not before в), across words too (ruSandhi); г as v in -ого -его, as x in
//     бог and before к; что, конечно with ʃ; сч зч as щ; the silent letters of солнце, сердце, поздно, -стн-,
//     здравствуй; -тся -ться ʦ. The unstressed vowels (RU_REDUCE 2, the spoken norm): о and а ɐ just before the
//     stress and at the word's start, ə elsewhere; after a soft consonant а е я ɪ (а я ə at the word's end after
//     the stress); е э after ж ш ц ɨ; и ɪ. RU_REDUCE 1: pajupilli's sung reduction, 0: none.
//     Stress: an accent mark, ё, a list of words (the singer's repertoire and common words, kStress), the
//     е-for-ё spellings of common words (kYo), else the endings' rules; one-vowel function words unstressed.
//   Church Slavonic (cu), as read in Russian churches: no vowel reduced, е never ё, г a stop (x in Бог), the final
//     consonants unvoiced; the old letters ѣ і ѡ ѧ ѵ ѳ ѕ read as е и о я и ф з.
// The sounds: strict IPA; ʲ ɕ ɫ and the short j̆ are puhuja.cc's rows for these languages.
#include <algorithm>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "language.h"
#include "params.h"

namespace puhuja {
namespace {

using U = std::u32string;

bool in(char32_t c, const char32_t* set) {
  for (; *set; ++set)
    if (*set == c) return true;
  return false;
}
bool cyr(char32_t c) {
  return (c >= 0x430 && c <= 0x44f) || c == 0x451 || c == 0x456 || c == 0x463 || c == 0x461 || c == 0x467 ||
         c == 0x475 || c == 0x473 || c == 0x455 || c == 0x450 || c == 0x45d;
}
bool latinLetter(char32_t c) {
  return (c >= 'a' && c <= 'z') || c == 0x10d || c == 0x161 || c == 0x17e || c == 0xeb || c == 0xe8 || c == 0x117;
}
bool softMarkOfLatin(char32_t c) { return c == '\'' || c == 0x2019 || c == 0x2b9 || c == 0x2bc; }
bool accent(char32_t c) { return c == 0x301 || c == 0x300 || c == 0x341; }
bool vowelLetter(char32_t c) { return in(c, U"аеёиоуыэюя"); }
bool voicedObstruent(char32_t c) { return in(c, U"бвгджз"); }
bool voicelessObstruent(char32_t c) { return in(c, U"пфктшсхцчщ"); }
char32_t unvoiced(char32_t c) {
  switch (c) {
    case U'б': return U'п'; case U'в': return U'ф'; case U'г': return U'к'; case U'д': return U'т';
    case U'ж': return U'ш'; case U'з': return U'с'; default: return c;
  }
}
char32_t voiced(char32_t c) {
  switch (c) {
    case U'п': return U'б'; case U'ф': return U'в'; case U'к': return U'г'; case U'т': return U'д';
    case U'ш': return U'ж'; case U'с': return U'з'; default: return c;
  }
}
bool endsWith(const U& w, const char32_t* t) {
  const U e = t;
  return w.size() >= e.size() && w.compare(w.size() - e.size(), e.size(), e) == 0;
}
bool startsWith(const U& w, const char32_t* t) {
  const U e = t;
  return w.compare(0, e.size(), e) == 0;
}

// --- A transliteration into Cyrillic letters: zh kh ts ch sh shch ya yu yo ye, y for ы and й, ' for ь; č š ž c j ʹ.
U toCyrillic(const U& w) {
  auto isV = [](char32_t c) { return in(c, U"aeiouyëèė"); };
  U out;
  for (size_t i = 0; i < w.size();) {
    auto at = [&](size_t k) { return i + k < w.size() ? w[i + k] : char32_t(0); };
    auto has = [&](const char32_t* t) {
      const U e = t;
      return w.compare(i, e.size(), e) == 0;
    };
    const char32_t prev = out.empty() ? 0 : out.back();
    const bool afterVowel = prev && vowelLetter(prev), start = out.empty();
    U put;
    size_t used = 1;
    if (has(U"shch") || has(U"štš")) put = U"щ", used = has(U"shch") ? 4 : 3;
    else if (has(U"sch")) put = U"сч", used = 3;
    else if (has(U"šč")) put = U"щ", used = 2;
    else if (has(U"zh")) put = U"ж", used = 2;
    else if (has(U"kh")) put = U"х", used = 2;
    else if (has(U"ch")) put = U"ч", used = 2;
    else if (has(U"sh")) put = U"ш", used = 2;
    else if (has(U"ts") || has(U"tz")) put = U"ц", used = 2;
    else if (has(U"ya") || has(U"ja")) put = U"я", used = 2;
    else if (has(U"yu") || has(U"ju")) put = U"ю", used = 2;
    else if (has(U"yo") || has(U"jo")) put = U"ё", used = 2;
    else if (has(U"ye") || has(U"je")) put = U"е", used = 2;
    else if (has(U"ia") && !start && !afterVowel && i + 2 == w.size()) put = U"ия", used = 2;
    else if (has(U"iy") || has(U"ij")) put = U"ий", used = 2;
    else if (has(U"yy") || has(U"yj")) put = U"ый", used = 2;
    else {
      switch (w[i]) {
        case 'a': put = U"а"; break;
        case 'b': put = U"б"; break;
        case 'v': case 'w': put = U"в"; break;
        case 'g': put = U"г"; break;
        case 'd': put = U"д"; break;
        case 'e': put = start ? U"э" : U"е"; break;
        case 0xeb: put = U"ё"; break;
        case 0xe8: case 0x117: put = U"э"; break;
        case 0x17e: put = U"ж"; break;
        case 'z': put = U"з"; break;
        case 'i': put = afterVowel && !isV(at(1)) ? U"й" : U"и"; break;
        case 'j': put = U"й"; break;
        case 'y': put = afterVowel || start || isV(at(1)) ? U"й" : U"ы"; break;
        case 'k': case 'q': put = U"к"; break;
        case 'l': put = U"л"; break;
        case 'm': put = U"м"; break;
        case 'n': put = U"н"; break;
        case 'o': put = U"о"; break;
        case 'p': put = U"п"; break;
        case 'r': put = U"р"; break;
        case 's': put = U"с"; break;
        case 't': put = U"т"; break;
        case 'u': put = U"у"; break;
        case 'f': put = U"ф"; break;
        case 'h': case 'x': put = U"х"; break;
        case 'c': put = U"ц"; break;
        case 0x10d: put = U"ч"; break;
        case 0x161: put = U"ш"; break;
        case '"': case 0x2ba: put = U"ъ"; break;
        default:
          if (softMarkOfLatin(w[i])) put = U"ь";
          else if (accent(w[i])) put.assign(1, w[i]);
          break;
      }
    }
    out += put;
    i += used;
  }
  return out;
}

// --- The stress of words: the mark after the stressed vowel. The singer's list (Church Slavonic's and Russian's
// liturgy, the romances and songs; pajupilli), then common words of speech, the number words among them.
const char* const kStress =
    // (the liturgy and the vigil)
    "коне'чно ску'чно наро'чно "
    "богоро'дице богоро'дицу де'во ра'дуйся благода'тная мари'е госпо'дь тобо'ю благослове'нна благослове'н жена'х "
    "пло'д чре'ва твоего' я'ко спа'са родила' еси' ду'ш на'ших го'споди поми'луй сла'ва отцу' сы'ну свято'му ду'ху "
    "ны'не при'сно ве'ки веко'в ами'нь аллилу'ия аллилу'иа тебе' пое'м благослови'м благодари'м мо'лим мо'лимся "
    "бо'же бо'г бо'га бо'гу на'ш о'тче и'же небесе'х святи'тся и'мя твое' прии'дет ца'рствие бу'дет во'ля твоя' "
    "небеси' земли' хле'б насу'щный да'ждь на'м дне'сь оста'ви до'лги на'ша оставля'ем должнико'м на'шим введи' "
    "на'с искуше'ние изба'ви лука'ваго херуви'мы херуви'м та'йно образу'юще животворя'щей тро'ице трисвяту'ю "
    "пе'снь припева'юще вся'кое жите'йское отложи'м попече'ние царя' все'х поды'мем а'нгельскими неви'димо "
    "дориноси'ма чи'нми све'те ти'хий святы'я сла'вы безсме'ртнаго бессме'ртнаго отца' небе'снаго свята'го "
    "блаже'ннаго иису'се христе' прише'дше за'пад со'лнца ви'девше све'т вече'рний сы'на ду'ха досто'ин времена' "
    "пе'т бы'ти гла'сы преподо'бными сы'не бо'жий живо'т дая'й те'мже ми'р тя' сла'вит отпуща'еши раба' влады'ко "
    "глаго'лу твоему' ми'ром ви'деста о'чи мои' спасе'ние е'же угото'вал лице'м люде'й открове'ние язы'ков сла'ву "
    "твои'х изра'иля хвали'те госпо'дне рабы' го'спода сио'на живы'й иерусали'ме испове'дайтеся бла'г ве'к "
    "ми'лость ми'лости ми'лостив его' небе'сному небе'сный досто'йно е'сть вои'стину блажи'ти присноблаже'нную "
    "пренепоро'чную ма'терь честне'йшую сла'внейшую сравне'ния серафи'м истле'ния сло'ва ро'ждшую су'щую велича'ем "
    "христо'с воскре'се ме'ртвых сме'ртию сме'рть попра'в су'щим гробе'х дарова'в свя'тый кре'пкий безсме'ртный "
    "бессме'ртный душе' моя' блаже'н му'ж воскресе'ние христо'во покло'нимся взбра'нной воево'де победи'тельная "
    "ве'рую еди'наго вседержи'теля творца' не'бу спаси' сохрани' ми'ра же'ртву хвале'ния царю' уте'шителю ду'ше "
    "и'стины благослови' свя'т свята'я святы'й святу'ю ве'чная па'мять упоко'й со святы'ми поко'й христо'са "
    // (the romances and the songs)
    "не'т то'лько то'т кто' зна'л свида'нья жа'жду ка'к страда'л стра'жду гляжу' вда'ль си'л ту'скнет о'ко а'х "
    "меня' люби'л вся' гру'дь гори'т зво'н мно'го ду'м наво'дит о'н ю'ных дня'х краю' родно'м где' о'тчий до'м "
    "навсегда' простя'сь та'м слу'шал после'дний ра'з кали'нка сосно'ю спа'ть положи'те вы' саду' я'года мали'нка "
    "люблю' любо'вь любви' се'рдце се'рдца душа' ду'шу но'чь но'чи де'нь со'лнце не'бо мо'ре ми'лый ми'лая мо'й "
    "тво'й тебя' мне' она' они' оно' и'х бы'л была' бы'ло все' э'то когда' тогда' всегда' никогда' о'чень "
    "хорошо' молоко' но'вого жи'знь жи'зни сча'стье ра'дость пе'сня пе'сни пе'сню ве'тер ве'чер у'тро весна' "
    "зима' ле'то о'сень цветы' ро'за солове'й луна' звезда' глаза' ру'ки по'ле ле'с река' во'лга доро'га "
    "ро'дина росси'я ма'ть оте'ц дру'г бра'т сестра' де'вушка краса'вица молодо'й молода'я си'ний бе'лый "
    "кра'сный по'мню чу'дное мгнове'нье пе'редо мно'й яви'лась виде'нье ге'ний чи'стой красоты' по'й гру'зии "
    "печа'льной сире'нь зде'сь одино'ко опя'ть сно'ва одна' оди'н хочу' могу' зна'ю ве'рю жду' приди' прости' "
    "проща'й за'втра сего'дня вчера' тепе'рь уже' то'же та'кже и'ли е'сли что'бы пото'м по'сле пе'ред ме'жду "
    "че'рез о'коло во'зле кро'ме вме'сте ско'ро до'лго ти'хо гро'мко далеко' бли'зко высоко' глубоко' сно'м "
    "слова' сло'во го'лос го'лосом ти'хо мечты' мечта' тоска' печа'ль го'ре судьба' во'ля сво'й свое' свое'й "
    "твое'й мое'й мои'х твои' тобо'й собо'й одно'й опя'ть оди'н лю'ди све'т светла' тишина' мину'ту ве'сь "
    "красо'ю весно'ю поро'ю ты' мы' я' до'ма домо'й степь круго'м пу'ть далёк ямщи'к замерза'л "
    "ещо' здра'вствуй здра'вствуйте же'нщина часы' жена' мо'жет бы'ть соловьи' люби'ла люби'ть забы'ть забы'л мечта'л "
    "спроси'ть сказа'ть сказа'л уста'ла уста'л слеза' о'блако ту'чи во'лны берега' бе'рег о'зеро ве'чно на'до "
    "мо'жно нельзя' пока' зате'м почему' заче'м отку'да куда' туда' сюда' наза'д вперёд домо'й одна'жды "
    // (the number words and the reader's own words)
    "но'ль ну'ль два' две' три' четы'ре пя'ть ше'сть се'мь во'семь де'вять де'сять оди'ннадцать двена'дцать "
    "трина'дцать четы'рнадцать пятна'дцать шестна'дцать семна'дцать восемна'дцать девятна'дцать два'дцать "
    "три'дцать со'рок пятьдеся'т шестьдеся'т се'мьдесят во'семьдесят девяно'сто сто' две'сти три'ста четы'реста "
    "пятьсо'т шестьсо'т семьсо'т восемьсо'т девятьсо'т ты'сяча ты'сячи ты'сяч миллио'н миллио'на миллио'нов "
    "миллиа'рд миллиа'рда миллиа'рдов триллио'н триллио'на триллио'нов запята'я проце'нтов плю'с ми'нус "
    "киломе'тров килогра'ммов сантиме'тров миллиме'тров мину'т часо'в секу'нд рубле'й копе'ек ты'сяч у'лица "
    "и'мени профе'ссор до'ктор господи'н госпожа' да'лее то'му подо'бное "
    "пе'рвый второ'й тре'тий "
    // (common words of speech)
    "кото'рый кото'рая кото'рое кото'рые кото'рых кото'рым кото'рой кото'рого како'й кака'я како'е каки'е "
    "тако'й така'я тако'е таки'е э'тот э'та э'ти э'того э'той э'тим э'тих то'т та' те' того' то'й ты'м "
    "ве'сь вся' все'м все'х всего' всё' са'м сама' само' са'ми са'мый са'мая свои' своего' свое'й "
    "ва'ш ва'ша ва'ше ва'ши на'ше на'ши его' её' и'х ей' ему' и'м не'й не'м ни'х ни'м нему' него' неё' "
    "меня' мно'ю тебя' тебе' ва'с ва'м ва'ми на'с на'ми себя' себе' "
    "е'сть бы'ть бы'л была' бы'ло бы'ли бу'ду бу'дешь бу'дет бу'дем бу'дете бу'дут "
    "говори'ть говори'т говорю' сказа'ла сказа'ли ска'жет ска'жи зна'ть зна'ет зна'ешь зна'ем зна'ют "
    "мо'чь мо'жешь мо'жем мо'гут мо'г могла' могли' хоте'ть хо'чет хо'чешь хоти'м хотя'т хоте'л хоте'ла "
    "де'лать де'лает де'лаю де'лал де'ло дела' ви'деть ви'жу ви'дит ви'дел ви'дела смотре'ть смотри' "
    "ду'мать ду'маю ду'мает ду'мал жи'ть живёт живу' жи'л жила' стоя'ть стои'т сиде'ть иду' идёт идти' "
    "пойти' пошёл пошла' пришёл пришла' прийти' уйти' ушёл ушла' е'хать е'дет дава'ть да'ть да'й да'йте "
    "бра'ть взя'ть взя'л взяла' сде'лать сде'лал сде'лала поня'ть по'нял поняла' понима'ю понима'ешь "
    "нача'ть на'чал начала' стать ста'л ста'ла каза'ться ка'жется получи'ть ну'жно ну'жен нужна' "
    "челове'к лю'ди вре'мя го'д года' лет де'ло жи'знь рука' глаз голова' сторона' страна' ми'р "
    "сло'во ме'сто лицо' дру'г дру'га дру'зья до'м до'ма две'рь город го'род города' вопро'с рабо'та "
    "рабо'тать рабо'тает ко'мната окно' стол сто'л ве'щь де'ньги вода' земля' си'ла ча'с ча'са "
    "мину'та неде'ля ме'сяц у'тром ве'чером но'чью днём сего'дня за'втра пра'вда систе'ма вопро'сы "
    "де'ти ребёнок жена' му'ж ма'ма па'па сы'н до'чь отцу' ма'тери шко'ла кни'га исто'рия "
    "хоро'ший хоро'шая плохо'й большо'й больша'я большо'е больши'е ма'ленький ма'ленькая но'вый но'вая "
    "ста'рый ста'рая молодо'й после'дний гла'вный ну'жный ру'сский ру'сская ру'сские англи'йский "
    "хорошо' пло'хо мно'го ма'ло бо'льше ме'ньше лу'чше ху'же сейча'с пото'м всегда' ча'сто иногда' "
    "уже' ещё' то'лько о'чень та'к та'м ту'т зде'сь вот где' куда' когда' почему' ка'к что' кто' "
    "ско'лько че'й чья' чьё' чьи' заче'м отку'да мо'жет быть да' не'т спаси'бо пожа'луйста "
    "здра'вствуйте приве'т извини'те хорошо' коне'ц нача'ло пра'вильно коне'чно наве'рное "
    "оди'н одна' одно' одни' пе'рвая второ'е друго'й друга'я друго'е други'е ка'ждый ка'ждая "
    "вме'сте сно'ва опя'ть сра'зу то'же та'кже потому' поэ'тому зна'чит же'нщина мужчи'на "
    "ве'рно бы'стро ме'дленно ти'хо гро'мко давно' неда'вно ра'но по'здно сего'дня вчера' "
    "москва' москве' росси'и росси'ю петербу'рг ру'сский язы'к языка' нау'ка страны' госуда'рство "
    "прави'тельство президе'нт компа'ния пробле'ма пробле'мы информа'ция разви'тие проце'сс "
    "у'ровень "
    "смотре'л слы'шать слы'шу сиди'т лежа'ть лежи'т писа'ть пи'шет чита'ть чита'ет игра'ть игра'ет "
    "люби'ть люблю' лю'бит люби'л жда'ть жду' ждёт ве'рить ве'рю по'мнить по'мню забы'ть забы'л "
    "спроси'л спроси'ла отве'тил отве'тила отве'т про'сто ти'хий лю'бит хо'дит ходи'ть пое'хать "
    "доро'гу ру'ку го'лову ра'зве ничего' не'чего никто' ничто' не'где ";

// Common words written with е for ё (the stressed ё; все, a word of its own, is not one).
const char* const kYo =
    "ещё всё её моё твоё своё идёт идём идёте пойдёт придёт найдёт живёт поёт даёт берёт ждёт зовёт несёт ведёт "
    "пошёл нашёл пришёл ушёл вошёл зашёл прошёл шёл днём огнём моём твоём своём ребёнок ребёнка жёлтый "
    "лёд мёд вперёд самолёт полёт учёный зелёный тёмный тёплый лёгкий весёлый чёрный чёрт счёт отчёт пёс "
    "звёзды звёзд сёстры жёны берёза ёлка ёж трёх четырёх причём";

const std::map<U, int>& stressList() {
  static const std::map<U, int> m = [] {
    std::map<U, int> out;
    U word;
    int vowels = 0, at = -1;
    auto flush = [&]() {
      if (!word.empty() && at >= 0) out.emplace(word, at);
      word.clear();
      vowels = 0, at = -1;
    };
    for (char32_t c : lowerLetters(kStress)) {
      if (c == ' ') flush();
      else if (c == '\'') at = vowels - 1;
      else {
        word.push_back(c);
        if (vowelLetter(c)) ++vowels;
      }
    }
    flush();
    return out;
  }();
  return m;
}

std::set<U> wordSet(const char* ws) {
  std::set<U> out;
  U word;
  for (char32_t c : lowerLetters(std::string(ws) + " ")) {
    if (c != ' ') { word.push_back(c); continue; }
    if (!word.empty()) out.insert(word);
    word.clear();
  }
  return out;
}

// The е-spelling of each kYo word -> the word with its ё.
const std::map<U, U>& yoList() {
  static const std::map<U, U> m = [] {
    std::map<U, U> out;
    for (const U& w : wordSet(kYo)) {
      U e = w;
      for (char32_t& c : e)
        if (c == U'ё') c = U'е';
      out.emplace(e, w);
    }
    return out;
  }();
  return m;
}

// The words without a stress of their own (prepositions, conjunctions, particles): said leaning on the next word.
const std::set<U>& lightWords() {
  static const std::set<U> s = wordSet("и в во на не но с со к ко у о об от по за из до же ли бы а да ни для без под над при про то обо изо");
  return s;
}
// ... those of them whose last consonant takes its voice from the next word's first sound (kept as written here;
// ruSandhi voices or unvoices it).
const std::set<U>& prepositions() {
  static const std::set<U> s = wordSet("в с к от из об без под над перед через");
  return s;
}

// --- One sound of a word.
struct Unit {
  char32_t c = 0;        // a consonant's letter (after the voicing: the sound's), a vowel's plain letter а о у э и ы
  int at = 0;            // the written letter it came from
  bool vowel = false;
  bool soft = false;     // a consonant: palatalised
  bool iot = false;      // a vowel with j before it (я ю е ё at a word's start, after a vowel, after ь ъ)
  bool glide = false;    // й after a vowel
  bool stressed = false;
  bool afterSoft = false;
  bool dead = false;     // a letter not sounded
  std::string ipa;       // a vowel's sound
};

int reduceKnob() {
  static const int k = static_cast<int>(param("RU_REDUCE", 2.0f) + 0.5f);
  return k;
}

// The stressed vowel of a word (its number among the vowels; -1: none): by the endings, when nothing else says.
int stressByEnding(const U& w, int n) {
  if (n <= 1) return n - 1;
  auto e = [&](const char32_t* t) { return endsWith(w, t); };
  if (n >= 3 && (e(U"ание") || e(U"ение") || e(U"ания") || e(U"ения"))) return n - 3;
  if (e(U"анье") || e(U"енье") || e(U"анья") || e(U"енья")) return n - 2;
  if (n >= 3 && (e(U"ая") || e(U"яя") || e(U"ое") || e(U"ее") || e(U"ые") || e(U"ие") || e(U"ого") || e(U"его") ||
                 e(U"аго") || e(U"яго") || e(U"ому") || e(U"ему") || e(U"ую") || e(U"юю") || e(U"ыя") || e(U"ия")))
    return n - 3;
  if (e(U"ый") || e(U"ий") || e(U"ым") || e(U"им") || e(U"ых") || e(U"их")) return n - 2;
  if (e(U"ать") || e(U"ять") || e(U"ить") || e(U"еть") || e(U"ал") || e(U"ял") || e(U"ил") || e(U"ел") || e(U"ой"))
    return n - 1;
  if (e(U"ала") || e(U"ила") || e(U"али") || e(U"или") || e(U"ало") || e(U"ило")) return n - 2;
  return vowelLetter(w.back()) ? n - 2 : n - 1;
}

// A word's sounds as IPA tokens. w: its letters (Cyrillic, lower case, the accents taken out: accentAt the letter one
// stood on, -1 none). stress: -2 by the word itself, -1 none (an acronym's letter), else the vowel's number.
std::vector<std::string> read(const U& w, int accentAt, bool church, int forceStress = -2) {
  const int reduce = church || forceStress == -1 ? 0 : reduceKnob();
  const bool light = forceStress == -2 && lightWords().count(w) > 0;
  std::vector<Unit> u;
  std::vector<int> unitOf(w.size(), -1);
  bool sep = false;
  for (size_t i = 0; i < w.size(); ++i) {
    const char32_t ch = w[i];
    Unit x;
    x.at = static_cast<int>(i);
    const bool first = u.empty(), afterV = !u.empty() && (u.back().vowel || u.back().glide);
    auto soften = [&]() {
      if (!u.empty() && !u.back().vowel && !u.back().glide && !in(u.back().c, U"жшц")) u.back().soft = true;
    };
    if (ch == U'ь') { soften(); sep = true; continue; }
    if (ch == U'ъ') { sep = !u.empty() && i + 1 < w.size(); continue; }
    if (vowelLetter(ch)) {
      x.vowel = true;
      const bool hardBefore = !u.empty() && in(u.back().c, U"жшц") && !u.back().vowel;
      switch (ch) {
        case U'е': x.c = U'э'; break;
        case U'ё': x.c = church ? U'э' : U'о'; x.stressed = !church; break;
        case U'ю': x.c = U'у'; break;
        case U'я': x.c = U'а'; break;
        case U'и': x.c = hardBefore ? U'ы' : U'и'; break;
        default: x.c = ch; break;
      }
      if (in(ch, U"еёюя")) {
        if (first || afterV || sep) x.iot = true;
        else soften();
      } else if (ch == U'и') {
        if (sep && !first) x.iot = true;  // (чьи, соловьи)
        else soften();
      }
    } else if (ch == U'й') {
      x.c = U'й';
      x.glide = afterV;
      x.soft = true;
    } else {
      x.c = ch;
      x.soft = in(ch, U"чщ");
    }
    sep = false;
    unitOf[i] = static_cast<int>(u.size());
    u.push_back(x);
  }
  // --- The words and the groups of letters with a sound of their own.
  auto unitAt = [&](size_t letter) -> Unit* {
    return letter < w.size() && unitOf[letter] >= 0 ? &u[static_cast<size_t>(unitOf[letter])] : nullptr;
  };
  auto each = [&](const char32_t* pat, auto f) {
    const U p = pat;
    for (size_t at = w.find(p); at != U::npos; at = w.find(p, at + 1)) f(at);
  };
  auto kill = [&](size_t letter) {
    if (Unit* x = unitAt(letter)) x->dead = true;
  };
  auto set = [&](size_t letter, char32_t c, bool soft) {
    if (Unit* x = unitAt(letter)) x->c = c, x->soft = soft;
  };
  if (!church) {
    static const std::set<U> kOgo = wordSet("много немного строго дорого убого долго");
    if (w.size() > 3 && (endsWith(w, U"ого") || endsWith(w, U"его")) && !kOgo.count(w)) set(w.size() - 2, U'в', false);
    if (w == U"его" || w == U"сегодня") set(w == U"его" ? 1 : 2, U'в', false);
    if (w == U"что" || w == U"чтобы" || w == U"чтоб" || w == U"ничто") set(w.find(U'ч'), U'ш', false);
    for (const char32_t* t : {U"конечно", U"скучно", U"нарочно"})
      if (startsWith(w, t)) set(U(t).find(U"чн"), U'ш', false);
    for (const char32_t* t : {U"тся", U"ться"})
      if (endsWith(w, t)) {
        for (size_t at = w.size() - U(t).size(); at + 2 < w.size(); ++at) kill(at);  // (т, ь)
        set(w.size() - 2, U'ц', false);
      }
  }
  if (w == U"бог") set(2, U'х', false);
  each(U"гк", [&](size_t at) { set(at, U'х', unitAt(at + 1) && unitAt(at + 1)->soft); });
  each(U"сч", [&](size_t at) { kill(at); set(at + 1, U'щ', true); });
  each(U"зч", [&](size_t at) { kill(at); set(at + 1, U'щ', true); });
  each(U"солнц", [&](size_t at) { kill(at + 2); });
  each(U"рдц", [&](size_t at) { kill(at + 1); });
  each(U"здн", [&](size_t at) { kill(at + 1); });
  each(U"стн", [&](size_t at) { kill(at + 1); });
  each(U"стл", [&](size_t at) { kill(at + 1); });
  each(U"вств", [&](size_t at) { if (at > 0 && in(w[at - 1], U"ау")) kill(at); });  // (здравствуй, чувство)
  u.erase(std::remove_if(u.begin(), u.end(), [](const Unit& x) { return x.dead; }), u.end());
  if (u.empty()) return {};
  // --- The stress.
  std::vector<size_t> vow;
  for (size_t k = 0; k < u.size(); ++k)
    if (u[k].vowel) vow.push_back(k);
  const int n = static_cast<int>(vow.size());
  int st = -1;
  if (forceStress >= -1) {
    st = forceStress < n ? forceStress : n - 1;
    for (size_t k : vow) u[k].stressed = false;
  } else {
    for (int k = 0; k < n; ++k)
      if (u[vow[static_cast<size_t>(k)]].stressed) st = k;
    if (accentAt >= 0)
      for (int k = 0; k < n; ++k)
        if (u[vow[static_cast<size_t>(k)]].at == accentAt) st = k;
    if (st < 0 && !light) {
      const auto it = stressList().find(w);
      if (it != stressList().end() && it->second < n) st = it->second;
    }
    if (st < 0 && !light && n >= 1) st = std::clamp(stressByEnding(w, n), 0, n - 1);
    if (light) st = -1;
  }
  if (st >= 0) u[vow[static_cast<size_t>(st)]].stressed = true;
  // --- Soft before a soft one: с з т д н before т д н, н before ч щ.
  {
    static const bool kAssim = param("RU_SOFT_ASSIM", 1.0f) > 0;
    for (size_t k = u.size() - 1; kAssim && k-- > 0;) {
      Unit& a = u[k];
      const Unit& b = u[k + 1];
      if (a.vowel || a.glide || b.vowel || !b.soft) continue;
      if ((in(a.c, U"сзтдн") && in(b.c, U"тдн")) || (a.c == U'н' && in(b.c, U"чщ"))) a.soft = true;
    }
  }
  // --- The vowels.
  for (size_t k = 0; k < u.size(); ++k)
    if (u[k].vowel) u[k].afterSoft = u[k].iot || (k > 0 && !u[k - 1].vowel && u[k - 1].soft);
  for (int k = 0; k < n; ++k) {
    Unit& x = u[vow[static_cast<size_t>(k)]];
    const size_t at = vow[static_cast<size_t>(k)];
    const bool final = at + 1 == u.size(), initial = at == 0 && !x.iot;
    const bool softNext = at + 1 < u.size() && !u[at + 1].vowel && u[at + 1].soft;
    // (where it stands by the stress: 0 on it, -1 just before it, -2 earlier, 1 after it; a light word leans on the
    // next word's stress: before it)
    const int pos = st < 0 ? -1 : k == st ? 0 : k == st - 1 ? -1 : k < st ? -2 : 1;
    if (reduce >= 2) {
      // The spoken norm: akanye (о а: ɐ just before the stress and at the word's start, ə elsewhere), ikanye
      // (after a soft consonant а е я ɪ, а я at the word's end after the stress ə), е after ж ш ц ɨ.
      switch (x.c) {
        case U'а':
        case U'о':
          if (pos == 0) x.ipa = x.c == U'а' ? "a" : "o";
          else if (light && x.c == U'о' && (w == U"но" || w == U"то")) x.ipa = "o";
          else if (x.afterSoft) x.ipa = final && pos > 0 ? "ə" : "ɪ";
          else x.ipa = pos == -1 || initial ? "ɐ" : "ə";
          break;
        case U'э':
          if (pos == 0) x.ipa = x.afterSoft && softNext ? "e" : "ɛ";
          else if (x.afterSoft) x.ipa = "ɪ";  // (здравствуйте -tʲɪ; я at the end ə: время)
          else if (initial) x.ipa = "ɛ";
          else x.ipa = final && pos > 0 ? "ə" : "ɨ";
          break;
        case U'и': x.ipa = pos == 0 ? "i" : "ɪ"; break;
        case U'ы': x.ipa = "ɨ"; break;
        default: x.ipa = "u"; break;
      }
      continue;
    }
    // (pajupilli's sung reduction, RU_REDUCE 1; 0 and Church Slavonic: none)
    const char* weak = "ʌ";
    switch (x.c) {
      case U'а':
        x.ipa = pos == 0 || reduce == 0 ? "a" : x.afterSoft ? (pos < 0 ? "ɪ" : weak) : (pos == -1 || initial ? "a" : weak);
        break;
      case U'о':
        x.ipa = pos == 0 || reduce == 0 || (light && (w == U"но" || w == U"то")) ? "o"
                : x.afterSoft ? "o" : (pos == -1 || initial ? "a" : weak);
        break;
      case U'э':
        if (pos == 0) x.ipa = x.afterSoft && softNext ? "e" : "ɛ";
        else if (reduce == 0 || light || (initial && !x.afterSoft)) x.ipa = "ɛ";
        else if (pos > 0 && final) x.ipa = "ɛ";
        else x.ipa = x.afterSoft ? "ɪ" : "ɨ";
        break;
      case U'и': x.ipa = "i"; break;
      case U'ы': x.ipa = "ɨ"; break;
      default: x.ipa = "u"; break;
    }
  }
  // --- The consonants' voice: the last of a word unvoiced (a preposition's: by the next word, ruSandhi); a run takes
  // its last one's (not before в).
  {
    Unit& last = u.back();
    if (!last.vowel && !last.glide && !prepositions().count(w)) last.c = unvoiced(last.c);
    for (size_t k = u.size() - 1; k-- > 0;) {
      Unit& a = u[k];
      const Unit& b = u[k + 1];
      if (a.vowel || a.glide || b.vowel || b.glide) continue;
      if (voicelessObstruent(b.c)) a.c = unvoiced(a.c);
      else if (voicedObstruent(b.c) && b.c != U'в') a.c = voiced(a.c);
    }
  }
  // --- The sounds.
  static const bool kDarkL = param("RU_DARK_L", 1.0f) > 0;     // the hard л as ɫ (0: a clear l)
  static const bool kGlide = param("RU_SOFT_GLIDE", 1.0f) > 0;  // a soft consonant before a o u ə: through j̆
  static const bool kTap = param("RU_TAP", 1.0f) > 0;           // р between vowels one tap ɾ (0: the trill)
  std::vector<std::string> out;
  for (size_t k = 0; k < u.size(); ++k) {
    const Unit& x = u[k];
    if (x.vowel) {
      if (x.iot) out.push_back("j");
      out.push_back((x.stressed ? "ˈ" : "") + x.ipa);
      continue;
    }
    if (x.glide) {
      out.push_back("j");
      continue;
    }
    const bool betweenVowels = k > 0 && k + 1 < u.size() && u[k - 1].vowel && u[k + 1].vowel;
    std::string s;
    bool soft = x.soft;
    switch (x.c) {
      case U'б': s = "b"; break;
      case U'п': s = "p"; break;
      case U'в': s = "v"; break;
      case U'ф': s = "f"; break;
      case U'г': s = "ɡ"; break;
      case U'к': s = "k"; break;
      case U'д': s = "d"; break;
      case U'т': s = "t"; break;
      case U'ж': s = "ʒ"; soft = false; break;
      case U'ш': s = "ʃ"; soft = false; break;
      case U'з': s = "z"; break;
      case U'с': s = "s"; break;
      case U'х': {
        // RU_X: the hard х as the velar fricative x (0), or as h (1: the velar row's noise was heard as ж ш).
        static const int kX = static_cast<int>(param("RU_X", 0.0f) + 0.5f);
        s = soft ? "ç" : kX == 1 ? "h" : "x";
        break;
      }
      case U'ц': s = "ʦ"; soft = false; break;
      case U'ч': s = "ʧ"; break;
      case U'щ': s = "ɕ"; break;
      case U'м': s = "m"; break;
      case U'н': s = "n"; break;
      case U'л': s = soft || !kDarkL ? "l" : "ɫ"; break;
      case U'р': s = betweenVowels && kTap ? "ɾ" : "r"; break;
      case U'й': s = "j"; soft = false; break;
      default: continue;
    }
    const bool own = s == "ç" || s == "ʧ" || s == "ɕ";  // (soft by their own shape)
    if (soft && !own) s += "ʲ";
    out.push_back(s);
    if (kGlide && soft && x.c != U'ч' && x.c != U'щ' && k + 1 < u.size() && u[k + 1].vowel && !u[k + 1].iot &&
        (u[k + 1].ipa == "a" || u[k + 1].ipa == "o" || u[k + 1].ipa == "u" || u[k + 1].ipa == "ə" || u[k + 1].ipa == "ʌ"))
      out.push_back("j̆");
  }
  return out;
}

// --- Letter names (an acronym said letter by letter: США, МГУ), each Cyrillic letter's.
const char* letterName(char32_t c) {
  switch (c) {
    case U'а': return "а"; case U'б': return "бэ"; case U'в': return "вэ"; case U'г': return "гэ";
    case U'д': return "дэ"; case U'е': return "е"; case U'ё': return "ё"; case U'ж': return "жэ";
    case U'з': return "зэ"; case U'и': return "и"; case U'й': return "й"; case U'к': return "ка";
    case U'л': return "эль"; case U'м': return "эм"; case U'н': return "эн"; case U'о': return "о";
    case U'п': return "пэ"; case U'р': return "эр"; case U'с': return "эс"; case U'т': return "тэ";
    case U'у': return "у"; case U'ф': return "эф"; case U'х': return "ха"; case U'ц': return "цэ";
    case U'ч': return "че"; case U'ш': return "ша"; case U'щ': return "ща"; case U'ы': return "ы";
    case U'э': return "э"; case U'ю': return "ю"; case U'я': return "я";
    default: return nullptr;
  }
}

// The word's letters (Cyrillic, lower case, the old letters as their modern ones) and its accent's place.
U lettersOf(std::string_view word, int* accentAt) {
  U raw;
  for (char32_t c : lowerLetters(word))
    if (cyr(c) || latinLetter(c) || accent(c) || softMarkOfLatin(c) || c == '"') raw.push_back(c);
  int nc = 0, nl = 0;
  for (char32_t c : raw) nc += cyr(c), nl += latinLetter(c);
  const U w = nl > nc ? toCyrillic(raw) : raw;
  U out;
  *accentAt = -1;
  for (char32_t c : w) {
    if (accent(c)) {
      if (!out.empty() && vowelLetter(out.back())) *accentAt = static_cast<int>(out.size()) - 1;
      continue;
    }
    if (c == 0x450) c = U'е', *accentAt = static_cast<int>(out.size());
    if (c == 0x45d) c = U'и', *accentAt = static_cast<int>(out.size());
    c = c == 0x463 ? U'е' : c == 0x456 || c == 0x475 ? U'и' : c == 0x461 ? U'о' : c == 0x467 ? U'я'
        : c == 0x473 ? U'ф' : c == 0x455 ? U'з' : c;
    if (cyr(c)) out.push_back(c);
  }
  return out;
}

// An acronym: two or more Cyrillic capitals with no vowel or with two consonants together (США, МГУ, ФСБ; not ВУЗ,
// НАТО: said as words).
bool acronym(std::string_view word) {
  U raw;  // (the code points as written: lowerLetters would lose the case)
  for (size_t i = 0; i < word.size();) {
    const unsigned char b = static_cast<unsigned char>(word[i]);
    const int len = b < 0x80 ? 1 : b < 0xe0 ? 2 : b < 0xf0 ? 3 : 4;
    char32_t cp = b < 0x80 ? b : b < 0xe0 ? (b & 0x1f) : b < 0xf0 ? (b & 0x0f) : (b & 0x07);
    for (int k = 1; k < len && i + static_cast<size_t>(k) < word.size(); ++k)
      cp = cp << 6 | (static_cast<unsigned char>(word[i + static_cast<size_t>(k)]) & 0x3f);
    raw.push_back(cp);
    i += static_cast<size_t>(len);
  }
  if (raw.size() < 2) return false;
  for (char32_t c : raw)
    if (!((c >= 0x410 && c <= 0x42f) || c == 0x401)) return false;
  const U w = lowerLetters(word);
  bool vowel = false, cluster = false;
  for (size_t i = 0; i < w.size(); ++i) {
    vowel = vowel || vowelLetter(w[i]);
    if (i > 0 && !vowelLetter(w[i]) && !vowelLetter(w[i - 1])) cluster = true;
  }
  return !vowel || cluster;
}

std::vector<std::string> russian(std::string_view word, bool church) {
  if (!church && acronym(word)) {
    const U w = lowerLetters(word);
    std::vector<std::string> out;
    for (size_t i = 0; i < w.size(); ++i) {
      const char* name = letterName(w[i]);
      if (!name) continue;
      const std::vector<std::string> t = read(lowerLetters(name), -1, false, i + 1 == w.size() ? 0 : -1);
      out.insert(out.end(), t.begin(), t.end());
    }
    return out;
  }
  int accentAt = -1;
  U w = lettersOf(word, &accentAt);
  if (w.empty()) return {};
  if (!church && accentAt < 0) {
    const auto it = yoList().find(w);
    if (it != yoList().end()) w = it->second;
  }
  return read(w, accentAt, church);
}

std::vector<std::string> ruRules(std::string_view word, std::string_view) { return russian(word, false); }
std::vector<std::string> cuRules(std::string_view word, std::string_view) { return russian(word, true); }

// ---------------------------------------------------------------------------------------------------------------
// Across words: a word's last obstruents take their voice from the next word's first sound (not from в), the last
// word's are unvoiced; и after a vowelless preposition's hard consonant is ɨ (в Италии).

std::string base(const std::string& s) {  // (a consonant without its ʲ)
  const std::string soft = "ʲ";
  return s.size() > soft.size() && s.compare(s.size() - soft.size(), soft.size(), soft) == 0
             ? s.substr(0, s.size() - soft.size()) : s;
}
bool oneOf(const std::string& s, std::initializer_list<const char*> set) {
  for (const char* x : set)
    if (s == x) return true;
  return false;
}
bool voicedTok(const std::string& s) { return oneOf(base(s), {"b", "d", "ɡ", "z", "ʒ", "v"}); }
bool voicelessTok(const std::string& s) { return oneOf(base(s), {"p", "t", "k", "s", "ʃ", "f", "x", "ç", "ʦ", "ʧ", "ɕ"}); }
std::string withVoice(const std::string& s, bool voice) {
  static const char* const kPairs[][2] = {{"b", "p"}, {"d", "t"}, {"ɡ", "k"}, {"z", "s"}, {"ʒ", "ʃ"}, {"v", "f"}};
  const std::string b = base(s), soft = s.substr(b.size());
  for (const auto& p : kPairs)
    if (b == p[voice ? 1 : 0]) return p[voice ? 0 : 1] + soft;
  return s;
}

void ruSandhi(std::vector<std::vector<std::string>>& words) {
  for (size_t i = 0; i < words.size(); ++i) {
    std::vector<std::string>& a = words[i];
    if (a.empty()) continue;
    // The next word's first sound.
    std::string next;
    size_t nextAt = 0;
    std::vector<std::string>* b = nullptr;
    for (size_t j = i + 1; j < words.size() && !b; ++j)
      if (!words[j].empty()) b = &words[j];
    if (b) {
      while (nextAt < b->size() && (*b)[nextAt] == "ˈ") ++nextAt;
      if (nextAt < b->size()) next = (*b)[nextAt];
    }
    // The last run of obstruents.
    size_t k = a.size();
    while (k > 0 && (voicedTok(a[k - 1]) || voicelessTok(a[k - 1]))) --k;
    if (k < a.size()) {
      const bool toVoiceless = !b || voicelessTok(next), toVoiced = b && voicedTok(next) && base(next) != "v";
      if (toVoiceless || toVoiced)
        for (size_t q = k; q < a.size(); ++q) a[q] = withVoice(a[q], toVoiced);
    }
    // (в Италии, к игре, с иконой: ɨ)
    bool vowel = false;
    for (const std::string& s : a) vowel = vowel || ipaVowel(s);
    if (b && !vowel && a.back().find("ʲ") == std::string::npos && (next == "i" || next == "ɪ")) (*b)[nextAt] = "ɨ";
  }
}

// ---------------------------------------------------------------------------------------------------------------
// Numbers (cardinals, as said alone: the nominative, masculine).

const char* const kUnits[20] = {"ноль", "один", "два", "три", "четыре", "пять", "шесть", "семь", "восемь", "девять",
                                "десять", "одиннадцать", "двенадцать", "тринадцать", "четырнадцать", "пятнадцать",
                                "шестнадцать", "семнадцать", "восемнадцать", "девятнадцать"};
const char* const kTens[10] = {"", "", "двадцать", "тридцать", "сорок", "пятьдесят", "шестьдесят", "семьдесят",
                               "восемьдесят", "девяносто"};
const char* const kHundreds[10] = {"", "сто", "двести", "триста", "четыреста", "пятьсот", "шестьсот", "семьсот",
                                   "восемьсот", "девятьсот"};

// n < 1000 (not 0); feminine: один два as одна две (тысяча).
void below1000(unsigned n, bool feminine, std::vector<std::string>& out) {
  if (n >= 100) out.push_back(kHundreds[n / 100]), n %= 100;
  if (n >= 20) out.push_back(kTens[n / 10]), n %= 10;
  if (n == 0) return;
  if (feminine && n == 1) out.push_back("одна");
  else if (feminine && n == 2) out.push_back("две");
  else out.push_back(kUnits[n]);
}

// The noun after a count: 1 (not 11) the first form, 2-4 (not 12-14) the second, else the third.
const char* countForm(unsigned n, const char* one, const char* few, const char* many) {
  const unsigned t = n % 100, u = n % 10;
  if (t >= 11 && t <= 14) return many;
  return u == 1 ? one : u >= 2 && u <= 4 ? few : many;
}

void ruSpell(unsigned long long n, std::vector<std::string>& out) {
  if (n == 0) {
    out.push_back(kUnits[0]);
    return;
  }
  struct Scale {
    unsigned long long size;
    const char *one, *few, *many;
    bool feminine;
  };
  static const Scale kScales[] = {{1000000000000ull, "триллион", "триллиона", "триллионов", false},
                                  {1000000000ull, "миллиард", "миллиарда", "миллиардов", false},
                                  {1000000ull, "миллион", "миллиона", "миллионов", false},
                                  {1000ull, "тысяча", "тысячи", "тысяч", true}};
  for (const Scale& s : kScales) {
    if (n < s.size) continue;
    const unsigned long long q = n / s.size;
    if (q >= 1000) ruSpell(q, out);
    else if (!(q == 1 && s.size == 1000)) below1000(static_cast<unsigned>(q), s.feminine, out);
    out.push_back(countForm(static_cast<unsigned>(q % 1000), s.one, s.few, s.many));
    n %= s.size;
  }
  if (n) below1000(static_cast<unsigned>(n), false, out);
}

// ---------------------------------------------------------------------------------------------------------------
// Abbreviations, letters, question words, settings.

const char* const kRuAbbrev[][2] = {
    {"=км", "километров"}, {"=кг", "килограммов"}, {"=см", "сантиметров"}, {"=мм", "миллиметров"},
    {"мин", "минут"}, {"сек", "секунд"}, {"руб", "рублей"}, {"коп", "копеек"}, {"тыс", "тысяч"},
    {"млн", "миллионов"}, {"млрд", "миллиардов"}, {"ул", "улица"}, {"им", "имени"}, {"проф", "профессор"},
    {"г", "года"}, {"гг", "годы"}, {"др", "другие"}, {"стр", "страница"}, {"св", "святой"}};
const char* const kRuMultiAbbrev[][2] = {{"т.е.", "то есть"}, {"т.д.", "так далее"}, {"т.п.", "тому подобное"},
                                         {"т.к.", "так как"}, {"н.э.", "нашей эры"}, {"до н.э.", "до нашей эры"}};
// The Latin letters as Russians name them in an acronym (BBC би-би-си).
const char* const kRuLetterNames[26] = {"эй", "би", "си", "ди", "и", "эф", "джи", "эйч", "ай", "джей", "кей", "эл",
                                        "эм", "эн", "оу", "пи", "кью", "ар", "эс", "ти", "ю", "ви", "дабл ю", "экс",
                                        "уай", "зед"};
const char* const kRuWh[] = {"кто", "что", "где", "когда", "куда", "откуда", "почему", "зачем", "как", "какой",
                             "какая", "какое", "какие", "сколько", "чей", "чья", "чьё", "чьи", "который", nullptr};

void ruSetup(Synth& s) {
  s.setSpellingRules(false);  // the rules' phonemes come ready-made
  s.setIpaStrict(true);
  s.setDarkL(false);          // (the hard л is the rules' ɫ)
  const float asp = param("RU_ASPIRATE", 0.0f);  // 0: p t k unaspirated, as Russian has them
  s.setAspiration(asp > 0);
  static const float kFric = param("LANG_FRIC_GAIN", 4.5f);  // the frication level the English reader uses
  s.setFricationGain(kFric);
  Synth::IpaReadings r;
  r.longShch = true;     // ɕ: щ
  r.softPalatal = true;  // ʲ: the soft consonants
  s.setIpaReadings(r);
}

}  // namespace

Language russianLanguage(const char* code, bool church) {
  Language l{};
  l.code = code;
  l.tables = nullptr;
  l.rules = church ? cuRules : ruRules;
  l.sandhi = ruSandhi;
  l.sOnset = true;
  l.spell = ruSpell;
  l.decimalWord = "запятая";
  l.decimalSep = ',';
  l.groupSep = '\0';
  l.groupSpace = true;
  l.abbrev = kRuAbbrev;
  l.abbrevCount = sizeof(kRuAbbrev) / sizeof(kRuAbbrev[0]);
  l.multiAbbrev = kRuMultiAbbrev;
  l.multiAbbrevCount = sizeof(kRuMultiAbbrev) / sizeof(kRuMultiAbbrev[0]);
  l.letterNames = kRuLetterNames;
  l.whFall = kRuWh;
  l.setup = ruSetup;
  l.percentWords = "процентов";
  l.andWord = "и";
  l.plusWord = "плюс";
  return l;
}

}  // namespace puhuja
