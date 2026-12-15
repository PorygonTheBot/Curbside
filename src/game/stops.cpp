#include "game/stops.h"

#include "world/metro.h"

int closestStop(V p) {
    int best = 0;
    float shortest = 1.e7f;
    for (int i = 0; i < stopCount; i++) {
        float d = len(p - stops[i].pos);
        if (d < shortest) {
            best = i;
            shortest = d;
        }
    }
    return best;
}

// Extra entrances (issue #29): curated stations in spots the survey's
// stair list leaves sparse, named for their nearest travel stop / road.
// Each passes the same checks as a survey stair before it joins the list:
// within 30 m of a road, on pavement, and clear of buildings/props.
// Survey stations are clustered (within 45 m, same lines): MTA sites list
// every stair corner separately, which made the picker a scroll through
// near-identical entries at the same station.
namespace {
struct ExtraEntrance { const char* name; const char* lines; V near; };
const ExtraEntrance extraEntrances[] = {
    {"GRAND CENTRAL / 42 ST", "4 5 6 7 S", {1743, 0, -2427}},
    {"TIMES SQ / 42 ST", "1 2 3 7 A C E N Q R W S", {868, 0, -2572}},
    {"PENN STATION / 34 ST", "1 2 3 A C E", {573, 0, -1702}},
    {"UNION SQUARE / 14 ST", "4 5 6 L N Q R W", {1784, 0, -208}},
    {"FULTON CENTER", "2 3 4 5 A C J Z", {1244, 0, -330}},
    {"WALL ST / BROADWAY", "4 5 R W", {1100, 0, 60}},
    {"CORTLANDT ST / CHURCH", "1 R W", {880, 0, -420}},
    {"CHAMBERS ST / HUDSON", "1 2 3 A C", {650, 0, -620}},
    {"CANAL ST / BROADWAY", "N Q R W 6 J Z", {1120, 0, -700}},
    {"SPRING ST / 6 AVE", "C E", {980, 0, -1080}},
    {"HOUSTON ST / 1 AVE", "F V", {2260, 0, -560}},
    {"8 ST / NYU", "R W", {1400, 0, -640}},
    {"14 ST / 8 AVE", "1 2 3 A C E L", {620, 0, -380}},
    {"34 ST / HERALD SQ", "B D F M N Q R W", {1121, 0, -1787}},
    {"42 ST / BRYANT PK", "B D F M", {1166, 0, -2426}},
    {"50 ST / 8 AVE", "C E", {560, 0, -3400}},
    {"59 ST / COLUMBUS", "1 2 3 A B C D", {620, 0, -3650}},
    {"72 ST / BROADWAY", "1 2 3", {820, 0, -3850}},
    {"86 ST / LEXINGTON", "4 5 6", {1950, 0, -3890}},
    {"96 ST / BROADWAY", "1 2 3", {830, 0, -3980}},
    {"125 ST / LENOX", "2 3 A B C D", {900, 0, -4100}},
    {"LEXINGTON / 63 ST", "4 5 6 F Q", {1950, 0, -3220}},
    {"3 AVE / 53 ST", "E M", {2054, 0, -3350}},
    {"CHANDELER PL / 58", "4 5 6 E M", {2050, 0, -3480}},
    {"RAMPY / HUDSON YDS", "7", {20, 0, -1900}},
    {"INWOOD / 207 ST", "1", {700, 0, -4300}},
};

vector<string> split(const string& s) {
    vector<string> out;
    string cur;
    for (char c : s) {
        if (c == ' ') { if (!cur.empty()) out.push_back(cur); cur.clear(); }
        else cur += c;
    }
    if (!cur.empty()) out.push_back(cur);
    return out;
}

void addStation(vector<Station>& list, V pos, const string& name, const string& line) {
    int id = ny.nearRoad(pos);
    if (id < 0) return;
    if (!ny.pavement(pos) || ny.obstacle(pos, .8f, 0)) return;
    Station st;
    st.pos = pos;
    st.name = name;
    st.line = line;
    st.yaw = heading(ny.lanes[id].f);
    list.push_back(st);
}

}  // namespace

const vector<Station>& stations() {
    static vector<Station> list;
    if (list.empty() && ny.ready) {
        // Cluster survey stairs: one station per group of stairs within
        // 45 m sharing the same line set (the survey lists every corner).
        vector<Station> raw;
        for (auto& e : ny.stairs) {
            Station st;
            st.pos = e.first;
            st.line = e.second;
            int id = ny.nearRoad(e.first);
            st.yaw = id >= 0 ? heading(ny.lanes[id].f) : 0.f;
            raw.push_back(st);
        }
        vector<char> used(raw.size(), 0);
        for (size_t i = 0; i < raw.size(); i++) {
            if (used[i]) continue;
            Station st = raw[i];
            int n = 1;
            used[i] = 1;
            for (size_t j = i + 1; j < raw.size(); j++) {
                if (used[j] || raw[j].line != st.line) continue;
                if (len((raw[j].pos - st.pos).flat()) <= 45.f) {
                    st.pos += raw[j].pos;
                    n++;
                    used[j] = 1;
                }
            }
            st.pos = st.pos / float(n);
            st.pos.y = .105f;
            if (!ny.pavement(st.pos) || ny.obstacle(st.pos, .8f, 0)) {
                // Nudge the cluster centroid onto the nearest pavement.
                bool placed = false;
                for (float t : {.9f, 1.8f, 2.7f, 3.6f}) {
                    if (placed) break;
                    for (float s : {1.f, -1.f}) {
                        V q = raw[i].pos + forward(st.yaw) * t * s;
                        if (ny.pavement(q) && !ny.obstacle(q, .8f, 0)) { st.pos = q; placed = true; break; }
                    }
                }
                if (!placed) continue;
            }
            list.push_back(st);
        }
        // Curated extras, deduped against everything already listed.
        for (auto& e : extraEntrances) {
            bool dup = false;
            for (auto& s : list)
                if (len((s.pos - e.near).flat()) < 30.f) { dup = true; break; }
            if (dup) continue;
            // Snap to the nearest road, then step to its pavement edge.
            int id = ny.nearRoad(e.near, 160.f);
            if (id < 0) continue;
            auto& lane = ny.lanes[id];
            V d = lane.b - lane.a, v = (e.near - lane.a).flat();
            V onRoad = lane.a + d * limit(dot(v, d) / max(.0001f, dot(d, d)));
            V pos = onRoad + rightOf(lane.f) * (lane.width * .5f + 1.2f);
            if (!ny.pavement(pos) || ny.obstacle(pos, .8f, 0)) {
                pos = onRoad - rightOf(lane.f) * (lane.width * .5f + 1.2f);
                if (!ny.pavement(pos) || ny.obstacle(pos, .8f, 0)) continue;
            }
            dup = false;
            for (auto& s : list)
                if (len((s.pos - pos).flat()) < 30.f) { dup = true; break; }
            if (dup) continue;
            addStation(list, pos, e.name, e.lines);
        }
        // Final merge: different survey line-sets can describe the same
        // physical station (e.g. "1" beside "1 2 3"). Fold any stations
        // within 30 m into the first, merging their line tokens, so the
        // picker never lists the same place twice.
        vector<Station> merged;
        for (auto& s : list) {
            bool folded = false;
            for (auto& m : merged) {
                if (len((m.pos - s.pos).flat()) >= 30.f) continue;
                for (auto& tok : split(s.line)) {
                    bool have = false;
                    for (auto& h : split(m.line))
                        if (h == tok) have = true;
                    if (!have) m.line += (m.line.empty() ? "" : " ") + tok;
                }
                if (m.name.empty()) m.name = s.name;
                folded = true;
                break;
            }
            if (!folded) merged.push_back(s);
        }
        list = merged;
    }
    return list;
}

int nearestStation(V p, float& dist) {
    const auto& list = stations();
    int best = -1;
    dist = 1e9f;
    for (int i = 0; i < (int)list.size(); i++) {
        float d = len((p - list[i].pos).flat());
        if (d < dist) {
            dist = d;
            best = i;
        }
    }
    return best;
}
