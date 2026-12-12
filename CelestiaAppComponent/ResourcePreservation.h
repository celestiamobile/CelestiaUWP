// Copyright (C) 2026-present, Celestia Development Team
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include <algorithm>
#include <filesystem>
#include <functional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace winrt::CelestiaAppComponent::implementation
{
    inline std::filesystem::path PreservedResourcePath(std::wstring const& value)
    {
        auto invalid = [&]() {
            throw std::filesystem::filesystem_error("Invalid preserved path", std::filesystem::path(value),
                std::make_error_code(std::errc::invalid_argument));
        };
        if (value.empty() || value.find_first_of(L"\\:") != std::wstring::npos ||
            std::any_of(value.begin(), value.end(), [](wchar_t c) { return c < 32 || (c >= 127 && c <= 159); }))
            invalid();
        std::filesystem::path path;
        std::wstring_view remaining(value);
        while (true)
        {
            auto end = remaining.find(L'/');
            auto component = remaining.substr(0, end);
            if (component.empty() || component.back() == L'.' || component.back() == L' ')
                invalid();
            path /= std::wstring(component);
            if (end == std::wstring_view::npos)
                return path;
            remaining.remove_prefix(end + 1);
        }
    }

    inline void CopyPreservedResource(std::filesystem::path const& source, std::filesystem::path const& target,
        std::function<void()> const& checkCancellation)
    {
        if (checkCancellation)
            checkCancellation();
        if (std::filesystem::is_directory(source))
        {
            if (!std::filesystem::create_directory(target))
                throw std::filesystem::filesystem_error("Preserved directory conflicts with new contents", target,
                    std::make_error_code(std::errc::file_exists));
            for (auto const& child : std::filesystem::directory_iterator(source))
                CopyPreservedResource(child.path(), target / child.path().filename(), checkCancellation);
        }
        else
        {
            std::filesystem::copy_file(source, target);
        }
    }

    inline void PreserveResourcePaths(std::vector<std::wstring> paths, std::filesystem::path const& installed,
        std::filesystem::path const& staging, std::function<void()> const& checkCancellation = {})
    {
        std::sort(paths.begin(), paths.end(), [](auto const& lhs, auto const& rhs) {
            return std::count(lhs.begin(), lhs.end(), L'/') < std::count(rhs.begin(), rhs.end(), L'/');
        });
        std::vector<std::wstring> selected;
        for (auto const& path : paths)
        {
            PreservedResourcePath(path);
            if (std::none_of(selected.begin(), selected.end(), [&](auto const& parent) {
                return path == parent || path.starts_with(parent + L"/");
            }))
                selected.push_back(path);
        }
        std::vector<std::pair<std::filesystem::path, std::filesystem::path>> copiedPaths;
        for (auto const& path : selected)
        {
            auto relative = PreservedResourcePath(path);
            auto source = installed / relative;
            if (!std::filesystem::exists(source))
                continue;
            auto target = staging / relative;
            bool covered = false;
            if (std::filesystem::exists(target))
            {
                for (auto ancestor = relative; !ancestor.empty() && !covered; ancestor = ancestor.parent_path())
                {
                    for (auto const& [copiedSource, copiedTarget] : copiedPaths)
                    {
                        if (std::filesystem::equivalent(staging / ancestor, copiedTarget))
                        {
                            if (!std::filesystem::equivalent(installed / ancestor, copiedSource))
                                throw std::filesystem::filesystem_error("Distinct preserved paths collide", target,
                                    std::make_error_code(std::errc::file_exists));
                            covered = true;
                            break;
                        }
                    }
                }
            }
            if (covered)
                continue;
            std::filesystem::create_directories(target.parent_path());
            CopyPreservedResource(source, target, checkCancellation);
            copiedPaths.emplace_back(source, target);
        }
    }
}
