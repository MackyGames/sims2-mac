#pragma once

// The second line of the loading screen: a joke in the spirit of the game's own, ours, one every few seconds.
// None comes back until all have been seen: the place in the list is kept from one launch to the next.

#include "macky/locale.hpp"

#include <array>
#include <cstdint>
#include <fstream>
#include <string>
#include <utility>

namespace sims2 {

inline constexpr std::array<const char*, 40> kLoadingJokes = {
    "sims2.joke.teleport", "sims2.joke.brains", "sims2.joke.gardens", "sims2.joke.simlish", "sims2.joke.ladder",
    "sims2.joke.cat", "sims2.joke.plumbobs", "sims2.joke.furniture", "sims2.joke.reaper", "sims2.joke.kitchen",
    "sims2.joke.bills", "sims2.joke.newspapers", "sims2.joke.trash", "sims2.joke.motherlode", "sims2.joke.gnome",
    "sims2.joke.llama", "sims2.joke.aliens", "sims2.joke.burglar", "sims2.joke.homework", "sims2.joke.bus",
    "sims2.joke.shower", "sims2.joke.toast", "sims2.joke.pizza", "sims2.joke.babysitter", "sims2.joke.repo",
    "sims2.joke.dance", "sims2.joke.wallpaper", "sims2.joke.door", "sims2.joke.ghosts", "sims2.joke.bed",
    "sims2.joke.plates", "sims2.joke.mirror", "sims2.joke.fridge", "sims2.joke.stereo", "sims2.joke.candles",
    "sims2.joke.snowman", "sims2.joke.fish", "sims2.joke.dog", "sims2.joke.telescope", "sims2.joke.phone"};
inline constexpr double kJokeSeconds = 6; // time to read it, and four minutes without repeating one

class LoadingJokes {
public:
    // `path` keeps the next joke to show; a missing or damaged file starts from the first.
    explicit LoadingJokes(std::string path) : path_(std::move(path)) {
        std::ifstream in(path_);
        if (size_t n = 0; in >> n) first_ = n % kLoadingJokes.size();
    }

    const char* Key(double time_s) {
        const auto step = static_cast<int64_t>(time_s > 0 ? time_s / kJokeSeconds : 0);
        const size_t i = (first_ + static_cast<size_t>(step)) % kLoadingJokes.size();
        if (step != shown_) { // saved as it changes: a launch that is cut short has shown them too
            shown_ = step;
            std::ofstream(path_, std::ios::trunc) << (i + 1) % kLoadingJokes.size() << "\n";
        }
        return kLoadingJokes[i];
    }
    std::string Text(double time_s) { return macky::L(Key(time_s)); }

private:
    std::string path_;
    size_t first_ = 0;
    int64_t shown_ = -1;
};

} // namespace sims2
