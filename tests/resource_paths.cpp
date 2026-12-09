// Copyright (C) 2026-present, Celestia Development Team
// SPDX-License-Identifier: GPL-2.0-or-later

#include "FileSystemPath.h"

#include <windows.h>

#include <cstdio>
#include <fstream>
#include <stdexcept>
#include <string>

namespace fs = std::filesystem;
using winrt::CelestiaAppComponent::implementation::ArchiveEntryPath;
using winrt::CelestiaAppComponent::implementation::FileSystemPath;

void check(bool condition, const char* message)
{
    if (!condition)
        throw std::runtime_error(message);
}

void testPathForms()
{
    check(FileSystemPath(L"C:/addons/staging/../installed").native() == L"\\\\?\\C:\\addons\\installed",
        "drive paths must be normalized before prefixing");
    check(FileSystemPath(L"\\\\server\\share\\addons").native() == L"\\\\?\\UNC\\server\\share\\addons",
        "UNC paths require the extended UNC prefix");
    const fs::path extended{ L"\\\\?\\C:\\addons\\installed" };
    check(FileSystemPath(extended) == extended, "extended paths must not be prefixed twice");
    const fs::path extendedUNC{ L"\\\\?\\UNC\\server\\share\\addons" };
    check(FileSystemPath(extendedUNC) == extendedUNC, "extended UNC paths must not be prefixed twice");
    auto relative = fs::path(L"addons") / L"installed";
    check(FileSystemPath(relative) == FileSystemPath(fs::current_path() / relative),
        "relative paths must be resolved before prefixing");
}

void testArchiveEntryPaths()
{
    check(ArchiveEntryPath("./").empty(), "ZIP root directory must not become a file");
    check(!ArchiveEntryPath("lua-applications/").has_filename(),
        "ZIP directory entries must retain their trailing separator");
    check(ArchiveEntryPath("./lua-applications/./init.lua") == fs::path("lua-applications") / "init.lua",
        "ZIP dot segments must be normalized before extended-path file access");
    check(ArchiveEntryPath("lua-applications/\xe5\xb7\xa5\xe5\x85\xb7/init.lua") ==
        fs::path(u8"lua-applications/\u5de5\u5177/init.lua"),
        "ZIP entry names must retain Unicode characters");
}

void testLongInstallationPaths()
{
    auto root = FileSystemPath(fs::temp_directory_path() /
        (L"celestia-resource-paths-" + std::to_wstring(GetCurrentProcessId())));
    check(fs::create_directory(root), "could not create isolated test directory");
    struct Cleanup
    {
        fs::path path;
        ~Cleanup()
        {
            std::error_code error;
            fs::remove_all(path, error);
            if (error)
                std::fprintf(stderr, "Test cleanup failed: %s\n", error.message().c_str());
        }
    } cleanup{ root };

    fs::path parent = root;
    for (int i = 0; i < 4; ++i)
        parent /= std::wstring(70, L'a');
    auto staging = parent / L".staging";
    auto destination = parent / L"installed";
    auto backup = parent / L".backup";
    auto entry = ArchiveEntryPath("lua-applications/\xe5\xb7\xa5\xe5\x85\xb7/\xe2\x98\x85.lua");
    auto file = staging / entry;
    check(file.native().size() > MAX_PATH, "fixture must exceed MAX_PATH");
    check(fs::create_directories(file.parent_path()), "could not create long Unicode directories");
    {
        std::ofstream output(file, std::ios::binary);
        check(static_cast<bool>(output << "return true"), "could not write long Unicode file");
    }

    fs::rename(staging, destination);
    check(fs::exists(destination / entry), "could not publish long-path installation");
    fs::rename(destination, backup);
    check(fs::exists(backup / entry), "could not back up long-path installation");
    fs::rename(backup, destination);
    {
        std::ifstream input(destination / entry, std::ios::binary);
        std::string contents;
        std::getline(input, contents);
        check(contents == "return true", "could not read long Unicode file after rollback");
    }
    check(fs::remove_all(destination) > 0 && !fs::exists(destination),
        "could not remove long-path installation");
}

int main()
{
    try
    {
        testArchiveEntryPaths();
        testPathForms();
        testLongInstallationPaths();
    }
    catch (const std::exception& error)
    {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
}
