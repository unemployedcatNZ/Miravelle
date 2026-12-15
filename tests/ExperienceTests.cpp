#include "TestFramework.h"

#include "miravelle/shared/progression/Experience.h"

#include <cstdint>

using namespace mv;

MV_TEST("Experience: level 1 starts at zero and level 2 takes 100 XP")
{
    MV_CHECK(experience::TotalForLevel(1) == 0);
    MV_CHECK(experience::ToNextLevel(1) == 100);
    MV_CHECK(experience::TotalForLevel(2) == 100);
}

MV_TEST("Experience: every level takes more than the one before, and much more later on")
{
    for (int level = 2; level < experience::kMaxLevel; ++level) {
        MV_CHECK(experience::ToNextLevel(level) > experience::ToNextLevel(level - 1));
    }
    MV_CHECK(experience::ToNextLevel(99) > 100 * experience::ToNextLevel(10));
    MV_CHECK(experience::ToNextLevel(experience::kMaxLevel) == 0);
}

MV_TEST("Experience: level for total XP matches the table at and around each boundary")
{
    MV_CHECK(experience::LevelForTotal(0) == 1);
    MV_CHECK(experience::LevelForTotal(-50) == 1);
    for (int level = 2; level <= experience::kMaxLevel; ++level) {
        const auto at = experience::TotalForLevel(level);
        MV_CHECK(experience::LevelForTotal(at) == level);
        MV_CHECK(experience::LevelForTotal(at - 1) == level - 1);
    }
    MV_CHECK(experience::LevelForTotal(experience::TotalForLevel(experience::kMaxLevel) * 10) == experience::kMaxLevel);
}

MV_TEST("Experience: adding XP reports levels gained and stops at the maximum level")
{
    Experience xp;
    MV_CHECK(xp.Level() == 1);
    MV_CHECK(xp.Add(60) == 0);
    MV_CHECK(xp.IntoLevel() == 60 && xp.LevelSize() == 100);
    MV_CHECK(xp.Add(40) == 1);
    MV_CHECK(xp.Level() == 2 && xp.IntoLevel() == 0);
    MV_CHECK(xp.Add(-1000) == 0);
    MV_CHECK(xp.Add(experience::TotalForLevel(10) - xp.Total()) == 8);
    MV_CHECK(xp.Level() == 10);

    MV_CHECK(xp.Add(INT64_MAX) == experience::kMaxLevel - 10);
    MV_CHECK(xp.IsMaxLevel());
    MV_CHECK(xp.Total() == experience::TotalForLevel(experience::kMaxLevel));
    MV_CHECK(xp.Add(1000) == 0);
    MV_CHECK(xp.Progress() == 1.0f);
}
