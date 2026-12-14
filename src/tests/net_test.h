#pragma once

#include <functional>

// LAN multiplayer checks (issue #6), run as part of --test.
void netChecks(const std::function<void(bool, const char*)>& verify);

// --lan-peer: headless two-machine LAN diagnostic.
int lanPeer(int argc, char** argv);
