#include "miravelle/shared/game/Content.h"

#include "ContentReader.h"

#include <nlohmann/json.hpp>

// Reads a creature from its file.
namespace mv::game {

bool KnownCreatureModel(const std::string& model) { return model == "pig" || model == "goblin" || model == "dark_wizard" || model == "knight" || model == "zombie" || model == "skeleton" || model == "rogue" || model == "acolyte" || model == "vampire" || model == "ghost" || model == "oathbroken" || model == "minstrel"; }

bool ParseCreature(const std::string& text, const std::string& file, CreatureDef& c, std::vector<std::string>& errors)
{
    Reader r(file, errors);
    r.Begin();
    json o;
    if (!Parse(text, r, o)) return false;
    if (!r.Object(o, "", {"id", "name", "model", "level", "health", "damage", "attackSeconds", "temper", "aggroRange", "walkSpeed",
            "runSpeed", "xp", "respawnSeconds", "loot", "scale", "deathWords", "oneAtATime", "spares"})) {
        return false;
    }
    c = {};
    c.id = r.String(o, "", "id", true);
    c.name = r.String(o, "", "name", true);
    c.model = r.String(o, "", "model", true);
    if (!c.model.empty() && !KnownCreatureModel(c.model)) r.Error("model", "\"" + c.model + "\" isn't a model the game can draw (use pig, goblin, dark_wizard, knight, zombie, skeleton, rogue, acolyte, vampire, ghost, oathbroken or minstrel)");
    c.level = static_cast<int>(r.Number(o, "", "level", 1, 1, 1000));
    c.health = static_cast<int>(r.Number(o, "", "health", 10, 1, 1'000'000));
    if (!o.contains("damage")) {
        r.Error("damage", "is missing (for example [1, 2]: the least and most it hits for)");
    } else if (!o["damage"].is_array() || o["damage"].size() != 2 || !o["damage"][0].is_number_integer() || !o["damage"][1].is_number_integer()) {
        r.Error("damage", "should be two whole numbers, the least and most it hits for, like [1, 2]");
    } else {
        c.damageMin = o["damage"][0].get<int>();
        c.damageMax = o["damage"][1].get<int>();
        if (c.damageMin < 0 || c.damageMax < c.damageMin) r.Error("damage", "the second number should be at least the first, and neither below 0");
    }
    c.attackSeconds = r.Decimal(o, "", "attackSeconds", 2.4f, 0.5f, 30.0f);
    const std::string temper = o.contains("temper") ? r.String(o, "", "temper", true) : "defensive";
    if (temper == "passive") c.temper = CreatureDef::Temper::Passive;
    else if (temper == "defensive") c.temper = CreatureDef::Temper::Defensive;
    else if (temper == "hostile") c.temper = CreatureDef::Temper::Hostile;
    else if (!temper.empty()) r.Error("temper", "\"" + temper + "\" isn't a temper (use passive, defensive or hostile)");
    c.aggroRange = r.Decimal(o, "", "aggroRange", 6.0f, 0.0f, 50.0f);
    c.walkSpeed = r.Decimal(o, "", "walkSpeed", 0.7f, 0.1f, 10.0f);
    c.runSpeed = r.Decimal(o, "", "runSpeed", 3.0f, 0.1f, 20.0f);
    c.xp = r.Number(o, "", "xp", 0, 0, 100'000'000);
    c.respawnSeconds = r.Decimal(o, "", "respawnSeconds", 30.0f, 1.0f, 86400.0f);
    c.scale = r.Decimal(o, "", "scale", 1.0f, 0.2f, 5.0f);
    if (o.contains("deathWords")) c.deathWords = r.String(o, "", "deathWords", false);
    if (o.contains("spares")) {
        if (o["spares"].is_boolean()) c.spares = o["spares"].get<bool>();
        else r.Error("spares", "should be true or false");
    }
    if (o.contains("oneAtATime")) {
        if (o["oneAtATime"].is_boolean()) c.oneAtATime = o["oneAtATime"].get<bool>();
        else r.Error("oneAtATime", "should be true or false");
    }
    if (o.contains("loot")) {
        if (!o["loot"].is_array()) {
            r.Error("loot", "should be a list [ ... ]");
        } else {
            for (std::size_t i = 0; i < o["loot"].size(); ++i) {
                const std::string p = "loot[" + std::to_string(i) + "]";
                const json& j = o["loot"][i];
                if (!r.Object(j, p, {"item", "count", "countMax", "chance"})) continue;
                LootDrop drop;
                drop.item = r.String(j, p, "item", true);
                drop.count = static_cast<int>(r.Number(j, p, "count", 1, 1, 1000));
                drop.countMax = static_cast<int>(r.Number(j, p, "countMax", 0, 0, 100000));
                if (drop.countMax != 0 && drop.countMax < drop.count) r.Error(p + ".countMax", "should be at least count");
                drop.chance = static_cast<int>(r.Number(j, p, "chance", 100, 1, 100));
                c.loot.push_back(std::move(drop));
            }
        }
    }
    return r.Ok();
}

} // namespace mv::game
