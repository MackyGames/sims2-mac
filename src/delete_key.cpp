#include "sims2/delete_key.hpp"

namespace sims2 {
namespace {

constexpr uint32_t kFrameworkPtr = 0x147861Cu;   // framework object (0x40531b stores it, 0x41cdfd returns it)
constexpr uint32_t kServiceMap = 0x94u;          // its service hash map (0x4062bc): buckets at +4, end at +8
constexpr uint32_t kWinMgrService = 0xA417445Eu; // window manager service id (0x73145e)
constexpr uint32_t kWinMgrServiceVtable = 0x121277Cu, kWinMgrVtable = 0x12127B0u; // constructor 0x72ec8e
constexpr uint32_t kFocus = 0x34u, kMainFocus = 0x40u; // key targets, in the order 0x730230 tries them
constexpr uint32_t kOnKeyDown = 0x25Cu;          // window vtable slot called by 0x6f033d for a key down
// The only two OnKeyDown of the 25 in the exe that handle VK_BACK: the text controls.
constexpr std::array<uint32_t, 2> kTextOnKeyDown = {0x711BF3u, 0x729567u};
// GZWinTextEdit: the one with a selection. Home/End move to the line ends, with Ctrl to the text's
// ends, and with Shift they extend the selection (anchor [this+0x130], caret [this+0x134], set at
// 0x7121f8). 0x729567 keeps no selection (End/Home set caret and both ends alike, 0x72969e/0x72991c).
constexpr uint32_t kTextEditOnKeyDown = 0x711BF3u;

constexpr uint32_t kWmKeyDown = 0x100u, kWmKeyUp = 0x101u, kVkBack = 0x08u, kVkDelete = 0x2Eu;
constexpr uint32_t kVkShift = 0x10u, kVkEnd = 0x23u, kVkHome = 0x24u;

bool FindWinMgr(const ReadU32& read, uint32_t& win_mgr) {
    uint32_t framework = 0, begin = 0, end = 0, node = 0;
    if (!read(kFrameworkPtr, framework) || !framework) return false;
    if (!read(framework + kServiceMap + 4u, begin) || !read(framework + kServiceMap + 8u, end)) return false;
    if (!begin || end <= begin) return false;
    const uint32_t buckets = (end - begin) / 4u;
    if (buckets == 0 || !read(begin + 4u * (kWinMgrService % buckets), node)) return false;
    for (int i = 0; node && i < 256; ++i) {
        uint32_t next = 0, key = 0, service = 0, vt = 0;
        if (!read(node, next) || !read(node + 4u, key)) return false;
        if (key == kWinMgrService) {
            if (!read(node + 8u, service) || !read(service, vt) || vt != kWinMgrServiceVtable) return false;
            win_mgr = service - 4u;
            return read(win_mgr, vt) && vt == kWinMgrVtable;
        }
        node = next;
    }
    return false;
}

// OnKeyDown of the window that gets key messages now (0 when it cannot be read).
uint32_t FocusedOnKeyDown(const ReadU32& read) {
    uint32_t win_mgr = 0;
    if (!FindWinMgr(read, win_mgr)) return 0;
    uint32_t window = 0;
    if (!read(win_mgr + kFocus, window)) return 0;
    if (!window && (!read(win_mgr + kMainFocus, window) || !window)) return 0;
    uint32_t vt = 0, on_key_down = 0;
    if (!read(window, vt) || !read(vt + kOnKeyDown, on_key_down)) return 0;
    return on_key_down;
}

} // namespace

KeyFocus GameKeyFocus(const ReadU32& read) {
    const uint32_t on_key_down = FocusedOnKeyDown(read);
    if (!on_key_down) return KeyFocus::kUnknown;
    for (uint32_t f : kTextOnKeyDown) {
        if (on_key_down == f) return KeyFocus::kText;
    }
    return KeyFocus::kOther;
}

bool TextEditHasFocus(const ReadU32& read) { return FocusedOnKeyDown(read) == kTextEditOnKeyDown; }

void DeleteKeyFilter::Apply(const ReadU32& read, uint32_t message, uint32_t& wparam, uint32_t& lparam) {
    if ((message != kWmKeyDown && message != kWmKeyUp) || wparam != kVkBack) return;
    const bool repeat = message == kWmKeyDown && (lparam & (1u << 30)) != 0;
    if (message == kWmKeyDown && !repeat) sent_delete_ = GameKeyFocus(read) == KeyFocus::kOther;
    if (sent_delete_) {
        wparam = kVkDelete;
        lparam = (lparam & 0xFE00FFFFu) | (0x53u << 16) | (1u << 24); // scancode of Delete, extended
    }
    if (message == kWmKeyUp) sent_delete_ = false;
}

std::vector<KeyMessage> SelectAllSequence() {
    // lParam as a PC keyboard sends them: Home/End are extended keys (scancodes 0x47/0x4F), left Shift 0x2A.
    return {
        {kSelectAllKeyDown, kVkHome, 0x01470001u},  {kSelectAllKeyUp, kVkHome, 0xC1470001u},
        {kSelectAllKeyDown, kVkShift, 0x002A0001u}, {kSelectAllKeyDown, kVkEnd, 0x014F0001u},
        {kSelectAllKeyUp, kVkEnd, 0xC14F0001u},     {kSelectAllKeyUp, kVkShift, 0xC02A0001u},
    };
}

void SelectAllFilter::Apply(const ReadU32& read, uint32_t& message, uint32_t& wparam, uint32_t& lparam) {
    if (message != kSelectAllKeyDown && message != kSelectAllKeyUp) return;
    // Decided once per sequence, at its first message (Home down): the steps never split.
    if (message == kSelectAllKeyDown && wparam == kVkHome) active_ = TextEditHasFocus(read);
    if (active_) {
        message = message == kSelectAllKeyDown ? kWmKeyDown : kWmKeyUp;
    } else {
        message = 0; // WM_NULL: Home/End/Shift outside a text field would reach the game's own keys
        wparam = 0;
        lparam = 0;
    }
}

} // namespace sims2
