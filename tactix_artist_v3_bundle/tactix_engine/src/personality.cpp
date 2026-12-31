#include "personality.h"
#include <algorithm>
#include <cctype>

namespace tactix {

namespace {

std::string normalize(std::string s) {
    std::string out;
    for (char c : s) {
        if (std::isalnum(static_cast<unsigned char>(c))) {
            out += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        }
    }
    return out;
}

const PersonalityConfig CONFIGS[static_cast<int>(PersonalityType::COUNT)] = {
    // 0: UNIVERSAL
    {
        PersonalityType::UNIVERSAL, "Universal",
        "Balanced positional and tactical play choosing the strongest objective move.",
        100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100,
        50, 0, 0, 0, 0, 60, true
    },
    // 1: AGGRESSIVE ATTACKER
    {
        PersonalityType::AGGRESSIVE_ATTACKER, "Aggressive Attacker",
        "Prioritizes initiative, active pieces, king attacks, and sound attacking sacrifices.",
        98, 120, 145, 95, 90, 120, 115, 105, 145, 95, 100, 125,
        78, 18, 10, 8, 25, 90, true
    },
    // 2: BRILLIANT SACRIFICER
    {
        PersonalityType::BRILLIANT_SACRIFICER, "Brilliant Sacrificer",
        "Searches deeply for validated sacrifices, dynamic compensation, and exchange sacrifices.",
        96, 118, 140, 95, 92, 115, 110, 110, 140, 100, 100, 130,
        95, 28, 12, 10, 20, 85, true
    },
    // 3: TACTICAL TRICKSTER
    {
        PersonalityType::TACTICAL_TRICKSTER, "Tactical Trickster",
        "Looks for traps, zwischenzugs, overloaded defenders, and tricky tactical resources.",
        100, 115, 120, 100, 95, 105, 110, 105, 125, 100, 100, 145,
        70, 14, 14, 24, 15, 75, true
    },
    // 4: POSITIONAL MASTER
    {
        PersonalityType::POSITIONAL_MASTER, "Positional Master",
        "Prioritizes pawn structure, outposts, piece harmony, and long-term weaknesses.",
        102, 115, 88, 115, 135, 125, 125, 135, 90, 115, 110, 95,
        32, 0, -5, 0, 5, 40, true
    },
    // 5: DEFENSIVE GENIUS
    {
        PersonalityType::DEFENSIVE_GENIUS, "Defensive Genius",
        "Prioritizes king safety, defensive resources, counterattacks, fortresses, and perpetuals.",
        103, 98, 82, 145, 120, 95, 105, 105, 85, 105, 115, 110,
        25, 0, -10, 8, -20, 35, true
    },
    // 6: CHAOS MODE
    {
        PersonalityType::CHAOS_MODE, "Chaos Mode",
        "Seeks complicated positions and practical attacking chances while rejecting blunders.",
        96, 125, 135, 88, 85, 125, 110, 100, 135, 105, 95, 140,
        88, 22, 22, 20, 30, 110, true
    },
    // 7: ENDGAME SPECIALIST
    {
        PersonalityType::ENDGAME_SPECIALIST, "Endgame Specialist",
        "Prioritizes king activity, pawn races, opposition, passed pawns, and endgame precision.",
        102, 108, 90, 110, 125, 105, 105, 110, 95, 145, 145, 100,
        35, 0, -4, 0, 10, 45, true
    }
};

} // namespace

const PersonalityConfig& personality::get(PersonalityType type) {
    int idx = static_cast<int>(type);
    if (idx < 0 || idx >= static_cast<int>(PersonalityType::COUNT)) idx = 0;
    return CONFIGS[idx];
}

PersonalityType personality::from_string(const std::string& name) {
    std::string n = normalize(name);
    if (n.find("aggress") != std::string::npos || n == "1") return PersonalityType::AGGRESSIVE_ATTACKER;
    if (n.find("brilliant") != std::string::npos || n.find("sacrif") != std::string::npos || n == "2") return PersonalityType::BRILLIANT_SACRIFICER;
    if (n.find("trick") != std::string::npos || n == "3") return PersonalityType::TACTICAL_TRICKSTER;
    if (n.find("position") != std::string::npos || n == "4") return PersonalityType::POSITIONAL_MASTER;
    if (n.find("universal") != std::string::npos || n.find("balanced") != std::string::npos || n == "5") return PersonalityType::UNIVERSAL;
    if (n.find("defens") != std::string::npos || n == "6") return PersonalityType::DEFENSIVE_GENIUS;
    if (n.find("chaos") != std::string::npos || n == "7") return PersonalityType::CHAOS_MODE;
    if (n.find("endgame") != std::string::npos || n == "8") return PersonalityType::ENDGAME_SPECIALIST;
    return PersonalityType::UNIVERSAL;
}

std::string personality::to_string(PersonalityType type) {
    return get(type).name;
}

std::string personality::list_names() {
    std::string res;
    for (int i = 0; i < static_cast<int>(PersonalityType::COUNT); ++i) {
        if (i > 0) res += ", ";
        res += CONFIGS[i].name;
    }
    return res;
}

} // namespace tactix
