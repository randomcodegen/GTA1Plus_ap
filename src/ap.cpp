#include "ap.h"

#include "console.h"
#include "gta1.h"
#include "log.h"
#include "overlay.h"
#include "pois.h"

#include <windows.h>

#include <Archipelago.h>
#include <json/json.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cwctype>
#include <map>
#include <mutex>
#include <random>
#include <set>
#include <tuple>

namespace ap {
namespace {
// colors as in the Archipelago text client
constexpr uint32_t kOwnPlayer = 0xEE00EE, kOtherPlayer = 0xFAFAD2,
                   kLocation = 0x00FF7F, kEntrance = 0x6495ED,
                   kProgression = 0xAF99EF, kUseful = 0x6D8BE8,
                   kTrap = 0xFA8072, kFiller = 0x00EEEE;

const wchar_t *const kCommands[] = {L"/connect",   L"/disconnect", L"/help",
                                    L"/inventory", L"/password",   L"/port",
                                    L"/server",    L"/slot",       L"/status"};
const wchar_t *const kServerCommands[] = {
    L"!help",      L"!hint",    L"!hint_location", L"!players", L"!status",
    L"!remaining", L"!missing", L"!checked",       L"!release", L"!collect",
    L"!countdown", L"!alias",   L"!options"};

std::wstring g_ini;
std::mutex g_mutex; // guards everything below (console thread and poll thread)
std::wstring g_server, g_slot, g_password;
std::set<int64_t> g_roomLocations;
std::wstring g_seed, g_saveFolder; // seed from RoomInfo, used for saves
int g_missionsPerLevel = 5, g_levelsToComplete = 6,
    g_missionLock = 0; // slot data
bool g_progressDirty =
    false; // checks changed: Tick looks at Level Complete and the goal
bool g_deathPending = false; // DeathLink from another player, applied in Tick
std::string g_deathFrom;
std::set<int64_t>
    g_checked; // done: sent in this session or known to the server already
std::vector<int64_t> g_items;               // received items
std::map<int64_t, int64_t> g_districtLocks; // district_lock: location id ->
                                            // item that opens it (slot data)
struct Unlock {
  int64_t item = 0;
  int count = 1;
}; // what opens a mission: that many of the item

// mission_lock 2 (progressive) and 3 (per_mission) lock each mission on its own:
std::map<int, std::map<int, Unlock>>
    g_missionUnlocks; // section -> start line -> unlock
std::map<int, std::vector<gta1::Storyline>>
    g_storylines; // San Andreas storylines per section
std::vector<std::pair<int, int>> g_secondPhones; // slot data "second_phones"
std::map<int, std::map<int, int>>
    g_lockedStartGoesOn; // slot data "locked_start_goes_on": section -> start -> label
std::map<int, std::map<int, Unlock>>
    g_storyUnlocks; // section -> MISSION_END line of a storyline mission -> unlock
std::map<int, std::map<int, std::vector<int>>>
    g_startMissions; // section -> start line -> MISSION_END lines of its missions
int g_storyRunning = -1;
unsigned g_slotLoads = 0; // slot data received (SetStorylines again)
std::string g_invKeyNext; // data storage key of the inventory, set on Connected
bool g_invReload = false;
std::atomic<bool> g_wrongRoom{false}; // the server runs another seed or slot than this game started with -> disconnecting
std::atomic<bool> g_roomReady{
    false}; // Connected handler ran

// Inventory (game thread): received crate items wait in stock until needed.
// saved in data storage as {"counted": received items already stocked, "stock": {item id: count}}.
// weapons have one entry each: base + type * 1000 -> ammo of all received packs
enum class Inv { Off, Load, Loading, Ready };
Inv g_inv = Inv::Off;
std::string g_invKey, g_invRaw;
AP_GetServerDataRequest g_invRequest;
size_t g_counted = 0;
std::map<int64_t, int> g_stock;
std::atomic<int> g_deploy{0};         // crate type a deploy key asked for
std::atomic<bool> g_listStock{false}; // /inventory asked

// map block (x, y) -> object number of its crate in mission.ini
std::map<std::pair<int, int>, int> g_crateObj;
// value of gta1::LevelLoads() when g_crateObj was filled, to notice a new level
unsigned g_crateLevel = ~0u;

// Location id, same as in the apworld (locations.py)
// line: object number of a crate, kMissionOffset or kFrenzyOffset + script line
// of a mission/kill frenzy/kCompleteLine
int64_t LocationId(int section, int line) {
  return kLocationBase + section * 100000LL + line;
}
constexpr int kMissionOffset = 50000, kFrenzyOffset = 60000,
              kCompleteLine = 99999;
constexpr int kSections[] = {1, 2, 102, 103, 202, 203};
constexpr int kMissionKeyItem = 7; // + level index, items.py order
constexpr int kCashItem = 6;       // items.py "Cash"

// district_lock: the item an open check still waits for (0 = none)
int64_t DistrictNeedLocked(int64_t id) {
  const auto it = g_districtLocks.find(id);
  if (it == g_districtLocks.end() || g_checked.count(id) ||
      std::count(g_items.begin(), g_items.end(), it->second))
    return 0;
  return it->second;
}

int64_t DistrictNeed(int64_t id) {
  std::lock_guard<std::mutex> lock(g_mutex);
  return DistrictNeedLocked(id);
}

void TellLocked(int64_t item, int more = 0);
int64_t FrenzyCrateNeed(int x, int y);

// loc id of a crate with this object line (-1: placed by a save, found by its block)
// if it is an open check in this room, else 0 (a normal crate)
int64_t CrateId(int obj, int x, int y) {
  const int section = pois::Section();
  if (!section)
    return 0;
  const std::vector<int> lines =
      obj >= 0 ? std::vector<int>{obj} : pois::PowerupsAt(x, y);
  std::lock_guard<std::mutex> lock(g_mutex);
  for (int line : lines) {
    const int64_t id = LocationId(section, line);
    if (g_roomLocations.count(id) && !g_checked.count(id))
      return id;
  }
  return 0;
}

int64_t CrateLocation(int x, int y) {
  const auto it = g_crateObj.find({x, y});
  return it == g_crateObj.end() ? 0 : CrateId(it->second, x, y);
}

void CratePlaced(int obj, int type, int amount, int x, int y) {
  if (g_crateLevel != gta1::LevelLoads()) {
    g_crateObj.clear();
    g_crateLevel = gta1::LevelLoads();
  }
  if (obj >= 0 ||
      !g_crateObj.count(
          {x, y})) // a save's crate keeps the line POWERUP_ON gave it
    g_crateObj[{x, y}] = obj;
  LOG("AP crate: placed obj %d type %d amount %d at %d,%d section %d", obj,
      type, amount, x, y, pois::Section());
}

// can the player pick up this crate item?
// 1: yes
// -1: no, its district is locked
// 0: not a check, vanilla item behaviour
int CrateClaim(int x, int y) {
  const int64_t id = CrateLocation(x, y);
  if (const int64_t need = id ? DistrictNeed(id) : FrenzyCrateNeed(x, y)) {
    TellLocked(need);
    return -1;
  }
  return id ? 1 : 0;
}

bool CratePicked(int player, int type, int amount, int x, int y) {
  if (player != gta1::LocalPlayerIndex())
    return false;
  const int64_t id = CrateLocation(x, y);
  LOG("AP crate: picked type %d amount %d at %d,%d, location %lld", type,
      amount, x, y, id);
  if (!id)
    return false;
  {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_checked.insert(id);
  }
  if (AP_IsInit() &&
      AP_GetConnectionStatus() == AP_ConnectionStatus::Authenticated)
    AP_SendItem(id); // the server's reply pops up and names what the crate held
  else
    gta1::ShowPickupMessage(L"Archipelago check");
  return true;
}
std::vector<std::wstring> g_itemNames,
    g_locationNames; // completion, filled on demand
std::string g_refused;
std::string g_roomSeed,
    g_lastSeed; // seed_name of this game's room (AP_SetRequiredSeed)
bool g_otherSeed = false; // the last room runs another seed

std::wstring Wide(const std::string &s) {
  if (s.empty())
    return {};
  const int n =
      MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
  std::wstring w(n, L'\0');
  MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), w.data(), n);
  return w;
}

std::string Utf8(const std::wstring &w) {
  if (w.empty())
    return {};
  const int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(),
                                    nullptr, 0, nullptr, nullptr);
  std::string s(n, '\0');
  WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), s.data(), n, nullptr,
                      nullptr);
  return s;
}

std::wstring Trim(const std::wstring &s) {
  const size_t a = s.find_first_not_of(L' '), b = s.find_last_not_of(L' ');
  return a == std::wstring::npos ? std::wstring() : s.substr(a, b - a + 1);
}

std::wstring Lower(std::wstring s) {
  for (wchar_t &c : s)
    c = (wchar_t)towlower(c);
  return s;
}

std::wstring ReadSetting(const wchar_t *key) {
  wchar_t buf[512] = {};
  GetPrivateProfileStringW(L"Archipelago", key, L"", buf, 512, g_ini.c_str());
  return buf;
}

void Print(const std::wstring &text, uint32_t rgb = console::kText) {
  console::Print(text, rgb);
  LOG("AP: %s", Utf8(text).c_str());
}

uint32_t PartColor(const AP_MessagePart &p) {
  switch (p.type) {
  case AP_PlayerText:
    return p.player == AP_GetPlayerID() ? kOwnPlayer : kOtherPlayer;
  case AP_LocationText:
    return kLocation;
  case AP_EntranceText:
    return kEntrance;
  case AP_ItemText:
    return p.flags & 1   ? kProgression
           : p.flags & 2 ? kUseful
           : p.flags & 4 ? kTrap
                         : kFiller;
  default:
    return console::kText;
  }
}

void PrintMessage(const AP_Message &m) {
  console::Line line;
  for (const AP_MessagePart &p : m.messageParts)
    line.push_back({Wide(p.text), PartColor(p)});
  if (line.empty())
    line.push_back({Wide(m.text), console::kText});
  if (gta1::InGame() && !overlay::ConsoleOpen())
    console::Popup(line);
  console::Print(std::move(line));
  LOG("AP: %s", m.text.c_str());
}

const char *StatusName(AP_ConnectionStatus s) {
  switch (s) {
  case AP_ConnectionStatus::Connected:
    return "connected";
  case AP_ConnectionStatus::Authenticated:
    return "authenticated";
  case AP_ConnectionStatus::ConnectionRefused:
    return "refused";
  default:
    return "disconnected";
  }
}

void Connect();
void Notify(const std::wstring &text, uint32_t rgb);

// Work through APCpp queues (connection, chat and item messages)
DWORD WINAPI PollThread(void *autoConnect) {
  if (autoConnect)
    Connect();
  AP_ConnectionStatus last = AP_ConnectionStatus::Disconnected;
  for (;;) {
    while (AP_Message *m = AP_PopLatestMessage()) {
      PrintMessage(*m);
      AP_FreeMessage(m);
    }
    const AP_ConnectionStatus now = AP_IsInit()
                                        ? AP_GetConnectionStatus()
                                        : AP_ConnectionStatus::Disconnected;
    if (now == AP_ConnectionStatus::Authenticated && !g_roomReady) {
      Sleep(10);
      continue;
    }
    if (now == AP_ConnectionStatus::Authenticated && g_wrongRoom) {
      AP_Shutdown(); // outside g_mutex: the packet callback takes it
      Notify(L"Disconnected: the server runs another seed or slot. Restart the "
             L"game to play it.",
             console::kError);
      last = AP_ConnectionStatus::Disconnected;
      continue;
    }
    if (now != last) {
      LOG("AP: %s -> %s", StatusName(last), StatusName(now));
      std::lock_guard<std::mutex> lock(g_mutex);
      if (now == AP_ConnectionStatus::Authenticated) {
        console::Print(L"Connected as " + g_slot + L".", console::kGood);
        if (!g_checked.empty())
          AP_SendItem(g_checked);
      } else if (now == AP_ConnectionStatus::ConnectionRefused && g_otherSeed)
        console::Print(L"Not connected: the server runs another seed than this "
                       L"game. Restart the game to play it.",
                       console::kError);
      else if (now == AP_ConnectionStatus::ConnectionRefused)
        console::Print(
            L"Connection refused: " +
                Wide(g_refused.empty() ? AP_GetConnectionError() : g_refused) +
                L". Check /slot and /password.",
            console::kError);
      else if (now == AP_ConnectionStatus::Disconnected &&
               last == AP_ConnectionStatus::Authenticated)
        console::Print(L"Lost the connection, reconnecting.", console::kError);
      last = now;
    }
    Sleep(100);
  }
}

void OnPacket(std::string packet) {
  Json::Value data;
  if (!Json::Reader().parse(packet, data) || !data.isArray() || data.empty())
    return;
  const Json::Value &msg = data[0];
  const std::string cmd = msg["cmd"].asString();
  std::lock_guard<std::mutex> lock(g_mutex);
  if (g_wrongRoom && cmd != "RoomInfo" && cmd != "Connected")
    return;
  if (cmd == "ReceivedItems") {
    // index 0 = the whole list (on connect and sync), else the items after it
    const size_t index = msg["index"].asUInt();
    if (index == 0)
      g_items.clear();
    if (index != g_items.size()) {
      LOG("AP: items from index %u, have %u, ignored until the next full list",
          (unsigned)index, (unsigned)g_items.size());
      return;
    }
    for (const Json::Value &item : msg["items"])
      g_items.push_back(item["item"].asInt64());
  } else if (cmd == "RoomInfo") // starts every connection
  {
    g_roomReady = false;
    g_lastSeed = msg["seed_name"].asString();
    g_otherSeed = !g_roomSeed.empty() &&
                  g_lastSeed != g_roomSeed; // APCpp does not log in
    g_seed.clear();
    for (wchar_t c : Wide(msg["seed_name"].asString()))
      if (iswalnum(c) || c == L'-' || c == L'_') // a folder name
        g_seed += c;
  } else if (cmd == "Connected") {
    // the first room ties this game to its saves and checks until a restart
    const std::wstring folder = L"\\AP_" + g_seed + L"_" +
                                std::to_wstring(msg["team"].asInt()) + L"_" +
                                std::to_wstring(msg["slot"].asInt());
    g_wrongRoom = !g_saveFolder.empty() && folder != g_saveFolder;
    g_roomReady = true;
    if (g_wrongRoom)
      return;
    g_saveFolder = folder;
    g_roomSeed = g_lastSeed;
    AP_SetRequiredSeed(g_roomSeed.c_str()); // also for APCpp's own reconnects
    g_invKeyNext = "GTA1_" + std::to_string(msg["team"].asInt()) + "_" +
                   std::to_string(msg["slot"].asInt()) + "_inventory";
    g_invReload = true;
    g_roomLocations.clear();
    for (const char *key : {"checked_locations", "missing_locations"})
      for (const Json::Value &id : msg[key])
        if (id.isInt64())
          g_roomLocations.insert(id.asInt64());
    for (const Json::Value &id : msg["checked_locations"])
      g_checked.insert(id.asInt64());
    const Json::Value &slot = msg["slot_data"];
    g_missionsPerLevel = slot.get("missions_per_level", 5).asInt();
    g_levelsToComplete = slot.get("levels_to_complete", 6).asInt();
    g_missionLock = slot.get("mission_lock", 0).asInt();
    g_districtLocks.clear();
    g_missionUnlocks.clear();
    const Json::Value &unlocks = slot["mission_unlocks"];
    for (const std::string &section : unlocks.getMemberNames())
      for (const std::string &line : unlocks[section].getMemberNames())
        g_missionUnlocks[std::stoi(section)][std::stoi(line)] = {
            unlocks[section][line][0].asInt64(),
            unlocks[section][line][1].asInt()};
    g_storylines.clear();
    g_storyUnlocks.clear();
    g_startMissions.clear();
    const Json::Value &starts = slot["start_missions"];
    for (const std::string &section : starts.getMemberNames())
      for (const std::string &line : starts[section].getMemberNames())
        for (const Json::Value &end : starts[section][line])
          g_startMissions[std::stoi(section)][std::stoi(line)].push_back(end.asInt());
    g_storyRunning = slot.get("storyline_running", -1).asInt();
    const Json::Value &stories = slot["storylines"];
    for (const std::string &section : stories.getMemberNames())
      for (const Json::Value &row : stories[section]) {
        gta1::Storyline line;
        line.phone = row[0].asInt();
        line.taken = row[1].asInt();
        for (const Json::Value &v : row[2])
          line.ends.push_back(v.asInt());
        for (const Json::Value &v : row[3])
          line.starts.push_back(v.asInt());
        line.after = row[4].asInt();
        for (const Json::Value &v : row[5])
          line.also.emplace_back(v[0].asInt(), v[1].asInt());
        g_storylines[std::stoi(section)].push_back(line);
      }
    g_lockedStartGoesOn.clear();
    const Json::Value &goesOn = slot["locked_start_goes_on"];
    for (const std::string &section : goesOn.getMemberNames())
      for (const std::string &start : goesOn[section].getMemberNames())
        g_lockedStartGoesOn[std::stoi(section)][std::stoi(start)] =
            goesOn[section][start].asInt();
    g_secondPhones.clear();
    for (const Json::Value &v : slot["second_phones"])
      g_secondPhones.emplace_back(v[0].asInt(), v[1].asInt());
    gta1::SetOpenAtStart(g_missionLock >= 2
                             ? g_secondPhones
                             : std::vector<std::pair<int, int>>());
    const Json::Value &storyItems = slot["story_unlocks"];
    for (const std::string &section : storyItems.getMemberNames())
      for (const std::string &end : storyItems[section].getMemberNames())
        g_storyUnlocks[std::stoi(section)][std::stoi(end)] = {
            storyItems[section][end][0].asInt64(),
            storyItems[section][end][1].asInt()};
    ++g_slotLoads;
    const Json::Value &locks = slot["district_locks"];
    for (const std::string &key : locks.getMemberNames())
      g_districtLocks[std::stoll(key)] = locks[key].asInt64();
    g_progressDirty = true;
    g_itemNames.clear();
    g_locationNames.clear();
    g_refused.clear();
  } else if (cmd ==
             "RoomUpdate") // checks done elsewhere, e.g. by a collect
  {
    for (const Json::Value &id : msg["checked_locations"])
      g_checked.insert(id.asInt64());
    g_progressDirty = true;
  } else if (cmd == "ConnectionRefused") {
    g_refused.clear();
    for (const Json::Value &e : msg["errors"])
      g_refused += (g_refused.empty() ? "" : ", ") + e.asString();
  }
}

void Connect() {
  std::wstring server, slot, password;
  std::string seed;
  {
    std::lock_guard<std::mutex> lock(g_mutex);
    server = g_server;
    slot = g_slot;
    password = g_password;
    seed = g_roomSeed;
  }
  if (server.empty() || slot.empty()) {
    Print(L"Set the address with /server and your slot name with /slot first.",
          console::kError);
    return;
  }
  if (AP_IsInit())
    AP_Shutdown();
  AP_Init(Utf8(server).c_str(), kGame, Utf8(slot).c_str(),
          Utf8(password).c_str());
  AP_SetRichMessageParts(true);
  AP_SetNativePacketCallback(&OnPacket);
  AP_SetRequiredSeed(seed.c_str());
  AP_SetDeathLinkSupported(
      true); // active only if the slot's death_link option is on
  AP_SetDeathLinkRecvCallback([](std::string source, std::string) {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_deathPending = true;
    g_deathFrom = source;
  });
  AP_Start();
  WritePrivateProfileStringW(L"Archipelago", L"Server", server.c_str(),
                             g_ini.c_str());
  WritePrivateProfileStringW(L"Archipelago", L"Slot", slot.c_str(),
                             g_ini.c_str());
  Print(L"Connecting to " + server + L" as " + slot + L"...", console::kDim);
}

void Help() {
  Print(
      L"/server <address:port>   Archipelago server, e.g. archipelago.gg:38281",
      console::kDim);
  Print(L"/port <port>   change only the port of the server", console::kDim);
  Print(L"/slot <name>   your slot name", console::kDim);
  Print(L"/password <password>   room password (not saved)", console::kDim);
  Print(L"/connect   connect with these settings, /disconnect to stop",
        console::kDim);
  Print(L"/status   connection and settings", console::kDim);
  Print(L"/inventory   items waiting in your stock. Keys 1-8 use one now "
        L"([Keys] in GTA1Plus.ini).",
        console::kDim);
  Print(L"Anything else is sent as chat, e.g. !hint <item>. Tab completes, "
        L"Up/Down for history.",
        console::kDim);
}

// tab completion: all names that start with the typed text.
// if there are none, all names that contain it.
std::vector<std::wstring> Match(const std::wstring &prefix,
                                const std::wstring &typed,
                                const std::vector<std::wstring> &names) {
  const std::wstring t = Lower(typed);
  std::vector<std::wstring> starts, contains;
  for (const std::wstring &n : names) {
    const size_t at = Lower(n).find(t);
    if (at == 0)
      starts.push_back(prefix + n);
    else if (at != std::wstring::npos)
      contains.push_back(prefix + n);
  }
  return starts.empty() ? contains : starts;
}

std::vector<std::wstring> Names(bool items) {
  if (AP_GetConnectionStatus() != AP_ConnectionStatus::Authenticated)
    return {};
  std::lock_guard<std::mutex> lock(g_mutex);
  std::vector<std::wstring> &out = items ? g_itemNames : g_locationNames;
  if (out.empty()) {
    auto add = [&](const std::string &name, const char *unknown) {
      if (!name.empty() && name.rfind(unknown, 0) != 0)
        out.push_back(Wide(name));
    };
    if (items)
      for (int64_t id = kItemBase; id < kItemBase + 1000; ++id)
        add(AP_GetItemName(id), "Unknown Item");
    else
      for (int64_t id : g_roomLocations)
        add(AP_GetLocationName(id), "Unknown Location");
    std::sort(out.begin(), out.end());
  }
  return out;
}
} // namespace

void Init(const wchar_t *basePath) {
  g_ini = std::wstring(basePath) + L"_ap.ini";
  g_server = ReadSetting(L"Server");
  g_slot = ReadSetting(L"Slot");
  console::SetHandlers(&Command, &Complete);
  gta1::WatchCrates(&CratePlaced, &CratePicked, &CrateClaim);
  console::Print(L"Archipelago console. /help lists the commands.",
                 console::kDim);
  // connects from the thread
  void *autoConnect = (void *)(uintptr_t)(!g_server.empty() && !g_slot.empty());
  if (HANDLE t = CreateThread(nullptr, 0, PollThread, autoConnect, 0, nullptr))
    CloseHandle(t);
}

namespace {
bool IsWeapon(int type) { return type >= 1 && type <= 4; }

// add ammo count etc. to inventory stock
// crate item id = base + type * 1000 + amount (items.py), for multipliers the amount is their level section
void AddStock(int64_t id, int count) {
  const int type = static_cast<int>((id - kItemBase) / 1000),
            amount = static_cast<int>((id - kItemBase) % 1000);
  if (IsWeapon(type) && amount) {
    id -= amount;
    count *= amount;
  }
  g_stock[id] += count;
}

void SaveInventory() {
  Json::Value v;
  v["counted"] = static_cast<Json::UInt64>(g_counted);
  v["stock"] = Json::objectValue;
  for (const auto &[id, count] : g_stock)
    v["stock"][std::to_string(id)] = count;
  std::string value = Json::FastWriter().write(v), empty = "{}";
  AP_SetServerDataRequest r;
  r.key = g_invKey;
  r.operations = {{"replace", &value}};
  r.default_value = &empty;
  r.type = AP_DataType::Raw;
  r.want_reply = false;
  AP_SetServerData(&r);
}

bool Online() {
  return g_roomReady && !g_wrongRoom && AP_IsInit() &&
         AP_GetConnectionStatus() == AP_ConnectionStatus::Authenticated;
}

void Notify(const std::wstring &text, uint32_t rgb) {
  if (gta1::InGame() && !overlay::ConsoleOpen())
    console::Popup({{text, rgb}});
  Print(text, rgb);
}

std::wstring ItemName(int64_t id) { return Wide(AP_GetItemName(id)); }

void TellLocked(int64_t item,
                int more) // more: how many are missing, 0 = one is enough
{
  static DWORD s_told =
      0; // asked every frame while the player stands at a locked check
  if (GetTickCount() - s_told <= 5000)
    return;
  s_told = GetTickCount();
  const std::wstring text = L"Locked. You need " +
                            (more ? std::to_wstring(more) + L" more " : L"") +
                            ItemName(item) + L".";
  console::Popup({{text, console::kError}});
  Print(text, console::kError);
}

const int kDeployTypes[8] = {1, 2, 3, 4, 10, 12, 9, 13};
const wchar_t *const kDeployNames[8] = {
    L"Pistol", L"Machine Gun",          L"Rocket Launcher", L"Flamethrower",
    L"Armour", L"Get Out of Jail Free", L"Bribe",           L"Extra Life"};

constexpr int kMaxAmmo = 99;

// why using this item now would do nothing, null if it helps.
// the maximums are the ones the game checks at a crate (GTA.exe 0x40C0EF)
const wchar_t *Useless(int type, const gta1::PlayerStock &st) {
  switch (type) {
  case 1:
  case 2:
  case 3:
  case 4:
    return st.ammo[type - 1] >= kMaxAmmo ? L"Ammo is full." : nullptr;
  case 9:
    return st.wanted <= 0 ? L"No wanted level." : nullptr;
  case 10:
    return st.armor >= 3 ? L"Armour is full." : nullptr;
  case 12:
    return st.jailCard ? L"You already have one." : nullptr;
  }
  return nullptr;
}

// auto-deploy weapons when low, armour when used up, jail card when none, extra life on the last life,
// bribe when two cops or more, a multiplier in its own level
bool Needed(int type, int amount, const gta1::PlayerStock &st) {
  constexpr int kLowAmmo = 10;
  switch (type) {
  case 1:
  case 2:
  case 3:
  case 4:
    return st.ammo[type - 1] <= kLowAmmo;
  case 9:
    return st.wanted >= 2;
  case 10:
    return st.armor <= 0;
  case 12:
    return st.jailCard == 0;
  case 13:
    return st.lives <= 1;
  case 11:
    return amount == pois::Section();
  default:
    return true;
  }
}
} // namespace

namespace {
ptrdiff_t MissionCount(const std::set<int64_t> &ids, int section) {
  return std::distance(ids.lower_bound(LocationId(section, kMissionOffset)),
                       ids.lower_bound(LocationId(section, kFrenzyOffset)));
}

// the level exit opens once X missions of the level are checked
bool ExitOpen(int section) {
  return g_checked.count(LocationId(section, kCompleteLine)) ||
         MissionCount(g_checked, section) >=
             std::min<ptrdiff_t>(g_missionsPerLevel,
                                 MissionCount(g_roomLocations, section));
}
} // namespace

namespace {
void DeathLinkTick() {
  static bool s_wasDead = false;
  static DWORD s_killedAt = 0; // our kill, not sent back
  const bool inLevel = pois::Section() != 0 && gta1::PlayerHealth() >= 0;
  const bool dead = inLevel && gta1::IsPlayerDead();
  if (dead && !s_wasDead) {
    if (!s_killedAt || GetTickCount() - s_killedAt > 3000) {
      LOG("AP: DeathLink sent");
      AP_DeathLinkSend();
    }
    s_killedAt = 0;
  }
  s_wasDead = dead;
  std::string from;
  {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!g_deathPending || (inLevel && dead))
      return; // dying already: wait for the respawn
    g_deathPending = false;
    if (!inLevel)
      return; // not playing: dropped
    from = g_deathFrom;
  }
  LOG("AP: DeathLink from %s", from.c_str());
  s_killedAt = GetTickCount();
  gta1::KillPlayer();
  Notify(Wide(from) + L" died, so did you.", console::kError);
}
} // namespace

namespace {
void CarLockTick();
}

namespace {
// enough of the item received
bool Unlocked(const Unlock &need) {
  return std::count(g_items.begin(), g_items.end(), need.item) >= need.count;
}

// storyline mission <end> of this level may start: unlock received, or none exist
bool StoryUnlocked(int end) {
  std::lock_guard<std::mutex> lock(g_mutex);
  const auto &items = g_storyUnlocks[pois::Section()];
  const auto it = items.find(end);
  return it == items.end() || Unlocked(it->second);
}
} // namespace

void Tick() {
  pois::LogStarts();
  {
    static std::tuple<unsigned, unsigned, bool, int> s_storyFor = {~0u, ~0u,
                                                                   false, -1};
    std::vector<gta1::Storyline> lines;
    int running;
    bool inGame;
    const int section = pois::Section(); // known a little bit after the level load
    {
      std::lock_guard<std::mutex> lock(g_mutex);
      inGame = !g_saveFolder.empty() &&
               g_missionLock >= 2; // only these locks play them out of order
      if (inGame)
        lines = g_storylines[section];
      running = g_storyRunning;
    }
    const std::tuple<unsigned, unsigned, bool, int> now = {
        gta1::LevelLoads(), g_slotLoads, inGame, section};
    if (s_storyFor != now) {
      s_storyFor = now;
      gta1::SetStorylines(lines, running, &StoryUnlocked);
      if (!lines.empty())
        LOG("AP: %d storylines in this level", (int)lines.size());
    }
  }
  CarLockTick();
  { // AP opens the level exit with X missions
    // skips vanilla score requirement
    std::lock_guard<std::mutex> lock(g_mutex);
    const int section = pois::Section();
    gta1::SetLevelExit(g_saveFolder.empty() ? -1
                                            : section && ExitOpen(section));
  }
  if (!AP_IsInit() ||
      AP_GetConnectionStatus() != AP_ConnectionStatus::Authenticated) {
    g_inv = Inv::Off;
    return;
  }
  DeathLinkTick();
  // the goal once enough levels are complete
  bool goal = false;
  {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (g_progressDirty) {
      g_progressDirty = false;
      int levels = 0;
      for (int section : kSections)
        levels += g_checked.count(LocationId(section, kCompleteLine)) != 0;
      goal = levels >= g_levelsToComplete;
    }
  }
  if (goal)
    AP_StoryComplete();

  std::vector<int64_t> fresh;
  {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (g_invReload) {
      g_invReload = false;
      g_invKey = g_invKeyNext;
      g_inv = Inv::Load;
    }
    if (g_inv == Inv::Ready && g_items.size() > g_counted)
      fresh.assign(g_items.begin() + g_counted, g_items.end());
  }
  switch (g_inv) {
  case Inv::Off:
    return;
  case Inv::Load:
    g_invRaw.clear();
    g_invRequest.key = g_invKey;
    g_invRequest.value = &g_invRaw;
    g_invRequest.type = AP_DataType::Raw;
    AP_GetServerData(&g_invRequest);
    g_inv = Inv::Loading;
    return;
  case Inv::Loading: {
    const AP_RequestStatus status =
        g_invRequest.status.load(std::memory_order_acquire);
    if (status == AP_RequestStatus::Error)
      g_inv = Inv::Load;
    if (status != AP_RequestStatus::Done)
      return;
    Json::Value v;
    Json::Reader().parse(g_invRaw, v); // null when the key is new
    g_counted = v.isObject() ? static_cast<size_t>(v["counted"].asUInt64()) : 0;
    g_stock.clear();
    if (v.isObject() && v["stock"].isObject())
      for (const std::string &id : v["stock"].getMemberNames())
        AddStock(std::stoll(id), v["stock"][id].asInt());
    LOG("AP: inventory loaded, %u items counted, %u kinds in stock",
        (unsigned)g_counted, (unsigned)g_stock.size());
    g_inv = Inv::Ready;
    return;
  }
  case Inv::Ready:
    break;
  }
  if (!fresh.empty()) {
    for (int64_t id : fresh)
      if ((id - kItemBase >= 1000 && id - kItemBase < 16000) ||
          id == kItemBase + kCashItem)
        AddStock(id, 1);
    g_counted += fresh.size();
    SaveInventory();
  }

  if (g_listStock.exchange(false)) {
    Print(g_stock.empty() ? L"Your stock is empty." : L"In your stock:",
          console::kDim);
    for (const auto &[id, count] : g_stock) {
      const int type = static_cast<int>((id - kItemBase) / 1000);
      Print(L"  " + (IsWeapon(type)
                         ? kDeployNames[type - 1] + (L" ammo: " + std::to_wstring(count))
                         : ItemName(id) + (count > 1 ? L" x" + std::to_wstring(count) : L"")));
    }
  }

  constexpr DWORD kGap =
      1500; // one item at a time, so each pickup message stays readable
  static DWORD s_last = 0;
  const DWORD now = GetTickCount();
  gta1::PlayerStock st;
  const bool canGive =
      gta1::RunState() == 1 && gta1::LevelSetUp(0) && gta1::GetPlayerStock(st);
  const int key = g_deploy.exchange(0) - 1;
  if (key >= 0 && !canGive)
    Notify(L"Can't use items right now.", console::kError);
  if (!canGive || (key < 0 && now - s_last < kGap))
    return;
  // Cash: 100 to 10000 points each
  if (const auto cash = g_stock.find(kItemBase + kCashItem);
      key < 0 && cash != g_stock.end()) {
    static std::mt19937 s_rng{std::random_device{}()};
    const int points = std::uniform_int_distribution<int>(100, 10000)(s_rng);
    if (gta1::AddScore(points)) {
      LOG("AP: Cash gave %d points", points);
      Notify(L"Cash: +" + std::to_wstring(points) + L" points.",
             console::kGood);
      if (--cash->second <= 0)
        g_stock.erase(cash);
      SaveInventory();
      s_last = now;
      return;
    }
  }
  // a deploy key uses the item right away, unless it would do nothing
  if (key >= 0)
    if (const wchar_t *why = Useless(kDeployTypes[key], st)) {
      Notify(std::wstring(kDeployNames[key]) + L" not used. " + why,
             console::kError);
      return;
    }
  for (auto it = g_stock.begin(); it != g_stock.end(); ++it) {
    const int type = static_cast<int>((it->first - kItemBase) / 1000),
              amount = static_cast<int>((it->first - kItemBase) % 1000);
    if (it->second <= 0 ||
        (key >= 0 ? type != kDeployTypes[key] : !Needed(type, amount, st)))
      continue;
    // weapons: only the ammo that is missing
    const int used = IsWeapon(type)
                         ? std::min(it->second, kMaxAmmo - st.ammo[type - 1])
                         : 1;
    if (!gta1::GiveCrate(type, IsWeapon(type) ? used : type == 11 ? 0 : amount))
      continue;
    const int left = it->second -= used;
    LOG("AP: used %d of item %lld from the inventory, %d left", used, it->first,
        left);
    if (key >= 0)
      Notify(L"Used " +
                 (IsWeapon(type) ? std::to_wstring(used) + L" " +
                                       kDeployNames[key] + L" ammo"
                                 : ItemName(it->first)) +
                 L" from your stock, " + std::to_wstring(left) + L" left.",
             console::kGood);
    if (left == 0)
      g_stock.erase(it);
    SaveInventory();
    s_last = now;
    return;
  }
  if (key >= 0)
    Notify(std::wstring(L"No ") + kDeployNames[key] + L" in your stock.",
           console::kError);
}

namespace {
void SendCheck(int64_t id) {
  {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!id || !g_roomLocations.count(id) || !g_checked.insert(id).second)
      return;
    g_progressDirty = true;
  }
  if (Online())
    AP_SendItem(
        id); // offline: sent with the rest of g_checked after the next connect
}
} // namespace

void FrenzyPassed(int line) {
  const int section = pois::Section();
  const int64_t id = section ? LocationId(section, kFrenzyOffset + line) : 0;
  LOG("AP: kill frenzy passed on line %d, section %d, location %lld", line,
      section, id);
  SendCheck(id);
}

void MissionPassed(int line) {
  const int section = pois::Section();
  const int64_t id = section ? LocationId(section, kMissionOffset + line) : 0;
  LOG("AP: mission end on line %d, section %d, location %lld", line, section,
      id);
  {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!id || !g_roomLocations.count(id) || !g_checked.insert(id).second)
      return;
    g_progressDirty = true;
  }
  if (Online())
    AP_SendItem(
        id); // offline: sent with the rest of g_checked after the next connect
}

namespace {
// does this phone, car or spot start a mission that is an open check and not locked?
// obj -1 = unknown phone: true while the level has any open mission check
bool StartsCheck(int section, int obj) {
  if (!MissionGate(obj, false))
    return false;
  std::lock_guard<std::mutex> lock(g_mutex);
  if (obj < 0)
    return MissionCount(g_checked, section) < MissionCount(g_roomLocations, section);
  const auto &unlocks = g_storyUnlocks[section];
  for (const int end : g_startMissions[section][obj]) {
    const int64_t id = LocationId(section, kMissionOffset + end);
    const auto need = unlocks.find(end);
    if (g_roomLocations.count(id) && !g_checked.count(id) &&
        (need == unlocks.end() || Unlocked(need->second)))
      return true;
  }
  return false;
}
} // namespace

const std::vector<pois::Poi> &Checks() {
  static std::vector<pois::Poi> s_checks;
  s_checks.clear();
  const int section = pois::Section();
  if (!section || g_crateLevel != gta1::LevelLoads())
    return s_checks;
  for (const auto &[pos, obj] : g_crateObj)
    if (const int64_t id = CrateId(obj, pos.first, pos.second);
        id && !DistrictNeed(id))
      s_checks.push_back(
          {pois::Kind::CheckCrate, pos.first + 0.5f, pos.second + 0.5f});
  for (const auto &[line, poi] : pois::Starts()) {
    if (poi.kind == pois::Kind::Frenzy) {
      const int64_t id = LocationId(section, kFrenzyOffset + line);
      std::lock_guard<std::mutex> lock(g_mutex);
      if (line >= 0 && g_roomLocations.count(id) && !g_checked.count(id))
        s_checks.push_back({pois::Kind::CheckFrenzy, poi.x, poi.y});
      continue;
    }
    for (int k = 0; k < std::max(poi.count, 1); ++k)
      if (StartsCheck(section, poi.obj + k)) {
        s_checks.push_back({pois::Kind::CheckMission, poi.x, poi.y});
        break;
      }
  }
  return s_checks;
}

int LevelGate(int section, bool start) {
  int64_t access = 0;
  {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (g_saveFolder.empty())
      return -1; // not an AP game
    const auto it =
        std::find(std::begin(kSections), std::end(kSections), section);
    if (it == std::end(kSections))
      return 0;
    access =
        kItemBase +
        (it - std::begin(
                  kSections)); // apworld items.py: Access items come first
    if (std::find(g_items.begin(), g_items.end(), access) != g_items.end())
      return 1;
  }
  if (start) {
    const std::wstring text = L"Locked. You need " + ItemName(access) + L".";
    console::Popup({{text, console::kError}});
    Print(text, console::kError);
  }
  return 0;
}

namespace {
// Things CarLockTick has locked in the running level, by their object number in mission.ini:

// cars with locked doors -> item that unlocks them (0: the car starts a mission, see MissionGate)
std::map<int, int64_t> g_heldCars;
// kill frenzies that are switched off -> district item that unlocks them
std::map<int, int64_t> g_heldTriggers;
// mission spots that are switched off (progressive and per_mission)
std::set<int> g_heldStarts;
// value of gta1::LevelLoads() for the lists above, to notice a new level
unsigned g_heldLevel = ~0u;
// player pressed the enter car key, tell them if the car is locked
bool g_enterPressed = false;

// mission_lock for mission cars: getting in starts their job, so while locked their doors are locked (LOCK_DOOR)
void CarLockTick() {
  if (g_heldLevel != gta1::LevelLoads()) {
    g_heldLevel = gta1::LevelLoads();
    g_heldCars.clear();
    g_heldTriggers.clear();
    g_heldStarts.clear();
  }
  float px, py, pz, cx, cy, tx, ty;
  int angle, kind, state;
  const bool onFoot = gta1::PlayerFoot(px, py, pz, angle);
  int openCar = -1; // a car whose mission is open
  for (const auto &[trigger, car] : pois::CarMissions()) {
    const bool held = g_heldCars.count(car) != 0;
    const bool open = MissionGate(trigger, false);
    const bool armed =
        gta1::ScriptTrigger(trigger, kind, state, tx, ty) && state == 1;
    if (openCar < 0 && open && armed && gta1::ScriptCarPos(car, cx, cy))
      openCar = car;
    if (!held && !open && armed && gta1::ScriptCarDoorLock(car, -1) == 0) {
      gta1::ScriptCarDoorLock(car, 1);
      g_heldCars[car] = 0;
      LOG("AP: mission car %d locked", car);
    } else if (held && (open || !armed)) {
      gta1::ScriptCarDoorLock(car, 0);
      g_heldCars.erase(car);
    }
  }
  // district_lock: a locked kill frenzy's trigger is off (4, as DISABLE)
  // if the frenzy is in a car, the door is locked
  const int section = pois::Section();
  for (const auto &[trigger, car, check] : pois::FrenzyStarts()) {
    const int64_t need =
        check >= 0 ? DistrictNeed(LocationId(section, kFrenzyOffset + check))
                   : 0;
    const bool held = g_heldTriggers.count(trigger) != 0;
    if (!gta1::ScriptTrigger(trigger, kind, state, tx, ty))
      continue;
    if (need && !held && state == 1) {
      gta1::SetScriptTriggerState(trigger, 4);
      g_heldTriggers[trigger] = need;
      if (car >= 0 && gta1::ScriptCarDoorLock(car, -1) == 0) {
        gta1::ScriptCarDoorLock(car, 1);
        g_heldCars[car] = need;
      }
      LOG("AP: kill frenzy trigger %d locked", trigger);
    } else if (!need && held) {
      if (state == 4)
        gta1::SetScriptTriggerState(trigger, 1);
      g_heldTriggers.erase(trigger);
      if (car >= 0 && g_heldCars.erase(car))
        gta1::ScriptCarDoorLock(car, 0);
    }
    if (need && held && car < 0 && onFoot && std::fabs(px / 64 - tx) < 1.5f &&
        std::fabs(py / 64 - ty) < 1.5f)
      TellLocked(need); // PlayerFoot: 64 per block
  }
  // mission_lock 2 and 3: a locked mission trigger is off (4) like a frenzy trigger
  // the jobs switch it on again when they end, so it is held every tick
  std::map<int, Unlock> starts;
  {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (g_missionLock >= 2)
      starts = g_missionUnlocks[section];
  }
  const auto groups = pois::PhoneGroups();
  const auto cars = pois::CarMissions();
  for (const auto &[line, item] : starts) {
    if (std::any_of(groups.begin(), groups.end(),
                    [&](const auto &g) {
                      return line >= g.first && line < g.first + g.second;
                    }) ||
        std::any_of(cars.begin(), cars.end(),
                    [&](const auto &c) { return c.first == line; }) ||
        !gta1::ScriptTrigger(line, kind, state, tx, ty) ||
        kind != 4) // 4: place trigger
      continue;
    const bool open = MissionGate(line, false);
    const bool held = g_heldStarts.count(line) != 0;
    // off already: Liberty City 2's Sasha trigger fires at the player's start,
    // the lock ends its script
    if (!open && (state == 1 || state == 4)) {
      if (state == 1)
        gta1::SetScriptTriggerState(line, 4);
      if (g_heldStarts.insert(line).second)
        LOG("AP: mission trigger %d locked", line);
    } else if (open && held) {
      if (state == 4)
        gta1::SetScriptTriggerState(line, 1);
      g_heldStarts.erase(line);
    }
    if (!open && onFoot && std::fabs(px / 64 - tx) < 1.5f &&
        std::fabs(py / 64 - ty) < 1.5f)
      MissionGate(line, true);
  }
  // between missions the arrow shows an open location:
  // booth phone, trigger or car
  // Starts() has only booths that are on, missions switch them off
  int phone = -1, spot = -1;
  for (const auto &[frenzy, poi] : pois::Starts())
    if (poi.kind != pois::Kind::Phone)
      continue;
    else if (gta1::ScriptTrigger(poi.obj, kind, state, tx, ty) && kind == 4)
      spot = spot < 0 ? poi.obj : spot;
    else
      for (int k = 0; k < poi.count && phone < 0; ++k)
        if (int32_t type, handle;
            gta1::ScriptObjectHandle(poi.obj + k, type, handle) &&
            handle != -1 && MissionGate(poi.obj + k, false))
          phone = poi.obj + k;
  gta1::SetIdleArrow(starts.empty() ? -2
                     : phone >= 0   ? phone
                     : spot >= 0    ? spot
                                    : openCar);
  // tell why a door stays shut
  if (g_enterPressed && onFoot)
    for (const auto &[car, need] : g_heldCars)
      if (gta1::ScriptCarPos(car, cx, cy) && std::fabs(px / 64 - cx) < 3 &&
          std::fabs(py / 64 - cy) < 3) {
        if (need)
          TellLocked(need);
        else
          for (const auto &[trigger, mission] : pois::CarMissions())
            if (mission == car)
              MissionGate(trigger, true);
      }
  g_enterPressed = false;
}
} // namespace

namespace {
// a locked kill frenzy's weapon crate stands on its trigger
int64_t FrenzyCrateNeed(int x, int y) {
  float tx, ty;
  int kind, state;
  for (const auto &[trigger, need] : g_heldTriggers)
    if (gta1::ScriptTrigger(trigger, kind, state, tx, ty) &&
        std::abs((int)tx - x) <= 1 && std::abs((int)ty - y) <= 1)
      return need;
  return 0;
}
} // namespace

void EnterCarPressed() { g_enterPressed = true; }

void ReleaseLocks() {
  for (const auto &[car, need] : g_heldCars)
    gta1::ScriptCarDoorLock(car, 0);
  g_heldCars.clear();
  float x, y;
  int kind, state;
  for (const auto &[trigger, need] : g_heldTriggers)
    if (gta1::ScriptTrigger(trigger, kind, state, x, y) && state == 4)
      gta1::SetScriptTriggerState(trigger, 1);
  g_heldTriggers.clear();
  for (const int trigger : g_heldStarts)
    if (gta1::ScriptTrigger(trigger, kind, state, x, y) && state == 4)
      gta1::SetScriptTriggerState(trigger, 1);
  g_heldStarts.clear();
}

bool MissionGate(int obj, bool tell) {
  Unlock need;
  int more = 0;
  // -2: not a storyline phone, -1: the phone is not locked,
  // otherwise the number of its locked mission.
  // called before locking g_mutex, because StorylinePhone locks it too
  const int story = obj >= 0 ? gta1::StorylinePhone(obj) : -2;
  {
    std::lock_guard<std::mutex> lock(g_mutex);
    const int section = pois::Section();
    const auto it =
        std::find(std::begin(kSections), std::end(kSections), section);
    if (g_saveFolder.empty() || !g_missionLock || it == std::end(kSections))
      return true;
    // a level whose mission checks are all done (or that has none) stays open
    if (MissionCount(g_checked, section) >=
        MissionCount(g_roomLocations, section))
      return true;
    if (g_missionLock >= 2) {
      // each start opens with its own unlock, starts without one stay open.
      // a storyline phone rings while one of its missions is unlocked + not passed yet
      if (story == -1)
        return true;
      const std::map<int, Unlock> &starts = g_missionUnlocks[section];
      if (story >= 0)
        need = g_storyUnlocks[section][story];
      else if (starts.empty())
        return true;
      else if (obj < 0) {
        for (const auto &[line, unlock] : starts)
          if (Unlocked(unlock))
            return true;
        need = starts.begin()->second;
      } else {
        const auto start = starts.find(obj);
        if (start == starts.end() || Unlocked(start->second))
          return true;
        need = start->second;
      }
    } else {
      need.item = kItemBase + kMissionKeyItem + (it - std::begin(kSections));
      if (Unlocked(need))
        return true;
    }
    if (g_missionLock == 2)
      more = need.count -
             (int)std::count(g_items.begin(), g_items.end(), need.item);
  }
  if (tell)
    TellLocked(need.item, more);
  return false;
}

int StartLocked(int obj) {
  int goesOn = -1;
  {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (g_missionLock < 2)
      return 0;
    const auto section = g_lockedStartGoesOn.find(pois::Section());
    if (section != g_lockedStartGoesOn.end())
      if (const auto it = section->second.find(obj);
          it != section->second.end())
        goesOn = it->second;
  }
  return MissionGate(obj, false) ? 0 : goesOn;
}

void LevelEnded() {
  const int section = pois::Section();
  const int64_t id = section ? LocationId(section, kCompleteLine) : 0;
  LOG("AP: level end, section %d, location %lld", section, id);
  {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!id || g_saveFolder.empty() || !ExitOpen(section) ||
        !g_roomLocations.count(id) || !g_checked.insert(id).second)
      return;
    g_progressDirty = true;
  }
  if (Online())
    AP_SendItem(id);
}

std::wstring SaveFolder() {
  std::lock_guard<std::mutex> lock(g_mutex);
  return g_saveFolder;
}

bool Deploy(int key, bool now) {
  if (key < 0 || key >= 8 || !Online())
    return false;
  if (now)
    g_deploy = key + 1;
  return true;
}

void Command(const std::wstring &raw) {
  const std::wstring line = Trim(raw);
  const size_t space = line.find(L' ');
  const std::wstring cmd = Lower(line.substr(0, space));
  const std::wstring arg =
      space == std::wstring::npos ? L"" : Trim(line.substr(space));
  console::Print(L"> " + (cmd == L"/password"
                              ? cmd + (arg.empty() ? L"" : L" ****")
                              : line),
                 console::kInput);

  if (cmd[0] != L'/') {
    if (AP_IsInit() &&
        AP_GetConnectionStatus() == AP_ConnectionStatus::Authenticated)
      AP_Say(Utf8(line));
    else
      Print(L"Not connected. /help lists the commands.", console::kError);
    return;
  }
  if (cmd == L"/help")
    Help();
  else if (cmd == L"/server" || cmd == L"/slot") {
    if (arg.empty()) {
      Print(L"Usage: " + cmd +
                (cmd == L"/server" ? L" <address:port>" : L" <name>"),
            console::kError);
      return;
    }
    std::lock_guard<std::mutex> lock(g_mutex);
    (cmd == L"/server" ? g_server : g_slot) = arg;
    console::Print((cmd == L"/server" ? L"Server: " : L"Slot: ") + arg +
                       L". /connect to use it.",
                   console::kDim);
  } else if (cmd == L"/password") {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_password = arg;
    console::Print(arg.empty() ? L"Password cleared." : L"Password set.",
                   console::kDim);
  } else if (cmd == L"/port") {
    if (arg.empty() ||
        arg.find_first_not_of(L"0123456789") != std::wstring::npos) {
      Print(L"Usage: /port <number>", console::kError);
      return;
    }
    std::lock_guard<std::mutex> lock(g_mutex);
    const size_t colon = g_server.rfind(L':');
    const bool hasPort =
        colon != std::wstring::npos && g_server.find(L"//") != colon + 1;
    g_server = (g_server.empty() ? L"archipelago.gg"
                : hasPort        ? g_server.substr(0, colon)
                                 : g_server) +
               L":" + arg;
    console::Print(L"Server: " + g_server + L". /connect to use it.",
                   console::kDim);
  } else if (cmd == L"/connect") {
    if (!arg.empty()) {
      std::lock_guard<std::mutex> lock(g_mutex);
      g_server = arg;
    }
    Connect();
  } else if (cmd == L"/disconnect") {
    if (AP_IsInit())
      AP_Shutdown();
    Print(L"Disconnected.", console::kDim);
  } else if (cmd == L"/status")
    Print(Status(), console::kDim);
  else if (cmd == L"/inventory") {
    if (Online())
      g_listStock = true; // Tick lists it, the stock belongs to the game thread
    else
      Print(L"Not connected.", console::kError);
  } else
    Print(L"Unknown command " + cmd + L". /help lists the commands.",
          console::kError);
}

std::vector<std::wstring> Complete(const std::wstring &input) {
  const size_t space = input.find(L' ');
  if (space == std::wstring::npos) {
    std::vector<std::wstring> list;
    if (input.empty() || input[0] == L'/')
      list.assign(std::begin(kCommands), std::end(kCommands));
    else if (input[0] == L'!')
      list.assign(std::begin(kServerCommands), std::end(kServerCommands));
    return Match(L"", input, list);
  }
  const std::wstring cmd = Lower(input.substr(0, space));
  if (cmd == L"!hint" || cmd == L"!hint_location")
    return Match(cmd + L" ", Trim(input.substr(space)), Names(cmd == L"!hint"));
  return {};
}

std::wstring Status() {
  std::wstring server, slot;
  {
    std::lock_guard<std::mutex> lock(g_mutex);
    server = g_server.empty() ? L"(no server)" : g_server;
    slot = g_slot.empty() ? L"(no slot)" : g_slot;
  }
  if (!AP_IsInit())
    return L"Not connected (" + slot + L" at " + server + L")";
  switch (AP_GetConnectionStatus()) {
  case AP_ConnectionStatus::Authenticated:
    return L"Connected as " + slot + L" at " + server;
  case AP_ConnectionStatus::ConnectionRefused:
    return L"Refused by " + server;
  default:
    return L"Connecting to " + server + L" as " + slot;
  }
}
} // namespace ap
