// MainWindow.xaml.cpp
//
// Copyright (C) 2025, Celestia Development Team
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.

#include "pch.h"
#include "MainWindow.xaml.h"
#if __has_include("MainWindow.g.cpp")
#include "MainWindow.g.cpp"
#endif

#include <fmt/format.h>
#include <fmt/printf.h>
#include <chrono>
#include <shlobj_core.h>
#pragma comment(lib, "shell32.lib")

#ifndef _DEBUG
#define SUPPORTS_SENTRY
#include <sentry.h>
#endif

using namespace winrt;
using namespace CelestiaAppComponent;
using namespace CelestiaComponent;
using namespace Microsoft::UI::Xaml;
using namespace Microsoft::UI::Xaml::Controls;
using namespace Microsoft::Windows::Storage::Pickers;
using namespace Windows::Data::Json;
using namespace Windows::Foundation;
using namespace Windows::Globalization;
using namespace Windows::Storage;
using namespace Windows::System;
using namespace Windows::UI::ViewManagement;

namespace winrt::CelestiaWinUI::implementation
{
    enum class ObjectURLAction
    {
        Select, Go, Center, Follow, Chase, Track, SyncOrbit, Lock, Land,
    };

    MainWindow::MainWindow()
    {
        systemAccessShutdownEvent.attach(CreateEvent(nullptr, true, false, nullptr));
        if (!systemAccessShutdownEvent)
            throw_last_error();

        CelestiaAppCore::SetUpLocale();
        appCore = CelestiaAppCore();
        appCore.SetScriptTextRequestHandler([window{ get_weak() }, dispatcher{ DispatcherQueue() }](hstring const& scriptPath,
            hstring const& title, hstring const& message, hstring const& placeholder, hstring const& initial)
            {
                return ShowScriptTextRequest(window, dispatcher, scriptPath, title, message, placeholder, initial);
            });
        appSettings = CelestiaAppComponent::AppSettings(AppDataHelper::LocalSettings());

        isXbox = Windows::System::Profile::AnalyticsInfo::VersionInfo().DeviceFamily() == L"Windows.Xbox";

        defaultParentPath = PackageHelper::InstalledLocationPath();
        defaultResourcePath = PathHelper::Combine(defaultParentPath, L"CelestiaResources");
        defaultConfigFilePath = PathHelper::Combine(defaultResourcePath, L"celestia.cfg");
    }

    void MainWindow::InitializeComponent()
    {
        MainWindowT::InitializeComponent();

        Title(L"Celestia");
        WindowHelper::SetWindowIcon(*this);
        WindowHelper::SetWindowTheme(*this);

        GLView().Loaded([weak_this{ get_weak() }](IInspectable const&, RoutedEventArgs const&)
            {
                auto strong_this { weak_this.get() };
                if (strong_this)
                    strong_this->GLView_Loaded();
            });

        Closed([weak_this{ get_weak() }](auto&&, auto&&)
            {
                auto strong_this{ weak_this.get() };
                if (strong_this)
                    strong_this->PrepareForClose();
            });

        AppWindow().Closing([weak_this{ get_weak() }](auto&&, auto&&)
            {
                auto strong_this{ weak_this.get() };
                if (strong_this)
                    strong_this->PrepareForClose();
            });
    }

    static void HideScriptTextDialog(weak_ref<ContentDialog> const& weakDialog)
    {
        if (auto dialog = weakDialog.get())
        {
            try
            {
                dialog.Hide();
            }
            catch (hresult_error const& error)
            {
                CelestiaLogger::Log(L"Unable to dismiss script input dialog: " + error.message());
            }
        }
    }

    void MainWindow::PrepareForClose()
    {
        if (isClosed.exchange(true))
            return;

        check_bool(SetEvent(systemAccessShutdownEvent.get()));
        HideScriptTextDialog(scriptTextDialog);
        if (systemAccessDialog != nullptr)
        {
            try
            {
                systemAccessDialog.Hide();
            }
            catch (hresult_error const& error)
            {
                CelestiaLogger::Log(L"Unable to dismiss script permission dialog: " + error.message());
            }
        }

        readyForInput = false;
        ResetPointerInteraction();
        GLView().IsHitTestVisible(false);
        MenuBar().IsEnabled(false);
    }

    void MainWindow::ResetPointerInteraction()
    {
        CancelInteraction();
    }

    void MainWindow::WillActivate(Microsoft::Windows::AppLifecycle::AppActivationArguments const& args)
    {
        using namespace Windows::ApplicationModel::Activation;
        using Microsoft::Windows::AppLifecycle::ExtendedActivationKind;

        if (args == nullptr) return;

        auto kind = args.Kind();
        if (kind == ExtendedActivationKind::File)
        {
            if (auto fileArgs = args.Data().try_as<FileActivatedEventArgs>())
            {
                auto file = fileArgs.Files().GetAt(0).as<Windows::Storage::StorageFile>();
                OpenFileIfReady(file);
            }
        }
        else if (kind == ExtendedActivationKind::Protocol)
        {
            if (auto protocolArgs = args.Data().try_as<ProtocolActivatedEventArgs>())
            {
                OpenURLIfReady(protocolArgs.Uri());
            }
        }
    }

    void MainWindow::GLView_Loaded()
    {
        featureFlags = FeatureFlags::Get(AppDataHelper::LocalSettings());
        requestedScale = appSettings.RenderingScale();
        UpdateScale(false);

        DispatcherQueue().TryEnqueue(Microsoft::UI::Dispatching::DispatcherQueuePriority::Normal, [weak_this{ get_weak() }]()
            {
                auto strong_this{ weak_this.get() };
                if (strong_this == nullptr || strong_this->isClosed) return;
                strong_this->SetUpWindow();
            });
    }

    fire_and_forget MainWindow::SetUpWindow()
    {
        auto strong_this = get_strong();
        if (isClosed)
            co_return;

        auto customDataFolderPath = appSettings.DataDirectoryPath();
        auto customConfigFilePath = appSettings.ConfigFilePath();

        if (customDataFolderPath.empty() && customConfigFilePath.empty())
        {
            // Read the Override path
            try
            {
                auto customDataFolder = co_await AppDataHelper::LocalFolder().GetFolderAsync(L"Override");
                if (isClosed)
                    co_return;
                auto customConfigFile = co_await customDataFolder.GetFileAsync(L"celestia.cfg");
                if (isClosed)
                    co_return;
                customDataFolderPath = customDataFolder.Path();
                customConfigFilePath = customConfigFile.Path();
            }
            catch (hresult_error const&) {}
        }

        if (isClosed)
            co_return;

        auto resourcePath = !customDataFolderPath.empty() ? customDataFolderPath : defaultResourcePath;
        auto configPath = !customConfigFilePath.empty() ? customConfigFilePath : defaultConfigFilePath;

        auto localePath = PathHelper::Combine(defaultResourcePath, L"locale");

        // Migrate override language to system
        auto overrideLocaleLegacy = appSettings.LanguageOverride();
        if (!overrideLocaleLegacy.empty())
        {
            if (AppDataHelper::IsPackaged())
            {
                try
                {
                    Windows::Globalization::ApplicationLanguages::PrimaryLanguageOverride(LocalizationHelper::ToWindowsTag(overrideLocaleLegacy));
                }
                catch (hresult_error const&) {}
                appSettings.LanguageOverride(L"");
                appSettings.Save(AppDataHelper::LocalSettings());
            }
            else
            {
                // For unpackaged apps, appSettings.LanguageOverride() is the source of truth.
                // Apply it via the Microsoft variant; the Windows variant crashes for unpackaged apps.
                try
                {
                    Microsoft::Windows::Globalization::ApplicationLanguages::PrimaryLanguageOverride(LocalizationHelper::ToWindowsTag(overrideLocaleLegacy));
                }
                catch (hresult_error const&) {}
            }
        }

        auto locale = co_await GetLocale(localePath);
        if (isClosed)
            co_return;
        WindowHelper::SetWindowFlowDirection(*this);

        auto resourceLoader{ Microsoft::Windows::ApplicationModel::Resources::ResourceLoader() };
        CelestiaLayoutDirection layoutDirection = resourceLoader.GetString(L"ApplicationFlowDirection") == L"RightToLeft" ? CelestiaLayoutDirection::RTL : CelestiaLayoutDirection::LTR;

        co_await CreateExtraFolders();
        if (isClosed)
            co_return;
        try
        {
            if (resourceManager != nullptr)
            {
                auto hooks = co_await resourceManager.InstalledLuaHooks();
                luaHookPaths.assign(hooks.begin(), hooks.end());
            }
        }
        catch (hresult_error const& error)
        {
            CelestiaLogger::Log(error.message());
            ShowLoadingFailure();
            co_return;
        }
        if (isClosed)
            co_return;
        auto defaultSettings = co_await ReadDefaultSettings();
        if (isClosed)
            co_return;

        renderer = CelestiaRenderer(appSettings.EnablePresentationMSAA(), appSettings.SwapInterval(), [weak_this{get_weak()}, resourcePath, configPath, locale, layoutDirection, defaultSettings](int32_t)
            {
                auto strong_this{ weak_this.get() };
                return (strong_this == nullptr || strong_this->isClosed) ? false : strong_this->StartEngine(resourcePath, configPath, locale, layoutDirection, defaultSettings);
            });
        renderer.RenderingFailed([weak_this{ get_weak() }, dispatcher{ DispatcherQueue() }](IInspectable const&, int32_t)
            {
                if (!dispatcher.TryEnqueue([weak_this]()
                    {
                        auto strong_this{ weak_this.get() };
                        if (strong_this == nullptr || strong_this->isClosed) return;
                        strong_this->readyForInput = false;
                        strong_this->ResetPointerInteraction();
                        strong_this->GLView().IsHitTestVisible(false);
                        strong_this->MenuBar().IsEnabled(false);
                        strong_this->LoadingText().Text(LocalizationHelper::Localize(L"Rendering stopped. Please restart Celestia.", L""));
                        strong_this->LoadingTextContainer().Visibility(Visibility::Visible);
                    }))
                {
                    CelestiaLogger::Log(L"Unable to show rendering failure: dispatcher queue is shutting down");
                }
            });
        renderer.SetCorePointer(appCore.Pointer());
        renderer.SetSurface(GLView(), scale);
        co_await renderer.Start();
    }

    bool MainWindow::StartEngine(hstring const resourcePath, hstring const& configPath, hstring const& locale, CelestiaLayoutDirection layoutDirection, JsonObject const& defaultSettings)
    {
        CelestiaAppCore::InitGL();

        std::vector<hstring> extraPaths;
        if (!extraAddonFolderPath.empty())
            extraPaths.emplace_back(extraAddonFolderPath);
        if (!extraHookFolderPath.empty())
            extraPaths.emplace_back(extraHookFolderPath);

        SetCurrentDirectoryW(resourcePath.c_str());
        hstring localeDirectory = PathHelper::Combine(resourcePath, L"locale");
        CelestiaAppCore::SetLocaleDirectory(localeDirectory, locale);

        auto ref = get_strong(); // Keep it alive
        bool loadSuccess = appCore.StartSimulation(configPath, extraPaths, luaHookPaths, featureFlags.MeshLod(), featureFlags.ReverseZ(), [weak_this{ get_weak() }](hstring const status) {
            auto strong_this{ weak_this.get() };
            if (strong_this == nullptr || strong_this->isClosed) return;
            strong_this->DispatcherQueue().TryEnqueue(Microsoft::UI::Dispatching::DispatcherQueuePriority::Normal, [weak_this{ strong_this->get_weak() }, status]()
                {
                    auto strong_this{ weak_this.get() };
                    if (strong_this == nullptr || strong_this->isClosed) return;
                    auto textToDisplay = to_hstring(fmt::sprintf(to_string(LocalizationHelper::Localize(L"Loading: %s", L"Celestia initialization, loading file")), to_string(status)));
                    strong_this->LoadingText().Text(textToDisplay);
                });
            });
        if (!loadSuccess)
        {
            if (resourcePath != defaultResourcePath || configPath != defaultConfigFilePath)
            {
                if (isClosed)
                    return false;

                // Try to restore originial settings
                DispatcherQueue().TryEnqueue(Microsoft::UI::Dispatching::DispatcherQueuePriority::Normal, [weak_this{ get_weak() }]()
                    {
                        auto strong_this{ weak_this.get() };
                        if (strong_this == nullptr) return;
                        ContentDialogHelper::ShowAlert(strong_this->Content(), LocalizationHelper::Localize(L"Error Loading Data", L""), LocalizationHelper::Localize(L"Error loading data, fallback to original configuration.", L""));
                    });
                SetCurrentDirectoryW(defaultResourcePath.c_str());
                CelestiaAppCore::SetLocaleDirectory(PathHelper::Combine(defaultResourcePath, L"locale"), locale);
                if (!appCore.StartSimulation(defaultConfigFilePath, extraPaths, luaHookPaths, featureFlags.MeshLod(), featureFlags.ReverseZ(), [weak_this{ get_weak() }](hstring const status) {
                    auto strong_this{ weak_this.get() };
                    if (strong_this == nullptr || strong_this->isClosed) return;
                    strong_this->DispatcherQueue().TryEnqueue(Microsoft::UI::Dispatching::DispatcherQueuePriority::Normal, [weak_this{ strong_this->get_weak() }, status]()
                        {
                            auto strong_this{ weak_this.get() };
                            if (strong_this == nullptr || strong_this->isClosed) return;
                            auto textToDisplay = to_hstring(fmt::sprintf(to_string(LocalizationHelper::Localize(L"Loading: %s", L"Celestia initialization, loading file")), to_string(status)));
                            strong_this->LoadingText().Text(textToDisplay);
                        });
                    }))
                {
                    ShowLoadingFailure();
                    return false;
                }
            }
            else
            {
                ShowLoadingFailure();
                return false;
            }
        }

        auto values = AppDataHelper::LocalSettings().Values();
        if (!values.HasKey(L"SceneMSAA"))
            values.Insert(L"SceneMSAA", box_value(appSettings.EnableMSAA()));
        auto sceneMSAA = unbox_value<bool>(values.Lookup(L"SceneMSAA"));
        if (!appCore.StartRenderer(appSettings.ShadowMapSize(), sceneMSAA ? 4 : 1, featureFlags.SystemFonts()))
        {
            ShowLoadingFailure();
            return false;
        }

        LocalizationHelper::Locale(CelestiaAppCore::Language());
        appCore.LayoutDirection(layoutDirection);
        appCore.ScreenDPI(static_cast<int>(96.0f * scale));
        appCore.PickTolerance(scale * static_cast<float>(appSettings.PickSensitivity()));
        appCore.TextScaleFactor(textScaleFactor);

        if (isClosed)
            return false;

        DispatcherQueue().TryEnqueue(Microsoft::UI::Dispatching::DispatcherQueuePriority::Normal, [weak_this{ get_weak() }, resourcePath]()
            {
                auto strong_this{ weak_this.get() };
                if (strong_this == nullptr || strong_this->isClosed) return;
                strong_this->UpdateScale(true);
                strong_this->GLView().CompositionScaleChanged([weak_this](auto const&, auto const&)
                    {
                        if (auto window = weak_this.get(); window && !window->isClosed)
                            window->UpdateScale(true);
                    });
                strong_this->LoadingTextContainer().Visibility(Visibility::Collapsed);
                strong_this->SetUpGLViewInteractions();
                strong_this->PopulateMenuBar(resourcePath);
                strong_this->InitialSetUpComplete();
            });

        ApplySettings(defaultSettings);

        appCore.Start();

        readyForInput = true;

        if (isClosed)
            return false;

        DispatcherQueue().TryEnqueue(Microsoft::UI::Dispatching::DispatcherQueuePriority::Normal, [weak_this{ get_weak() }]()
            {
                auto strong_this{ weak_this.get() };
                if (strong_this == nullptr || strong_this->isClosed) return;
                strong_this->OpenFileOrURL();
            });
        return true;
    }

    IAsyncAction MainWindow::CreateExtraFolders()
    {
        auto folder{ AppDataHelper::LocalFolder() };
        try
        {
            auto mainFolder = co_await folder.CreateFolderAsync(L"CelestiaResources", CreationCollisionOption::OpenIfExists);
            extraAddonFolder = co_await mainFolder.CreateFolderAsync(L"extras", CreationCollisionOption::OpenIfExists);
            extraAddonFolderPath = extraAddonFolder.Path();
            extraScriptFolder = co_await mainFolder.CreateFolderAsync(L"scripts", CreationCollisionOption::OpenIfExists);
            extraScriptFolderPath = extraScriptFolder.Path();
            extraHookFolder = co_await mainFolder.CreateFolderAsync(L"hooks", CreationCollisionOption::OpenIfExists);
            extraHookFolderPath = extraHookFolder.Path();
            resourceManager = ResourceManager(extraAddonFolder, extraScriptFolder, extraHookFolder);
        }
        catch (hresult_error const& error)
        {
            CelestiaLogger::Log(error.message());
        }
    }

    IAsyncOperation<JsonObject> MainWindow::ReadDefaultSettings()
    {
        try
        {
            auto installedFolder = co_await StorageFolder::GetFolderFromPathAsync(PackageHelper::InstalledLocationPath());
            auto file = co_await installedFolder.GetFileAsync(L"defaults.json");
            auto text = co_await FileIO::ReadTextAsync(file);
            co_return JsonObject::Parse(text);
        }
        catch (hresult_error const&)
        {
            co_return nullptr;
        }
    }

    void MainWindow::ApplySettings(JsonObject const& defaultSettings)
    {
        auto localSettings = AppDataHelper::LocalSettings();
        auto values = localSettings.Values();
        if (defaultSettings != nullptr)
        {
            if (!unbox_value_or<bool>(values.TryLookup(L"StarColorsIlluminantEMigrated"), false))
            {
                auto starColors = unbox_value_or<int32_t>(values.TryLookup(L"StarColors"), 0);
                if (starColors >= 1 && starColors <= 3)
                    values.Insert(L"StarColors", box_value(starColors + 1));
                values.Insert(L"StarColorsIlluminantEMigrated", box_value(true));
            }
            for (const auto& [key, value] : defaultSettings)
            {
                auto customSetting = localSettings.Values().TryLookup(key);
                auto potentialBooleanEntry = CelestiaExtension::GetBooleanEntryByName(key);
                if (potentialBooleanEntry != CelestiaSettingBooleanEntry::None)
                {
                    bool currentValue = false;
                    if (value.ValueType() == JsonValueType::Boolean)
                        currentValue = value.GetBoolean();
                    else
                        currentValue = value.GetNumber() > 0.5;
                    if (customSetting != nullptr)
                        currentValue = unbox_value_or<bool>(customSetting, currentValue);
                    CelestiaExtension::SetCelestiaBooleanValue(appCore, potentialBooleanEntry, currentValue);
                    continue;
                }
                auto potentialInt32Entry = CelestiaExtension::GetInt32EntryByName(key);
                if (potentialInt32Entry != CelestiaSettingInt32Entry::None)
                {
                    int32_t currentValue = static_cast<int32_t>(value.GetNumber());
                    if (customSetting != nullptr)
                        currentValue = unbox_value_or<int32_t>(customSetting, currentValue);
                    CelestiaExtension::SetCelestiaInt32Value(appCore, potentialInt32Entry, currentValue);
                    continue;
                }
                auto potentialSingleEntry = CelestiaExtension::GetSingleEntryByName(key);
                if (potentialSingleEntry != CelestiaSettingSingleEntry::None)
                {
                    float currentValue = static_cast<float>(value.GetNumber());
                    if (customSetting != nullptr)
                        currentValue = unbox_value_or<float>(customSetting, currentValue);
                    CelestiaExtension::SetCelestiaSingleValue(appCore, potentialSingleEntry, currentValue);
                    continue;
                }
            }
        }

        // Apply the rollout gate last, even if defaults are unavailable; never save the forced value.
        auto inertiaKey = CelestiaExtension::GetNameByBooleanEntry(CelestiaSettingBooleanEntry::EnableInteractionInertia);
        appCore.EnableInteractionInertia(featureFlags.InteractionInertia() && unbox_value_or<bool>(values.TryLookup(inertiaKey), true));
    }

    void MainWindow::ShowLoadingFailure()
    {
        DispatcherQueue().TryEnqueue(Microsoft::UI::Dispatching::DispatcherQueuePriority::Normal, [weak_this{ get_weak() }]()
            {
                auto strong_this{ weak_this.get() };
                if (strong_this == nullptr) return;
                strong_this->LoadingText().Text(LocalizationHelper::Localize(L"Loading Celestia failed\u2026", L"Celestia loading failed"));
            });
    }

    void MainWindow::UpdateScale(bool updateCelestia)
    {
        auto scaleValue = requestedScale >= 1 && requestedScale <= 4
            ? static_cast<float>(requestedScale) : WindowHelper::GetWindowScaleFactor(*this);

        auto textScaleFactorValue = static_cast<float>(Windows::UI::ViewManagement::UISettings().TextScaleFactor());

        if (updateCelestia && scale != scaleValue)
            renderer.SetSurface(GLView(), scaleValue);
        scale = scaleValue;
        textScaleFactor = textScaleFactorValue;
        if (updateCelestia)
        {
            renderer.EnqueueTask([weak_this{ get_weak() }, scaleValue, textScaleFactorValue]()
                {
                    auto strong_this{ weak_this.get() };
                    if (strong_this == nullptr) return;
                    strong_this->appCore.ScreenDPI(static_cast<int>(96.0f * scaleValue));
                    strong_this->appCore.PickTolerance(scaleValue * static_cast<float>(strong_this->appSettings.PickSensitivity()));
                    strong_this->appCore.TextScaleFactor(textScaleFactorValue);
                });
        }
    }

    IAsyncOperation<hstring> MainWindow::GetLocale(hstring const& localePath)
    {
        try
        {
            if (availableLanguages.empty())
            {
                auto folder{ co_await StorageFolder::GetFolderFromPathAsync(localePath) };
                auto files{ co_await folder.GetFoldersAsync() };
                std::vector<hstring> availableLocales;
                for (const auto& file : files)
                {
                    availableLocales.emplace_back(file.Name());
                }
                std::sort(availableLocales.begin(), availableLocales.end());
                availableLanguages = availableLocales;
            }
            auto resourceLoader{ Microsoft::Windows::ApplicationModel::Resources::ResourceLoader() };
            co_return resourceLoader.GetString(L"CelestiaLanguage");
        }
        catch (hresult_error const&)
        {
            co_return L"en";
        }
    }

    void AppendItem(MenuFlyout const& parent, hstring const& text, RoutedEventHandler const& click, Input::KeyboardAccelerator const& accelerator = nullptr);
    void AppendItem(MenuBarItem const& parent, hstring const& text, RoutedEventHandler const& click, Input::KeyboardAccelerator const& accelerator = nullptr);
    void AppendSubItem(MenuFlyoutSubItem const& parent, hstring const& text, RoutedEventHandler click);
    void AppendToggleSubItem(MenuFlyoutSubItem const& parent, hstring const& text, bool isChecked, RoutedEventHandler const& click);
    void AppendCharEnterItem(MenuBarItem const& item, hstring const& title, short input, CelestiaAppCore const& appCore, CelestiaRenderer const& renderer, std::optional<VirtualKey> key = std::nullopt, std::optional<VirtualKeyModifiers> modifiers = std::nullopt);
    void AppendPerformActionItem(MenuBarItem const& item, hstring const& title, CelestiaAction action, CelestiaAppCore const& appCore, CelestiaRenderer const& renderer, std::optional<VirtualKey> key = std::nullopt, std::optional<VirtualKeyModifiers> modifiers = std::nullopt);
    void PopulateBodyMenu(CelestiaBody const& body, MenuFlyout const& menu, CelestiaAppCore const& appCore, CelestiaRenderer const& renderer);

    void MainWindow::SetUpGLViewInteractions()
    {
        appCore.ShowContextMenu({ get_weak(), &MainWindow::AppCore_ShowContextMenu });
        appCore.FatalError({ get_weak(), &MainWindow::AppCore_FatalError });
        appCore.SystemAccessRequest({ get_weak(), &MainWindow::AppCore_SystemAccessRequest });
        GLView().PointerPressed({ get_weak(), &MainWindow::GLView_PointerPressed });
        GLView().PointerMoved({ get_weak(), &MainWindow::GLView_PointerMoved });
        GLView().PointerReleased({ get_weak(), &MainWindow::GLView_PointerReleased });
        GLView().PointerCanceled([weak_this{ get_weak() }](IInspectable const&, Input::PointerRoutedEventArgs const& args)
            {
                if (auto strong_this = weak_this.get(); strong_this &&
                    args.Pointer().PointerDeviceType() == Microsoft::UI::Input::PointerDeviceType::Mouse &&
                    strong_this->currentPointerId == args.Pointer().PointerId())
                    strong_this->CancelInteraction();
            });
        GLView().PointerCaptureLost([weak_this{ get_weak() }](IInspectable const&, Input::PointerRoutedEventArgs const& args)
            {
                if (auto strong_this = weak_this.get(); strong_this &&
                    args.Pointer().PointerDeviceType() == Microsoft::UI::Input::PointerDeviceType::Mouse &&
                    strong_this->currentPointerId == args.Pointer().PointerId())
                    strong_this->CancelInteraction();
            });
        Activated([weak_this{ get_weak() }](IInspectable const&, WindowActivatedEventArgs const& args)
            {
                if (auto strong_this = weak_this.get(); strong_this && args.WindowActivationState() == WindowActivationState::Deactivated)
                    strong_this->CancelInteraction();
            });
        GLView().PointerWheelChanged({ get_weak(), &MainWindow::GLView_PointerWheelChanged });
        motionSettings = UISettings();

        FocusHelperControl().Focus(FocusState::Programmatic);
        isGLViewFocused = true;
        Input::FocusManager::GotFocus({ get_weak(), &MainWindow::FocusManager_GotFocus });
        FocusHelperControl().CharacterReceived({ get_weak(), &MainWindow::FocusHelperControl_CharacterReceived });
        FocusHelperControl().KeyDown({ get_weak(), &MainWindow::FocusHelperControl_KeyDown });
        FocusHelperControl().KeyUp({ get_weak(), &MainWindow::FocusHelperControl_KeyUp });
        MenuBar().KeyUp({ get_weak() , &MainWindow::MenuBar_KeyUp });
        gamepadManager = GamepadManager(appSettings);
        renderer.SetPreRenderTask([weak_this{ get_weak() }]()
            {
                auto strong_this{ weak_this.get() };
                if (strong_this == nullptr) return;
                if (strong_this->appCore.EnableInteractionInertia() && !strong_this->motionSettings.AnimationsEnabled())
                    strong_this->appCore.InteractionUpdate(CelestiaInteractionPhase::Cancel, 0.0, 0.0);
                if (!strong_this->isGLViewFocused) return;
                strong_this->gamepadManager.PollGamepad(strong_this->appCore);
            });
    }

    void MainWindow::PopulateMenuBar(hstring const& resourcePath)
    {
        MenuBar().Visibility(isXbox ? Visibility::Collapsed : Visibility::Visible);

        MenuBarItem fileItem;
        fileItem.Title(LocalizationHelper::Localize(L"File", L"File menu"));

        AppendItem(fileItem, LocalizationHelper::Localize(L"Run Script\u2026", L""), [weak_this{ get_weak() }](IInspectable const&, RoutedEventArgs const&)
            {
                auto strong_this{ weak_this.get() };
                if (strong_this == nullptr) return;
                strong_this->PickScript();
            });

        MenuFlyoutSubItem scriptsItem;
        scriptsItem.Text(LocalizationHelper::Localize(L"Scripts", L""));

        auto scripts = CelestiaAppCore::ReadScripts(PathHelper::Combine(resourcePath, L"scripts"), true);
        for (const auto script : scripts)
        {
            AppendSubItem(scriptsItem, script.Title(), [weak_this{ get_weak() }, script](IInspectable const&, RoutedEventArgs const&)
                {
                    auto strong_this{ weak_this.get() };
                    if (strong_this == nullptr) return;
                    strong_this->appCore.RunScript(script.Filename());
                });
        }
        if (!extraScriptFolderPath.empty())
        {
            auto extraScripts = CelestiaAppCore::ReadScripts(extraScriptFolderPath, true);
            for (const auto script : extraScripts)
            {
                AppendSubItem(scriptsItem, script.Title(), [weak_this{ get_weak() }, script](IInspectable const&, RoutedEventArgs const&)
                    {
                        auto strong_this{ weak_this.get() };
                        if (strong_this == nullptr) return;
                        strong_this->appCore.RunScript(script.Filename());
                    });
            }
        }
        fileItem.Items().Append(scriptsItem);
        fileItem.Items().Append(MenuFlyoutSeparator());

        Input::KeyboardAccelerator captureImageKeyboardAccelerator;
        captureImageKeyboardAccelerator.Key(VirtualKey::F10);
        AppendItem(fileItem, LocalizationHelper::Localize(L"Capture Image", L"Take a screenshot in Celestia"), [weak_this{ get_weak() }](IInspectable const&, RoutedEventArgs const&)
            {
                auto strong_this{ weak_this.get() };
                if (strong_this == nullptr) return;
                strong_this->CaptureImage();
            }, captureImageKeyboardAccelerator);

        fileItem.Items().Append(MenuFlyoutSeparator());

        Input::KeyboardAccelerator copyKeyboardAccelerator;
        copyKeyboardAccelerator.Key(VirtualKey::C);
        copyKeyboardAccelerator.Modifiers(VirtualKeyModifiers::Control);
        AppendItem(fileItem, LocalizationHelper::Localize(L"Copy URL", L"Copy current URL to pasteboard"), [weak_this{ get_weak() }](IInspectable const&, RoutedEventArgs const&)
            {
                auto strong_this{ weak_this.get() };
                if (strong_this == nullptr) return;
                strong_this->CopyURL();
            }, copyKeyboardAccelerator);
        Input::KeyboardAccelerator pasteKeyboardAccelerator;
        pasteKeyboardAccelerator.Key(VirtualKey::V);
        pasteKeyboardAccelerator.Modifiers(VirtualKeyModifiers::Control);
        AppendItem(fileItem, LocalizationHelper::Localize(L"Paste URL", L"Paste URL from pasteboard"), [weak_this{ get_weak() }](IInspectable const&, RoutedEventArgs const&)
            {
                auto strong_this{ weak_this.get() };
                if (strong_this == nullptr) return;
                strong_this->PasteURL();
            }, pasteKeyboardAccelerator);
        fileItem.Items().Append(MenuFlyoutSeparator());

        AppendItem(fileItem, LocalizationHelper::Localize(L"Settings", L""), [weak_this{ get_weak() }](IInspectable const&, RoutedEventArgs const&)
            {
                auto strong_this{ weak_this.get() };
                if (strong_this == nullptr || strong_this->isClosed) return;
                strong_this->renderer.EnqueueTask([weak_this{ strong_this->get_weak() }]
                    {
                        auto strong_this{ weak_this.get() };
                        if (strong_this == nullptr || strong_this->isClosed) return;
                        strong_this->renderer.MakeContextCurrent();
                        auto displayInformation = strong_this->renderer.DisplayInformation();
                        strong_this->DispatcherQueue().TryEnqueue(Microsoft::UI::Dispatching::DispatcherQueuePriority::Normal, [weak_this{ strong_this->get_weak() }, displayInformation]()
                            {
                                auto strong_this{ weak_this.get() };
                                if (strong_this == nullptr || strong_this->isClosed) return;
                                strong_this->ShowSettings(displayInformation);
                            });
                    });
            });
        fileItem.Items().Append(MenuFlyoutSeparator());

        if (!isXbox)
        {
            AppendItem(fileItem, LocalizationHelper::Localize(L"Open Custom Folder", L"Open folder for customization"), [](IInspectable const&, RoutedEventArgs const&)
                {
                    Launcher::LaunchFolderAsync(AppDataHelper::LocalFolder());
                });
            fileItem.Items().Append(MenuFlyoutSeparator());
        }

        AppendItem(fileItem, LocalizationHelper::Localize(L"Exit", L"Exit Celestia"), [weak_this{ get_weak() }](IInspectable const&, RoutedEventArgs const&)
            {
                auto strong_this{ weak_this.get() };
                if (strong_this == nullptr) return;
                strong_this->Close();
            });
        MenuBarItem navigationItem;
        navigationItem.Title(LocalizationHelper::Localize(L"Navigation", L"Navigation menu"));

        AppendItem(navigationItem, LocalizationHelper::Localize(L"Get Info", L"Action for getting info about current selected object"), [weak_this{ get_weak() }](IInspectable const&, RoutedEventArgs const&)
            {
                auto strong_this{ weak_this.get() };
                if (strong_this == nullptr) return;
                strong_this->renderer.EnqueueTask([strong_this]()
                    {
                        auto selection = strong_this->appCore.Simulation().Selection();
                        if (selection.IsEmpty()) return;
                        strong_this->DispatcherQueue().TryEnqueue(Microsoft::UI::Dispatching::DispatcherQueuePriority::Normal, [strong_this, selection]()
                            {
                                strong_this->ShowInfo(selection);
                            });
                    });
            });
        navigationItem.Items().Append(MenuFlyoutSeparator());

        AppendPerformActionItem(navigationItem, LocalizationHelper::Localize(L"Select Home", L"Select the configured home object"), CelestiaAction::Home, appCore, renderer, VirtualKey::H);
        AppendItem(navigationItem, LocalizationHelper::Localize(L"Search\u2026", L"Menu item to start searching"), [weak_this{ get_weak() }](IInspectable const&, RoutedEventArgs const&)
            {
                auto strong_this{ weak_this.get() };
                if (strong_this == nullptr) return;
                strong_this->ShowSearch();
            });
        AppendItem(navigationItem, LocalizationHelper::Localize(L"Go to Object", L""), [weak_this{ get_weak() }](IInspectable const&, RoutedEventArgs const&)
            {
                auto strong_this{ weak_this.get() };
                if (strong_this == nullptr) return;
                strong_this->ShowGotoObject();
            });
        navigationItem.Items().Append(MenuFlyoutSeparator());


        std::vector<std::pair<hstring, CelestiaAction>> actions =
        {
            {LocalizationHelper::Localize(L"Center Selection", L"Center selected object"), CelestiaAction::Center},
            {LocalizationHelper::Localize(L"Go to Selection", L"Go to selected object"), CelestiaAction::GoTo},
            {LocalizationHelper::Localize(L"Follow Selection", L""), CelestiaAction::Follow},
            {LocalizationHelper::Localize(L"Sync Orbit Selection", L""), CelestiaAction::SyncOrbit},
            {LocalizationHelper::Localize(L"Track Selection", L"Track selected object"), CelestiaAction::Track}
        };

        for (const auto& [name, code] : actions)
        {
            AppendPerformActionItem(navigationItem, name, code, appCore, renderer, static_cast<VirtualKey>((static_cast<int>(code) - 32)));
        }
        navigationItem.Items().Append(MenuFlyoutSeparator());

        AppendItem(navigationItem, LocalizationHelper::Localize(L"Flight Mode", L""), [weak_this{ get_weak() }](IInspectable const&, RoutedEventArgs const&)
            {
                auto strong_this{ weak_this.get() };
                if (strong_this == nullptr) return;
                strong_this->ShowObserverMode();
            });

        MenuBarItem toolsItem;
        toolsItem.Title(LocalizationHelper::Localize(L"Tools", L"Tools menu title"));
        AppendItem(toolsItem, LocalizationHelper::Localize(L"Tour Guide", L""), [weak_this{ get_weak() }](IInspectable const&, RoutedEventArgs const&)
            {
                auto strong_this{ weak_this.get() };
                if (strong_this == nullptr) return;
                strong_this->ShowTourGuide();
            });
        AppendItem(toolsItem, LocalizationHelper::Localize(L"Star Browser", L""), [weak_this{ get_weak() }](IInspectable const&, RoutedEventArgs const&)
            {
                auto strong_this{ weak_this.get() };
                if (strong_this == nullptr) return;
                strong_this->ShowBrowser();
            });
        AppendItem(toolsItem, LocalizationHelper::Localize(L"Eclipse Finder", L""), [weak_this{ get_weak() }](IInspectable const&, RoutedEventArgs const&)
            {
                auto strong_this{ weak_this.get() };
                if (strong_this == nullptr) return;
                strong_this->ShowEclipseFinder();
            });
        toolsItem.Items().Append(MenuFlyoutSeparator());
        AppendItem(toolsItem, LocalizationHelper::Localize(L"Get Add-ons", L"Open webpage for downloading add-ons"), [weak_this{ get_weak() }](IInspectable const&, RoutedEventArgs const&)
            {
                auto strong_this{ weak_this.get() };
                if (strong_this == nullptr) return;
                strong_this->ShowOnlineAddons();
            });
        AppendItem(toolsItem, LocalizationHelper::Localize(L"Installed Add-ons", L"Open a page for managing installed add-ons"), [weak_this{ get_weak() }](IInspectable const&, RoutedEventArgs const&)
            {
                auto strong_this{ weak_this.get() };
                if (strong_this == nullptr) return;
                strong_this->ShowAddonManagement();
            });

        if (!isXbox)
        {
            toolsItem.Items().Append(MenuFlyoutSeparator());
            AppendItem(toolsItem, LocalizationHelper::Localize(L"Open Add-on Folder", L"Open the folder for add-ons"), [weak_this{ get_weak() }](IInspectable const&, RoutedEventArgs const&)
                {
                    auto strong_this{ weak_this.get() };
                    if (strong_this == nullptr) return;
                    auto folder = strong_this->extraAddonFolder;
                    if (folder != nullptr)
                        Launcher::LaunchFolderAsync(folder);
                });
            AppendItem(toolsItem, LocalizationHelper::Localize(L"Open Script Folder", L"Open the folder for scripts"), [weak_this{ get_weak() }](IInspectable const&, RoutedEventArgs const&)
                {
                    auto strong_this{ weak_this.get() };
                    if (strong_this == nullptr) return;
                    auto folder = strong_this->extraScriptFolder;
                    if (folder != nullptr)
                        Launcher::LaunchFolderAsync(folder);
                });
        }

        MenuBarItem timeItem;
        timeItem.Title(LocalizationHelper::Localize(L"Time", L""));
        AppendPerformActionItem(timeItem, LocalizationHelper::Localize(L"10x Faster", L"10x time speed"), CelestiaAction::Faster, appCore, renderer, VirtualKey::L);
        AppendPerformActionItem(timeItem, LocalizationHelper::Localize(L"10x Slower", L"0.1x time speed"), CelestiaAction::Slower, appCore, renderer, VirtualKey::K);
        AppendPerformActionItem(timeItem, LocalizationHelper::Localize(L"Freeze", L"Freeze time"), CelestiaAction::PlayPause, appCore, renderer, VirtualKey::Space);
        AppendPerformActionItem(timeItem, LocalizationHelper::Localize(L"Real Time", L"Reset time speed to 1x"), CelestiaAction::RealTime, appCore, renderer);
        AppendPerformActionItem(timeItem, LocalizationHelper::Localize(L"Reverse Time", L""), CelestiaAction::Reverse, appCore, renderer, VirtualKey::J);

        timeItem.Items().Append(MenuFlyoutSeparator());

        AppendPerformActionItem(timeItem, LocalizationHelper::Localize(L"Set to Current Time", L"Set simulation time to device"), CelestiaAction::CurrentTime, appCore, renderer);
        AppendItem(timeItem, LocalizationHelper::Localize(L"Set Time\u2026", L"Select simulation time"), [weak_this{ get_weak() }](IInspectable const&, RoutedEventArgs const&)
            {
                auto strong_this{ weak_this.get() };
                if (strong_this == nullptr) return;
                strong_this->ShowTimeSetting();
            });

        MenuBarItem viewItem;
        viewItem.Title(LocalizationHelper::Localize(L"Views", L"Menu for split views"));
        AppendCharEnterItem(viewItem, LocalizationHelper::Localize(L"Split Horizontally", L"Split view"), 18, appCore, renderer, VirtualKey::R, VirtualKeyModifiers::Control);
        AppendCharEnterItem(viewItem, LocalizationHelper::Localize(L"Split Vertically", L"Split view"), 21, appCore, renderer, VirtualKey::U, VirtualKeyModifiers::Control);
        AppendCharEnterItem(viewItem, LocalizationHelper::Localize(L"Delete Active View", L"Delete current view (in split view mode)"), 127, appCore, renderer, VirtualKey::Delete);
        AppendCharEnterItem(viewItem, LocalizationHelper::Localize(L"Delete Other Views", L"Delete views other than current view (in split view mode)"), 4, appCore, renderer, VirtualKey::D, VirtualKeyModifiers::Control);
        viewItem.Items().Append(MenuFlyoutSeparator());
        Input::KeyboardAccelerator fullScreenKeyboardAccelerator;
        fullScreenKeyboardAccelerator.Key(VirtualKey::F11);
        AppendItem(viewItem, LocalizationHelper::Localize(L"Toggle Fullscreen", L""), [weak_this{ get_weak() }](IInspectable const&, RoutedEventArgs const&)
            {
                auto strong_this{ weak_this.get() };
                if (strong_this == nullptr) return;
                strong_this->ToggleFullScreen();
            }, fullScreenKeyboardAccelerator);

        MenuBarItem bookmarkItem;
        bookmarkItem.Title(LocalizationHelper::Localize(L"Bookmarks", L"URL bookmarks"));
        AppendItem(bookmarkItem, LocalizationHelper::Localize(L"Add Bookmark", L"Add a new bookmark"), [weak_this{ get_weak() }](IInspectable const&, RoutedEventArgs const&)
            {
                auto strong_this{ weak_this.get() };
                if (strong_this == nullptr) return;
                strong_this->ShowNewBookmark();
            });
        AppendItem(bookmarkItem, LocalizationHelper::Localize(L"Organize Bookmarks\u2026", L""), [weak_this{ get_weak() }](IInspectable const&, RoutedEventArgs const&)
            {
                auto strong_this{ weak_this.get() };
                if (strong_this == nullptr) return;
                strong_this->ShowBookmarkOrganizer();
            });

        MenuBarItem helpItem;
        helpItem.Title(LocalizationHelper::Localize(L"Help", L""));
        AppendItem(helpItem, LocalizationHelper::Localize(L"Run Demo", L""), [weak_this{ get_weak() }](IInspectable const&, RoutedEventArgs const&)
            {
                auto strong_this{ weak_this.get() };
                if (strong_this == nullptr) return;
                strong_this->renderer.EnqueueTask([strong_this]()
                    {
                        strong_this->appCore.RunDemo();
                    });
            });
        helpItem.Items().Append(MenuFlyoutSeparator());
        AppendItem(helpItem, LocalizationHelper::Localize(L"OpenGL Info", L""), [weak_this{ get_weak() }](IInspectable const&, RoutedEventArgs const&)
            {
                auto strong_this{ weak_this.get() };
                if (strong_this == nullptr) return;
                strong_this->renderer.EnqueueTask([strong_this]()
                    {
                        auto renderInfo = strong_this->appCore.RenderInfo();
                        strong_this->DispatcherQueue().TryEnqueue(Microsoft::UI::Dispatching::DispatcherQueuePriority::Normal, [strong_this, renderInfo]()
                            {
                                ContentDialogHelper::ShowText(strong_this->Content(), LocalizationHelper::Localize(L"OpenGL Info", L""), renderInfo);
                            });
                    });
            });

        if (!isXbox)
        {
            helpItem.Items().Append(MenuFlyoutSeparator());
            AppendItem(helpItem, LocalizationHelper::Localize(L"Report a Bug", L""), [weak_this{ get_weak() }](IInspectable const&, RoutedEventArgs const&)
                {
                    auto strong_this{ weak_this.get() };
                    if (strong_this == nullptr) return;
                    strong_this->ReportBug();
                });
            AppendItem(helpItem, LocalizationHelper::Localize(L"Suggest a Feature", L""), [weak_this{ get_weak() }](IInspectable const&, RoutedEventArgs const&)
                {
                    auto strong_this{ weak_this.get() };
                    if (strong_this == nullptr) return;
                    strong_this->SuggestFeature();
                });
        }

        helpItem.Items().Append(MenuFlyoutSeparator());
        AppendItem(helpItem, LocalizationHelper::Localize(L"Celestia Help", L""), [weak_this{ get_weak() }](IInspectable const&, RoutedEventArgs const&)
            {
                auto strong_this{ weak_this.get() };
                if (strong_this == nullptr) return;
                strong_this->ShowHelp();
            });
        AppendItem(helpItem, LocalizationHelper::Localize(L"About Celestia", L"System menu item"), [weak_this{ get_weak() }](IInspectable const&, RoutedEventArgs const&)
            {
                auto strong_this{ weak_this.get() };
                if (strong_this == nullptr) return;
                AboutDialog dialog;
                ContentDialogHelper::ShowContentDialogAsync(strong_this->Content(), dialog);
            });

        MenuBar().Items().Append(fileItem);
        MenuBar().Items().Append(navigationItem);
        MenuBar().Items().Append(timeItem);
        MenuBar().Items().Append(toolsItem);
        MenuBar().Items().Append(viewItem);
        MenuBar().Items().Append(bookmarkItem);
        MenuBar().Items().Append(helpItem);
    }

    void MainWindow::ShowTimeSetting()
    {
        renderer.EnqueueTask([weak_this{ get_weak() }]()
            {
                auto strong_this{ weak_this.get() };
                if (strong_this == nullptr) return;
                double julianDay = strong_this->appCore.Simulation().JulianDay();
                strong_this->DispatcherQueue().TryEnqueue(Microsoft::UI::Dispatching::DispatcherQueuePriority::Normal, [weak_this{ strong_this->get_weak() }, julianDay]()
                    {
                        auto strong_this{ weak_this.get() };
                        if (strong_this == nullptr) return;
                        strong_this->ShowTimeSetting(julianDay);
                    });
            });
    }

    IAsyncAction MainWindow::ShowTimeSetting(double julianDay)
    {
        TimeSettingDialog dialog{ julianDay };
        if (co_await ContentDialogHelper::ShowContentDialogAsync(Content(), dialog) == ContentDialogResult::Primary)
        {
            auto newDay = dialog.JulianDay();
            renderer.EnqueueTask([weak_this{ get_weak() }, newDay]()
                {
                    auto strong_this{ weak_this.get() };
                    if (strong_this == nullptr) return;
                    strong_this->appCore.Simulation().JulianDay(newDay);
                });
        }
    }

    IAsyncAction MainWindow::ShowGotoObject()
    {
        GotoObjectDialog dialog{ appCore, renderer };
        if (co_await ContentDialogHelper::ShowContentDialogAsync(Content(), dialog) == ContentDialogResult::Primary)
        {
            auto object = dialog.Object();
            if (object.IsEmpty())
            {
                ShowObjectNotFound();
                co_return;
            }

            auto latitude = dialog.Latitude();
            auto longitude = dialog.Longitude();
            auto distance = dialog.Distance();
            auto unit = dialog.UnitType();
            renderer.EnqueueTask([weak_this{ get_weak() }, object, latitude, longitude, distance, unit]
                {
                    auto strong_this{ weak_this.get() };
                    if (strong_this == nullptr) return;
                    CelestiaGotoLocation location{ object, latitude, longitude, distance, unit };
                    strong_this->appCore.Simulation().GoToLocation(location);
                });
        }
    }

    IAsyncAction MainWindow::ShowObjectNotFound()
    {
        co_await ContentDialogHelper::ShowAlert(Content(), LocalizationHelper::Localize(L"Object not found", L""));
    }

    IAsyncAction MainWindow::PickScript()
    {
        auto hWnd = WindowHandle();
        if (hWnd == 0) co_return;

        FileOpenPicker picker{ AppWindow().Id() };
        picker.ViewMode(PickerViewMode::Thumbnail);
        picker.SuggestedStartLocation(PickerLocationId::Downloads);
        picker.FileTypeFilter().Append(L".cel");
        picker.FileTypeFilter().Append(L".celx");
        if (auto fileResult = co_await picker.PickSingleFileAsync(); fileResult != nullptr)
        {
            try
            {
                auto file = co_await StorageFile::GetFileFromPathAsync(fileResult.Path());
                OpenFileIfReady(file);
            }
            catch (hresult_error const&) {}
        }
    }

    void MainWindow::OpenFileIfReady(StorageFile const scriptFile)
    {
        auto dispatcherQueue{ DispatcherQueue() };
        if (dispatcherQueue == nullptr) return;
        dispatcherQueue.TryEnqueue(Microsoft::UI::Dispatching::DispatcherQueuePriority::Normal, [weak_this{ get_weak() }, scriptFile]()
            {
                auto strong_this{ weak_this.get() };
                if (strong_this == nullptr) return;
                strong_this->scriptFileToOpen = scriptFile;
                strong_this->urlToOpen = nullptr;
                if (strong_this->readyForInput)
                    strong_this->OpenFileOrURL();
            });
    }

    void MainWindow::OpenURLIfReady(Uri const url)
    {
        auto dispatcherQueue{ DispatcherQueue() };
        if (dispatcherQueue == nullptr) return;
        dispatcherQueue.TryEnqueue(Microsoft::UI::Dispatching::DispatcherQueuePriority::Normal, [weak_this{ get_weak() }, url]()
            {
                auto strong_this{ weak_this.get() };
                if (strong_this == nullptr) return;
                strong_this->urlToOpen = url;
                strong_this->scriptFileToOpen = nullptr;
                if (strong_this->readyForInput)
                    strong_this->OpenFileOrURL();
            });
    }

    Uri GetURIForGuide(hstring const& guide)
    {
        using namespace Windows::Web::Http;
        bool isXbox = Windows::System::Profile::AnalyticsInfo::VersionInfo().DeviceFamily() == L"Windows.Xbox";
        auto query = HttpFormUrlEncodedContent(
            {
                {L"lang", LocalizationHelper::Locale()},
                {L"guide", guide},
                {L"platform", isXbox ? L"xbox" : L"uwp"},
                {L"transparentBackground", L"1"},
                {L"api", to_hstring(CelestiaComponent::CelestiaAppCore::ApiVersion())},
            });
        return Uri(hstring(L"https://celestia.mobi/resources/guide") + L"?" + query.ToString());
    }

    Uri GetURIForPath(hstring const& path)
    {
        using namespace Windows::Web::Http;
        bool isXbox = Windows::System::Profile::AnalyticsInfo::VersionInfo().DeviceFamily() == L"Windows.Xbox";
        auto query = HttpFormUrlEncodedContent(
            {
                {L"lang", LocalizationHelper::Locale()},
                {L"platform", isXbox ? L"xbox" : L"uwp"},
                {L"transparentBackground", L"1"},
                {L"api", to_hstring(CelestiaComponent::CelestiaAppCore::ApiVersion())},
            });
        return Uri(hstring(L"https://celestia.mobi") + path + L"?" + query.ToString());
    }

    IAsyncAction MainWindow::OpenFileOrURL()
    {
        using namespace Windows::Web::Http;

        auto scriptFile = scriptFileToOpen;
        auto url = urlToOpen;
        if (scriptFile != nullptr)
        {
            if (co_await ContentDialogHelper::ShowOption(Content(), LocalizationHelper::Localize(L"Run script?", L"Request user consent to run a script")))
            {
                renderer.EnqueueTask([weak_this{ get_weak() }, scriptFile]()
                    {
                        auto strong_this{ weak_this.get() };
                        if (strong_this == nullptr) return;
                        strong_this->appCore.RunScript(scriptFile.Path());
                    });
                SHAddToRecentDocs(SHARD_PATHW, scriptFile.Path().c_str());
            }
            co_return;
        }

        if (url != nullptr && co_await OpenURL(url))
        {
            co_return;
        }

        if (!appSettings.OnboardMessageDisplayed())
        {
            appSettings.OnboardMessageDisplayed(true);
            appSettings.Save(AppDataHelper::LocalSettings());
            ShowHelp();
            co_return;
        }

        HttpClient client;
        HttpFormUrlEncodedContent query({ {L"type", L"news"}, {L"lang", LocalizationHelper::Locale()}, {L"platform", isXbox ? L"xbox" : L"uwp"} });
        auto latestGuideURL = hstring(L"https://celestia.mobi/api/2") + L"/resource/latest" + L"?" + query.ToString();
        try
        {
            auto content = co_await client.GetStringAsync(Uri(latestGuideURL));
            auto item = GuideItem::TryParse(content);
            if (appSettings.LastNewsID() != item.ID())
            {
                OpenArticle(item.ID(), item.Title(), true);
                co_return;
            }
        }
        catch (hresult_error const&) {}
    }

    IAsyncOperation<bool> MainWindow::OpenURL(Uri const url)
    {
        using namespace Windows::Web::Http;

        // Convert to modern URL
        if (url.SchemeName() == L"celaddon")
        {
            if (url.Host() == L"item" && !url.Query().empty())
            {
                if (auto parsed = url.QueryParsed(); parsed != nullptr)
                {
                    if (auto addon = parsed.GetFirstValueByName(L"item"); !addon.empty())
                    {
                        if (auto uri = Uri(hstring(L"celestia://addon/") + Uri::EscapeComponent(addon)); uri != nullptr)
                            co_return co_await OpenURL(uri);
                    }
                }
            }
            co_return false;
        }

        if (url.SchemeName() == L"celguide")
        {
            if (url.Host() == L"guide" && !url.Query().empty())
            {
                if (auto parsed = url.QueryParsed(); parsed != nullptr)
                {
                    if (auto guide = parsed.GetFirstValueByName(L"guide"); !guide.empty())
                    {
                        if (auto uri = Uri(hstring(L"celestia://article/") + Uri::EscapeComponent(guide)); uri != nullptr)
                            co_return co_await OpenURL(uri);
                    }
                }
            }
            co_return false;
        }

        if (url.SchemeName() == L"cel")
        {
            if (co_await ContentDialogHelper::ShowOption(Content(), LocalizationHelper::Localize(L"Open URL?", L"Request user consent to open a URL")))
            {
                renderer.EnqueueTask([weak_this{ get_weak() }, url]()
                    {
                        auto strong_this{ weak_this.get() };
                        if (strong_this == nullptr) return;
                        strong_this->appCore.GoToURL(url.AbsoluteUri());
                    });
            }
            co_return true;
        }

        if (url.SchemeName() == L"http" || url.SchemeName() == L"https")
        {
            if (url.Host() == L"celestia.mobi")
            {
                auto segments = UriHelper::PathSegments(url);
                if (segments.Size() >= 2 && segments.GetAt(0) == L"resources")
                {
                    auto type = segments.GetAt(1);
                    auto id = segments.Size() > 2 ? segments.GetAt(2) : L"";
                    if (type == L"item")
                    {
                        if (id.empty())
                        {
                            if (auto parsed = url.QueryParsed(); parsed != nullptr)
                            {
                                id = parsed.GetFirstValueByName(L"item");
                            }
                        }

                        if (!id.empty())
                        {
                            if (auto uri = Uri(hstring(L"celestia://addon/") + Uri::EscapeComponent(id)); uri != nullptr)
                                co_return co_await OpenURL(uri);
                        }
                    }
                    else if (type == L"guide")
                    {
                        if (id.empty())
                        {
                            if (auto parsed = url.QueryParsed(); parsed != nullptr)
                            {
                                id = parsed.GetFirstValueByName(L"guide");
                            }
                        }

                        if (!id.empty())
                        {
                            if (auto uri = Uri(hstring(L"celestia://article/") + Uri::EscapeComponent(id)); uri != nullptr)
                                co_return co_await OpenURL(uri);
                        }
                    }
                }
            }
            co_return false;
        }

        // Unsupported scheme
        if (url.SchemeName() != L"celestia")
            co_return false;

        if (resourceManager != nullptr && url.Host() == L"addon")
        {
            auto segments = UriHelper::PathSegments(url);
            auto addon = segments.Size() > 0 ? segments.GetAt(0) : L"";
            if (!addon.empty())
            {
                HttpClient client;
                HttpFormUrlEncodedContent query({ {L"item", addon}, { L"lang", LocalizationHelper::Locale()} });
                auto itemURL = hstring(L"https://celestia.mobi/api/2") + L"/resource/item" + L"?" + query.ToString();
                try
                {
                    auto content = co_await client.GetStringAsync(Uri(itemURL));
                    auto item = ResourceItem::TryParse(content);
                    auto trackedWindow = WindowHelper::GetTrackedWindow(item.ID());
                    if (trackedWindow != nullptr)
                    {
                        trackedWindow.Activate();
                        co_return true;
                    }
                    Window window;
                    window.SystemBackdrop(Media::MicaBackdrop());
                    window.Title(item.Name());
                    ResourceItemUserControl userControl{ appCore, renderer, item, resourceManager, [weak_window{ make_weak(window) }]()
                        {
                            return weak_window.get();
                        }
                    };
                    window.Content(userControl);
                    WindowHelper::SetWindowIcon(window);
                    WindowHelper::SetWindowTheme(window);
                    WindowHelper::SetWindowFlowDirection(window);
                    WindowHelper::ResizeWindow(window, 400, 600);
                    WindowHelper::TrackWindow(window, item.ID());
                    window.Activate();
                    co_return true;
                }
                catch (hresult_error const&) {}
            }
            co_return false;
        }

        if (url.Host() == L"article")
        {
            auto segments = UriHelper::PathSegments(url);
            auto guide = segments.Size() > 0 ? segments.GetAt(0) : L"";
            if (!guide.empty())
            {
                OpenArticle(guide, L"", false);
                co_return true;
            }
            co_return false;
        }

        if (url.Host() == L"object")
        {
            auto segments = UriHelper::PathSegments(url);
            auto objectPath = StringHelper::Join(segments, L"/");

            std::optional<ObjectURLAction> action = std::nullopt;
            std::unordered_map<hstring, ObjectURLAction> actionMap{ {L"select", ObjectURLAction::Select}, {L"go", ObjectURLAction::Go}, {L"center", ObjectURLAction::Center}, {L"follow",ObjectURLAction::Follow}, {L"chase", ObjectURLAction::Chase}, {L"track", ObjectURLAction::Track}, {L"syncOrbit", ObjectURLAction::SyncOrbit}, {L"lock", ObjectURLAction::Lock}, {L"land", ObjectURLAction::Land} };
            if (auto parsed = url.QueryParsed(); parsed != nullptr)
            {
                if (auto key = parsed.GetFirstValueByName(L"action"); !key.empty())
                {
                    if (auto iter = actionMap.find(key); iter != actionMap.end())
                    {
                        action = iter->second;
                    }
                }
            }
            if (!objectPath.empty())
            {
                renderer.EnqueueTask([weak_this{ get_weak() }, objectPath, action]()
                    {
                        auto strong_this{ weak_this.get() };
                        if (strong_this == nullptr || strong_this->isClosed) return;
                        auto appCore{ strong_this->appCore };
                        auto selection{ appCore.Simulation().Find(objectPath) };
                        if (selection.IsEmpty()) return;

                        if (action.has_value())
                        {
                            switch (action.value())
                            {
                            case ObjectURLAction::Select:
                                appCore.Simulation().Selection(selection);
                                break;
                            case ObjectURLAction::Go:
                                appCore.Simulation().Selection(selection);
                                appCore.Perform(CelestiaAction::GoTo);
                                break;
                            case ObjectURLAction::Center:
                                appCore.Simulation().Selection(selection);
                                appCore.Perform(CelestiaAction::Center);
                                break;
                            case ObjectURLAction::Follow:
                                appCore.Simulation().Selection(selection);
                                appCore.Perform(CelestiaAction::Follow);
                                break;
                            case ObjectURLAction::Chase:
                                appCore.Simulation().Selection(selection);
                                appCore.Perform(CelestiaAction::Chase);
                                break;
                            case ObjectURLAction::Track:
                                appCore.Simulation().Selection(selection);
                                appCore.Perform(CelestiaAction::Track);
                                break;
                            case ObjectURLAction::SyncOrbit:
                                appCore.Simulation().Selection(selection);
                                appCore.Perform(CelestiaAction::SyncOrbit);
                                break;
                            case ObjectURLAction::Lock:
                                appCore.Simulation().Selection(selection);
                                appCore.Perform(CelestiaAction::Lock);
                                break;
                            case ObjectURLAction::Land:
                                appCore.Simulation().Selection(selection);
                                appCore.Perform(CelestiaAction::GoToSurface);
                                break;
                            }
                        }
                        else
                        {
                            strong_this->DispatcherQueue().TryEnqueue(Microsoft::UI::Dispatching::DispatcherQueuePriority::Normal, [weak_this{ strong_this->get_weak() }, selection]()
                                {
                                    auto strong_this{ weak_this.get() };
                                    if (strong_this == nullptr || strong_this->isClosed) return;
                                    strong_this->ShowInfo(selection);
                                });
                        }
                    });
                co_return true;
            }

            co_return false;
        }

        if (url.Host() == L"settime")
        {
            if (auto parsed = url.QueryParsed(); parsed != nullptr)
            {
                if (auto julianDayStr = parsed.GetFirstValueByName(L"julianDay"); !julianDayStr.empty())
                {
                    wchar_t* end = nullptr;
                    double julianDay = std::wcstod(julianDayStr.c_str(), &end);
                    if (end != julianDayStr.c_str())
                    {
                        renderer.EnqueueTask([weak_this{ get_weak() }, julianDay]()
                            {
                                auto strong_this{ weak_this.get() };
                                if (strong_this == nullptr || strong_this->isClosed) return;
                                strong_this->appCore.Simulation().JulianDay(julianDay);
                            });
                        co_return true;
                    }
                }
            }
            co_return false;
        }

        co_return false;
    }

    void MainWindow::OpenArticle(hstring const& id, hstring const& title, bool trackLastNewsID)
    {
        auto trackedWindow = WindowHelper::GetTrackedWindow(id);
        if (trackedWindow != nullptr)
        {
            trackedWindow.Activate();
            return;
        }
        Window window;
        window.SystemBackdrop(Media::MicaBackdrop());
        window.Title(title.empty() ? L"Celestia" : title);
        SafeWebUserControl userControl{ CelestiaWinUI::CommonWebParameter(GetURIForGuide(id), single_threaded_vector(std::vector<hstring>({ L"guide" })), appCore, renderer, L"", [weak_this{ get_weak() }, trackLastNewsID](hstring const& id)
            {
                if (trackLastNewsID)
                {
                    auto strong_this = weak_this.get();
                    if (strong_this)
                    {
                        strong_this->appSettings.LastNewsID(id);
                        strong_this->appSettings.Save(AppDataHelper::LocalSettings());
                    }
                }
            }, [weak_window{ make_weak(window)}]()
            {
                return weak_window.get();
            }, title.empty()) };
        window.Content(userControl);
        WindowHelper::SetWindowIcon(window);
        WindowHelper::SetWindowTheme(window);
        WindowHelper::SetWindowFlowDirection(window);
        WindowHelper::ResizeWindow(window, 400, 600);
        WindowHelper::TrackWindow(window, id);
        window.Activate();
    }

    void MainWindow::CopyURL()
    {
        using namespace Windows::ApplicationModel::DataTransfer;
        renderer.EnqueueTask([weak_this{ get_weak() }]()
            {
                auto strong_this{ weak_this.get() };
                if (strong_this == nullptr) return;
                auto url = strong_this->appCore.CurrentURL();
                strong_this->DispatcherQueue().TryEnqueue(Microsoft::UI::Dispatching::DispatcherQueuePriority::Normal, [url]()
                    {
                        DataPackage dataPackage;
                        dataPackage.RequestedOperation(DataPackageOperation::Copy);
                        dataPackage.SetText(url);
                        Clipboard::SetContent(dataPackage);
                    });
            });
    }

    IAsyncAction MainWindow::PasteURL()
    {
        using namespace Windows::ApplicationModel::DataTransfer;
        auto dataPackageView = Clipboard::GetContent();
        if (dataPackageView.Contains(StandardDataFormats::Text()))
        {
            auto text = co_await dataPackageView.GetTextAsync();
            OpenURLIfReady(Uri(text));
        }
    }

    void MainWindow::ShowSearch()
    {
        const hstring id = L"Search";
        auto trackedWindow = WindowHelper::GetTrackedWindow(id);
        if (trackedWindow != nullptr)
        {
            trackedWindow.Activate();
            trackedWindow.Content().as<CelestiaWinUI::SearchUserControl>().FocusSearchBox();
            return;
        }
        SearchUserControl userControl{ appCore, renderer };
        userControl.OpenURL([weak_this{ get_weak() }](IInspectable const&, hstring const& url)
            {
                auto strong_this{ weak_this.get() };
                if (strong_this == nullptr) return;
                strong_this->OpenURLIfReady(Uri(url));
            });
        userControl.GetInfo([weak_this{ get_weak() }](IInspectable const&, CelestiaWinUI::InfoGetInfoArgs const& args)
            {
                auto strong_this{ weak_this.get() };
                if (strong_this == nullptr) return;
                args.Handled(true);
                strong_this->ShowInfo(args.Selection());
            });
        userControl.ShowSubsystem([weak_this{ get_weak() }](IInspectable const&, CelestiaWinUI::InfoShowSubsystemArgs const& args)
            {
                auto strong_this{ weak_this.get() };
                if (strong_this == nullptr) return;
                args.Handled(true);
                strong_this->ShowSubsystem(args.Selection());
            });
        Window window;
        window.SystemBackdrop(Media::MicaBackdrop());
        window.Title(LocalizationHelper::Localize(L"Search", L""));
        window.Content(userControl);
        WindowHelper::SetWindowIcon(window);
        WindowHelper::SetWindowTheme(window);
        WindowHelper::SetWindowFlowDirection(window);
        WindowHelper::ResizeWindow(window, 500, 500);
        WindowHelper::TrackWindow(window, id);
        window.Activate();
    }

    void MainWindow::CaptureImage()
    {
        const bool transparent = (GetKeyState(VK_MENU) & 0x8000) != 0;
        auto tempFolder{ AppDataHelper::TemporaryFolder() };
        auto path = PathHelper::Combine(tempFolder.Path(), to_hstring(GuidHelper::CreateNewGuid()) + L".png");
        renderer.EnqueueTask([weak_this{ get_weak() }, path, transparent]()
            {
                auto strong_this{ weak_this.get() };
                if (strong_this == nullptr) return;
                const bool wasTransparent = strong_this->appCore.TransparentBackground();
                if (transparent)
                {
                    strong_this->appCore.TransparentBackground(true);
                    strong_this->appCore.Draw();
                }
                const bool success = strong_this->appCore.SaveScreenshot(path);
                if (transparent)
                    strong_this->appCore.TransparentBackground(wasTransparent);
                if (success)
                {
                    strong_this->DispatcherQueue().TryEnqueue(Microsoft::UI::Dispatching::DispatcherQueuePriority::Normal, [weak_this{ strong_this->get_weak() }, path]()
                        {
                            auto strong_this{ weak_this.get() };
                            if (strong_this == nullptr) return;
                            strong_this->SaveScreenshot(path);
                        });
                }
                else
                {
                    strong_this->DispatcherQueue().TryEnqueue(Microsoft::UI::Dispatching::DispatcherQueuePriority::Normal, [weak_this{ strong_this->get_weak() }]()
                        {
                            auto strong_this{ weak_this.get() };
                            if (strong_this == nullptr) return;
                            ContentDialogHelper::ShowAlert(strong_this->Content(), LocalizationHelper::Localize(L"Failed in capturing screenshot.", L""));
                        });
                }
            });
    }

    IAsyncAction MainWindow::SaveScreenshot(hstring const path)
    {
        apartment_context ui_thread;
        bool failed = false;
        try
        {
            auto hWnd = WindowHandle();
            if (hWnd == 0) co_return;

            FileSavePicker savePicker{ AppWindow().Id() };
            savePicker.SuggestedStartLocation(PickerLocationId::DocumentsLibrary);
            // Dropdown of file types the user can save the file as
            auto fileExtensions = winrt::single_threaded_observable_vector<winrt::hstring>();
            fileExtensions.Append(L".png");
            savePicker.FileTypeChoices().Insert(LocalizationHelper::Localize(L"Image", L"Sharing option, image"), fileExtensions);
            // Default file name if the user does not type one in or select a file to replace
            savePicker.SuggestedFileName(LocalizationHelper::Localize(L"Celestia Screenshot", L""));

            auto fileResult{ co_await savePicker.PickSaveFileAsync() };
            if (fileResult == nullptr) co_return;

            auto destinationPath = fileResult.Path();
            co_await resume_background();
            check_bool(CopyFileW(path.c_str(), destinationPath.c_str(), FALSE));
        }
        catch (hresult_error const&)
        {
            failed = true;
        }
        if (failed)
        {
            co_await ui_thread;
            ContentDialogHelper::ShowAlert(Content(), LocalizationHelper::Localize(L"Failed in capturing screenshot.", L""));
        }
    }

    void MainWindow::ShowTourGuide()
    {
        const hstring id = L"TourGuide";
        auto trackedWindow = WindowHelper::GetTrackedWindow(id);
        if (trackedWindow != nullptr)
        {
            trackedWindow.Activate();
            return;
        }
        TourGuideWindow window{ appCore.Destinations(), appCore, renderer };
        window.SystemBackdrop(Media::MicaBackdrop());
        window.Title(LocalizationHelper::Localize(L"Tour Guide", L""));
        WindowHelper::SetWindowIcon(window);
        WindowHelper::SetWindowTheme(window);
        WindowHelper::SetWindowFlowDirection(window);
        WindowHelper::ResizeWindow(window, 600, 400);
        WindowHelper::TrackWindow(window, id);
        window.Activate();
    }

    void MainWindow::ShowInfo(CelestiaSelection const& selection)
    {
        // No need for tracking...
        InfoUserControl userControl{ appCore, renderer, selection };
        userControl.OpenURL([weak_this{ get_weak() }](IInspectable const&, hstring const& url)
            {
                auto strong_this{ weak_this.get() };
                if (strong_this == nullptr) return;
                strong_this->OpenURLIfReady(Uri(url));
            });
        userControl.GetInfo([weak_this{ get_weak() }](IInspectable const&, CelestiaWinUI::InfoGetInfoArgs const& args)
            {
                auto strong_this{ weak_this.get() };
                if (strong_this == nullptr) return;
                args.Handled(true);
                strong_this->ShowInfo(args.Selection());
            });
        userControl.ShowSubsystem([weak_this{ get_weak() }](IInspectable const&, CelestiaWinUI::InfoShowSubsystemArgs const& args)
            {
                auto strong_this{ weak_this.get() };
                if (strong_this == nullptr) return;
                args.Handled(true);
                strong_this->ShowSubsystem(args.Selection());
            });
        Window window;
        window.SystemBackdrop(Media::MicaBackdrop());
        window.Content(userControl);
        window.Title(appCore.Simulation().Universe().NameForSelection(selection));
        WindowHelper::SetWindowIcon(window);
        WindowHelper::SetWindowTheme(window);
        WindowHelper::SetWindowFlowDirection(window);
        WindowHelper::ResizeWindow(window, 600, 600);
        window.Activate();
    }

    void MainWindow::ShowSubsystem(CelestiaSelection const& selection)
    {
        if (!selection.IsSelectable()) return;
        CelestiaAppCore core = appCore;
        auto items = single_threaded_observable_vector<BrowserItem>();
        CelestiaBrowserItem browserItem{ appCore.Simulation().Universe().NameForSelection(selection), selection.Object(), [core](CelestiaBrowserItem const& item)
            {
                return CelestiaExtension::GetChildren(item, core);
            }, false };
        items.Append(BrowserItem(browserItem));
        BrowserItemUserControl userControl{ appCore, renderer, BrowserItemTab(items, L"") };
        userControl.OpenURL([weak_this{ get_weak() }](IInspectable const&, hstring const& url)
            {
                auto strong_this{ weak_this.get() };
                if (strong_this == nullptr) return;
                strong_this->OpenURLIfReady(Uri(url));
            });
        userControl.GetInfo([weak_this{ get_weak() }](IInspectable const&, CelestiaWinUI::InfoGetInfoArgs const& args)
            {
                auto strong_this{ weak_this.get() };
                if (strong_this == nullptr) return;
                args.Handled(true);
                strong_this->ShowInfo(args.Selection());
            });
        userControl.ShowSubsystem([weak_this{ get_weak() }](IInspectable const&, CelestiaWinUI::InfoShowSubsystemArgs const& args)
            {
                auto strong_this{ weak_this.get() };
                if (strong_this == nullptr) return;
                args.Handled(true);
                strong_this->ShowSubsystem(args.Selection());
            });
        Window window;
        window.SystemBackdrop(Media::MicaBackdrop());
        window.Content(userControl);
        window.Title(appCore.Simulation().Universe().NameForSelection(selection));
        WindowHelper::SetWindowIcon(window);
        WindowHelper::SetWindowTheme(window);
        WindowHelper::SetWindowFlowDirection(window);
        WindowHelper::ResizeWindow(window, 600, 600);
        window.Activate();
    }

    void MainWindow::ShowEclipseFinder()
    {
        const hstring id = L"EclipseFinder";
        auto trackedWindow = WindowHelper::GetTrackedWindow(id);
        if (trackedWindow != nullptr)
        {
            trackedWindow.Activate();
            return;
        }
        EclipseFinderUserControl userControl{ appCore, renderer };
        Window window;
        window.SystemBackdrop(Media::MicaBackdrop());
        window.Title(LocalizationHelper::Localize(L"Eclipse Finder", L""));
        window.Content(userControl);
        WindowHelper::SetWindowIcon(window);
        WindowHelper::SetWindowTheme(window);
        WindowHelper::SetWindowFlowDirection(window);
        WindowHelper::ResizeWindow(window, 400, 600);
        WindowHelper::TrackWindow(window, id);
        window.Activate();
    }

    fire_and_forget MainWindow::ShowObserverMode()
    {
        ObserverModeDialog dialog{ appCore, renderer };
        if (co_await ContentDialogHelper::ShowContentDialogAsync(Content(), dialog) != ContentDialogResult::Primary) co_return;
        auto coordinateSystem = dialog.SelectedCoordinateSystem();
        auto referenceObject = dialog.ReferenceObject();
        auto targetObject = dialog.TargetObject();
        renderer.EnqueueTask([weak_this { get_weak() }, coordinateSystem, referenceObject, targetObject]()
            {
                auto strong_this{ weak_this.get() };
                if (strong_this == nullptr) return;
                strong_this->appCore.Simulation().ActiveObserver().SetFrame(coordinateSystem, referenceObject, targetObject);
            });
    }

    void MainWindow::ShowBrowser()
    {
        const hstring id = L"Browser";
        auto trackedWindow = WindowHelper::GetTrackedWindow(id);
        if (trackedWindow != nullptr)
        {
            trackedWindow.Activate();
            return;
        }
        BrowserUserControl userControl{ appCore, renderer };
        userControl.OpenURL([weak_this{ get_weak() }](IInspectable const&, hstring const& url)
            {
                auto strong_this{ weak_this.get() };
                if (strong_this == nullptr) return;
                strong_this->OpenURLIfReady(Uri(url));
            });
        userControl.GetInfo([weak_this{ get_weak() }](IInspectable const&, CelestiaWinUI::InfoGetInfoArgs const& args)
            {
                auto strong_this{ weak_this.get() };
                if (strong_this == nullptr) return;
                args.Handled(true);
                strong_this->ShowInfo(args.Selection());
            });
        userControl.ShowSubsystem([weak_this{ get_weak() }](IInspectable const&, CelestiaWinUI::InfoShowSubsystemArgs const& args)
            {
                auto strong_this{ weak_this.get() };
                if (strong_this == nullptr) return;
                args.Handled(true);
                strong_this->ShowSubsystem(args.Selection());
            });
        Window window;
        window.SystemBackdrop(Media::MicaBackdrop());
        window.Title(LocalizationHelper::Localize(L"Star Browser", L""));
        window.Content(userControl);
        WindowHelper::SetWindowIcon(window);
        WindowHelper::SetWindowTheme(window);
        WindowHelper::SetWindowFlowDirection(window);
        WindowHelper::ResizeWindow(window, 600, 600);
        WindowHelper::TrackWindow(window, id);
        window.Activate();
    }

    void MainWindow::ShowBookmarkOrganizer()
    {
        const hstring id = L"BookmarkOrganizer";
        auto trackedWindow = WindowHelper::GetTrackedWindow(id);
        if (trackedWindow != nullptr)
        {
            trackedWindow.Activate();
            return;
        }
        BookmarkOrganizerUserControl userControl{ appCore, renderer, false };
        Window window;
        window.SystemBackdrop(Media::MicaBackdrop());
        window.Title(LocalizationHelper::Localize(L"Bookmark Organizer", L""));
        window.Content(userControl);
        WindowHelper::SetWindowIcon(window);
        WindowHelper::SetWindowTheme(window);
        WindowHelper::SetWindowFlowDirection(window);
        WindowHelper::ResizeWindow(window, 400, 600);
        WindowHelper::TrackWindow(window, id);
        window.Activate();
    }

    void MainWindow::ShowNewBookmark()
    {
        const hstring id = L"NewBookmark";
        auto trackedWindow = WindowHelper::GetTrackedWindow(id);
        if (trackedWindow != nullptr)
        {
            trackedWindow.Activate();
            return;
        }
        NewBookmarkUserControl userControl{ appCore, renderer };
        Window window;
        window.SystemBackdrop(Media::MicaBackdrop());
        window.Title(LocalizationHelper::Localize(L"Add Bookmark", L"Add a new bookmark"));
        window.Content(userControl);
        WindowHelper::SetWindowIcon(window);
        WindowHelper::SetWindowTheme(window);
        WindowHelper::SetWindowFlowDirection(window);
        WindowHelper::ResizeWindow(window, 400, 600);
        WindowHelper::TrackWindow(window, id);
        window.Activate();
    }

    void MainWindow::ShowSettings(DisplayInformation const& displayInformation)
    {
        const hstring id = L"Settings";
        auto trackedWindow = WindowHelper::GetTrackedWindow(id);
        if (trackedWindow != nullptr)
        {
            trackedWindow.Activate();
            return;
        }
        auto languages = single_threaded_vector<hstring>();
        languages.ReplaceAll(availableLanguages);
        Window window;
        SettingsUserControl userControl{ appCore, renderer, appSettings, AppDataHelper::LocalSettings(), languages, MaximumDisplayFrequency(), displayInformation, featureFlags, SettingParameter([weak_window{make_weak(window)}]()
            {
                return weak_window.get();
            }) };
        window.SystemBackdrop(Media::MicaBackdrop());
        window.Title(LocalizationHelper::Localize(L"Settings", L""));
        window.Content(userControl);
        window.ExtendsContentIntoTitleBar(true);
        window.SetTitleBar(userControl.TitleBarElement());
        WindowHelper::SetWindowIcon(window);
        WindowHelper::SetWindowTheme(window);
        WindowHelper::SetWindowFlowDirection(window);
        WindowHelper::ResizeWindow(window, 900, 700);
        WindowHelper::TrackWindow(window, id);
        window.Activate();
    }

    void MainWindow::ShowAddonManagement()
    {
        const hstring id = L"AddonManagement";
        auto trackedWindow = WindowHelper::GetTrackedWindow(id);
        if (trackedWindow != nullptr)
        {
            trackedWindow.Activate();
            return;
        }
        Window window;
        window.SystemBackdrop(Media::MicaBackdrop());
        ResourceManagerUserControl userControl{ appCore, renderer, resourceManager, [weak_window{ make_weak(window) }]()
            {
                return weak_window.get();
            },
            [weak_this{ get_weak() }]()
            {
                auto strong_this = weak_this.get();
                if (strong_this)
                    strong_this->ShowOnlineAddons();
            }
        };
        window.Content(userControl);
        window.Title(LocalizationHelper::Localize(L"Manage Add-ons", L"window title for add-on list"));
        WindowHelper::SetWindowIcon(window);
        WindowHelper::SetWindowTheme(window);
        WindowHelper::SetWindowFlowDirection(window);
        WindowHelper::ResizeWindow(window, 400, 600);
        WindowHelper::TrackWindow(window, id);
        window.Activate();
    }

    fire_and_forget MainWindow::ShowOnlineAddons()
    {
        std::map<hstring, hstring> content;
        content.emplace(L"lang", LocalizationHelper::Locale());
        auto encoder = Windows::Web::Http::HttpFormUrlEncodedContent(content);
        hstring url = hstring(L"https://celestia.mobi/resources/categories") + L"?" + encoder.ToString();
        co_await Launcher::LaunchUriAsync(Uri(url));
    }

    void MainWindow::ToggleFullScreen()
    {
        auto appWindow = AppWindow();
        if (appWindow == nullptr) return;

        using namespace Microsoft::UI::Windowing;
        bool isFullScreen = appWindow.Presenter().Kind() == AppWindowPresenterKind::FullScreen;
        appWindow.SetPresenter(isFullScreen ? AppWindowPresenterKind::Default : AppWindowPresenterKind::FullScreen);
        isFullScreen = !isFullScreen;
        MenuBar().Visibility(isFullScreen ? Visibility::Collapsed : Visibility::Visible);
    }

    void MainWindow::ShowHelp()
    {
        const hstring id = L"Welcome";
        auto trackedWindow = WindowHelper::GetTrackedWindow(id);
        if (trackedWindow != nullptr)
        {
            trackedWindow.Activate();
            return;
        }
        Window window;
        window.SystemBackdrop(Media::MicaBackdrop());
        window.Title(L"Celestia");
        SafeWebUserControl userControl{ CelestiaWinUI::CommonWebParameter(GetURIForPath(L"/help/welcome"), single_threaded_vector<hstring>(), appCore, renderer, L"", nullptr, [weak_window{make_weak(window)}]()
            {
                return weak_window.get();
            }, true)
        };
        window.Content(userControl);
        WindowHelper::SetWindowIcon(window);
        WindowHelper::SetWindowTheme(window);
        WindowHelper::SetWindowFlowDirection(window);
        WindowHelper::ResizeWindow(window, 400, 600);
        WindowHelper::TrackWindow(window, id);
        window.Activate();
    }

    fire_and_forget MainWindow::ReportBug()
    {
        auto tempFolder{ AppDataHelper::TemporaryFolder() };
        try
        {
             // Create all the files that might be needed in a folder to avoid collision
            auto parentFolder = co_await tempFolder.CreateFolderAsync(to_hstring(GuidHelper::CreateNewGuid()));
            auto screenshotFile = co_await parentFolder.CreateFileAsync(L"screenshot.png");
            auto renderInfoFile = co_await parentFolder.CreateFileAsync(L"renderinfo.txt");
            auto urlInfoFile = co_await parentFolder.CreateFileAsync(L"urlinfo.txt");
            auto systemInfoFile = co_await parentFolder.CreateFileAsync(L"systeminfo.txt");
            auto addonInfoFile = co_await parentFolder.CreateFileAsync(L"addoninfo.txt");
            hstring screenshotFilePath = screenshotFile.Path();
            renderer.EnqueueTask([weak_this{ get_weak() }, screenshotFile, renderInfoFile, urlInfoFile, systemInfoFile, addonInfoFile, screenshotFilePath]()
                {
                    auto strong_this{ weak_this.get() };
                    if (strong_this == nullptr) return;
                    auto renderInfo = strong_this->appCore.RenderInfo();
                    auto url = strong_this->appCore.CurrentURL();
                    bool saveScreenshotSuccess = strong_this->appCore.SaveScreenshot(screenshotFilePath);
                    strong_this->DispatcherQueue().TryEnqueue(Microsoft::UI::Dispatching::DispatcherQueuePriority::Normal, [weak_this{ strong_this->get_weak() }, screenshotFile, renderInfoFile, urlInfoFile, systemInfoFile, addonInfoFile, renderInfo, url, saveScreenshotSuccess]()
                        {
                            auto strong_this{ weak_this.get() };
                            if (strong_this == nullptr) return;
                            strong_this->ReportBug(saveScreenshotSuccess ? screenshotFile : nullptr, renderInfoFile, urlInfoFile, systemInfoFile, addonInfoFile, renderInfo, url);
                        });
                });
        }
        catch (hresult_error const&)
        {
            ReportBugOrSuggestFeatureFallback();
        }
    }

    static hstring feedbackLinkAddress = L"https://celestia.mobi/feedback";
    static hstring feedbackEmailAddress = L"celestia.mobile@outlook.com";

    IAsyncOperation<bool> SendEmail(hstring const& subject, hstring const& body, hstring const& to, Collections::IVector<StorageFile> const& files)
    {
        auto uri = EmailHelper::UriForEmail(to, subject, body, files);
        if (uri == nullptr)
            co_return false;
        try
        {
            co_await Launcher::LaunchUriAsync(uri);
            co_return true;
        }
        catch (hresult_error const&)
        {
            co_return false;
        }
    }

    fire_and_forget MainWindow::ReportBug(StorageFile const screenshotFile, StorageFile const renderInfoFile, StorageFile const urlInfoFile, StorageFile const systemInfoFile, StorageFile const addonInfoFile, hstring const renderInfo, hstring const url)
    {
        try
        {
            co_await FileIO::WriteTextAsync(renderInfoFile, renderInfo);
            co_await FileIO::WriteTextAsync(urlInfoFile, url);
            auto addons = co_await resourceManager.InstalledItems();
            hstring installedAddonList = L"";
            for (const auto& addon : addons)
                installedAddonList = installedAddonList + to_hstring(fmt::format("{}/{}\n", to_string(addon.Name()), to_string(addon.ID())));

            if (!installedAddonList.empty())
                co_await FileIO::WriteTextAsync(addonInfoFile, hstring(installedAddonList));
            auto systemInfo = SystemInformation::Instance();
            auto version = systemInfo.ApplicationVersion();
            auto systemInfoText = to_hstring(fmt::format(
                "Application Version: {}.{}.{}.{}\nOperating System: {}\nOperating System Version: {}\nOperating System Architecture: {}\nDevice Family: {}\nDevice Model: {}\nDevice Manufacturer: {}",
                version.Major, version.Minor, version.Build, version.Revision,
                to_string(systemInfo.OperatingSystem()),
                to_string(systemInfo.OperatingSystemVersion()),
                to_string(systemInfo.OperatingSystemArchitectureString()),
                to_string(systemInfo.DeviceFamily()),
                to_string(systemInfo.DeviceModel()),
                to_string(systemInfo.DeviceManufacturer())
            ));
            co_await FileIO::WriteTextAsync(systemInfoFile, systemInfoText);
            Collections::IVector<StorageFile> attachments = single_threaded_vector<StorageFile>();
            if (screenshotFile != nullptr)
                attachments.Append(screenshotFile);
            attachments.Append(renderInfoFile);
            attachments.Append(urlInfoFile);
            attachments.Append(systemInfoFile);
            if (!installedAddonList.empty())
                attachments.Append(addonInfoFile);
            if (!co_await SendEmail(LocalizationHelper::Localize(L"Bug report for Celestia", L""), LocalizationHelper::Localize(L"Please describe the issue and repro steps, if known.", L"Default email body for bug report"), feedbackEmailAddress, attachments))
            {
                ReportBugOrSuggestFeatureFallback();
            }
        }
        catch (hresult_error const&)
        {
            ReportBugOrSuggestFeatureFallback();
        }
    }

    fire_and_forget MainWindow::SuggestFeature()
    {
        if (!co_await SendEmail(LocalizationHelper::Localize(L"Feature suggestion for Celestia", L"Default email title for feature suggestion"), LocalizationHelper::Localize(L"Please describe the feature you want to see in Celestia.", L"Default email body for feature suggestion"), feedbackEmailAddress, single_threaded_vector<StorageFile>()))
        {
            ReportBugOrSuggestFeatureFallback();
        }
    }

    fire_and_forget MainWindow::ReportBugOrSuggestFeatureFallback()
    {
        co_await Launcher::LaunchUriAsync(Uri(feedbackLinkAddress));
    }

    fire_and_forget MainWindow::InitialSetUpComplete()
    {
        try
        {
            co_await FeatureFlags::UpdateAsync(isXbox, AppDataHelper::LocalSettings());
        }
        catch (hresult_error const&) {}

#ifdef SUPPORTS_SENTRY
        auto localFolder = AppDataHelper::LocalFolder();
        try
        {
            auto sentryDatabaseFolder = co_await localFolder.GetFolderAsync(L"sentry");
            auto addonInfoFile = co_await sentryDatabaseFolder.CreateFileAsync(L"installed-addons.txt", CreationCollisionOption::ReplaceExisting);
            auto addons = co_await resourceManager.InstalledItems();
            hstring installedAddonList = L"";
            for (const auto& addon : addons)
                installedAddonList = installedAddonList + to_hstring(fmt::format("{}/{}\n", to_string(addon.Name()), to_string(addon.ID())));
            co_await FileIO::WriteTextAsync(addonInfoFile, hstring(installedAddonList));

            auto localSettings = AppDataHelper::LocalSettings();
            auto stored = localSettings.Values().TryLookup(L"FeatureFlags");
            if (stored)
            {
                auto storedFeatureFlags = unbox_value<hstring>(stored);
                auto featureFlagsFile = co_await sentryDatabaseFolder.CreateFileAsync(L"feature-flags.txt", CreationCollisionOption::ReplaceExisting);
                co_await FileIO::WriteTextAsync(featureFlagsFile, storedFeatureFlags);
            }
        }
        catch (hresult_error const&) {}
#endif
    }

    IAsyncOperation<hstring> MainWindow::ShowScriptTextRequest(weak_ref<MainWindow> window,
        Microsoft::UI::Dispatching::DispatcherQueue dispatcher, hstring scriptPath, hstring title,
        hstring message, hstring placeholder, hstring initial)
    {
        auto cancellation = co_await get_cancellation_token();
        co_await wil::resume_foreground(dispatcher);
        auto owner = window.get();
        if (!owner || owner->isClosed || cancellation())
            throw hresult_canceled();

        ContentDialog dialog;
        dialog.Title(box_value(LocalizationHelper::Localize(L"Script Input", L"Title for a script requesting text input")));
        dialog.DefaultButton(ContentDialogButton::Primary);
        dialog.PrimaryButtonText(LocalizationHelper::Localize(L"OK", L""));
        dialog.CloseButtonText(LocalizationHelper::Localize(L"Cancel", L""));
        StackPanel panel;
        panel.Spacing(8);
        for (auto const& text : { scriptPath, title, message })
        {
            if (text.empty())
                continue;
            TextBlock label;
            label.TextWrapping(TextWrapping::Wrap);
            label.Text(text);
            panel.Children().Append(label);
        }
        TextBox input;
        input.PlaceholderText(placeholder);
        input.Text(initial);
        panel.Children().Append(input);
        dialog.Content(panel);

        // A cancelled request may still be queued behind another content dialog.
        auto cancelled = std::make_shared<std::atomic<bool>>(false);
        cancellation.callback([dispatcher, weakDialog{ make_weak(dialog) }, cancelled]()
            {
                *cancelled = true;
                try
                {
                    dispatcher.TryEnqueue([weakDialog]() { HideScriptTextDialog(weakDialog); });
                }
                catch (hresult_error const&) {} // Dispatcher shut down with the window.
            });
        dialog.Opened([window, cancelled, input](ContentDialog const& sender, auto&&)
            {
                auto owner = window.get();
                if (!owner || owner->isClosed || *cancelled)
                {
                    sender.Hide();
                    return;
                }
                input.Focus(FocusState::Programmatic);
                input.SelectAll();
            });
        owner->scriptTextDialog = make_weak(dialog);
        auto element = owner->Content();
        owner = nullptr;
        auto result = co_await ContentDialogHelper::ShowContentDialogAsync(element, dialog);
        if (result != ContentDialogResult::Primary)
            throw hresult_canceled();
        co_return input.Text();
    }

    fire_and_forget MainWindow::ShowSystemAccessRequest(std::shared_ptr<PendingSystemAccessRequest> request)
    {
        auto strong_this = get_strong();
        if (!isClosed)
        {
            try
            {
                ContentDialog dialog;
                dialog.DefaultButton(ContentDialogButton::Primary);
                dialog.Title(box_value(LocalizationHelper::Localize(L"Script System Access", L"Alert title for scripts requesting system access")));
                auto warning = LocalizationHelper::Localize(L"This script requests permission to read/write files and execute external programs. Allowing this can be dangerous.\nDo you trust the script and want to allow this?", L"Alert message for scripts requesting system access");
                TextBlock message;
                message.TextWrapping(TextWrapping::Wrap);
                message.Text(request->scriptPath.empty() ? warning : request->scriptPath + L"\n\n" + warning);
                dialog.Content(message);
                dialog.PrimaryButtonText(LocalizationHelper::Localize(L"OK", L""));
                dialog.SecondaryButtonText(LocalizationHelper::Localize(L"Cancel", L""));
                dialog.IsSecondaryButtonEnabled(true);
                dialog.Opened([weak_this{ get_weak() }](ContentDialog const& sender, auto&&)
                    {
                        auto strong_this{ weak_this.get() };
                        // The shared dialog helper may have queued this behind another dialog.
                        if (strong_this == nullptr || strong_this->isClosed)
                            sender.Hide();
                    });
                systemAccessDialog = dialog;
                auto result = co_await ContentDialogHelper::ShowContentDialogAsync(Content(), dialog);
                request->granted = !isClosed && result == ContentDialogResult::Primary;
            }
            catch (hresult_error const& error)
            {
                CelestiaLogger::Log(L"Script permission request failed; denying access: " + error.message());
            }
            systemAccessDialog = nullptr;
        }
        check_bool(SetEvent(request->completed.get()));
    }

    HWND MainWindow::WindowHandle()
    {
        auto windowNative = try_as<::IWindowNative>();
        if (windowNative == nullptr)
            return 0;
        HWND hWnd{ 0 };
        windowNative->get_WindowHandle(&hWnd);
        return hWnd;
    }

    void MainWindow::AppCore_ShowContextMenu(IInspectable const&, ShowContextMenuArgs const& args)
    {
        auto x = args.X();
        auto y = args.Y();
        auto selection = args.Selection();
        if (!selection.IsSelectable()) return;
        DispatcherQueue().TryEnqueue(Microsoft::UI::Dispatching::DispatcherQueuePriority::Normal, [weak_this{ get_weak() }, selection, x, y]()
            {
                auto strong_this{ weak_this.get() };
                if (strong_this == nullptr) return;

                MenuFlyout menu;
                AppendItem(menu, strong_this->appCore.Simulation().Universe().NameForSelection(selection), nullptr);
                menu.Items().Append(MenuFlyoutSeparator());

                AppendItem(menu, LocalizationHelper::Localize(L"Get Info", L"Action for getting info about current selected object"), [weak_this{ strong_this->get_weak() }, selection](IInspectable const&, RoutedEventArgs const&)
                    {
                        auto strong_this{ weak_this.get() };
                        if (strong_this == nullptr) return;
                        strong_this->ShowInfo(selection);
                    });

                menu.Items().Append(MenuFlyoutSeparator());

                AppendItem(menu, LocalizationHelper::Localize(L"Select", L"Select an object"), [weak_this{ strong_this->get_weak() }, selection](IInspectable const&, RoutedEventArgs const&)
                    {
                        auto strong_this{ weak_this.get() };
                        if (strong_this == nullptr) return;
                        strong_this->renderer.EnqueueTask([strong_this, selection]()
                            {
                                strong_this->appCore.Simulation().Selection(selection);
                            });
                    });
                auto menuState = std::make_shared<ContextMenuState>();
                menuState->actions =
                {
                    {LocalizationHelper::Localize(L"Go", L"Go to an object"), CelestiaAction::GoTo},
                    {LocalizationHelper::Localize(L"Center", L"Center an object"), CelestiaAction::Center},
                    {LocalizationHelper::Localize(L"Follow", L""), CelestiaAction::Follow},
                    {LocalizationHelper::Localize(L"Chase", L""), CelestiaAction::Chase},
                    {LocalizationHelper::Localize(L"Track", L"Track an object"), CelestiaAction::Track},
                    {LocalizationHelper::Localize(L"Sync Orbit", L""), CelestiaAction::SyncOrbit},
                    {LocalizationHelper::Localize(L"Lock", L""), CelestiaAction::Lock},
                    {LocalizationHelper::Localize(L"Land", L"Go to surface of an object"), CelestiaAction::GoToSurface},
                };
                for (const auto& [name, code] : menuState->actions)
                {
                    auto copiedCode = code;
                    AppendItem(menu, name, [weak_this{ strong_this->get_weak() }, selection, copiedCode](IInspectable const&, RoutedEventArgs const&)
                        {
                            auto strong_this{ weak_this.get() };
                            if (strong_this == nullptr) return;
                            strong_this->renderer.EnqueueTask([strong_this, selection, copiedCode]()
                                {
                                    strong_this->appCore.Simulation().Selection(selection);
                                    strong_this->appCore.Perform(copiedCode);
                                });
                        });
                }
                CelestiaBody body = selection.Object().try_as<CelestiaBody>();
                if (body != nullptr)
                {
                    PopulateBodyMenu(body, menu, strong_this->appCore, strong_this->renderer);
                }

                CelestiaBrowserItem browserItem{ strong_this->appCore.Simulation().Universe().NameForSelection(selection), selection.Object(), [weak_this{ strong_this->get_weak() }](CelestiaBrowserItem const& item)
                    {
                        auto strong_this{ weak_this.get() };
                        if (strong_this == nullptr) return com_array<CelestiaBrowserItem>();
                        return CelestiaExtension::GetChildren(item, strong_this->appCore);
                    }, false };
                auto browserMenuItems = strong_this->CreateChildMenuItems(browserItem, selection, 0, menuState);

                if (!browserMenuItems.empty())
                {
                    menu.Items().Append(MenuFlyoutSeparator());
                    for (const auto& browserMenuItem : browserMenuItems)
                    {
                        menu.Items().Append(browserMenuItem);
                    }
                }
                menu.Items().Append(MenuFlyoutSeparator());

                MenuFlyoutSubItem markMenu;
                BrowserMarkAction markAction;
                markMenu.Text(markAction.Name());

                for (const auto menuItem : markAction.MenuItems())
                {
                    AppendSubItem(markMenu, menuItem.Title(), [weak_this{ strong_this->get_weak() }, selection, menuItem](IInspectable const&, RoutedEventArgs const&)
                        {
                            auto strong_this{ weak_this.get() };
                            if (strong_this == nullptr) return;
                            strong_this->renderer.EnqueueTask([strong_this, selection, menuItem]()
                                {
                                    if (!menuItem.Mark())
                                    {
                                        strong_this->appCore.Simulation().Universe().UnmarkSelection(selection);
                                    }
                                    else
                                    {
                                        strong_this->appCore.Simulation().Universe().MarkSelection(selection, menuItem.Marker());
                                        strong_this->appCore.ShowMarkers(true);
                                    }
                                });
                        });
                }
                menu.Items().Append(markMenu);

                menu.ShowAt(strong_this->GLView(), Point(x / strong_this->scale, y / strong_this->scale));
            });
    }

    void MainWindow::AppCore_FatalError(IInspectable const&, FatalErrorArgs const& args)
    {
        auto message = args.Message();
        DispatcherQueue().TryEnqueue(Microsoft::UI::Dispatching::DispatcherQueuePriority::Normal, [weak_this{ get_weak() }, message]()
            {
                auto strong_this{ weak_this.get() };
                if (strong_this != nullptr)
                {
                    ContentDialogHelper::ShowAlert(strong_this->Content(), LocalizationHelper::Localize(L"Fatal Error", L"Error for fatal error alert title"), message);
                }
            });
    }

    void MainWindow::AppCore_SystemAccessRequest(IInspectable const&, SystemAccessRequestArgs const& args)
    {
        args.Result(SystemAccessRequestResult::Denied);
        if (isClosed)
            return;

        // A late UI completion must retain its event after the render thread stops waiting.
        auto request = std::make_shared<PendingSystemAccessRequest>();
        request->scriptPath = args.ScriptPath();
        request->completed.attach(CreateEvent(nullptr, true, false, nullptr));
        if (!request->completed)
        {
            CelestiaLogger::Log(L"Cannot create script permission completion event; denying access, error " + to_hstring(static_cast<uint32_t>(GetLastError())));
            return;
        }

        try
        {
            auto dispatcher = DispatcherQueue();
            if (dispatcher == nullptr || !dispatcher.TryEnqueue([weak_this{ get_weak() }, request]()
            {
                auto strong_this{ weak_this.get() };
                if (strong_this == nullptr || strong_this->isClosed)
                {
                    check_bool(SetEvent(request->completed.get()));
                    return;
                }
                strong_this->ShowSystemAccessRequest(request);
            }))
            {
                CelestiaLogger::Log(L"Cannot enqueue script permission request; denying access");
                return;
            }
        }
        catch (hresult_error const& error)
        {
            CelestiaLogger::Log(L"Cannot dispatch script permission request; denying access: " + error.message());
            return;
        }

        HANDLE events[] = { systemAccessShutdownEvent.get(), request->completed.get() };
        const auto result = WaitForMultipleObjects(2, events, false, INFINITE);
        if (result == WAIT_OBJECT_0 + 1)
        {
            if (!isClosed && request->granted)
                args.Result(SystemAccessRequestResult::Granted);
        }
        else if (result != WAIT_OBJECT_0)
        {
            CelestiaLogger::Log(L"Script permission wait failed; denying access, error " + to_hstring(static_cast<uint32_t>(GetLastError())));
        }
    }

    void MainWindow::GLView_PointerPressed(IInspectable const& sender, Input::PointerRoutedEventArgs const& args)
    {
        if (isClosed || !readyForInput) return;
        renderer.EnqueueTask([weak_this{ get_weak() }]()
            {
                if (auto strong_this = weak_this.get())
                    strong_this->appCore.InteractionUpdate(CelestiaInteractionPhase::Cancel, 0.0, 0.0);
            });
        if (args.Pointer().PointerDeviceType() == Microsoft::UI::Input::PointerDeviceType::Mouse)
        {
            auto point = args.GetCurrentPoint(sender.as<UIElement>());
            auto properties = point.Properties();
            std::optional<CelestiaMouseButton> newButtonPressed = std::nullopt;
            switch (properties.PointerUpdateKind())
            {
            case Microsoft::UI::Input::PointerUpdateKind::LeftButtonPressed:
                newButtonPressed = CelestiaMouseButton::Left;
                break;
            case Microsoft::UI::Input::PointerUpdateKind::RightButtonPressed:
                newButtonPressed = CelestiaMouseButton::Right;
                break;
            case Microsoft::UI::Input::PointerUpdateKind::MiddleButtonPressed:
                newButtonPressed = CelestiaMouseButton::Middle;
                break;
            case Microsoft::UI::Input::PointerUpdateKind::Other:
                if (properties.IsLeftButtonPressed())
                    newButtonPressed = CelestiaMouseButton::Left;
                else if (properties.IsRightButtonPressed())
                    newButtonPressed = CelestiaMouseButton::Right;
                else if (properties.IsMiddleButtonPressed())
                    newButtonPressed = CelestiaMouseButton::Middle;
                break;
            default:
                break;
            }
            if (newButtonPressed.has_value())
            {
                if (currentPressedButton.has_value())
                    CancelInteraction();
                currentPressedButton = newButtonPressed;
                currentPointerId = args.Pointer().PointerId();
                auto position = point.Position();
                auto scaledPosition = Point(position.X * scale, position.Y * scale);
                auto timestamp = static_cast<double>(point.Timestamp()) / 1000000.0;
                auto phase = motionSettings.AnimationsEnabled() &&
                    (static_cast<int>(properties.IsLeftButtonPressed()) + static_cast<int>(properties.IsRightButtonPressed()) +
                        static_cast<int>(properties.IsMiddleButtonPressed()) == 1) &&
                    !properties.IsXButton1Pressed() && !properties.IsXButton2Pressed() ?
                    CelestiaInteractionPhase::Begin : CelestiaInteractionPhase::Cancel;

                bool hideCursor = appSettings.HideCursorDuringDragging();
                bool infiniteDrag = appSettings.InfiniteDragging();
                bool inLuaRegion = (hideCursor || infiniteDrag) &&
                    appCore.HasLuaTouchRegionAt(static_cast<float>(scaledPosition.X), static_cast<float>(scaledPosition.Y));

                renderer.EnqueueTask([weak_this{ get_weak() }, scaledPosition, newButtonPressed, timestamp, phase]()
                    {
                        auto strong_this{ weak_this.get() };
                        if (strong_this == nullptr) return;
                        strong_this->appCore.CursorWarping(false);
                        strong_this->appCore.MouseButtonDown(static_cast<float>(scaledPosition.X), static_cast<float>(scaledPosition.Y), newButtonPressed.value());
                        strong_this->appCore.InteractionUpdate(phase, timestamp, 0.0);
                    });

                lastMousePosition = position;

                if (infiniteDrag && !inLuaRegion)
                {
                    POINT globalPosition;
                    if (GetCursorPos(&globalPosition))
                        lastMouseGlobalPosition = Point(static_cast<float>(globalPosition.x), static_cast<float>(globalPosition.y));
                    else
                        lastMouseGlobalPosition = std::nullopt;
                }
                else
                {
                    lastMouseGlobalPosition = std::nullopt;
                }

                if (hideCursor && !inLuaRegion && !isMouseHidden)
                {
                    GLView().as<IUIElementProtected>().ProtectedCursor(Microsoft::UI::Input::InputSystemCursor::Create(Microsoft::UI::Input::InputSystemCursorShape::Arrow));
                    GLView().as<IUIElementProtected>().ProtectedCursor().Close();
                    isMouseHidden = true;
                }
                if (!GLView().CapturePointer(args.Pointer()))
                    CancelInteraction();
            }
        }
    }

    void MainWindow::GLView_PointerMoved(IInspectable const& sender, Input::PointerRoutedEventArgs const& args)
    {
        if (isClosed || !readyForInput) return;
        if (args.Pointer().PointerDeviceType() == Microsoft::UI::Input::PointerDeviceType::Mouse)
        {
            if (!lastMousePosition.has_value() || !currentPressedButton.has_value() ||
                currentPointerId != args.Pointer().PointerId()) return;

            auto point = args.GetCurrentPoint(sender.as<UIElement>());
            auto properties = point.Properties();
            bool buttonDown = currentPressedButton == CelestiaMouseButton::Left ? properties.IsLeftButtonPressed() :
                currentPressedButton == CelestiaMouseButton::Right ? properties.IsRightButtonPressed() : properties.IsMiddleButtonPressed();
            if (!buttonDown)
            {
                CancelInteraction();
                return;
            }
            auto phase = motionSettings.AnimationsEnabled() &&
                (static_cast<int>(properties.IsLeftButtonPressed()) + static_cast<int>(properties.IsRightButtonPressed()) +
                    static_cast<int>(properties.IsMiddleButtonPressed()) == 1) &&
                !properties.IsXButton1Pressed() && !properties.IsXButton2Pressed() ?
                CelestiaInteractionPhase::Update : CelestiaInteractionPhase::Cancel;
            auto position = point.Position();
            auto scaledPosition = Point(position.X * scale, position.Y * scale);
            auto oldPosition = lastMousePosition.value();
            auto oldScaledPosition = Point(oldPosition.X * scale, oldPosition.Y * scale);
            auto x = scaledPosition.X - oldScaledPosition.X;
            auto y = scaledPosition.Y - oldScaledPosition.Y;
            auto button = currentPressedButton.value();
            auto timestamp = static_cast<double>(point.Timestamp()) / 1000000.0;

            bool cursorWarping = false;
            if (appSettings.InfiniteDragging() && lastMouseGlobalPosition.has_value())
            {
                int globalX = static_cast<int>(lastMouseGlobalPosition.value().X);
                int globalY = static_cast<int>(lastMouseGlobalPosition.value().Y);
                cursorWarping = SetCursorPos(globalX, globalY) != 0;
                if (!cursorWarping)
                {
                    lastMouseGlobalPosition = std::nullopt;
                    lastMousePosition = position;
                }
            }
            else
            {
                lastMousePosition = position;
            }

            renderer.EnqueueTask([weak_this{ get_weak() }, x, y, button, cursorWarping, timestamp, phase]()
                {
                    auto strong_this{ weak_this.get() };
                    if (strong_this == nullptr) return;
                    strong_this->appCore.CursorWarping(cursorWarping);
                    strong_this->appCore.InteractionUpdate(phase, timestamp, 0.0);
                    strong_this->appCore.MouseMove(static_cast<float>(x), static_cast<float>(y), button);
                });
        }
    }

    void MainWindow::GLView_PointerReleased(IInspectable const& sender, Input::PointerRoutedEventArgs const& args)
    {
        if (isClosed || !readyForInput) return;
        if (args.Pointer().PointerDeviceType() == Microsoft::UI::Input::PointerDeviceType::Mouse)
        {
            if (!currentPressedButton.has_value() || currentPointerId != args.Pointer().PointerId()) return;
            auto point = args.GetCurrentPoint(sender.as<UIElement>());
            auto properties = point.Properties();
            bool buttonReleased = false;
            if (currentPressedButton == CelestiaMouseButton::Left)
            {
                buttonReleased = !properties.IsLeftButtonPressed();
            }
            else if (currentPressedButton == CelestiaMouseButton::Right)
            {
                buttonReleased = !properties.IsRightButtonPressed();
            }
            else if (currentPressedButton == CelestiaMouseButton::Middle)
            {
                buttonReleased = !properties.IsMiddleButtonPressed();
            }

            if (buttonReleased)
            {
                auto button = currentPressedButton.value();
                auto position = point.Position();
                auto scaledPosition = Point(position.X * scale, position.Y * scale);
                auto timestamp = static_cast<double>(point.Timestamp()) / 1000000.0;
                // Include time spent waiting on the UI thread, not just the render queue.
                auto enqueuedAt = std::chrono::steady_clock::now();
                auto eventAge = static_cast<double>(GetTickCount64()) / 1000.0 - timestamp;
                if (eventAge < 0.0)
                    eventAge = 0.0;
                bool allowInertia = motionSettings.AnimationsEnabled() &&
                    !properties.IsLeftButtonPressed() && !properties.IsRightButtonPressed() &&
                    !properties.IsMiddleButtonPressed() && !properties.IsXButton1Pressed() && !properties.IsXButton2Pressed();
                renderer.EnqueueTask([weak_this{ get_weak() }, scaledPosition, button, timestamp, eventAge, enqueuedAt, allowInertia]()
                    {
                        auto strong_this{ weak_this.get() };
                        if (strong_this == nullptr) return;
                        strong_this->appCore.CursorWarping(false);
                        if (!allowInertia)
                            strong_this->appCore.InteractionUpdate(CelestiaInteractionPhase::Cancel, 0.0, 0.0);
                        strong_this->appCore.MouseButtonUp(static_cast<float>(scaledPosition.X), static_cast<float>(scaledPosition.Y), button);
                        auto inputAge = eventAge + std::chrono::duration<double>(std::chrono::steady_clock::now() - enqueuedAt).count();
                        strong_this->appCore.InteractionUpdate(CelestiaInteractionPhase::End, timestamp, inputAge);
                    });
                lastMousePosition = std::nullopt;
                currentPressedButton = std::nullopt;
                currentPointerId = std::nullopt;
                lastMouseGlobalPosition = std::nullopt;

                if (isMouseHidden)
                {
                    GLView().as<IUIElementProtected>().ProtectedCursor(Microsoft::UI::Input::InputSystemCursor::Create(Microsoft::UI::Input::InputSystemCursorShape::Arrow));
                    isMouseHidden = false;
                }
                GLView().ReleasePointerCapture(args.Pointer());
            }
        }
    }

    void MainWindow::GLView_PointerWheelChanged(IInspectable const& sender, Input::PointerRoutedEventArgs const& args)
    {
        if (isClosed || !readyForInput) return;
        auto delta = args.GetCurrentPoint(sender.as<UIElement>()).Properties().MouseWheelDelta();
        renderer.EnqueueTask([weak_this{ get_weak() }, delta]()
            {
                auto strong_this{ weak_this.get() };
                if (strong_this == nullptr) return;
                strong_this->appCore.MouseWheel(delta > 0 ? -1.0f : 1.0f, 0);
            });
    }

    void MainWindow::CancelInteraction()
    {
        auto button = currentPressedButton;
        auto position = lastMousePosition.value_or(Point{});
        auto scaledPosition = Point(position.X * scale, position.Y * scale);
        currentPressedButton = std::nullopt;
        currentPointerId = std::nullopt;
        lastMousePosition = std::nullopt;
        lastMouseGlobalPosition = std::nullopt;
        if (isMouseHidden)
        {
            GLView().as<IUIElementProtected>().ProtectedCursor(Microsoft::UI::Input::InputSystemCursor::Create(Microsoft::UI::Input::InputSystemCursorShape::Arrow));
            isMouseHidden = false;
        }
        if (button.has_value())
            GLView().ReleasePointerCaptures();
        if (renderer == nullptr) return;
        renderer.EnqueueTask([weak_this{ get_weak() }, button, scaledPosition]()
            {
                if (auto strong_this = weak_this.get())
                {
                    strong_this->appCore.CursorWarping(false);
                    if (button.has_value())
                        strong_this->appCore.MouseButtonCancel(scaledPosition.X, scaledPosition.Y, button.value());
                    else
                        strong_this->appCore.InteractionUpdate(CelestiaInteractionPhase::Cancel, 0.0, 0.0);
                }
            });
    }

    void MainWindow::FocusManager_GotFocus(IInspectable const&, Input::FocusManagerGotFocusEventArgs const& args)
    {
        auto focusedItem = args.NewFocusedElement();
        auto glViewHasFocus = focusedItem == FocusHelperControl();
        if (!glViewHasFocus)
        {
            auto element = focusedItem.try_as<FrameworkElement>();
            if (element != nullptr && !isClosed && element.XamlRoot() == Content().XamlRoot())
            {
                // Do not give up focus to GLView and its parents
                FrameworkElement parent = GLView();
                while (parent != nullptr && parent != element)
                {
                    auto potentialParent = parent.Parent();
                    if (potentialParent != nullptr)
                        parent = potentialParent.try_as<FrameworkElement>();
                    else
                        parent = nullptr;
                }
                if (parent == element)
                {
                    FocusHelperControl().Focus(FocusState::Programmatic);
                    glViewHasFocus = true;
                }
            }
        }

        if (!glViewHasFocus)
            CancelInteraction();

        renderer.EnqueueTask([weak_this{ get_weak() }, glViewHasFocus]()
            {
                auto strong_this{ weak_this.get() };
                if (strong_this == nullptr) return;
                strong_this->isGLViewFocused = glViewHasFocus;
            });
    }

    void MainWindow::FocusHelperControl_CharacterReceived(IInspectable const&, Input::CharacterReceivedRoutedEventArgs const& args)
    {
        int16_t key = args.Character();
        renderer.EnqueueTask([weak_this{ get_weak() }, key]()
            {
                auto strong_this{ weak_this.get() };
                if (strong_this == nullptr) return;
                strong_this->appCore.CharEnter(key);
            });
    }

    void MainWindow::FocusHelperControl_KeyDown(IInspectable const&, Input::KeyRoutedEventArgs const& args)
    {
        if (args.OriginalKey() >= VirtualKey::GamepadA && args.OriginalKey() <= VirtualKey::GamepadRightThumbstickLeft) return;

        int32_t modifiers = 0;
        auto key = args.Key();

        bool isShiftPressed = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
        bool isControlPressed = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
        if (isControlPressed)
            modifiers |= 16;
        if (isShiftPressed)
            modifiers |= 8;

        renderer.EnqueueTask([weak_this{ get_weak() }, key, modifiers]()
            {
                auto strong_this{ weak_this.get() };
                if (strong_this == nullptr) return;
                strong_this->appCore.KeyDown(static_cast<int32_t>(key), modifiers);
            });
    }

    void MainWindow::MenuBar_KeyUp(IInspectable const&, Input::KeyRoutedEventArgs const& args)
    {
        if (isXbox && args.Key() == VirtualKey::GamepadMenu)
        {
            MenuBar().Visibility(Visibility::Collapsed);
            FocusHelperControl().Focus(FocusState::Programmatic);
        }
    }

    void MainWindow::FocusHelperControl_KeyUp(IInspectable const&, Input::KeyRoutedEventArgs const& args)
    {
        if (isXbox)
        {
            if (args.Key() == VirtualKey::GamepadMenu)
            {
                MenuBar().Visibility(Visibility::Visible);
                if (MenuBar().Items().GetAt(0).IsLoaded())
                    MenuBar().Items().GetAt(0).Focus(FocusState::Programmatic);
                else
                    MenuBar().Items().GetAt(0).Loaded([](IInspectable const& sender, RoutedEventArgs const&)
                        {
                            sender.as<MenuBarItem>().Focus(FocusState::Programmatic);
                        });
                return;
            }
        }

        if (args.OriginalKey() >= VirtualKey::GamepadA && args.OriginalKey() <= VirtualKey::GamepadRightThumbstickLeft) return;

        auto key = static_cast<int32_t>(args.Key());

        renderer.EnqueueTask([weak_this{ get_weak() }, key]()
            {
                auto strong_this{ weak_this.get() };
                if (strong_this == nullptr) return;
                strong_this->appCore.KeyUp(key, 0);
            });
    }

    void AppendItem(MenuFlyout const& parent, hstring const& text, RoutedEventHandler const& click, Input::KeyboardAccelerator const& accelerator)
    {
        MenuFlyoutItem item;
        item.Text(text);
        if (accelerator != nullptr)
            item.KeyboardAccelerators().Append(accelerator);
        if (click != nullptr)
            item.Click(click);
        parent.Items().Append(item);
    }

    void AppendItem(MenuBarItem const& parent, hstring const& text, RoutedEventHandler const& click, Input::KeyboardAccelerator const& accelerator)
    {
        MenuFlyoutItem item;
        item.Text(text);
        if (accelerator != nullptr)
            item.KeyboardAccelerators().Append(accelerator);
        if (click != nullptr)
            item.Click(click);
        parent.Items().Append(item);
    }

    void AppendSubItem(MenuFlyoutSubItem const& parent, hstring const& text, RoutedEventHandler click)
    {
        MenuFlyoutItem item;
        item.Text(text);
        if (click != nullptr)
            item.Click(click);
        parent.Items().Append(item);
    }

    void AppendToggleSubItem(MenuFlyoutSubItem const& parent, hstring const& text, bool isChecked, RoutedEventHandler const& click)
    {
        ToggleMenuFlyoutItem item;
        item.IsChecked(isChecked);
        item.Text(text);
        item.Click(click);
        parent.Items().Append(item);
    }

    void AppendPerformActionItem(MenuBarItem const& item, hstring const& title, CelestiaAction action, CelestiaAppCore const& appCore, CelestiaRenderer const& renderer, std::optional<VirtualKey> key, std::optional<VirtualKeyModifiers> modifiers)
    {
        Input::KeyboardAccelerator keyboardAccelerator = nullptr;
        if (key.has_value())
        {
            keyboardAccelerator = Input::KeyboardAccelerator();
            keyboardAccelerator.Key(key.value());
            if (modifiers.has_value())
            {
                keyboardAccelerator.Modifiers(modifiers.value());
            }
        }
        AppendItem(item, title, [appCore, renderer, action](IInspectable const& sender, RoutedEventArgs const&)
            {
                auto flyoutItem = sender.as<MenuFlyoutItem>();
                if (!flyoutItem.IsLoaded())
                    return;
                renderer.EnqueueTask([appCore, action]
                    {
                        appCore.Perform(action);
                    });
            }, keyboardAccelerator);
    }

    void AppendCharEnterItem(MenuBarItem const& item, hstring const& title, short input, CelestiaAppCore const& appCore, CelestiaRenderer const& renderer, std::optional<VirtualKey> key, std::optional<VirtualKeyModifiers> modifiers)
    {
        Input::KeyboardAccelerator keyboardAccelerator = nullptr;
        if (key.has_value())
        {
            keyboardAccelerator = Input::KeyboardAccelerator();
            keyboardAccelerator.Key(key.value());
            if (modifiers.has_value())
            {
                keyboardAccelerator.Modifiers(modifiers.value());
            }
        }
        AppendItem(item, title, [appCore, renderer, input](IInspectable const& sender, RoutedEventArgs const&)
            {
                auto flyoutItem = sender.as<MenuFlyoutItem>();
                if (!flyoutItem.IsLoaded())
                    return;
                renderer.EnqueueTask([appCore, input]
                    {
                        appCore.CharEnter(input);
                    });
            }, keyboardAccelerator);
    }

    void PopulateBodyMenu(CelestiaBody const& body, MenuFlyout const& menu, CelestiaAppCore const& appCore, CelestiaRenderer const& renderer)
    {
        auto surfaces = body.AlternateSurfaceNames();
        if (!surfaces.empty())
        {
            menu.Items().Append(MenuFlyoutSeparator());

            MenuFlyoutSubItem altSur;
            altSur.Text(LocalizationHelper::Localize(L"Alternate Surfaces", L"Alternative textures to display"));
            AppendSubItem(altSur, LocalizationHelper::Localize(L"Default", L""), [appCore, renderer](IInspectable const&, RoutedEventArgs const&)
                {
                    renderer.EnqueueTask([appCore]()
                        {
                            appCore.Simulation().ActiveObserver().DisplayedSurfaceName(L"");
                        });
                });

            for (const auto name : surfaces)
            {
                AppendSubItem(altSur, name, [appCore, renderer, name](IInspectable const&, RoutedEventArgs const&)
                    {
                        renderer.EnqueueTask([appCore, name]()
                            {
                                appCore.Simulation().ActiveObserver().DisplayedSurfaceName(name);
                            });
                    });
            }

            menu.Items().Append(altSur);
        }

        menu.Items().Append(MenuFlyoutSeparator());
        MenuFlyoutSubItem refMarkMenu;
        refMarkMenu.Text(LocalizationHelper::Localize(L"Reference Vectors", L"Reference vectors for an object"));


        enum class RefMarkMenuActionType
        {
            ShowBodyAxes, ShowFrameAxes, ShowSunDirection, ShowVelocityVector, ShowPlanetographicGrid, ShowTerminator
        };

        std::vector<std::pair<hstring, RefMarkMenuActionType>> refMarkMenuActions =
        {
            {LocalizationHelper::Localize(L"Show Body Axes", L"Reference vector"), RefMarkMenuActionType::ShowBodyAxes},
            {LocalizationHelper::Localize(L"Show Frame Axes", L"Reference vector"), RefMarkMenuActionType::ShowFrameAxes},
            {LocalizationHelper::Localize(L"Show Sun Direction", L"Reference vector"), RefMarkMenuActionType::ShowSunDirection},
            {LocalizationHelper::Localize(L"Show Velocity Vector", L"Reference vector"), RefMarkMenuActionType::ShowVelocityVector},
            {LocalizationHelper::Localize(L"Show Planetographic Grid", L"Reference vector"), RefMarkMenuActionType::ShowPlanetographicGrid},
            {LocalizationHelper::Localize(L"Show Terminator", L"Reference vector"), RefMarkMenuActionType::ShowTerminator}
        };
        for (const auto& [name, type] : refMarkMenuActions)
        {
            bool isEnabled = false;
            switch (type)
            {
            case RefMarkMenuActionType::ShowBodyAxes:
                isEnabled = appCore.ShowBodyAxes();
                break;
            case RefMarkMenuActionType::ShowFrameAxes:
                isEnabled = appCore.ShowFrameAxes();
                break;
            case RefMarkMenuActionType::ShowSunDirection:
                isEnabled = appCore.ShowSunDirection();
                break;
            case RefMarkMenuActionType::ShowVelocityVector:
                isEnabled = appCore.ShowVelocityVector();
                break;
            case RefMarkMenuActionType::ShowPlanetographicGrid:
                isEnabled = appCore.ShowPlanetographicGrid();
                break;
            case RefMarkMenuActionType::ShowTerminator:
                isEnabled = appCore.ShowTerminator();
                break;
            default:
                break;
            }
            auto copiedType = type;
            AppendToggleSubItem(refMarkMenu, name, isEnabled, [appCore, renderer, copiedType, isEnabled](IInspectable const&, RoutedEventArgs const&)
                {
                    renderer.EnqueueTask([appCore, copiedType, isEnabled]()
                        {
                            switch (copiedType)
                            {
                            case RefMarkMenuActionType::ShowBodyAxes:
                                appCore.ShowBodyAxes(!isEnabled);
                                break;
                            case RefMarkMenuActionType::ShowFrameAxes:
                                appCore.ShowFrameAxes(!isEnabled);
                                break;
                            case RefMarkMenuActionType::ShowSunDirection:
                                appCore.ShowSunDirection(!isEnabled);
                                break;
                            case RefMarkMenuActionType::ShowVelocityVector:
                                appCore.ShowVelocityVector(!isEnabled);
                                break;
                            case RefMarkMenuActionType::ShowPlanetographicGrid:
                                appCore.ShowPlanetographicGrid(!isEnabled);
                                break;
                            case RefMarkMenuActionType::ShowTerminator:
                                appCore.ShowTerminator(!isEnabled);
                                break;
                            default:
                                break;
                            }
                        });
                });
        }
        menu.Items().Append(refMarkMenu);
    }

    MenuFlyoutItemBase MainWindow::CreateMenuItem(CelestiaBrowserItem const item, CelestiaSelection const& parentSelection, uint32_t depth, std::shared_ptr<ContextMenuState> const& state)
    {
        MenuFlyoutSubItem menu;
        menu.Text(item.Name());

        menu.Loaded([weak_this{ get_weak() }, item, parentSelection, depth, state, loaded = false](IInspectable const& sender, RoutedEventArgs const&) mutable
            {
                auto strong_this{ weak_this.get() };
                if (strong_this == nullptr) return;

                if (loaded) return;
                loaded = true;
                auto senderMenu = sender.as<MenuFlyoutSubItem>();

                std::vector<MenuFlyoutItemBase> children;
                auto obj = item.Object();
                if (obj != nullptr)
                {
                    MenuFlyoutItem getInfoItem;
                    getInfoItem.Text(LocalizationHelper::Localize(L"Get Info", L"Action for getting info about current selected object"));
                    getInfoItem.Click([weak_this{ strong_this->get_weak() }, obj](IInspectable const&, RoutedEventArgs const&)
                    {
                        auto strong_this{ weak_this.get() };
                        if (strong_this == nullptr) return;
                        strong_this->ShowInfo(CelestiaSelection(obj));
                    });
                    children.emplace_back(getInfoItem);

                    children.emplace_back(MenuFlyoutSeparator());

                    MenuFlyoutItem selectItem;
                    selectItem.Text(LocalizationHelper::Localize(L"Select", L"Select an object"));
                    selectItem.Click([appCore = strong_this->appCore, renderer = strong_this->renderer, obj](IInspectable const&, RoutedEventArgs const&)
                        {
                            renderer.EnqueueTask([appCore, obj]()
                                {
                                    CelestiaSelection selection{ obj };
                                    appCore.Simulation().Selection(selection);
                                });
                        });
                    children.emplace_back(selectItem);
                    for (const auto& [name, code] : state->actions)
                    {
                        auto copiedCode = code;
                        MenuFlyoutItem newItem;
                        newItem.Text(name);
                        newItem.Click([appCore = strong_this->appCore, renderer = strong_this->renderer, obj, copiedCode](IInspectable const&, RoutedEventArgs const&)
                        {
                            renderer.EnqueueTask([appCore, obj, copiedCode]()
                                {
                                    CelestiaSelection selection{ obj };
                                    appCore.Simulation().Selection(selection);
                                    appCore.Perform(copiedCode);
                                });
                        });
                        children.emplace_back(newItem);
                    }
                }
                auto selection = obj != nullptr ? CelestiaSelection(obj) : parentSelection;
                auto childItems = strong_this->CreateChildMenuItems(item, selection, depth, state, true);
                if (!childItems.empty())
                {
                    children.emplace_back(MenuFlyoutSeparator());
                    children.insert(children.end(), childItems.begin(), childItems.end());
                }
                for (const auto& child : children)
                {
                    senderMenu.Items().Append(child);
                }
            });
        return menu;
    }

    std::vector<MenuFlyoutItemBase> MainWindow::CreateChildMenuItems(CelestiaBrowserItem const& item, CelestiaSelection const& selection, uint32_t depth, std::shared_ptr<ContextMenuState> const& state, bool fallbackReserved)
    {
        std::vector<MenuFlyoutItemBase> result;
        auto children = item.Children();
        if (children == nullptr || children.Size() == 0)
        {
            if (fallbackReserved) ++state->remainingItems;
            return result;
        }

        if (!fallbackReserved) --state->remainingItems;
        if (depth < MaximumContextMenuDepth)
        {
            auto appendChild = [&](CelestiaBrowserItem const& child)
            {
                auto itemCost = child.Object() != nullptr ? state->actions.size() + 3 : std::size_t{ 1 };
                // Lazy submenus reserve Subsystem before they load.
                ++itemCost;
                if (state->remainingItems < itemCost)
                    return false;
                state->remainingItems -= itemCost;
                result.emplace_back(CreateMenuItem(child, selection, depth + 1, state));
                return true;
            };
            CelestiaBrowserItem surfaceFeatures{ nullptr };
            CelestiaBrowserItem locations{ nullptr };
            for (const auto& child : children)
            {
                if (child.Object() == nullptr)
                {
                    auto entries = child.Children();
                    if (entries && entries.Size() > 0)
                    {
                        auto first = entries.GetAt(0).Object();
                        if (first.try_as<CelestiaLocation>())
                        {
                            locations = child;
                            continue;
                        }
                        if (auto body = first.try_as<CelestiaBody>(); body && body.Type() == CelestiaBodyType::SurfaceFeature)
                        {
                            surfaceFeatures = child;
                            continue;
                        }
                    }
                }
                if (!appendChild(child))
                {
                    surfaceFeatures = nullptr;
                    locations = nullptr;
                    break;
                }
            }
            if (surfaceFeatures)
                appendChild(surfaceFeatures);
            if (locations)
                appendChild(locations);
        }

        MenuFlyoutItem subsystem;
        subsystem.Text(LocalizationHelper::Localize(L"Subsystem", L"Subsystem of an object (e.g. planetarium system)"));
        subsystem.Click([weak_this{ get_weak() }, selection](IInspectable const&, RoutedEventArgs const&)
            {
                auto strong_this{ weak_this.get() };
                if (strong_this == nullptr) return;
                strong_this->ShowSubsystem(selection);
            });
        result.emplace_back(subsystem);
        return result;
    }

    Windows::Foundation::IReference<int32_t> MainWindow::MaximumDisplayFrequency()
    {
        auto hWnd = WindowHandle();
        if (hWnd == nullptr) return nullptr;

        HMONITOR hMonitor = MonitorFromWindow(hWnd, MONITOR_DEFAULTTONEAREST);
        if (hMonitor == nullptr) return nullptr;

        MONITORINFOEXW info = {};
        info.cbSize = sizeof(MONITORINFOEXW);
        if (!GetMonitorInfoW(hMonitor, &info)) return nullptr;

        DEVMODEW devMode = {};
        devMode.dmSize = sizeof(DEVMODEW);
        if (!EnumDisplaySettingsW(info.szDevice, ENUM_CURRENT_SETTINGS, &devMode)) return nullptr;

        return static_cast<int32_t>(devMode.dmDisplayFrequency);
    }
}