// Copyright (C) 2026-present, Celestia Development Team
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include <windows.h>
#include <winhttp.h>

namespace script_http_api
{
    BOOL setOption(HINTERNET, DWORD, void*, DWORD);
    void waitForClose(HANDLE) noexcept;
}
