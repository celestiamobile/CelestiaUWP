// ResourceManager.h
//
// Copyright (C) 2025, Celestia Development Team
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.

#pragma once

#include "ResourceManager.g.h"
#include "ResourceManagerDownloadProgressArgs.g.h"
#include "ResourceManagerDownloadSuccessArgs.g.h"
#include "ResourceManagerDownloadFailureArgs.g.h"

namespace winrt::CelestiaAppComponent::implementation
{
    struct ResourceManagerDownloadProgressArgs : ResourceManagerDownloadProgressArgsT<ResourceManagerDownloadProgressArgs>
    {
        ResourceManagerDownloadProgressArgs(CelestiaAppComponent::ResourceItem const& item, double progress) : item(item), progress(progress) {};
        CelestiaAppComponent::ResourceItem Item() { return item; };
        double Progress() { return progress; };
    private:
        CelestiaAppComponent::ResourceItem item;
        double progress;
    };

    struct ResourceManagerDownloadSuccessArgs : ResourceManagerDownloadSuccessArgsT<ResourceManagerDownloadSuccessArgs>
    {
        ResourceManagerDownloadSuccessArgs(CelestiaAppComponent::ResourceItem const& item) : item(item) {};
        CelestiaAppComponent::ResourceItem Item() { return item; };
    private:
        CelestiaAppComponent::ResourceItem item;
    };

    struct ResourceManagerDownloadFailureArgs : ResourceManagerDownloadFailureArgsT<ResourceManagerDownloadFailureArgs>
    {
        ResourceManagerDownloadFailureArgs(CelestiaAppComponent::ResourceItem const& item, CelestiaAppComponent::ResourceErrorType errorType, hstring const& contextPath = L"") : item(item), errorType(errorType), contextPath(contextPath) {};
        CelestiaAppComponent::ResourceItem Item() { return item; };
        CelestiaAppComponent::ResourceErrorType ErrorType() { return errorType; };
        hstring ContextPath() { return contextPath; };
    private:
        CelestiaAppComponent::ResourceItem item;
        CelestiaAppComponent::ResourceErrorType errorType;
        hstring contextPath;
    };

    struct ResourceManager : ResourceManagerT<ResourceManager>
    {
        ResourceManager(Windows::Storage::StorageFolder const& addonFolder, Windows::Storage::StorageFolder const& scriptFolder);
        ResourceManager(Windows::Storage::StorageFolder const& addonFolder, Windows::Storage::StorageFolder const& scriptFolder, Windows::Storage::StorageFolder const& hookFolder);
        Windows::Foundation::IAsyncOperation<Windows::Foundation::Collections::IVector<hstring>> InstalledLuaHooks();
        bool IsHookEnabled(hstring const& identifier);
        void SetHookEnabled(hstring const& identifier, bool enabled);

        hstring ItemPath(CelestiaAppComponent::ResourceItem const& item);
        hstring ScriptPath(CelestiaAppComponent::ResourceItem const& item);
        CelestiaAppComponent::ResourceItemState StateForItem(CelestiaAppComponent::ResourceItem const& item);
        void Download(CelestiaAppComponent::ResourceItem const& item);
        Windows::Foundation::IAsyncAction DownloadAsync(CelestiaAppComponent::ResourceItem const item);
        void Cancel(CelestiaAppComponent::ResourceItem const& item);
        Windows::Foundation::IAsyncAction Uninstall(CelestiaAppComponent::ResourceItem const item);

        Windows::Foundation::IAsyncOperation<Windows::Foundation::Collections::IVector<CelestiaAppComponent::ResourceItem>> InstalledItems();
        Windows::Foundation::IAsyncOperation<CelestiaAppComponent::ResourceItem> InstalledItem(CelestiaAppComponent::ResourceItem const item);

        event_token DownloadProgressUpdate(Windows::Foundation::EventHandler<CelestiaAppComponent::ResourceManagerDownloadProgressArgs> const&);
        void DownloadProgressUpdate(event_token const&);
        event_token DownloadSuccess(Windows::Foundation::EventHandler<CelestiaAppComponent::ResourceManagerDownloadSuccessArgs> const&);
        void DownloadSuccess(event_token const&);
        event_token DownloadFailure(Windows::Foundation::EventHandler<CelestiaAppComponent::ResourceManagerDownloadFailureArgs> const&);
        void DownloadFailure(event_token const&);

    private:
        struct DownloadTask
        {
            guid identifier;
            Windows::Foundation::IAsyncAction operation;
        };

        Windows::Foundation::IAsyncAction RunDownloadAsync(CelestiaAppComponent::ResourceItem item, guid identifier);

        template<typename Token>
        Windows::Foundation::IAsyncAction DownloadAndFinalizeAsync(CelestiaAppComponent::ResourceItem item, guid identifier, Token cancellation);

        Windows::Storage::StorageFolder addonFolder;
        Windows::Storage::StorageFolder scriptFolder;
        Windows::Storage::StorageFolder hookFolder{ nullptr };
        std::unordered_map<hstring, DownloadTask> tasks;

        event<Windows::Foundation::EventHandler<CelestiaAppComponent::ResourceManagerDownloadProgressArgs>> downloadProgressUpdateEvent;
        event<Windows::Foundation::EventHandler<CelestiaAppComponent::ResourceManagerDownloadSuccessArgs>> downloadSuccessEvent;
        event<Windows::Foundation::EventHandler<CelestiaAppComponent::ResourceManagerDownloadFailureArgs>> downloadFailureEvent;
    };
}

namespace winrt::CelestiaAppComponent::factory_implementation
{
    struct ResourceManager : ResourceManagerT<ResourceManager, implementation::ResourceManager>
    {
    };
}
