// SPDX-License-Identifier: MPL-2.0
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once
#define MUSUBI_API_MAJOR 2
#define MUSUBI_API_MINOR 1
#define MUSUBI_API_PATCH 0
#define MUSUBI_API_STRING_IMPL(x) #x
#define MUSUBI_API_STRING(x) MUSUBI_API_STRING_IMPL(x)
#define MUSUBI_API_VERSION MUSUBI_API_STRING(MUSUBI_API_MAJOR) "." MUSUBI_API_STRING(MUSUBI_API_MINOR) "." MUSUBI_API_STRING(MUSUBI_API_PATCH)
#define MUSUBI_API_VERSION_NUMBERS MUSUBI_API_MAJOR,MUSUBI_API_MINOR,MUSUBI_API_PATCH,0
