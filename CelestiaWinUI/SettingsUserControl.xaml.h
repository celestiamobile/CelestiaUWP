// SettingsUserControl.xaml.h
//
// Copyright (C) 2025, Celestia Development Team
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.

#pragma once

#include "SettingsNavigationItemGroup.g.h"
#include "SettingsUserControl.g.h"

namespace winrt::CelestiaWinUI::implementation
{
    struct SettingsNavigationItemGroup : SettingsNavigationItemGroupT<SettingsNavigationItemGroup>
    {
        SettingsNavigationItemGroup(hstring const& title, Microsoft::UI::Xaml::Controls::Symbol icon, Windows::Foundation::Collections::IObservableVector<Windows::Foundation::IInspectable> const& items);

        hstring Title();
        Microsoft::UI::Xaml::Controls::Symbol Icon();
        Windows::Foundation::Collections::IObservableVector<Windows::Foundation::IInspectable> Items();
    private:
        hstring title;
        Microsoft::UI::Xaml::Controls::Symbol icon;
        Windows::Foundation::Collections::IObservableVector<Windows::Foundation::IInspectable> items;
    };

    struct SettingsUserControl : SettingsUserControlT<SettingsUserControl>
    {
        SettingsUserControl(CelestiaComponent::CelestiaAppCore const& appCore, CelestiaComponent::CelestiaRenderer const& renderer, CelestiaAppComponent::AppSettings const& appSettings, Microsoft::Windows::Storage::ApplicationDataContainer const& localSettings, Windows::Foundation::Collections::IVector<hstring> const& availableLanguages, Windows::Foundation::IReference<int32_t> maximumDisplayFrequency, CelestiaComponent::DisplayInformation const& displayInformation, CelestiaWinUI::FeatureFlags const& featureFlags, CelestiaWinUI::SettingParameter const& parameter);
        void InitializeComponent();

        Windows::Foundation::Collections::IObservableVector<CelestiaWinUI::SettingsNavigationItemGroup> ItemGroups();
        Microsoft::UI::Xaml::UIElement TitleBarElement();
        void ResetLab_Click(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void HideLab_Click(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);

        void NavigationView_SelectionChanged(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::Controls::NavigationViewSelectionChangedEventArgs const& args);
        void NavigationView_DisplayModeChanged(Microsoft::UI::Xaml::Controls::NavigationView const&, Microsoft::UI::Xaml::Controls::NavigationViewDisplayModeChangedEventArgs const& args);
        void PaneToggleButton_Click(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
    private:
        Windows::Foundation::Collections::IObservableVector<CelestiaWinUI::SettingsNavigationItemGroup> itemGroups;
        CelestiaWinUI::SettingParameter parameter;
        CelestiaWinUI::SettingsNavigationItemGroup labGroup{ nullptr };

        void ItemGroupSelected(CelestiaWinUI::SettingsNavigationItemGroup const& itemGroup);
   };
}

namespace winrt::CelestiaWinUI::factory_implementation
{
    struct SettingsNavigationItemGroup : SettingsNavigationItemGroupT<SettingsNavigationItemGroup, implementation::SettingsNavigationItemGroup>
    {
    };

    struct SettingsUserControl : SettingsUserControlT<SettingsUserControl, implementation::SettingsUserControl>
    {
    };
}
