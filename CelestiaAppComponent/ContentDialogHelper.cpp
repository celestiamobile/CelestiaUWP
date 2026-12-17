// ContentDialogHelper.cpp
//
// Copyright (C) 2025, Celestia Development Team
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.

#include "pch.h"
#include "ContentDialogHelper.h"
#include <map>
#include <memory>
#include <mutex>
#include <queue>
#if __has_include("ContentDialogHelper.g.cpp")
#include "ContentDialogHelper.g.cpp"
#endif

using namespace winrt;
using namespace Microsoft::UI::Xaml;
using namespace Microsoft::UI::Xaml::Controls;
using namespace Windows::Foundation;

namespace winrt::CelestiaAppComponent::implementation
{
    namespace
    {
        std::mutex dialogQueueMutex;
        std::map<XamlRoot, std::queue<std::weak_ptr<winrt::handle>>> pendingContentDialogRequests;
    }

    IAsyncAction ContentDialogHelper::ShowAlert(UIElement const element, hstring const message, hstring const content)
    {
        ContentDialog dialog;
        dialog.DefaultButton(ContentDialogButton::Primary);
        dialog.Title(box_value(message));
        if (!content.empty())
            dialog.Content(box_value(content));
        dialog.PrimaryButtonText(LocalizationHelper::Localize(L"OK", L""));
        dialog.IsSecondaryButtonEnabled(false);
        co_await ShowContentDialogAsync(element, dialog);
    }

    IAsyncOperation<bool> ContentDialogHelper::ShowOption(UIElement const element, hstring const message, hstring const content)
    {
        ContentDialog dialog;
        dialog.DefaultButton(ContentDialogButton::Primary);
        dialog.Title(box_value(message));
        if (!content.empty())
            dialog.Content(box_value(content));
        dialog.PrimaryButtonText(LocalizationHelper::Localize(L"OK", L""));
        dialog.SecondaryButtonText(LocalizationHelper::Localize(L"Cancel", L""));
        dialog.IsSecondaryButtonEnabled(true);
        auto result{ co_await ShowContentDialogAsync(element, dialog) };
        co_return result == ContentDialogResult::Primary;
    }

    IAsyncOperation<hstring> ContentDialogHelper::GetText(UIElement const element, hstring const message, hstring const placeholder)
    {
        ContentDialog dialog;
        dialog.DefaultButton(ContentDialogButton::Primary);
        dialog.Title(box_value(message));
        dialog.PrimaryButtonText(LocalizationHelper::Localize(L"OK", L""));
        dialog.SecondaryButtonText(LocalizationHelper::Localize(L"Cancel", L""));
        dialog.IsSecondaryButtonEnabled(true);
        TextBox textBox;
        textBox.Text(placeholder);
        dialog.Content(textBox);

        auto result{ co_await ShowContentDialogAsync(element, dialog) };
        if (result == ContentDialogResult::Primary)
            co_return textBox.Text();
        co_return L"";
    }

    IAsyncAction ContentDialogHelper::ShowText(UIElement const element, hstring const title, hstring const text)
    {
        ContentDialog dialog;
        dialog.DefaultButton(ContentDialogButton::Primary);
        dialog.Title(box_value(title));
        dialog.PrimaryButtonText(LocalizationHelper::Localize(L"OK", L""));
        dialog.IsSecondaryButtonEnabled(false);
        TextBox textBox;
        textBox.TextWrapping(TextWrapping::Wrap);
        textBox.IsReadOnly(true);
        textBox.Text(text);
        dialog.Content(textBox);
        co_await ShowContentDialogAsync(element, dialog);
    }

    IAsyncOperation<ContentDialogResult> ContentDialogHelper::ShowContentDialogAsync(UIElement const element, ContentDialog const contentDialog)
    {
        winrt::apartment_context context;
        auto xamlRoot = element.XamlRoot();
        std::shared_ptr<winrt::handle> waiter;
        {
            std::scoped_lock lock(dialogQueueMutex);
            auto [queue, first] = pendingContentDialogRequests.try_emplace(xamlRoot);
            if (!first)
            {
                waiter = std::make_shared<winrt::handle>();
                waiter->attach(check_pointer(CreateEvent(nullptr, true, false, nullptr)));
                queue->second.emplace(waiter);
            }
        }
        if (waiter)
            co_await winrt::resume_on_signal(waiter->get());

        ContentDialogResult dialogResult;
        try
        {
            if (waiter)
                co_await context;
            contentDialog.XamlRoot(xamlRoot);
            dialogResult = co_await contentDialog.ShowAsync();
        }
        catch (...)
        {
            // A failed presentation must not strand the other dialogs for this root.
            NotifyNextContentDialog(xamlRoot);
            throw;
        }
        NotifyNextContentDialog(xamlRoot);
        co_return dialogResult;
    }

    void ContentDialogHelper::NotifyNextContentDialog(XamlRoot const xamlRoot)
    {
        std::scoped_lock lock(dialogQueueMutex);
        auto result = pendingContentDialogRequests.find(xamlRoot);
        if (result == pendingContentDialogRequests.end())
            return;
        auto& queue = result->second;
        while (!queue.empty())
        {
            auto next = queue.front().lock();
            queue.pop();
            if (next)
            {
                check_bool(SetEvent(next->get()));
                return;
            }
        }
        pendingContentDialogRequests.erase(result);
    }
}
