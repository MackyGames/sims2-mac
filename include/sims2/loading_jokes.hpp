#pragma once

// The second line of the loading screen: a joke in the spirit of the game's own, ours, one every few seconds.

#include "macky/locale.hpp"

#include <array>
#include <cstdint>
#include <string>

namespace sims2 {

inline constexpr std::array<const char*, 10> kLoadingJokes = {
    "sims2.joke.teleport", "sims2.joke.brains", "sims2.joke.gardens", "sims2.joke.simlish", "sims2.joke.ladder",
    "sims2.joke.cat", "sims2.joke.plumbobs", "sims2.joke.furniture", "sims2.joke.reaper", "sims2.joke.kitchen"};
inline constexpr double kJokeSeconds = 4; // time to read it

// `seed` changes where each launch starts.
inline std::string LoadingJoke(uint64_t seed, double time_s) {
    return macky::L(kLoadingJokes[(seed + static_cast<uint64_t>(time_s > 0 ? time_s / kJokeSeconds : 0)) % kLoadingJokes.size()]);
}

} // namespace sims2
