#pragma once
// The Mac "delete" key in The Sims 2 (Sims2EP9.exe rld-s2mg, base 0x400000).
//
// The game sells/discards the held object with VK_DELETE (KEYD resources, "Delete") and its text
// controls erase with VK_BACK; a Mac keyboard has one delete key. DeleteKeyFilter turns Backspace
// into Delete unless a text control has the game's keyboard focus. Both cannot be sent: the text
// controls also erase forward with VK_DELETE.
//
// The focus is read from the game's window manager (sims2-mac/knowledge/exe/teclado-aspyr.md). Anything
// that does not look like this exe (another build, too early in the boot) keeps Backspace.

#include <array>
#include <cstdint>
#include <functional>
#include <vector>

namespace sims2 {

using ReadU32 = std::function<bool(uint32_t va, uint32_t& out)>;

enum class KeyFocus { kUnknown, kText, kOther };
// Which kind of control will get a key message now.
KeyFocus GameKeyFocus(const ReadU32& read);

// The focused window is the text control that keeps a selection (GZWinTextEdit).
bool TextEditHasFocus(const ReadU32& read);

// Cmd+A, "select all", which the game's text controls lack. The host posts SelectAllSequence() in
// place of the A key (Cmd already holds the guest's Ctrl): Ctrl+Home, then Ctrl+Shift+End, as
// private messages. SelectAllFilter, on the game's thread, turns them into the real key messages if
// GZWinTextEdit has the focus, and into WM_NULL otherwise (Home/End are not text keys elsewhere).
constexpr uint32_t kSelectAllKeyDown = 0xBF00u, kSelectAllKeyUp = 0xBF01u; // WM_APP range, never the game's
struct KeyMessage {
    uint32_t message, wparam, lparam;
};
std::vector<KeyMessage> SelectAllSequence();

class SelectAllFilter {
public:
    void Apply(const ReadU32& read, uint32_t& message, uint32_t& wparam, uint32_t& lparam);
private:
    bool active_ = false;
};

class DeleteKeyFilter {
public:
    // Adjusts one WM_KEYDOWN/WM_KEYUP; a key up always matches its key down.
    void Apply(const ReadU32& read, uint32_t message, uint32_t& wparam, uint32_t& lparam);
private:
    bool sent_delete_ = false;
};

} // namespace sims2
