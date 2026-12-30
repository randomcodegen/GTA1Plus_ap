#pragma once

#include "pois.h"

#include <string>
#include <vector>

// archipelago client
namespace ap
{
    constexpr const char* kGame = "Grand Theft Auto";
    constexpr long long kItemBase = 19970000, kLocationBase = 19970000;   // must match the AP world

    // basePath = path of the .asi
    // GTA1Plus_ap.ini keeps the last server and slot
    void Init(const wchar_t* basePath);

    void Tick();   // game thread, every frame

    int LevelGate(int section, bool start); // gta1::SetLevelGate
    bool MissionGate(int obj, bool tell);   // gta1::SetMissionGate: mission_lock of a start (-1 = any), tell = show why

    int StartLocked(int obj);   // gta1::SetStartLock: progressive and per_mission, start trigger obj waits for its unlock:
                                // label its process goes on at, -1 = it ends, 0 = open

    void EnterCarPressed(); // game thread: player pressed the enter/exit car key
    void ReleaseLocks();    // game thread: unlocks all cars, kill frenzies and mission spots locked by AP, before a save or load

    const std::vector<pois::Poi>& Checks();   // game thread: open crate checks of the running level

    void LevelEnded();              // game thread: the script ran END (the player took the level exit)
    void MissionPassed(int line);   // game thread: the script ran the MISSION_END on this line
    void FrenzyPassed(int line);    // game thread: the kill frenzy of the FRENZY_CHECK on this line passed

    // Deploy key 0..7 (pistol, machine gun, rocket launcher, flamethrower, armour, jail card, bribe, extra life):
    // now = queue that stock item for Tick. 
    // false = not connected, the key belongs to the game. (any thread)
    bool Deploy(int key, bool now);

    void Command(const std::wstring& line);
    std::vector<std::wstring> Complete(const std::wstring& input);
    std::wstring Status();   // one line for the console header
    // Save subfolder of the seed, team and slot last connected to this session, e.g. L"\\AP_123_0_1", else L""
    // (any thread)
    std::wstring SaveFolder();
}
