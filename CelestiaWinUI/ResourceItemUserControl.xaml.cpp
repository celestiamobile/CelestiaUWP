// ResourceItemUserControl.xaml.cpp
//
// Copyright (C) 2025, Celestia Development Team
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.

#include "pch.h"
#include <winrt/Microsoft.UI.Xaml.Automation.h>
#include "ResourceItemUserControl.xaml.h"
#if __has_include("ResourceItemUserControl.g.cpp")
#include "ResourceItemUserControl.g.cpp"
#endif

using namespace winrt;
using namespace CelestiaComponent;
using namespace CelestiaAppComponent;
using namespace Windows::Foundation;
using namespace Microsoft::UI::Xaml;

namespace winrt::CelestiaWinUI::implementation
{
    ResourceItemUserControl::ResourceItemUserControl(CelestiaComponent::CelestiaAppCore const& appCore, CelestiaComponent::CelestiaRenderer const& renderer, CelestiaAppComponent::ResourceItem const& item, ResourceManager const& resourceManager, CelestiaWinUI::WebWindowProvider const& windowProvider)
        : appCore(appCore), renderer(renderer), item(item), resourceManager(resourceManager), windowProvider(windowProvider)
    {
        auto accentButtonStyleValue = Resources().TryLookup(box_value(L"AccentButtonStyle"));
        if (accentButtonStyleValue != nullptr)
            accentButtonStyle = accentButtonStyleValue.try_as<Microsoft::UI::Xaml::Style>();
    }

    void ResourceItemUserControl::InitializeComponent()
    {
        ResourceItemUserControlT::InitializeComponent();

        UpdateButton().Content(box_value(LocalizationHelper::Localize(L"Update", L"")));
        auto hookEnabledLabel = LocalizationHelper::Localize(L"Enabled", L"Whether a hook add-on is enabled");
        HookSwitch().OnContent(box_value(hookEnabledLabel));
        HookSwitch().OffContent(box_value(hookEnabledLabel));
        Automation::AutomationProperties::SetName(HookSwitch(), hookEnabledLabel);

        UpdateState();
        ReloadItemOnDisk();
        ReloadItem();

        resourceManager.DownloadSuccess({ get_weak(), &ResourceItemUserControl::ResourceManager_DownloadSuccess });
        resourceManager.DownloadFailure({ get_weak(), &ResourceItemUserControl::ResourceManager_DownloadFailure });
        resourceManager.DownloadProgressUpdate({ get_weak(), &ResourceItemUserControl::ResourceManager_DownloadProgressUpdate });

        bool isXbox = Windows::System::Profile::AnalyticsInfo::VersionInfo().DeviceFamily() == L"Windows.Xbox";
        auto uriString = hstring(L"https://celestia.mobi/resources/item") + L"?" + Windows::Web::Http::HttpFormUrlEncodedContent(
            {
                {L"lang", LocalizationHelper::Locale()},
                {L"item", item.ID()},
                {L"platform", isXbox ? L"xbox" : L"uwp"},
                {L"titleVisibility", L"visible"},
                {L"transparentBackground", L"1"},
                {L"api", to_hstring(CelestiaComponent::CelestiaAppCore::ApiVersion())},
            }
        ).ToString();
        webPage = CelestiaWinUI::SafeWebUserControl(CelestiaWinUI::CommonWebParameter(Uri(uriString), single_threaded_vector<hstring>(std::vector<hstring>{ L"item" }), appCore, renderer, resourceManager.ItemPath(item), nullptr, windowProvider));
        WebContent().Children().Append(webPage);
        WebContent().SetAlignTopWithPanel(webPage, true);
        WebContent().SetAlignBottomWithPanel(webPage, true);
        WebContent().SetAlignLeftWithPanel(webPage, true);
        WebContent().SetAlignRightWithPanel(webPage, true);
    }

    void ResourceItemUserControl::CloseWebViewIfNeeded()
    {
        if (webPage != nullptr)
            webPage.CloseWebViewIfNeeded();
    }

    fire_and_forget ResourceItemUserControl::ActionButton_Click(IInspectable const&, RoutedEventArgs const&)
    {
        auto weak_this{ get_weak() };
        switch (resourceManager.StateForItem(item))
        {
        case ResourceItemState::Installed:
            co_await RequestUninstall();
            break;
        case ResourceItemState::Downloading:
            resourceManager.Cancel(item);
            break;
        case ResourceItemState::None:
            RequestDownload();
            break;
        default:
            break;
        }
        auto strong_this = weak_this.get();
        if (strong_this)
            strong_this->UpdateState();
    }

    void ResourceItemUserControl::UpdateButton_Click(IInspectable const&, RoutedEventArgs const&)
    {
        RequestDownload();
        UpdateState();
    }

    fire_and_forget ResourceItemUserControl::HookSwitch_Toggled(IInspectable const&, RoutedEventArgs const&)
    {
        if (updatingHookSwitch || item.Type() != L"hook")
            co_return;
        auto lifetime = get_strong();
        bool failed = false;
        try
        {
            resourceManager.SetHookEnabled(item.ID(), HookSwitch().IsOn());
        }
        catch (hresult_error const& error)
        {
            CelestiaLogger::Log(error.message());
            failed = true;
        }
        if (failed)
        {
            UpdateState();
            co_await ContentDialogHelper::ShowAlert(*this, LocalizationHelper::Localize(L"Unable to update add-on settings.", L""));
        }
    }

    fire_and_forget ResourceItemUserControl::RequestDownload()
    {
        if (!item.SupportsApiVersion(CelestiaComponent::CelestiaAppCore::ApiVersion()))
        {
            co_await ContentDialogHelper::ShowAlert(*this, LocalizationHelper::Localize(L"This add-on is not compatible with this version of Celestia.", L""));
            co_return;
        }
        resourceManager.Download(item);
    }

    IAsyncAction ResourceItemUserControl::RequestUninstall()
    {
        bool result = co_await ContentDialogHelper::ShowOption(
            Content(),
            LocalizationHelper::Localize(L"Do you want to uninstall this add-on?", L"")
        );
        if (result)
            co_await resourceManager.Uninstall(item);
    }

    bool FileExists(hstring const& path)
    {
        auto attribs = GetFileAttributesW(path.c_str());
        return attribs != INVALID_FILE_ATTRIBUTES && ((attribs & (FILE_ATTRIBUTE_NORMAL | FILE_ATTRIBUTE_ARCHIVE)) != 0);
    }

    void ResourceItemUserControl::GoButton_Click(IInspectable const&, RoutedEventArgs const&)
    {
        if (item.Type() == L"script")
        {
            auto scriptPath = resourceManager.ScriptPath(item);
            if (!scriptPath.empty())
            {
                renderer.EnqueueTask([weak_this{ get_weak() }, scriptPath]()
                    {
                        auto strong_this{ weak_this.get() };
                        if (strong_this == nullptr) return;
                        strong_this->appCore.RunScript(scriptPath);
                    });
            }
        }
        else
        {
            auto demoObjectName = item.DemoObjectName();
            if (!demoObjectName.empty())
            {
                renderer.EnqueueTask([weak_this{ get_weak() }, demoObjectName]()
                    {
                        auto strong_this{ weak_this.get() };
                        if (strong_this == nullptr) return;
                        auto selection = strong_this->appCore.Simulation().Find(demoObjectName);
                        if (!selection.IsEmpty())
                        {
                            strong_this->appCore.Simulation().Selection(selection);
                            strong_this->appCore.Perform(CelestiaAction::GoTo);
                        }
                    });
            }
        }
    }

    void ResourceItemUserControl::ResourceManager_DownloadProgressUpdate(IInspectable const&, ResourceManagerDownloadProgressArgs const& args)
    {
        if (item.ID() != args.Item().ID()) return;
        InstallProgressBar().Value(args.Progress());
    }

    void ResourceItemUserControl::ResourceManager_DownloadSuccess(IInspectable const&, ResourceManagerDownloadSuccessArgs const& args)
    {
        if (item.ID() != args.Item().ID()) return;
        installedAddonChecksum = L"";
        UpdateState();
        ReloadItemOnDisk();
    }

    fire_and_forget ResourceItemUserControl::ResourceManager_DownloadFailure(IInspectable const&, ResourceManagerDownloadFailureArgs const& args)
    {
        if (item.ID() != args.Item().ID()) co_return;
        UpdateState();

        hstring message = L"";
        switch (args.ErrorType())
        {
            case ResourceErrorType::Cancelled:
                break;
            case ResourceErrorType::Download:
                message = LocalizationHelper::Localize(L"Error downloading add-on", L"");
                break;
            case ResourceErrorType::Zip:
                message = LocalizationHelper::Localize(L"Error unzipping add-on", L"");
                break;
            case ResourceErrorType::CreateDirectory:
                message = LocalizationHelper::Localize(L"Error creating directory for add-on", L"");
                break;
            case ResourceErrorType::OpenFile:
                message = LocalizationHelper::Localize(L"Error opening file for saving add-on", L"");
                break;
            case ResourceErrorType::WriteFile:
                message = LocalizationHelper::Localize(L"Error writing data file for add-on", L"");
                break;
            default:
                break;
        }

        if (!message.empty())
            co_await ContentDialogHelper::ShowAlert(*this, LocalizationHelper::Localize(L"Failed to download or install this add-on.", L""), message);
    }


    void ResourceItemUserControl::UpdateState()
    {
        auto state = resourceManager.StateForItem(item);
        switch (state)
        {
        case ResourceItemState::Installed:
            InstallProgressBar().Visibility(Visibility::Collapsed);
            ActionButton().Style(defaultButtonStyle);
            ActionButton().Content(box_value(LocalizationHelper::Localize(L"Uninstall", L"")));
            UpdateButton().Visibility(installedAddonChecksum != item.Checksum() && !installedAddonChecksum.empty() && !item.Checksum().empty() ? Visibility::Visible : Visibility::Collapsed);
            break;
        case ResourceItemState::Downloading:
            InstallProgressBar().Visibility(Visibility::Visible);
            ActionButton().Style(defaultButtonStyle);
            ActionButton().Content(box_value(LocalizationHelper::Localize(L"Cancel", L"")));
            UpdateButton().Visibility(Visibility::Collapsed);
            break;
        case ResourceItemState::None:
            InstallProgressBar().Visibility(Visibility::Collapsed);
            ActionButton().Style(accentButtonStyle);
            ActionButton().Content(box_value(LocalizationHelper::Localize(L"Install", L"")));
            UpdateButton().Visibility(Visibility::Collapsed);
            break;
        default:
            break;
        }

        updatingHookSwitch = true;
        HookSwitch().IsOn(resourceManager.IsHookEnabled(item.ID()));
        updatingHookSwitch = false;
        HookSwitch().Visibility(state == ResourceItemState::Installed && item.Type() == L"hook" ? Visibility::Visible : Visibility::Collapsed);
        if (state != ResourceItemState::Installed || item.Type() == L"hook")
        {
            GoButton().Visibility(Visibility::Collapsed);
        }
        else if (item.Type() == L"script")
        {
            GoButton().Content(box_value(LocalizationHelper::Localize(L"Run", L"")));
            auto scriptPath = resourceManager.ScriptPath(item);
            if (!scriptPath.empty())
            {
                GoButton().Visibility(FileExists(scriptPath) ? Visibility::Visible : Visibility::Collapsed);
            }
            else
            {
                GoButton().Visibility(Visibility::Collapsed);
            }
        }
        else
        {
            GoButton().Content(box_value(LocalizationHelper::Localize(L"Go", L"")));
            auto demoObjectName = item.DemoObjectName();
            GoButton().Visibility(!demoObjectName.empty() ? Visibility::Visible : Visibility::Collapsed);
        }
    }

    fire_and_forget ResourceItemUserControl::ReloadItem()
    {
        using namespace Windows::Web::Http;

        HttpClient client;
        HttpFormUrlEncodedContent query({ {L"item", item.ID()}, {L"lang", LocalizationHelper::Locale()} });
        auto url = hstring(L"https://celestia.mobi/api/2") + L"/resource/item" + L"?" + query.ToString();
        auto weak_this{ get_weak() };
        try
        {
            auto content = co_await client.GetStringAsync(Uri(url));

            auto strong_this = weak_this.get();
            if (strong_this == nullptr)
                co_return;

            auto newItem = ResourceItem::TryParse(content);
            strong_this->item = newItem;
            strong_this->UpdateState();
        }
        catch (hresult_error const&) {}
    }


    fire_and_forget ResourceItemUserControl::ReloadItemOnDisk()
    {
        auto itemOnDisk = co_await resourceManager.InstalledItem(item);
        installedAddonChecksum = itemOnDisk == nullptr ? L"" : itemOnDisk.Checksum();
        UpdateState();
    }
}
