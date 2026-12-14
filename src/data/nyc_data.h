#pragma once

// NYC survey geometry in metres. +X crosses the avenues, -Z follows Fifth north.
// EPSG:2263, US survey feet x 1200/3937. Rotated 0.505870926 radians about the
// projection of (-73.99,40.75), translated to (946.870292,-1715.144084).
// The southern link continues into the fictional downtown and Hudson bridge.
// Data sources, City of New York Open Data (modern survey, period art direction):
// data.cityofnewyork.us/d/5zhs-2jue   Building Footprints, roof heights, BIN
// data.cityofnewyork.us/d/inkn-q76z   CSCL, names, widths and traffic directions
// data.cityofnewyork.us/d/i36f-5ih7   NYC Planimetric Database, Roadbed
// data.cityofnewyork.us/d/gthc-hcne   Borough Boundaries
// data.cityofnewyork.us/d/enfh-gkve   Parks Properties
// data.cityofnewyork.us/d/uvpi-gqnh   2015 Tree Census
// data.ny.gov/d/i9wp-a4ja            MTA Subway Entrances & Exits
// Base64 payload decoded by GeoReader (world/metro), split into a
// null-terminated list of chunks.
extern const char* const nycData[];
