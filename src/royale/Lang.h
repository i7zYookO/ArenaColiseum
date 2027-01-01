#pragma once
// The languages of the game. Everything is written in Spanish in the code and
// changes when it is drawn: media/idiomas/textos.txt has each text and its
// translations. A text with %d or %s matches whatever was put there.
#include <string>
#include <vector>
namespace ac::royale {
enum class Language { Spanish, English, French, German, Chinese, Japanese, Count };
inline constexpr int kLanguages = static_cast<int>(Language::Count);
const char* LanguageName(int language);  // in its own language, as plain text
int SystemLanguage();                    // the one of this computer or phone
void SetLanguage(int language);
int CurrentLanguage();
const char* Tr(const char* spanish);  // valid until a couple of thousand texts later
inline const char* Tr(const std::string& s) { return Tr(s.c_str()); }
// What people write (names, chat) is left as it is.
struct Verbatim { Verbatim(); ~Verbatim(); Verbatim(const Verbatim&) = delete; Verbatim& operator=(const Verbatim&) = delete; };
// The same for a name inside a longer text: the mark is never drawn.
inline std::string Own(const std::string& name) { return '\x02' + name; }
// The letters that the game's own font does not have.
struct Letter { int width, height, top, advance; const unsigned short* rows; };
bool AsianLetters();
const Letter* FindLetter(int code);
int LetterCount(); const Letter& LetterAt(int index, int& code);
// For the tests: what was drawn without a translation, and what did not fit.
extern bool watchTexts;
std::vector<std::string>& MissingTexts(); std::vector<std::string>& TightTexts();
}  // namespace ac::royale
