#pragma once

#include <tuple>
#include <utility>
#include <vector>

// Orte für die Karte (Lackierereien, Bombenläden, Autokräne) aus dem Missionsskript des laufenden Levels, dazu die
// Abstellplätze der Hubschrauber und die Stellen, an denen gerade eine Mission beginnen kann
namespace pois
{
    enum class Kind { Spray, BombShop, Crane, Heli, Phone, CarMission, Frenzy, Prize, CheckMission, CheckCrate, CheckFrenzy, Count };   // Check*: ap::Checks

    struct Poi
    {
        Kind kind;
        float x, y;   // Blockkoordinaten (Mitte)
        int obj = -1, count = 0;   // mission starts: first phone or CARTRIGGER line and how many (mission_lock)
    };

    // Orte des laufenden Levels; wird beim ersten Aufruf nach einem Levelstart eingelesen (Spiel-Thread)
    const std::vector<Poi>& Current();

    // Missionsstarts, die gerade offen sind: Telefone der Auftraggeber (Phone), abgestellte Autos mit Auftrag
    // (CarMission) und bei level >= 2 Kill Frenzies (Frenzy). Erledigte und gerade gesperrte fehlen. Spiel-Thread.
    const std::vector<Poi>& Missions(int level);

    // POWERUP object lines of the running level's script on block (x, y)
    std::vector<int> PowerupsAt(int x, int y);

    // mission and kill frenzy starts that can trigger now,
    // kill frenzies with the script index of their FRENZY_CHECK (else -1)
    const std::vector<std::pair<int, Poi>>& Starts();

    // Belohnungskiste nach einer geschafften Kill Frenzy, die gerade steht und auf Abholung wartet (Vice City: "COLLECT
    // YOUR PRIZE ..." mit Frist). Spiel-Thread.
    bool Prize(float& x, float& y);

    // booth phones of the running level: first phone object line, count
    std::vector<std::pair<int, int>> PhoneGroups();

    // kill frenzy starts of the running level:
    // trigger object line, car object line (-1 = none), script index of its FRENZY_CHECK (-1 = unknown)
    std::vector<std::tuple<int, int, int>> FrenzyStarts();

    // mission cars of the running level:
    // trigger object line, car object line
    std::vector<std::pair<int, int>> CarMissions();

    // logs mission cars whose trigger fires (getting in starts their job), to map starts to missions
    void LogStarts();

    // section of the running level in mission.ini ([1] Liberty City 1 ...), 0 = unknown
    int Section();
}
