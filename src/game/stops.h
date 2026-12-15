#pragma once

// District directory travel stops.

#include "core/math.h"

struct Stop {
    const char* title;
    const char* road;
    V pos;
    float yaw;
};

inline const Stop stops[] = {{"TIMES SQUARE", "BROADWAY   /   W 44 ST", {868, 0, -2572}, -.238f},
                      {"BRYANT PARK", "6 AVE   /   W 42 ST", {1166, 0, -2426}, PI / 2},
                      {"GRAND CENTRAL", "PARK AVE   /   E 42 ST", {1743, 0, -2427}, 0},
                      {"CHRYSLER BUILDING", "LEXINGTON AVE   /   E 42 ST", {1900, 0, -2412}, .47f},
                      {"UNITED NATIONS", "1 AVE   /   E 45 ST", {2501, 0, -2671}, PI - .63f},
                      {"ROCKEFELLER CENTER", "5 AVE   /   W 49 ST", {1432, 0, -2989}, -PI * .5f},
                      {"ST PATRICK'S", "5 AVE   /   E 50 ST", {1432, 0, -3072}, .86f},
                      {"CENTRAL PARK SOUTH", "5 AVE   /   E 59 ST", {1390, 0, -3798}, -PI / 2},
                      {"HELL'S KITCHEN", "10 AVE   /   W 46 ST", {24, 0, -2753}, PI},
                      {"HUDSON PIERS", "12 AVE   /   W 42 ST", {-525, 0, -2427}, -PI / 2},
                      {"EMPIRE STATE", "5 AVE   /   W 34 ST", {1432, 0, -1787}, -1.92f},
                      {"PENN STATION", "8 AVE   /   W 33 ST", {573, 0, -1702}, 1.99f},
                      {"HERALD SQUARE", "BROADWAY   /   W 34 ST", {1121, 0, -1787}, -1.2f},
                      {"CHELSEA", "10 AVE   /   W 23 ST", {24, 0, -910}, 0},
                      {"FLATIRON BUILDING", "BROADWAY   /   W 23 ST", {1449, 0, -935}, PI},
                      {"UNION SQUARE", "E 14 ST   /   UNION SQ WEST", {1784, 0, -208}, .12f},
                      {"KIPS BAY", "2 AVE   /   E 27 ST", {2270, 0, -1231}, PI},
                      {"TURTLE BAY", "3 AVE   /   E 50 ST", {2054, 0, -3071}, 0},
                      {"THE SQUARE", "ORIGINAL BMX PARK", {0, 0, 26}, 0},
                      {"JERSEY DOCKS", "HUDSON BRIDGE   /   WEST", {-342, .105f, 7}, 0}};

constexpr int stopCount = sizeof(stops) / sizeof(stops[0]);

int closestStop(V p);

// Subway stations (issue #5): filled from the survey's stair entrances
// (position + line name) on first use. Riding between stations is fast
// travel on foot.
struct Station {
    V pos;
    string line;
    string name;  // curated stations only; empty for survey clusters
    float yaw = 0;
};
const vector<Station>& stations();
int nearestStation(V p, float& dist);
