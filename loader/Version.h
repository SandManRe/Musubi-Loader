// SPDX-License-Identifier: MPL-2.0
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once
#define LOADER_MAJOR 2
#define LOADER_MINOR 1
#define LOADER_PATCH 0
#define LOADER_STRING_IMPL(x) #x
#define LOADER_STRING(x) LOADER_STRING_IMPL(x)
#define LOADER_VERSION LOADER_STRING(LOADER_MAJOR) "." LOADER_STRING(LOADER_MINOR) "." LOADER_STRING(LOADER_PATCH)
#define LOADER_VERSION_NUMBERS LOADER_MAJOR,LOADER_MINOR,LOADER_PATCH,0
