#include "nav.h"
#include "pois.h"
#include "citymap.h"
#include "config.h"
#include "gta1.h"
#include "log.h"

#include <windows.h>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <queue>

#include <tuple>

namespace nav
{
    namespace
    {
        constexpr int kMaxWaypoints = 8;
        constexpr float kTurnCost = 0.6f;   // Abbiegen kostet etwas, damit Routen nicht zickzacken
        constexpr float kArriveDist = 1.5f; // Blöcke

        std::vector<Point> g_waypoints;
        TargetKind g_kind = TargetKind::None;
        Point g_target = {};
        Point g_player = {};

        std::vector<Point> g_route;
        int  g_lastStart = -1, g_lastGoal = -1;
        bool g_lastOnFoot = false;
        DWORD g_lastSearch = 0;
        const CityMap* g_lastMap = nullptr;

        // A* buffers: state = (cell * 6 + level) * 4 + direction (0 north, 1 east, 2 south, 3 west). An entry counts
        // only if its stamp is the current search, so nothing needs clearing between searches.
        constexpr int kLevels = 6;
        std::vector<float> g_cost;
        std::vector<int> g_parent;
        std::vector<uint32_t> g_stamp;
        uint32_t g_search = 0;

        const int kDx[4] = { 0, 1, 0, -1 };
        const int kDy[4] = { -1, 0, 1, 0 };

        // Kosten pro Block; < 0 = nicht passierbar. Straßen sind die Hauptroute, alles andere
        // ist deutlich teurer und wird nur als Verbindungsstück genutzt (Start/Ziel abseits der Straße, Lücken)
        float StepCost(const CityMap& map, int x, int y, bool onFoot)
        {
            if (map.IsRoad(x, y))
                return 1.0f;                            // Straße, auch Brücke, Tunnel, Überweg
            switch (map.Surface(x, y))
            {
            case 3: return onFoot ? 3.0f : 6.0f;        // Gehweg
            case 4: return onFoot ? 4.0f : 8.0f;        // Wiese
            case 0:                                      // Plätze u.ä. ohne eigenen Typ, aber mit Boden
                return map.LidLevel(x, y) >= 3 && map.LidLevel(x, y) <= 5 ? (onFoot ? 4.0f : 8.0f) : -1.0f;
            default: return -1.0f;                       // Wasser, Gebäude
            }
        }

        // Nächste passierbare Zelle in einem kleinen Umkreis (Spieler steht z.B. auf dem Gehweg neben der Straße)
        int Snap(const CityMap& map, float fx, float fy, bool onFoot)
        {
            const int cx = (int)fx, cy = (int)fy;
            int best = -1;
            float bestD = 1e9f;
            for (int r = 0; r <= 8 && best < 0; ++r)
                for (int y = cy - r; y <= cy + r; ++y)
                    for (int x = cx - r; x <= cx + r; ++x)
                    {
                        if (x < 0 || y < 0 || x > 255 || y > 255 || std::max(std::abs(x - cx), std::abs(y - cy)) != r)
                            continue;
                        if (StepCost(map, x, y, onFoot) < 0)
                            continue;
                        const float d = (x + 0.5f - fx) * (x + 0.5f - fx) + (y + 0.5f - fy) * (y + 0.5f - fy);
                        if (d < bestD)
                        {
                            bestD = d;
                            best = y * 256 + x;
                        }
                    }
            return best;
        }

        // Nächste Straßenzelle zum Punkt (für Ziele, die vom Straßennetz abgeschnitten sind)
        int NearestRoad(const CityMap& map, float fx, float fy)
        {
            const int cx = (int)fx, cy = (int)fy;
            for (int r = 0; r <= 32; ++r)
            {
                int best = -1;
                float bestD = 1e9f;
                for (int y = cy - r; y <= cy + r; ++y)
                    for (int x = cx - r; x <= cx + r; ++x)
                    {
                        if (x < 0 || y < 0 || x > 255 || y > 255 || std::max(std::abs(x - cx), std::abs(y - cy)) != r || !map.IsRoad(x, y))
                            continue;
                        const float d = (x + 0.5f - fx) * (x + 0.5f - fx) + (y + 0.5f - fy) * (y + 0.5f - fy);
                        if (d < bestD)
                        {
                            bestD = d;
                            best = y * 256 + x;
                        }
                    }
                if (best >= 0)
                    return best;
            }
            return -1;
        }

        // level of the start cell nearest the player's height (blocks from the top, street 3.98)
        int StartLevel(const CityMap& map, int cell, float z)
        {
            const int mask = map.NavLevels(cell & 255, cell >> 8);
            int best = std::clamp((int)z, 0, kLevels - 1);
            for (int r = 0; r < kLevels; ++r)
            {
                if (best - r >= 0 && (mask >> (best - r) & 1))
                    return best - r;
                if (best + r < kLevels && (mask >> (best + r) & 1))
                    return best + r;
            }
            return best;
        }

        // from level la in (ax, ay) one step in direction d to level lb in the neighbour
        // keeps routes from leaving a bridge or its ramp for the road below
        bool LevelStep(const CityMap& map, int ax, int ay, int la, int d, int bx, int by, int lb)
        {
            const int upA = map.SlopeUp(ax, ay, la), upB = map.SlopeUp(bx, by, lb);
            const int back = (d + 2) % 4;
            if (la == lb)
                return upA == upB || ((upA < 0 || upA == back) && (upB < 0 || upB == d));   // via low ends only
            if (la == lb + 1)
                return upA == d && (upB < 0 || upB == d);         // up off A's high end
            if (lb == la + 1)
                return upB == back && (upA < 0 || upA == upB);    // down onto B's high end
            return false;
        }

        bool Search(const CityMap& map, int start, int startLevel, int goal, bool onFoot, std::vector<int>& cells)
        {
            const size_t states = 65536 * kLevels * 4;
            if (g_cost.size() != states)
            {
                g_cost.assign(states, 0);
                g_parent.assign(states, -1);
                g_stamp.assign(states, 0);
            }
            if (++g_search == 0)   // wrapped: stamps from long ago would count again
            {
                std::fill(g_stamp.begin(), g_stamp.end(), 0);
                g_search = 1;
            }
            const auto cost = [&](int s) { return g_stamp[s] == g_search ? g_cost[s] : 1e30f; };

            // Entry: estimate, cost so far, state
            // With this heuristic a state popped at a higher cost than its best is stale
            using Entry = std::tuple<float, float, int>;
            std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> open;
            const int gx = goal & 255, gy = goal >> 8;
            auto h = [&](int cell) { return (float)(std::abs((cell & 255) - gx) + std::abs((cell >> 8) - gy)); };

            for (int d = 0; d < 4; ++d)
            {
                const int s = (start * kLevels + startLevel) * 4 + d;
                g_cost[s] = 0;
                g_parent[s] = -1;
                g_stamp[s] = g_search;
                open.push({ h(start), 0.0f, s });
            }

            int found = -1;
            while (!open.empty())
            {
                const auto [f, g, s] = open.top();
                open.pop();
                if (g > cost(s))
                    continue;
                const int cell = s / (kLevels * 4), level = (s >> 2) % kLevels, dir = s & 3;
                if (cell == goal)
                {
                    found = s;
                    break;
                }
                const int x = cell & 255, y = cell >> 8;
                for (int d = 0; d < 4; ++d)
                {
                    if (d == (dir + 2) % 4)
                        continue; // nicht wenden
                    const int nx = x + kDx[d], ny = y + kDy[d];
                    if (nx < 0 || ny < 0 || nx > 255 || ny > 255)
                        continue;
                    const float step = StepCost(map, nx, ny, onFoot);
                    if (step < 0)
                        continue;
                    const int levels = map.NavLevels(nx, ny);
                    for (int nl = 0; nl < kLevels; ++nl)
                    {
                        if (!(levels >> nl & 1) || !LevelStep(map, x, y, level, d, nx, ny, nl))
                            continue;
                        const int ns = ((ny * 256 + nx) * kLevels + nl) * 4 + d;
                        const float c = g + step + (d != dir ? kTurnCost : 0.0f);
                        if (c < cost(ns))
                        {
                            g_cost[ns] = c;
                            g_parent[ns] = s;
                            g_stamp[ns] = g_search;
                            open.push({ c + h(ny * 256 + nx), c, ns });
                        }
                    }
                }
            }
            if (found < 0)
                return false;

            cells.clear();
            for (int s = found; s >= 0; s = g_parent[s])
                cells.push_back(s / (kLevels * 4));
            std::reverse(cells.begin(), cells.end());
            return true;
        }

        void BuildRoute(const std::vector<int>& cells, const gta1::Player& p)
        {
            g_route.clear();
            g_route.push_back({ p.x, p.y });
            for (size_t i = 1; i + 1 < cells.size(); ++i)
            {
                const int dxa = (cells[i] & 255) - (cells[i - 1] & 255), dya = (cells[i] >> 8) - (cells[i - 1] >> 8);
                const int dxb = (cells[i + 1] & 255) - (cells[i] & 255), dyb = (cells[i + 1] >> 8) - (cells[i] >> 8);
                if (dxa != dxb || dya != dyb)
                    g_route.push_back({ (cells[i] & 255) + 0.5f, (cells[i] >> 8) + 0.5f });
            }
            if (!cells.empty())
                g_route.push_back({ (cells.back() & 255) + 0.5f, (cells.back() >> 8) + 0.5f });
            g_route.push_back(g_target);
        }

        float Dist(Point a, Point b) { return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y)); }
    }

    void Reset()
    {
        g_route.clear();
        g_lastStart = g_lastGoal = -1;
        g_kind = TargetKind::None;
    }

    void Update(const CityMap& map, const gta1::Player* p)
    {
        // Ziel wählen: eigener Wegpunkt vor Belohnung (mit Frist) vor Missionspfeil vor rotem Pfeil
        TargetKind kind = TargetKind::None;
        Point target = {};
        float tx, ty;
        if (g_cfg.waypoints && !g_waypoints.empty())
        {
            kind = TargetKind::Waypoint;
            target = g_waypoints.back();
            if (p && Dist({ p->x, p->y }, target) < kArriveDist)
            {
                LOG("Wegpunkt erreicht");
                g_waypoints.pop_back();
                return Update(map, p);
            }
        }
        else if (pois::Prize(tx, ty))
        {
            kind = TargetKind::Prize;
            target = { tx, ty };
        }
        else if (gta1::GetArrowTarget(0, tx, ty))
        {
            kind = TargetKind::Mission;
            target = { tx, ty };
        }
        else if (gta1::GetArrowTarget(1, tx, ty))
        {
            kind = TargetKind::MissionRed;
            target = { tx, ty };
        }
        g_kind = kind;
        g_target = target;
        if (p)
            g_player = { p->x, p->y };

        if (kind == TargetKind::None || !p || !g_cfg.gps || !map.Loaded())
        {
            g_route.clear();
            g_lastStart = g_lastGoal = -1;
            return;
        }

        const bool onFoot = p->ctrlType != 0;
        const int start = Snap(map, p->x, p->y, onFoot);
        const int goal = Snap(map, target.x, target.y, onFoot);
        const DWORD now = GetTickCount();
        const bool changed = start != g_lastStart || goal != g_lastGoal || onFoot != g_lastOnFoot || &map != g_lastMap;
        if (!changed && now - g_lastSearch < 2000)
        {
            if (!g_route.empty())
                g_route.front() = { p->x, p->y };
            return;
        }
        g_lastStart = start;
        g_lastGoal = goal;
        g_lastOnFoot = onFoot;
        g_lastMap = &map;
        g_lastSearch = now;

        std::vector<int> cells;
        const int level = start >= 0 ? StartLevel(map, start, p->z) : 0;
        bool found = start >= 0 && goal >= 0 && Search(map, start, level, goal, onFoot, cells);
        if (!found && start >= 0)
        {
            // Ziel liegt z.B. im Wasser neben einer Bahnbrücke: bis zur nächsten erreichbaren Straße führen
            const int road = NearestRoad(map, target.x, target.y);
            found = road >= 0 && road != goal && Search(map, start, level, road, onFoot, cells);
        }
        if (!found)
        {
            g_route.clear();
            return;
        }
        BuildRoute(cells, *p);
    }

    TargetKind Kind() { return g_kind; }
    Point Target() { return g_target; }
    const std::vector<Point>& Route() { return g_route; }

    bool NextTurn(Point& out)
    {
        if (g_kind == TargetKind::None)
            return false;
        if (g_route.size() < 2)
        {
            out = g_target;
            return true;
        }
        // Schon kurz vor einer Abbiegung auf die nächste zeigen (zu Fuß 10 m, im Auto 20 m, 4 m je Block),
        // damit man dem Pfeil folgend nicht im Zickzack über die Straße fährt
        const float lookAhead = g_lastOnFoot ? 2.5f : 5.0f;
        const Point me = g_route.front();
        for (size_t i = 1; i < g_route.size(); ++i)
        {
            if (Dist(me, g_route[i]) > lookAhead)
            {
                out = g_route[i];
                return true;
            }
        }
        out = g_target;
        return true;
    }

    float RemainingBlocks()
    {
        if (g_kind == TargetKind::None)
            return 0.0f;
        if (g_route.size() < 2)
            return Dist(g_player, g_target);
        float len = 0;
        for (size_t i = 1; i < g_route.size(); ++i)
            len += Dist(g_route[i - 1], g_route[i]);
        return len;
    }

    const std::vector<Point>& Waypoints() { return g_waypoints; }

    void ToggleWaypoint(float x, float y)
    {
        for (size_t i = 0; i < g_waypoints.size(); ++i)
        {
            if (Dist(g_waypoints[i], { x, y }) < 1.2f)
            {
                g_waypoints.erase(g_waypoints.begin() + i);
                return;
            }
        }
        if ((int)g_waypoints.size() >= kMaxWaypoints)
            g_waypoints.erase(g_waypoints.begin());
        g_waypoints.push_back({ std::floor(x) + 0.5f, std::floor(y) + 0.5f });
    }

    void ClearWaypoints() { g_waypoints.clear(); }
}
