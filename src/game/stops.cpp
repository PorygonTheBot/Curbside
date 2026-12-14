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

const vector<Station>& stations() {
    static vector<Station> list;
    if (list.empty() && ny.ready)
        for (auto& e : ny.stairs) {
            Station st;
            st.pos = e.first;
            st.line = e.second;
            int id = ny.nearRoad(e.first);
            st.yaw = id >= 0 ? heading(ny.lanes[id].f) : 0.f;
            list.push_back(st);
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
