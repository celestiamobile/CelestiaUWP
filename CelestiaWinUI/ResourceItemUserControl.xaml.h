// ResourceItemUserControl.xaml.h
//
// Copyright (C) 2025, Celestia Development Team
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.

#pragma once

#include "ResourceItemUserControl.g.h"

namespace winrt::CelestiaWinUI::implementation
{
    struct ResourceItemUserControl : ResourceItemUserControlT<ResourceItemUserControl>
    {
        ResourceItemUserControl(CelestiaComponent::CelestiaAppCore const& appCore, CelestiaComponent::CelestiaRenderer const& renderer, CelestiaAppComponent::ResourceItem const& item, CelestiaAppComponent::ResourceManager const& resourceManager, CelestiaWinUI::WebWindowProvider const& windowProvider);
        void InitializeComponent();

        fire_and_forget ActionButton_Click(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void UpdateButton_Click(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void GoButton_Click(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
        fire_and_forget HookSwitch_Toggled(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);

        void ResourceManager_DownloadProgressUpdate(Windows::Foundation::IInspectable const&, CelestiaAppComponent::ResourceManagerDownloadProgressArgs const&);
        void ResourceManager_DownloadSuccess(Windows::Foundation::IInspectable const&, CelestiaAppComponent::ResourceManagerDownloadSuccessArgs const&);
        fire_and_forget ResourceManager_DownloadFailure(Windows::Foundation::IInspectable const&, CelestiaAppComponent::ResourceManagerDownloadFailureArgs const&);

        void CloseWebViewIfNeeded();
        Windows::Foundation::IAsyncAction RequestUninstall();

    private:
        CelestiaComponent::CelestiaAppCore appCore;
        CelestiaComponent::CelestiaRenderer renderer;
        CelestiaAppComponent::ResourceItem item;
        CelestiaAppComponent::ResourceManager resourceManager;
        CelestiaWinUI::WebWindowProvider windowProvider;
        CelestiaWinUI::SafeWebUserControl webPage{ nullptr };
        hstring installedAddonChecksum;
        bool updatingHookSwitch{ false };

        Microsoft::UI::Xaml::Style accentButtonStyle{ nullptr };
        Microsoft::UI::Xaml::Style defaultButtonStyle{ nullptr };

        void UpdateState();
        fire_and_forget RequestDownload();
        fire_and_forget ReloadItem();
        fire_and_forget ReloadItemOnDisk();
    };
}

namespace winrt::CelestiaWinUI::factory_implementation
{
    struct ResourceItemUserControl : ResourceItemUserControlT<ResourceItemUserControl, implementation::ResourceItemUserControl>
    {
    };
}
