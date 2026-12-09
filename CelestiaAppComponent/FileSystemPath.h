// Copyright (C) 2026-present, Celestia Development Team
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include <filesystem>
#include <string>
#include <string_view>

namespace winrt::CelestiaAppComponent::implementation
{
    inline std::filesystem::path ArchiveEntryPath(std::string_view name)
    {
        auto path = std::filesystem::path(std::u8string(name.begin(), name.end())).lexically_normal();
        return path == "." ? std::filesystem::path{} : path;
    }

    inline std::filesystem::path FileSystemPath(std::filesystem::path path)
    {
        // Explicit prefixes do not depend on the machine's LongPathsEnabled policy.
        path = std::filesystem::absolute(path).lexically_normal().make_preferred();
        const auto& value = path.native();
        if (value.starts_with(L"\\\\?\\"))
            return path;
        if (value.starts_with(L"\\\\"))
            return std::filesystem::path(L"\\\\?\\UNC\\" + value.substr(2));
        return std::filesystem::path(L"\\\\?\\" + value);
    }
}
