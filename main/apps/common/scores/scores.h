/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

// Medals of the games, the challenge of the day and the flight school. No dependency on the hardware.
namespace scores {

enum class Medal : std::uint8_t {
    None,
    Bronze,
    Silver,
    Gold,
};

struct GameScore {
    // Name of the app.
    const char* app;
    const char* recordKey;
    // Score of each medal.
    int bronze;
    int silver;
    int gold;
    const char* unit   = "";
    bool lowerIsBetter = false;
};

inline constexpr std::array<GameScore, 22> AllGames = {{
    {"Snake", "rec_snake", 10, 25, 45},
    {"Marble Maze", "rec_marble", 3, 6, 10},
    {"Reflex", "rec_reflex", 330, 270, 220, " ms", true},
    {"Bricks", "rec_bricks", 40, 100, 200},
    {"Sequence", "rec_sequence", 6, 10, 15},
    {"2048", "rec_tiles", 2000, 7000, 16000},
    {"Safe Cracker", "rec_safe", 500, 1500, 2800},
    {"Gyro Pong", "rec_pong", 200, 500, 1000},
    {"Lighthouse", "rec_light", 300, 700, 1100},
    {"Tea Time", "rec_tea", 300, 600, 900},
    {"Tiny Planet", "rec_planet", 600, 1500, 3000, " km"},
    {"Gone Fishing", "rec_fishing", 200, 450, 800},
    {"Moon Lander", "rec_lander", 400, 1000, 2200},
    {"Final Approach", "rec_approach", 55, 75, 95},
    {"Paper Pilot", "rec_paper", 300, 600, 900, " m"},
    {"Sky Glider", "rec_glider", 250, 600, 1000},
    {"Mail Plane", "rec_mail", 120, 280, 450},
    {"Ski Slalom", "rec_ski", 250, 700, 1500},
    {"Meteor Field", "rec_meteor", 1000, 2500, 5000},
    {"Deep Dive", "rec_dive", 300, 700, 1200},
    {"Black Hole", "rec_hole", 400, 1500, 3000},
    // Days in a row, saved by the challenge itself.
    {"Daily Challenge", "rec_daily", 3, 7, 30, " days"},
}};
inline constexpr std::size_t PlayedGames            = AllGames.size() - 1;

const GameScore* findGame(std::string_view app);
bool reaches(const GameScore& game, int score, int target);
Medal medalFor(const GameScore& game, std::optional<int> best);
// Of the next medal. Empty after the gold one.
std::optional<int> nextTarget(const GameScore& game, std::optional<int> best);
const char* nameOf(Medal medal);
std::string scoreText(const GameScore& game, int score);
// Such as "Reach 300 m".
std::string goalText(const GameScore& game, int target);

struct Goal {
    // In AllGames.
    std::size_t game = 0;
    int target       = 0;
};

// The same on every device. Days from 1970. All the games come before one is repeated.
Goal challengeOf(std::int32_t day);

struct Daily {
    // Day of the last challenge that was completed.
    std::int32_t doneDay = 0;
    int streak           = 0;
    int longest          = 0;
    // Best score of the last day it was played.
    std::int32_t playedDay = 0;
    std::optional<int> best;

    bool done(std::int32_t today) const
    {
        return streak > 0 && doneDay == today;
    }
    // Lost after a day without a challenge.
    int streakOn(std::int32_t today) const
    {
        return doneDay == today || doneDay == today - 1 ? streak : 0;
    }
    std::optional<int> bestOn(std::int32_t today) const
    {
        return playedDay == today ? best : std::nullopt;
    }
    // True when this score completes the challenge.
    bool play(std::int32_t today, const GameScore& game, int score);

    std::string serialize() const;
    static Daily parse(const std::string& text);
};

struct Lesson {
    const char* title;
    const char* app;
    int target;
};

inline constexpr std::array<Lesson, 12> FlightLessons = {{
    {"First throw", "Paper Pilot", 150},
    {"First rings", "Sky Glider", 100},
    {"First parcels", "Mail Plane", 60},
    {"First landing", "Final Approach", 40},
    {"Warm air", "Paper Pilot", 400},
    {"Side wind", "Sky Glider", 350},
    {"Busy island", "Mail Plane", 180},
    {"Smooth landing", "Final Approach", 75},
    {"Long flight", "Paper Pilot", 700},
    {"Ring master", "Sky Glider", 700},
    {"Express mail", "Mail Plane", 330},
    {"Perfect landing", "Final Approach", 90},
}};

// Four lessons for each licence.
const char* flightRank(std::size_t passed);

}  // namespace scores
