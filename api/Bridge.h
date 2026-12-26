#pragma once
#include "Hybrid.h"
// Internal adapter. State transitions that may start consumers run on the sampler.
bool registerExternal(const char* id);
void externalState(const char* id,HybridState state);
void advanceEarly(uint32_t through);
bool hasEarly();
