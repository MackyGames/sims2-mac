// The Mac delete key: Backspace in the game's text controls, Delete (sell) anywhere else, and
// Backspace whenever the game's window manager cannot be recognised.
#include "sims2/delete_key.hpp"

#include <cassert>
#include <cstdio>
#include <map>
#include <vector>

using namespace sims2;

int main() {
    std::map<uint32_t, uint32_t> mem;
    const ReadU32 read = [&](uint32_t va, uint32_t& out) {
        auto it = mem.find(va);
        if (it == mem.end()) return false;
        out = it->second;
        return true;
    };
    constexpr uint32_t fw = 0x10000000, buckets = 0x10001000, mgr = 0x20000000, win = 0x30000000, vt = 0x120E088;
    constexpr uint32_t n = 193, svc = 0xA417445E;
    DeleteKeyFilter f;
    auto send = [&](uint32_t message, uint32_t vk, uint32_t lp) {
        f.Apply(read, message, vk, lp);
        return std::pair<uint32_t, uint32_t>{vk, lp};
    };
    const std::pair<uint32_t, uint32_t> back_down{0x08, 0x000E0001}, back_up{0x08, 0xC00E0001},
        del_down{0x2E, 0x01530001}, del_rep{0x2E, 0x41530001}, del_up{0x2E, 0xC1530001};
    auto down = [&] { return send(0x100, 0x08, 0x000E0001); };
    auto up = [&] { return send(0x101, 0x08, 0xC00E0001); };

    assert(GameKeyFocus(read) == KeyFocus::kUnknown); // nothing there yet
    assert(down() == back_down && up() == back_up);

    mem[0x147861C] = fw;
    mem[fw + 0x98] = buckets;
    mem[fw + 0x9C] = buckets + 4 * n;
    mem[buckets + 4 * (svc % n)] = 0x10002000; // another service in the same bucket, then ours
    mem[0x10002000] = 0x10002100; mem[0x10002004] = 0x1234; mem[0x10002008] = 0x40000000;
    mem[0x10002100] = 0; mem[0x10002104] = svc; mem[0x10002108] = mgr + 4;
    mem[mgr] = 0x12127B0; mem[mgr + 4] = 0x121277C;
    mem[mgr + 0x34] = win; mem[mgr + 0x40] = 0;
    mem[win] = vt;
    for (uint32_t handler : {0x711BF3u, 0x729567u}) { // text control focused
        mem[vt + 0x25C] = handler;
        assert(GameKeyFocus(read) == KeyFocus::kText);
        assert(down() == back_down && up() == back_up);
    }
    mem[vt + 0x25C] = 0x488E77; // any other window
    assert(GameKeyFocus(read) == KeyFocus::kOther);
    assert(down() == del_down);
    assert(send(0x100, 0x08, 0x400E0001) == del_rep);
    mem[vt + 0x25C] = 0x711BF3; // focus moved to text with the key held: its repeats and key up still match
    assert(send(0x100, 0x08, 0x400E0001) == del_rep);
    assert(up() == del_up);
    assert(down() == back_down && up() == back_up);
    // No focused window: the main one gets the key.
    mem[mgr + 0x34] = 0; mem[mgr + 0x40] = win; mem[vt + 0x25C] = 0x6FBE60;
    assert(down() == del_down && up() == del_up);
    // Other keys, text and mouse messages are left alone.
    assert((send(0x100, 'Z', 0x002C0001) == std::pair<uint32_t, uint32_t>{'Z', 0x002C0001}));
    assert((send(0x102, 0x08, 0x000E0001) == back_down));
    // Not the expected window manager (another exe): Backspace.
    mem[mgr] = 0x12127B4;
    assert(GameKeyFocus(read) == KeyFocus::kUnknown);
    assert(down() == back_down && up() == back_up);
    mem[mgr] = 0x12127B0;
    // Cmd+A: Ctrl+Home, then Ctrl+Shift+End, only when GZWinTextEdit has the focus.
    {
        const auto seq = SelectAllSequence();
        assert(seq.size() == 6);
        auto run = [&](SelectAllFilter& sa) {
            std::vector<KeyMessage> got;
            for (KeyMessage m : seq) {
                sa.Apply(read, m.message, m.wparam, m.lparam);
                got.push_back(m);
            }
            return got;
        };
        auto same = [](const KeyMessage& a, uint32_t msg, uint32_t wp, uint32_t lp) {
            return a.message == msg && a.wparam == wp && a.lparam == lp;
        };
        mem[mgr + 0x34] = win; mem[mgr + 0x40] = 0;
        mem[vt + 0x25C] = 0x711BF3;
        SelectAllFilter sa;
        assert(TextEditHasFocus(read));
        auto got = run(sa);
        assert(same(got[0], 0x100, 0x24, 0x01470001) && same(got[1], 0x101, 0x24, 0xC1470001));
        assert(same(got[2], 0x100, 0x10, 0x002A0001) && same(got[3], 0x100, 0x23, 0x014F0001));
        assert(same(got[4], 0x101, 0x23, 0xC14F0001) && same(got[5], 0x101, 0x10, 0xC02A0001));
        // The other text control keeps no selection, and any other window: nothing reaches the game.
        for (uint32_t handler : {0x729567u, 0x488E77u}) {
            mem[vt + 0x25C] = handler;
            assert(!TextEditHasFocus(read));
            for (const auto& m : run(sa)) assert(same(m, 0, 0, 0));
        }
        // Real key messages pass untouched.
        uint32_t msg = 0x100, wp = 'A', lp = 0x001E0001;
        sa.Apply(read, msg, wp, lp);
        assert(msg == 0x100 && wp == 'A' && lp == 0x001E0001);
    }
    mem[0x10002100] = 0x10002000; mem[0x10002104] = 1; // a loop in the bucket ends
    assert(GameKeyFocus(read) == KeyFocus::kUnknown);
    assert(!TextEditHasFocus(read));
    std::printf("[test_delete_key] OK\n");
    return 0;
}
