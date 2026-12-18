// MainWindow.xaml.h
//
// Copyright (C) 2025, Celestia Development Team
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.

#pragma once

#include <atomic>
#include <cstddef>
#include <memory>

#include "MainWindow.g.h"

namespace winrt::CelestiaWinUI::implementation
{
    struct MainWindow : MainWindowT<MainWindow>
    {
        MainWindow();
        void InitializeComponent();

        void WillActivate(Microsoft::Windows::AppLifecycle::AppActivationArguments const& args);

    private:
        static constexpr uint32_t MaximumContextMenuDepth = 2;
        static constexpr std::size_t MaximumContextMenuBrowserItems = 100;
        struct ContextMenuState
        {
            std::size_t remainingItems{ MaximumContextMenuBrowserItems };
            std::vector<std::pair<hstring, CelestiaComponent::CelestiaAction>> actions;
        };

        struct PendingSystemAccessRequest
        {
            hstring scriptPath;
            winrt::handle completed;
            bool granted{ false };
        };

        winrt::handle systemAccessShutdownEvent;
        Microsoft::UI::Xaml::Controls::ContentDialog systemAccessDialog{ nullptr };
        weak_ref<Microsoft::UI::Xaml::Controls::ContentDialog> scriptTextDialog;

        CelestiaComponent::CelestiaAppCore appCore{ nullptr };
        CelestiaComponent::CelestiaRenderer renderer{ nullptr };
        CelestiaAppComponent::AppSettings appSettings{ nullptr };
        CelestiaAppComponent::GamepadManager gamepadManager{ nullptr };
        CelestiaAppComponent::ResourceManager resourceManager{ nullptr };
        int32_t requestedScale{ 0 };
        float scale{ 1.0f };
        float textScaleFactor{ 1.0f };
        std::atomic<bool> readyForInput{ false };
        hstring defaultParentPath{ L""};
        hstring defaultResourcePath{ L"" };
        hstring defaultConfigFilePath{ L"" };
        Windows::Storage::StorageFolder extraAddonFolder{ nullptr };
        Windows::Storage::StorageFolder extraScriptFolder{ nullptr };
        Windows::Storage::StorageFolder extraHookFolder{ nullptr };
        std::vector<hstring> luaHookPaths;
        hstring extraAddonFolderPath{ L"" };
        hstring extraScriptFolderPath{ L"" };
        hstring extraHookFolderPath{ L"" };
        std::vector<hstring> availableLanguages;
        bool isMouseHidden{ false };
        std::optional<Windows::Foundation::Point> lastMousePosition{ std::nullopt };
        std::optional<Windows::Foundation::Point> lastMouseGlobalPosition{ std::nullopt };
        std::optional<CelestiaComponent::CelestiaMouseButton> currentPressedButton{ std::nullopt };
        std::optional<uint32_t> currentPointerId{ std::nullopt };
        Windows::UI::ViewManagement::UISettings motionSettings{ nullptr };
        Windows::Storage::StorageFile scriptFileToOpen{ nullptr };
        Windows::Foundation::Uri urlToOpen{ nullptr };
        bool isXbox{ false };
        CelestiaWinUI::FeatureFlags featureFlags;
        bool isGLViewFocused{ false };
        std::atomic<bool> isClosed{ false };

        void PrepareForClose();
        void ResetPointerInteraction();

        bool StartEngine(hstring const resourcePath, hstring const& configPath, hstring const& locale, CelestiaComponent::CelestiaLayoutDirection layoutDirection, Windows::Data::Json::JsonObject const& defaultSettings);
        Windows::Foundation::IAsyncAction CreateExtraFolders();
        void ShowLoadingFailure();
        void UpdateScale(bool updateCelestia);
        void SetUpGLViewInteractions();
        void PopulateMenuBar(hstring const& resourcePath);
        void ShowTimeSetting();
        Windows::Foundation::IAsyncAction ShowTimeSetting(double julianDay);
        Windows::Foundation::IAsyncAction ShowGotoObject();
        Windows::Foundation::IAsyncAction ShowObjectNotFound();
        Windows::Foundation::IAsyncAction PickScript();
        Windows::Foundation::IAsyncAction OpenFileOrURL();
        void CopyURL();
        Windows::Foundation::IAsyncAction PasteURL();
        void ShowSearch();
        void CaptureImage();
        Windows::Foundation::IAsyncAction SaveScreenshot(hstring const path);
        void ShowTourGuide();
        void ShowInfo(CelestiaComponent::CelestiaSelection const& selection);
        void ShowSubsystem(CelestiaComponent::CelestiaSelection const& selection);
        void ShowEclipseFinder();
        winrt::fire_and_forget ShowObserverMode();
        void ShowBrowser();
        void ShowBookmarkOrganizer();
        void ShowNewBookmark();
        Windows::Foundation::IAsyncOperation<Windows::Data::Json::JsonObject> ReadDefaultSettings();
        void ApplySettings(Windows::Data::Json::JsonObject const& defaultSettings);
        void ShowSettings(CelestiaComponent::DisplayInformation const& displayInformation);
        void ShowAddonManagement();
        winrt::fire_and_forget ShowOnlineAddons();
        void ToggleFullScreen();
        void ShowHelp();
        fire_and_forget ReportBug();
        fire_and_forget SuggestFeature();
        fire_and_forget ReportBugOrSuggestFeatureFallback();
        fire_and_forget ReportBug(Windows::Storage::StorageFile const screenshotFile, Windows::Storage::StorageFile const renderInfoFile, Windows::Storage::StorageFile const urlInfoFile, Windows::Storage::StorageFile const systemInfoFile, Windows::Storage::StorageFile const addonInfoFile, hstring const renderInfo, hstring const url);
        fire_and_forget InitialSetUpComplete();
        fire_and_forget ShowSystemAccessRequest(std::shared_ptr<PendingSystemAccessRequest> request);
        static Windows::Foundation::IAsyncOperation<hstring> ShowScriptTextRequest(weak_ref<MainWindow> window,
            Microsoft::UI::Dispatching::DispatcherQueue dispatcher, hstring scriptPath, hstring title,
            hstring message, hstring placeholder, hstring initial);
        void OpenFileIfReady(Windows::Storage::StorageFile const scriptFileToOpen);
        void OpenURLIfReady(Windows::Foundation::Uri const urlToOpen);
        Windows::Foundation::IAsyncOperation<bool> OpenURL(Windows::Foundation::Uri const url);
        void OpenArticle(hstring const& id, hstring const& title, bool trackLastNewsID);

        HWND WindowHandle();
        Windows::Foundation::IAsyncOperation<hstring> GetLocale(hstring const& localePath);

        void GLView_Loaded();
        winrt::fire_and_forget SetUpWindow();
        void AppCore_ShowContextMenu(Windows::Foundation::IInspectable const&, CelestiaComponent::ShowContextMenuArgs const& args);
        void AppCore_FatalError(Windows::Foundation::IInspectable const&, CelestiaComponent::FatalErrorArgs const& args);
        void AppCore_SystemAccessRequest(Windows::Foundation::IInspectable const&, CelestiaComponent::SystemAccessRequestArgs const& args);
        void GLView_PointerPressed(Windows::Foundation::IInspectable const& sender, Microsoft::UI::Xaml::Input::PointerRoutedEventArgs const& args);
        void GLView_PointerMoved(Windows::Foundation::IInspectable const& sender, Microsoft::UI::Xaml::Input::PointerRoutedEventArgs const& args);
        void GLView_PointerReleased(Windows::Foundation::IInspectable const& sender, Microsoft::UI::Xaml::Input::PointerRoutedEventArgs const& args);
        void CancelInteraction();
        void GLView_PointerWheelChanged(Windows::Foundation::IInspectable const& sender, Microsoft::UI::Xaml::Input::PointerRoutedEventArgs const& args);
        void FocusManager_GotFocus(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::Input::FocusManagerGotFocusEventArgs const& args);
        void FocusHelperControl_CharacterReceived(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::Input::CharacterReceivedRoutedEventArgs const& args);
        void FocusHelperControl_KeyDown(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::Input::KeyRoutedEventArgs const& args);
        void FocusHelperControl_KeyUp(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::Input::KeyRoutedEventArgs const& args);
        void MenuBar_KeyUp(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::Input::KeyRoutedEventArgs const& args);
        Microsoft::UI::Xaml::Controls::MenuFlyoutItemBase CreateMenuItem(CelestiaComponent::CelestiaBrowserItem const item, CelestiaComponent::CelestiaSelection const& parentSelection, uint32_t depth, std::shared_ptr<ContextMenuState> const& state);
        std::vector<Microsoft::UI::Xaml::Controls::MenuFlyoutItemBase> CreateChildMenuItems(CelestiaComponent::CelestiaBrowserItem const& item, CelestiaComponent::CelestiaSelection const& selection, uint32_t depth, std::shared_ptr<ContextMenuState> const& state, bool fallbackReserved = false);
        Windows::Foundation::IReference<int32_t> MaximumDisplayFrequency();
    };
}

namespace winrt::CelestiaWinUI::factory_implementation
{
    struct MainWindow : MainWindowT<MainWindow, implementation::MainWindow>
    {
    };
}
