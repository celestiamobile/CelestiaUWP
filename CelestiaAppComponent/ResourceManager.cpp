// ResourceManager.cpp
//
// Copyright (C) 2025, Celestia Development Team
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.

#include "pch.h"
#include "ResourceManager.h"
#include "FileSystemPath.h"
#include "ResourcePreservation.h"
#if __has_include("ResourceManager.g.cpp")
#include "ResourceManager.g.cpp"
#endif

#include <algorithm>
#include <atomic>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <mutex>
#include <string>
#include <utility>
#include <vector>
#include <zip.h>

using namespace std;
using namespace winrt;
using namespace Windows::Foundation;
using namespace Windows::Storage;
using namespace Windows::Web::Http;

namespace winrt::CelestiaAppComponent::implementation
{
    CelestiaAppComponent::ResourceItem ReadInstalledHook(hstring const& path);

    class ResourceDownloadCancellation
    {
        struct State
        {
            std::atomic<bool> requested{ false };
            std::mutex mutex;
            bool finished{ false };
            winrt::delegate<> callback;
        };

        std::shared_ptr<State> state{ std::make_shared<State>() };

    public:
        bool operator()() const noexcept
        {
            return state->requested.load();
        }

        void Cancel() const
        {
            winrt::delegate<> callback;
            {
                std::lock_guard guard(state->mutex);
                if (state->finished || state->requested.load())
                    return;
                state->requested.store(true);
                callback = std::move(state->callback);
            }
            if (callback)
                callback();
        }

        void callback(winrt::delegate<>&& handler) const
        {
            bool requested;
            {
                std::lock_guard guard(state->mutex);
                if (state->finished)
                    return;
                requested = state->requested.load();
                if (!requested)
                    std::swap(state->callback, handler);
            }
            if (requested && handler)
                handler();
        }

        bool Complete() const
        {
            winrt::delegate<> callback;
            bool requested;
            {
                std::lock_guard guard(state->mutex);
                state->finished = true;
                requested = state->requested.load();
                callback = std::move(state->callback);
            }
            return requested;
        }
    };

    struct ResourceDownloadAction : implements<ResourceDownloadAction, IAsyncAction, IAsyncInfo>
    {
        ResourceDownloadAction(IAsyncAction const& worker, ResourceDownloadCancellation cancellation)
            : worker(worker), cancellation(std::move(cancellation))
        {
        }

        uint32_t Id() const { return worker.Id(); }
        AsyncStatus Status() const { return worker.Status(); }
        hresult ErrorCode() const { return worker.ErrorCode(); }
        void GetResults() const { worker.GetResults(); }
        void Close() const { worker.Close(); }

        void Cancel() const
        {
            if (worker.Status() == AsyncStatus::Started)
                cancellation.Cancel();
        }

        void Completed(AsyncActionCompletedHandler const& handler)
        {
            agile_ref<AsyncActionCompletedHandler> agileHandler;
            if (handler)
                agileHandler = agile_ref<AsyncActionCompletedHandler>{ handler };
            {
                std::lock_guard guard(mutex);
                if (completedAssigned)
                    throw hresult_illegal_delegate_assignment();
                completedAssigned = true;
                completedHandler = agileHandler;
            }
            worker.Completed([lifetime = get_strong()](IAsyncAction const&, AsyncStatus status)
                {
                    agile_ref<AsyncActionCompletedHandler> handler;
                    {
                        std::lock_guard guard(lifetime->mutex);
                        handler = std::move(lifetime->completedHandler);
                    }
                    if (handler)
                    {
                        auto callback = handler.get();
                        if (callback)
                            callback(lifetime.as<IAsyncAction>(), status);
                        else
                            CelestiaComponent::CelestiaLogger::Log(L"Unable to resolve add-on download completion handler");
                    }
                });
        }

        AsyncActionCompletedHandler Completed() const
        {
            agile_ref<AsyncActionCompletedHandler> handler;
            {
                std::lock_guard guard(mutex);
                handler = completedHandler;
            }
            return handler ? handler.get() : nullptr;
        }

    private:
        IAsyncAction worker;
        ResourceDownloadCancellation cancellation;
        mutable std::mutex mutex;
        bool completedAssigned{ false };
        agile_ref<AsyncActionCompletedHandler> completedHandler;
    };

    bool CompareResourceItems(const CelestiaAppComponent::ResourceItem& lhs, const CelestiaAppComponent::ResourceItem& rhs)
    {
        return CompareStringEx(nullptr, SORT_DIGITSASNUMBERS, lhs.Name().c_str(), lhs.Name().size(), rhs.Name().c_str(), rhs.Name().size(), nullptr, nullptr, 0) == CSTR_LESS_THAN;
    }

    ResourceManager::ResourceManager(StorageFolder const& addonFolder, StorageFolder const& scriptFolder) : addonFolder(addonFolder), scriptFolder(scriptFolder)
    {
    }

    ResourceManager::ResourceManager(StorageFolder const& addonFolder, StorageFolder const& scriptFolder, StorageFolder const& hookFolder) : addonFolder(addonFolder), scriptFolder(scriptFolder), hookFolder(hookFolder)
    {
    }

    IAsyncAction WriteDescriptionFile(StorageFolder folder, CelestiaAppComponent::ResourceItem item)
    {
        auto file = co_await folder.CreateFileAsync(L"description.json", CreationCollisionOption::ReplaceExisting);
        co_await FileIO::WriteTextAsync(file, item.JSONRepresentation().Stringify());
    }

    template<typename Async, typename Token>
    std::decay_t<Async> MakeCancellable(Async&& async, Token&& token)
    {
        token.callback([async] { async.Cancel(); });
        return std::forward<Async>(async);
    }

    void RemoveTemporaryResource(std::filesystem::path const& path)
    {
        if (path.empty())
            return;
        std::error_code error;
        std::filesystem::remove_all(path, error);
        if (error)
            CelestiaComponent::CelestiaLogger::Log(hstring{ L"Unable to remove temporary add-on path " + path.wstring() + L": " } + to_hstring(error.message()));
    }

    void CommitResourceInstallation(std::filesystem::path const& staging, std::filesystem::path const& destination)
    {
        auto backup = destination.parent_path() / (L"." + std::wstring(to_hstring(GuidHelper::CreateNewGuid())) + L".backup");
        bool replacing = std::filesystem::exists(destination);
        if (replacing)
            std::filesystem::rename(destination, backup);
        try
        {
            std::filesystem::rename(staging, destination);
        }
        catch (std::filesystem::filesystem_error const&)
        {
            if (replacing)
            {
                std::error_code error;
                std::filesystem::rename(backup, destination, error);
                if (error)
                    CelestiaComponent::CelestiaLogger::Log(hstring{ L"Unable to restore add-on from " + backup.wstring() + L": " } + to_hstring(error.message()));
            }
            throw;
        }
        if (replacing)
            RemoveTemporaryResource(backup);
    }

    template<typename Token>
    IAsyncOperation<CelestiaAppComponent::ResourceManagerDownloadFailureArgs> Unzip(CelestiaAppComponent::ResourceItem const item, hstring source, hstring destinationPath, Token cancellation)
    {
        winrt::apartment_context ui_thread;
        co_await resume_background();
        auto sourcePath = FileSystemPath(source.c_str());
        auto destinationFolder = FileSystemPath(destinationPath.c_str());
        auto archiveSource = zip_source_win32w_create(sourcePath.c_str(), 0, -1, nullptr);
        std::unique_ptr<zip_t, decltype(&zip_discard)> archive{
            archiveSource ? zip_open_from_source(archiveSource, ZIP_RDONLY, nullptr) : nullptr, zip_discard };
        if (!archive && archiveSource)
            zip_source_free(archiveSource);

        if (!archive)
        {
            co_await ui_thread;
            co_return make<ResourceManagerDownloadFailureArgs>(item, CelestiaAppComponent::ResourceErrorType::Zip);
        }

        CelestiaAppComponent::ResourceManagerDownloadFailureArgs failureArgs = nullptr;
        std::unique_ptr<zip_file_t, decltype(&zip_fclose)> currentEntry{ nullptr, zip_fclose };
        bool hasZipError = false;
        bool hasSystemError = false;
        bool isCancelled = false;

        for (zip_int64_t i = 0; i < zip_get_num_entries(archive.get(), 0); i += 1)
        {
            // Check cancellation
            if (cancellation())
            {
                isCancelled = true;
                break;
            }

            struct zip_stat st;
            if (zip_stat_index(archive.get(), i, 0, &st) != 0)
            {
                hasZipError = true;
                failureArgs = make<ResourceManagerDownloadFailureArgs>(item, CelestiaAppComponent::ResourceErrorType::Zip);
                break;
            }

            auto name = ArchiveEntryPath(st.name);
            std::vector<std::filesystem::path> components;

            for (auto const& component : name)
                components.emplace_back(component);

            bool isRegularFile = name.has_filename();
            std::filesystem::path currentDirectory = destinationFolder;

            for (std::size_t j = 0; j < components.size(); ++j)
            {
                const auto& component = components[j];
                if (component.empty())
                    continue;

                // The last one is the filename for file entries, we don't create directory for it
                if (!isRegularFile || j != components.size() - 1)
                {
                    currentDirectory = currentDirectory / component;
                    std::error_code ec;
                    bool exists = std::filesystem::exists(currentDirectory, ec);
                    if (ec)
                    {
                        CelestiaComponent::CelestiaLogger::Log(hstring{ L"Unable to inspect add-on directory " + currentDirectory.wstring() + L": " } + to_hstring(ec.message()));
                        hasSystemError = true;
                        failureArgs = make<ResourceManagerDownloadFailureArgs>(item, CelestiaAppComponent::ResourceErrorType::CreateDirectory, hstring(currentDirectory.c_str()));
                        break;
                    }

                    if (!exists)
                    {
                        bool success = std::filesystem::create_directory(currentDirectory, ec);
                        if (!success || ec)
                        {
                            CelestiaComponent::CelestiaLogger::Log(hstring{ L"Unable to create add-on directory " + currentDirectory.wstring() + L": " } + to_hstring(ec.message()));
                            hasSystemError = true;
                            failureArgs = make<ResourceManagerDownloadFailureArgs>(item, CelestiaAppComponent::ResourceErrorType::CreateDirectory, hstring(currentDirectory.c_str()));
                            break;
                        }
                    }
                }
            }

            if (hasSystemError)
                break;

            if (!isRegularFile)
                continue;

            currentEntry.reset(zip_fopen_index(archive.get(), i, 0));
            if (!currentEntry)
            {
                hasZipError = true;
                failureArgs = make<ResourceManagerDownloadFailureArgs>(item, CelestiaAppComponent::ResourceErrorType::Zip);
                break;
            }

            std::filesystem::path filePath = currentDirectory / name.filename();
            std::ofstream file(filePath, std::ios::binary);
            if (!file.good())
            {
                hasSystemError = true;
                failureArgs = make<ResourceManagerDownloadFailureArgs>(item, CelestiaAppComponent::ResourceErrorType::OpenFile, hstring(filePath.c_str()));
                break;
            }

            zip_uint64_t bytesWritten = 0;
            const uint32_t bufferSize = 4096;
            char buffer[bufferSize];
            while (bytesWritten != st.size)
            {
                // Check cancellation
                if (cancellation())
                {
                    isCancelled = true;
                    break;
                }

                auto bytesRead = zip_fread(currentEntry.get(), buffer, bufferSize);
                if (bytesRead < 0)
                {
                    hasZipError = true;
                    failureArgs = make<ResourceManagerDownloadFailureArgs>(item, CelestiaAppComponent::ResourceErrorType::Zip);
                    break;
                }

                if (!file.write(buffer, bytesRead).good())
                {
                    hasSystemError = true;
                    failureArgs = make<ResourceManagerDownloadFailureArgs>(item, CelestiaAppComponent::ResourceErrorType::WriteFile, hstring(filePath.c_str()));
                    break;
                }

                bytesWritten += bytesRead;
            }

            currentEntry.reset();

            if (hasSystemError || hasZipError || isCancelled)
                break;
        }

        // Clean up
        currentEntry.reset();
        archive.reset();

        co_await ui_thread;

        // Rethrow the cancellation
        if (isCancelled)
            throw hresult_canceled();

        co_return failureArgs;
    }

    void ResourceManager::Download(CelestiaAppComponent::ResourceItem const& item)
    {
        if (tasks.find(item.ID()) != tasks.end())
            return;
        auto identifier = GuidHelper::CreateNewGuid();
        tasks[item.ID()] = DownloadTask{ identifier, RunDownloadAsync(item, identifier) };
    }

    IAsyncAction ResourceManager::DownloadAsync(CelestiaAppComponent::ResourceItem const item)
    {
        return RunDownloadAsync(item, GuidHelper::CreateNewGuid());
    }

    IAsyncAction ResourceManager::RunDownloadAsync(CelestiaAppComponent::ResourceItem item, guid identifier)
    {
        ResourceDownloadCancellation cancellation;
        auto worker = DownloadAndFinalizeAsync(item, identifier, cancellation);
        return make<ResourceDownloadAction>(worker, std::move(cancellation));
    }

    template<typename Token>
    IAsyncAction ResourceManager::DownloadAndFinalizeAsync(CelestiaAppComponent::ResourceItem item, guid identifier, Token cancellation)
    {
        auto lifetime = get_strong();
        apartment_context ui_thread;
        CelestiaAppComponent::ResourceManagerDownloadFailureArgs failureArgs = nullptr;
        StorageFile tempFile = nullptr;
        std::filesystem::path archivePath;
        std::filesystem::path stagingPath;
        auto errorType = CelestiaAppComponent::ResourceErrorType::Download;
        try
        {
            HttpClient client;
            auto tempFolder{ AppDataHelper::TemporaryFolder() };
            tempFile = co_await tempFolder.CreateFileAsync(to_hstring(GuidHelper::CreateNewGuid()) + L".zip");
            archivePath = FileSystemPath(tempFile.Path().c_str());
            if (cancellation())
                throw hresult_canceled();

            auto response = co_await MakeCancellable(client.GetAsync(Uri(item.URL()), HttpCompletionOption::ResponseHeadersRead), cancellation);
            response.EnsureSuccessStatusCode();

            int64_t total = response.Content().Headers().ContentLength() != nullptr ? response.Content().Headers().ContentLength().Value() : -1L;
            bool canReportProgress = total > 0;
            auto httpStream = co_await MakeCancellable(response.Content().ReadAsInputStreamAsync(), cancellation);
            auto fileStream = co_await tempFile.OpenAsync(FileAccessMode::ReadWrite);
            auto fileOutputStream = fileStream.GetOutputStreamAt(0);

            int64_t totalRead = 0L;
            bool isMoreToRead = true;

            const size_t bufferSize = 4096;
            using namespace Streams;

            do
            {
                if (cancellation())
                    throw hresult_canceled();
                auto buffer{ co_await MakeCancellable(httpStream.ReadAsync(Buffer{ bufferSize }, bufferSize, InputStreamOptions::None), cancellation) };
                if (buffer.Length() > 0)
                {
                    co_await fileOutputStream.WriteAsync(buffer);
                    totalRead += buffer.Length();
                    if (canReportProgress)
                    {
                        downloadProgressUpdateEvent(*this, make<ResourceManagerDownloadProgressArgs>(item, static_cast<double>(totalRead) / total));
                    }
                }
                else
                {
                    isMoreToRead = false;
                }
            } while (isMoreToRead);
            co_await fileOutputStream.FlushAsync();
            fileOutputStream.Close();
            fileStream.Close();
            httpStream.Close();

            if (cancellation())
                throw hresult_canceled();
            errorType = CelestiaAppComponent::ResourceErrorType::CreateDirectory;
            auto parentFolder = item.Type() == L"script" ? scriptFolder : addonFolder;
            if (item.Type() == L"hook")
            {
                auto destination = ItemPath(item);
                parentFolder = addonFolder != nullptr && destination == PathHelper::Combine(addonFolder.Path(), item.ID()) ? addonFolder : hookFolder;
            }
            if (parentFolder == nullptr)
                throw hresult_invalid_argument(L"Hook add-on directory is unavailable");
            auto stagingFolder = co_await parentFolder.CreateFolderAsync(L"." + to_hstring(GuidHelper::CreateNewGuid()) + L".staging");
            stagingPath = FileSystemPath(stagingFolder.Path().c_str());
            if (cancellation())
                throw hresult_canceled();

            errorType = CelestiaAppComponent::ResourceErrorType::Zip;
            failureArgs = co_await Unzip(item, tempFile.Path(), stagingFolder.Path(), cancellation);
            if (cancellation())
                throw hresult_canceled();
            if (failureArgs == nullptr)
            {
                errorType = CelestiaAppComponent::ResourceErrorType::WriteFile;
                co_await WriteDescriptionFile(stagingFolder, item);
                auto destinationPath = FileSystemPath(ItemPath(item).c_str());
                std::vector<std::wstring> preservedPaths;
                if (item.Type() == L"script" || item.Type() == L"hook")
                {
                    for (auto const& path : item.PreservedPaths())
                        preservedPaths.emplace_back(path);
                }
                if (item.Type() == L"hook" && ReadInstalledHook(ItemPath(item)) == nullptr)
                    SetHookEnabled(item.ID(), false);
                co_await resume_background();
                if (cancellation())
                    throw hresult_canceled();
                PreserveResourcePaths(std::move(preservedPaths), destinationPath, stagingPath, [&] {
                    if (cancellation())
                        throw hresult_canceled();
                });
                if (cancellation())
                    throw hresult_canceled();
                CommitResourceInstallation(stagingPath, destinationPath);
            }
        }
        catch (hresult_canceled const&)
        {
            failureArgs = make<ResourceManagerDownloadFailureArgs>(item, CelestiaAppComponent::ResourceErrorType::Cancelled);
        }
        catch (hresult_error const& error)
        {
            CelestiaComponent::CelestiaLogger::Log(error.message());
            failureArgs = make<ResourceManagerDownloadFailureArgs>(item, errorType, ItemPath(item));
        }
        catch (std::filesystem::filesystem_error const& error)
        {
            CelestiaComponent::CelestiaLogger::Log(to_hstring(error.what()));
            failureArgs = make<ResourceManagerDownloadFailureArgs>(item, CelestiaAppComponent::ResourceErrorType::WriteFile, ItemPath(item));
        }

        co_await resume_background();
        RemoveTemporaryResource(stagingPath);
        RemoveTemporaryResource(archivePath);
        co_await ui_thread;
        auto task = tasks.find(item.ID());
        if (task != tasks.end() && task->second.identifier == identifier)
            tasks.erase(task);
        if (failureArgs != nullptr)
            downloadFailureEvent(*this, failureArgs);
        else
            downloadSuccessEvent(*this, make<ResourceManagerDownloadSuccessArgs>(item));
        if (cancellation.Complete())
            throw hresult_canceled();
    }

    CelestiaAppComponent::ResourceItem ReadInstalledHook(hstring const& path)
    {
        auto directory = FileSystemPath(path.c_str());
        auto descriptionPath = directory / L"description.json";
        std::ifstream file(descriptionPath, std::ios::binary);
        if (!file)
        {
            std::error_code error;
            if (std::filesystem::exists(descriptionPath, error) || error)
                CelestiaComponent::CelestiaLogger::Log(L"Unable to open hook description " + path);
            return nullptr;
        }
        std::string contents{ std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>() };
        if (file.bad())
        {
            CelestiaComponent::CelestiaLogger::Log(L"Unable to read hook description " + path);
            return nullptr;
        }
        if (contents.starts_with("\xEF\xBB\xBF"))
            contents.erase(0, 3);
        try
        {
            auto item = CelestiaAppComponent::ResourceItem::TryParse(to_hstring(contents));
            return item.ID() == hstring(directory.filename().c_str()) && item.Type() == L"hook" ? item : nullptr;
        }
        catch (hresult_error const& error)
        {
            CelestiaComponent::CelestiaLogger::Log(error.message());
            return nullptr;
        }
    }

    hstring ResourceManager::ItemPath(CelestiaAppComponent::ResourceItem const& item)
    {
        if (item.Type() == L"script")
            return PathHelper::Combine(scriptFolder.Path(), item.ID());
        if (item.Type() == L"hook")
        {
            for (const auto& parent : { hookFolder, addonFolder })
            {
                if (parent == nullptr) continue;
                auto path = PathHelper::Combine(parent.Path(), item.ID());
                if (ReadInstalledHook(path) != nullptr)
                    return path;
            }
            if (hookFolder == nullptr)
                throw hresult_invalid_argument(L"Hook add-on directory is unavailable");
            return PathHelper::Combine(hookFolder.Path(), item.ID());
        }
        return PathHelper::Combine(addonFolder.Path(), item.ID());
    }

    hstring ResourceManager::ScriptPath(CelestiaAppComponent::ResourceItem const& item)
    {
        if (item.Type() != L"script")
            return L"";
        std::wstring scriptFileName(item.MainScriptName());
        if (scriptFileName.empty())
            return L"";
        std::replace(scriptFileName.begin(), scriptFileName.end(), L'/', L'\\');
        return PathHelper::Combine(ItemPath(item), scriptFileName);
    }

    bool DirectoryExists(hstring const& path)
    {
        auto directory = FileSystemPath(path.c_str());
        auto attribs = GetFileAttributesW(directory.c_str());
        return attribs != INVALID_FILE_ATTRIBUTES && ((attribs & FILE_ATTRIBUTE_DIRECTORY) != 0);
    }

    CelestiaAppComponent::ResourceItemState ResourceManager::StateForItem(CelestiaAppComponent::ResourceItem const& item)
    {
        if (tasks.find(item.ID()) != tasks.end())
            return ResourceItemState::Downloading;
        if (item.Type() == L"hook")
            return ReadInstalledHook(ItemPath(item)) != nullptr ? ResourceItemState::Installed : ResourceItemState::None;
        if (DirectoryExists(ItemPath(item)))
            return ResourceItemState::Installed;
        return CelestiaAppComponent::ResourceItemState::None;
    }

    void ResourceManager::Cancel(CelestiaAppComponent::ResourceItem const& item)
    {
        auto task = tasks.find(item.ID());
        if (task != tasks.end())
            task->second.operation.Cancel();
    }

    IAsyncAction ResourceManager::Uninstall(CelestiaAppComponent::ResourceItem const item)
    {
        try
        {
            if (item.Type() == L"hook")
            {
                std::vector<hstring> paths;
                for (const auto& parent : { hookFolder, addonFolder })
                {
                    if (parent == nullptr) continue;
                    auto path = PathHelper::Combine(parent.Path(), item.ID());
                    if (ReadInstalledHook(path) != nullptr)
                        paths.emplace_back(path);
                }
                if (!paths.empty())
                {
                    for (const auto& path : paths)
                    {
                        auto folder = co_await StorageFolder::GetFolderFromPathAsync(path);
                        co_await folder.DeleteAsync();
                    }
                    co_return;
                }
            }
            auto folder = co_await StorageFolder::GetFolderFromPathAsync(ItemPath(item));
            co_await folder.DeleteAsync();
        }
        catch (hresult_error const& error)
        {
            CelestiaComponent::CelestiaLogger::Log(error.message());
        }
    }

    IAsyncOperation<Collections::IVector<CelestiaAppComponent::ResourceItem>> ResourceManager::InstalledItems()
    {
        std::vector<CelestiaAppComponent::ResourceItem> items;
        try
        {
            for (const auto& folder : co_await scriptFolder.GetFoldersAsync())
            {
                try
                {
                    auto descriptionFile = co_await folder.GetFileAsync(L"description.json");
                    auto fileContent = co_await FileIO::ReadTextAsync(descriptionFile);
                    auto parsedItem = CelestiaAppComponent::ResourceItem::TryParse(fileContent);
                    if (parsedItem != nullptr && parsedItem.ID() == folder.Name() && parsedItem.Type() == L"script")
                    {
                        items.emplace_back(parsedItem);
                    }
                }
                catch (hresult_error const&) {}
            }
        }
        catch (hresult_error const&) {}
        try
        {
            for (const auto& folder : co_await addonFolder.GetFoldersAsync())
            {
                try
                {
                    auto descriptionFile = co_await folder.GetFileAsync(L"description.json");
                    auto fileContent = co_await FileIO::ReadTextAsync(descriptionFile);
                    auto parsedItem = CelestiaAppComponent::ResourceItem::TryParse(fileContent);
                    if (parsedItem != nullptr && parsedItem.ID() == folder.Name() && parsedItem.Type() != L"script")
                    {
                        items.emplace_back(parsedItem);
                    }
                }
                catch (hresult_error const&) {}
            }
        }
        catch (hresult_error const&) {}
        if (hookFolder != nullptr)
        {
            for (const auto& folder : co_await hookFolder.GetFoldersAsync())
            {
                try
                {
                    auto descriptionFile = co_await folder.GetFileAsync(L"description.json");
                    auto fileContent = co_await FileIO::ReadTextAsync(descriptionFile);
                    auto parsedItem = CelestiaAppComponent::ResourceItem::TryParse(fileContent);
                    if (parsedItem != nullptr && parsedItem.ID() == folder.Name() && parsedItem.Type() == L"hook")
                    {
                        std::erase_if(items, [&parsedItem](auto const& item) {
                            return item.Type() == L"hook" && item.ID() == parsedItem.ID();
                        });
                        items.emplace_back(parsedItem);
                    }
                }
                catch (hresult_error const& error)
                {
                    CelestiaComponent::CelestiaLogger::Log(error.message());
                }
            }
        }
        std::sort(items.begin(), items.end(), CompareResourceItems);
        
        co_return single_threaded_vector<CelestiaAppComponent::ResourceItem>({ items.begin(), items.end() });
    }

    IAsyncOperation<Collections::IVector<hstring>> ResourceManager::InstalledLuaHooks()
    {
        auto lifetime = get_strong();
        std::vector<CelestiaAppComponent::ResourceItem> hooks;
        for (const auto& item : co_await InstalledItems())
            if (item.Type() == L"hook")
                hooks.emplace_back(item);
        std::sort(hooks.begin(), hooks.end(), [](auto const& lhs, auto const& rhs) { return lhs.ID() < rhs.ID(); });
        std::vector<hstring> paths;
        for (const auto& item : hooks)
        {
            if (!IsHookEnabled(item.ID()))
                continue;
            std::wstring mainScriptName(item.MainScriptName());
            if (mainScriptName.empty())
            {
                CelestiaComponent::CelestiaLogger::Log(L"Unable to load hook add-on " + item.ID() + L": mainScriptName is missing");
                continue;
            }
            std::replace(mainScriptName.begin(), mainScriptName.end(), L'/', L'\\');
            paths.emplace_back(PathHelper::Combine(ItemPath(item), mainScriptName));
        }
        co_return single_threaded_vector<hstring>(std::move(paths));
    }

    bool ResourceManager::IsHookEnabled(hstring const& identifier)
    {
        auto hooks = AppDataHelper::LocalSettings().Containers().TryLookup(L"installedHooks");
        if (hooks == nullptr)
            return true;
        auto configuration = hooks.Containers().TryLookup(identifier);
        if (configuration == nullptr)
            return true;
        auto value = configuration.Values().TryLookup(L"enabled");
        return value == nullptr || unbox_value<bool>(value);
    }

    void ResourceManager::SetHookEnabled(hstring const& identifier, bool enabled)
    {
        auto hooks = AppDataHelper::LocalSettings().CreateContainer(L"installedHooks", Microsoft::Windows::Storage::ApplicationDataCreateDisposition::Always);
        auto configuration = hooks.CreateContainer(identifier, Microsoft::Windows::Storage::ApplicationDataCreateDisposition::Always);
        configuration.Values().Insert(L"enabled", box_value(enabled));
    }

    IAsyncOperation<CelestiaAppComponent::ResourceItem> ResourceManager::InstalledItem(CelestiaAppComponent::ResourceItem const item)
    {
        CelestiaAppComponent::ResourceItem itemOnDisk = nullptr;
        try
        {
            auto folder = co_await StorageFolder::GetFolderFromPathAsync(ItemPath(item));
            auto descriptionFile = co_await folder.GetFileAsync(L"description.json");
            auto fileContent = co_await FileIO::ReadTextAsync(descriptionFile);
            itemOnDisk = CelestiaAppComponent::ResourceItem::TryParse(fileContent);
        }
        catch (hresult_error const&) {}
        co_return itemOnDisk;
    }

    event_token ResourceManager::DownloadProgressUpdate(EventHandler<CelestiaAppComponent::ResourceManagerDownloadProgressArgs> const& handler)
    {
        return downloadProgressUpdateEvent.add(handler);
    }

    void ResourceManager::DownloadProgressUpdate(event_token const& token)
    {
        downloadProgressUpdateEvent.remove(token);
    }

    event_token ResourceManager::DownloadSuccess(EventHandler<CelestiaAppComponent::ResourceManagerDownloadSuccessArgs> const& handler)
    {
        return downloadSuccessEvent.add(handler);
    }

    void ResourceManager::DownloadSuccess(event_token const& token)
    {
        downloadSuccessEvent.remove(token);
    }

    event_token ResourceManager::DownloadFailure(EventHandler<CelestiaAppComponent::ResourceManagerDownloadFailureArgs> const& handler)
    {
        return downloadFailureEvent.add(handler);
    }

    void ResourceManager::DownloadFailure(event_token const& token)
    {
        downloadFailureEvent.remove(token);
    }
}
