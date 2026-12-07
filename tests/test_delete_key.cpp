// The Mac delete key: Backspace in the game's text controls, Delete (sell) anywhere else, and
// Backspace whenever the game's window manager cannot be recognised.
#include "sims2/delete_key.hpp"

#include <cassert>
#include <cstdio>
#include <map>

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
    mem[0x10002100] = 0x10002000; mem[0x10002104] = 1; // a loop in the bucket ends
    assert(GameKeyFocus(read) == KeyFocus::kUnknown);
    std::printf("[test_delete_key] OK\n");
    return 0;
}
