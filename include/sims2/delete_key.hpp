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

namespace sims2 {

using ReadU32 = std::function<bool(uint32_t va, uint32_t& out)>;

enum class KeyFocus { kUnknown, kText, kOther };
// Which kind of control will get a key message now.
KeyFocus GameKeyFocus(const ReadU32& read);

class DeleteKeyFilter {
public:
    // Adjusts one WM_KEYDOWN/WM_KEYUP; a key up always matches its key down.
    void Apply(const ReadU32& read, uint32_t message, uint32_t& wparam, uint32_t& lparam);
private:
    bool sent_delete_ = false;
};

} // namespace sims2
