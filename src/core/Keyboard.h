#pragma once
// The keyboard of the phone. On a PC there is none and nothing here is used.
#include <string>
namespace ac {
#if defined(__ANDROID__)
inline constexpr bool kPhoneKeyboard = true;
enum class KeyboardState { Closed, Open, Done };
void OpenKeyboard(const std::string& text, bool code, int max, const std::string& hint);
// Replaces what was read, unless something else was typed meanwhile.
void SetKeyboardText(const std::string& read, const std::string& text);
KeyboardState ReadKeyboard(std::string& text);
void CloseKeyboard();
#else
inline constexpr bool kPhoneKeyboard = false;
enum class KeyboardState { Closed, Open, Done };
inline void OpenKeyboard(const std::string&, bool, int, const std::string&) {}
inline void SetKeyboardText(const std::string&, const std::string&) {}
inline KeyboardState ReadKeyboard(std::string&) { return KeyboardState::Closed; }
inline void CloseKeyboard() {}
#endif
}  // namespace ac
