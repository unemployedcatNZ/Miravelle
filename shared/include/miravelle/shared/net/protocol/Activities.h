#pragma once

// Talking, gathering, crafting and examining.

#include "miravelle/shared/game/QuestProgress.h"

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace mv::net {

struct AbandonQuest {
    std::string quest;
};

std::vector<std::uint8_t> Encode(const AbandonQuest& m);
bool Decode(std::span<const std::uint8_t> data, AbandonQuest& m);

struct FinishTalk {
    std::string npc;
};

struct StartChop {
    std::uint32_t tree = 0;
};

struct StopChop {};
struct StartSmelt {};
struct StopSmelt {};
std::vector<std::uint8_t> Encode(const StartSmelt& m);
std::vector<std::uint8_t> Encode(const StopSmelt& m);
bool Decode(std::span<const std::uint8_t> data, StartSmelt& m);
bool Decode(std::span<const std::uint8_t> data, StopSmelt& m);

struct StartFish {};
struct StopFish {};
std::vector<std::uint8_t> Encode(const StartFish& m);
std::vector<std::uint8_t> Encode(const StopFish& m);
bool Decode(std::span<const std::uint8_t> data, StartFish& m);
bool Decode(std::span<const std::uint8_t> data, StopFish& m);

struct StartCook {};
struct StopCook {};
std::vector<std::uint8_t> Encode(const StartCook& m);
std::vector<std::uint8_t> Encode(const StopCook& m);
bool Decode(std::span<const std::uint8_t> data, StartCook& m);
bool Decode(std::span<const std::uint8_t> data, StopCook& m);

struct ExamineThing {
    std::string id;
};

std::vector<std::uint8_t> Encode(const ExamineThing& m);
bool Decode(std::span<const std::uint8_t> data, ExamineThing& m);

std::vector<std::uint8_t> Encode(const FinishTalk& m);
std::vector<std::uint8_t> Encode(const StartChop& m);
std::vector<std::uint8_t> Encode(const StopChop& m);
bool Decode(std::span<const std::uint8_t> data, FinishTalk& m);
bool Decode(std::span<const std::uint8_t> data, StartChop& m);
bool Decode(std::span<const std::uint8_t> data, StopChop& m);

} // namespace mv::net
