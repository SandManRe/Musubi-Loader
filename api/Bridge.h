// SPDX-License-Identifier: MPL-2.0
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once
#include "Hybrid.h"
// Internal adapter. State transitions that may start consumers run on the sampler.
bool registerExternal(const char* id);
void externalState(const char* id,HybridState state);
void advanceEarly(uint32_t through);
bool hasEarly();
