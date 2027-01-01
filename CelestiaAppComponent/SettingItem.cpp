// SettingItem.cpp
//
// Copyright (C) 2025, Celestia Development Team
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.

#include "pch.h"
#include "SettingItem.h"
#include <algorithm>
#include <cmath>
#if __has_include("SettingDataDirectoryItem.g.cpp")
#include "SettingDataDirectoryItem.g.cpp"
#endif
#if __has_include("SettingConfigFileItem.g.cpp")
#include "SettingConfigFileItem.g.cpp"
#endif
#if __has_include("SettingHeaderItem.g.cpp")
#include "SettingHeaderItem.g.cpp"
#endif
#if __has_include("OptionPair.g.cpp")
#include "OptionPair.g.cpp"
#endif
#if __has_include("AppCoreBooleanItem.g.cpp")
#include "AppCoreBooleanItem.g.cpp"
#endif
#if __has_include("AppCoreInt32Item.g.cpp")
#include "AppCoreInt32Item.g.cpp"
#endif
#if __has_include("AppCoreInt32SliderItem.g.cpp")
#include "AppCoreInt32SliderItem.g.cpp"
#endif
#if __has_include("AppCoreSingleItem.g.cpp")
#include "AppCoreSingleItem.g.cpp"
#endif
#if __has_include("AppSettingsBooleanItem.g.cpp")
#include "AppSettingsBooleanItem.g.cpp"
#endif
#if __has_include("AppSettingsInt32Item.g.cpp")
#include "AppSettingsInt32Item.g.cpp"
#endif
#if __has_include("AppSettingsDoubleItem.g.cpp")
#include "AppSettingsDoubleItem.g.cpp"
#endif
#if __has_include("LanguageInt32Item.g.cpp")
#include "LanguageInt32Item.g.cpp"
#endif
#if __has_include("FrameRateInt32Item.g.cpp")
#include "FrameRateInt32Item.g.cpp"
#endif
#if __has_include("LogarithmicSliderValueConverter.g.cpp")
#include "LogarithmicSliderValueConverter.g.cpp"
#endif

#include <fmt/printf.h>

#include "AppDataHelper.h"

using namespace winrt;
using namespace CelestiaComponent;
using namespace Microsoft::UI::Xaml;
using namespace Windows::Foundation;
using namespace Windows::Globalization;

namespace winrt::CelestiaAppComponent::implementation
{
    // Compare with the last value shown by the binding. The engine can change independently.
    template<typename T>
    static bool AcceptChange(std::optional<T>& lastValue, T value)
    {
        if (!lastValue || *lastValue == value)
            return false;
        lastValue = value;
        return true;
    }

    bool SettingInt32Item::ShouldUpdateSelection(int32_t index)
    {
        return index >= 0 && static_cast<uint32_t>(index) < Options().Size() && AcceptChange(lastValue, index);
    }

    bool SettingBaseItem::IsVisible()
    {
        return isVisible;
    }

    void SettingBaseItem::IsVisible(bool value)
    {
        if (isVisible == value)
            return;
        isVisible = value;
        RaisePropertyChanged(L"IsVisible");
    }

    event_token SettingBaseItem::PropertyChanged(Data::PropertyChangedEventHandler const& handler)
    {
        return propertyChangedEvent.add(handler);
    }

    void SettingBaseItem::PropertyChanged(event_token const& token) noexcept
    {
        propertyChangedEvent.remove(token);
    }

    void SettingBaseItem::RaisePropertyChanged(hstring const& propertyName)
    {
        propertyChangedEvent(*this, Data::PropertyChangedEventArgs(propertyName));
    }

    SettingDataDirectoryItem::SettingDataDirectoryItem(CelestiaAppComponent::AppSettings const& appSettings, Microsoft::Windows::Storage::ApplicationDataContainer const& localSettings) : appSettings(appSettings), localSettings(localSettings) {}

    hstring SettingDataDirectoryItem::Title()
    {
        return LocalizationHelper::Localize(L"Data Directory", L"Directory to load data from");
    }

    hstring SettingDataDirectoryItem::DisplayValue()
    {
        if (!appSettings.DataDirectoryPath().empty())
            return LocalizationHelper::Localize(L"Custom", L"");
        return LocalizationHelper::Localize(L"Default", L"");
    }

    hstring SettingDataDirectoryItem::ChangeButtonTitle()
    {
        return LocalizationHelper::Localize(L"Change", L"Change a value");
    }

    hstring SettingDataDirectoryItem::ResetButtonTitle()
    {
        return LocalizationHelper::Localize(L"Reset", L"Reset a value to default");
    }

    hstring SettingDataDirectoryItem::Path()
    {
        return appSettings.DataDirectoryPath();
    }

    void SettingDataDirectoryItem::Path(hstring const& value)
    {
        appSettings.DataDirectoryPath(value);
        appSettings.Save(localSettings);
        RaisePropertyChanged(L"DisplayValue");
    }

    SettingConfigFileItem::SettingConfigFileItem(CelestiaAppComponent::AppSettings const& appSettings, Microsoft::Windows::Storage::ApplicationDataContainer const& localSettings) : appSettings(appSettings), localSettings(localSettings) {}

    hstring SettingConfigFileItem::Title()
    {
        return LocalizationHelper::Localize(L"Config File", L"celestia.cfg");
    }

    hstring SettingConfigFileItem::DisplayValue()
    {
        if (!appSettings.ConfigFilePath().empty())
            return LocalizationHelper::Localize(L"Custom", L"");
        return LocalizationHelper::Localize(L"Default", L"");
    }

    hstring SettingConfigFileItem::ChangeButtonTitle()
    {
        return LocalizationHelper::Localize(L"Change", L"Change a value");
    }

    hstring SettingConfigFileItem::ResetButtonTitle()
    {
        return LocalizationHelper::Localize(L"Reset", L"Reset a value to default");
    }

    hstring SettingConfigFileItem::Path()
    {
        return appSettings.ConfigFilePath();
    }

    void SettingConfigFileItem::Path(hstring const& value)
    {
        appSettings.ConfigFilePath(value);
        appSettings.Save(localSettings);
        RaisePropertyChanged(L"DisplayValue");
    }

    SettingHeaderItem::SettingHeaderItem(hstring const& title) : title(title) {};

    SettingHeaderItem::SettingHeaderItem(hstring const& title, hstring const& description) : title(title), description(description) {};

    hstring SettingHeaderItem::Title()
    {
        return title;
    }

    hstring SettingHeaderItem::Description()
    {
        return description;
    }

    bool SettingHeaderItem::DescriptionVisibility()
    {
        return !description.empty();
    }

    OptionPair::OptionPair(int32_t value, hstring const& name) : value(value), name(name) {};

    int32_t OptionPair::Value()
    {
        return value;
    }

    hstring OptionPair::Name()
    {
        return name;
    }

    AppCoreBooleanItem::AppCoreBooleanItem(hstring const& title, CelestiaAppCore const& appCore, CelestiaRenderer const& renderer, CelestiaSettingBooleanEntry entry, Microsoft::Windows::Storage::ApplicationDataContainer const& localSettings, hstring const& note) : appCore(appCore), renderer(renderer), title(title), entry(entry), localSettings(localSettings), note(note)
    {
    }

    bool AppCoreBooleanItem::IsEnabled()
    {
        auto savedValue = cachedValue.Get();
        return lastValue.emplace(savedValue ? *savedValue : CelestiaExtension::GetCelestiaBooleanValue(appCore, entry));
    }

    void AppCoreBooleanItem::IsEnabled(bool value)
    {
        if (!AcceptChange(lastValue, value))
            return;
        cachedValue.Set(value);
        renderer.EnqueueTask([weak_this{ get_weak() }, appCore{ appCore }, entry{ entry }, value]
            {
                CelestiaExtension::SetCelestiaBooleanValue(appCore, entry, value);
                auto strong_this = weak_this.get();
                if (!strong_this)
                    return;

                strong_this->cachedValue.Complete();
            });
        auto key = CelestiaExtension::GetNameByBooleanEntry(entry);
        if (!key.empty())
            localSettings.Values().Insert(key, box_value(value));
        RaisePropertyChanged(L"IsEnabled");
    }

    hstring AppCoreBooleanItem::Title()
    {
        return title;
    }

    hstring AppCoreBooleanItem::Note()
    {
        return note;
    }

    bool AppCoreBooleanItem::NoteVisibility()
    {
        return !note.empty();
    }

    AppCoreInt32Item::AppCoreInt32Item(hstring const& title, CelestiaAppCore const& appCore, CelestiaRenderer const& renderer, CelestiaSettingInt32Entry entry, Collections::IVector<CelestiaAppComponent::OptionPair> const& options, Microsoft::Windows::Storage::ApplicationDataContainer const& localSettings, hstring const& note) : appCore(appCore), renderer(renderer), title(title), entry(entry), options(options), localSettings(localSettings), note(note)
    {
        itemTitles = single_threaded_observable_vector<hstring>();
        for (auto const& option : options)
            itemTitles.Append(option.Name());
    }

    int32_t AppCoreInt32Item::Value()
    {
        auto savedValue = cachedValue.Get();
        auto value = savedValue ? *savedValue : CelestiaExtension::GetCelestiaInt32Value(appCore, entry);
        for (uint32_t i = 0; i < options.Size(); i += 1)
            if (options.GetAt(i).Value() == value)
                return lastValue.emplace(static_cast<int32_t>(i));
        return lastValue.emplace(0);
    }

    void AppCoreInt32Item::Value(int32_t value)
    {
        if (!ShouldUpdateSelection(value))
            return;
        auto actualValue = options.GetAt(value).Value();
        cachedValue.Set(actualValue);
        renderer.EnqueueTask([weak_this{ get_weak() }, actualValue]
            {
                auto strong_this = weak_this.get();
                if (!strong_this)
                    return;

                CelestiaExtension::SetCelestiaInt32Value(strong_this->appCore, strong_this->entry, actualValue);
                strong_this->cachedValue.Complete();
            });
        auto key = CelestiaExtension::GetNameByInt32Entry(entry);
        if (!key.empty())
            localSettings.Values().Insert(key, box_value(actualValue));
        RaisePropertyChanged(L"Value");
    }

    hstring AppCoreInt32Item::Title()
    {
        return title;
    }

    Collections::IObservableVector<hstring> AppCoreInt32Item::Options()
    {
        return itemTitles;
    }

    hstring AppCoreInt32Item::Note()
    {
        return note;
    }

    bool AppCoreInt32Item::NoteVisibility()
    {
        return !note.empty();
    }

    AppCoreInt32SliderItem::AppCoreInt32SliderItem(hstring const& title, CelestiaAppCore const& appCore, CelestiaRenderer const& renderer, CelestiaSettingInt32Entry entry, int32_t minValue, int32_t maxValue, int32_t step, Microsoft::Windows::Storage::ApplicationDataContainer const& localSettings, hstring const& note) : appCore(appCore), renderer(renderer), title(title), entry(entry), minValue(minValue), maxValue(maxValue), step(step), localSettings(localSettings), note(note)
    {
    }

    double AppCoreInt32SliderItem::Value()
    {
        auto savedValue = cachedValue.Get();
        auto actual = savedValue ? *savedValue : CelestiaExtension::GetCelestiaInt32Value(appCore, entry);
        return lastValue.emplace(std::clamp(actual, minValue, maxValue));
    }

    void AppCoreInt32SliderItem::Value(double value)
    {
        auto actualValue = std::clamp(static_cast<int32_t>(std::round(value)), minValue, maxValue);
        if (!AcceptChange(lastValue, static_cast<double>(actualValue)))
            return;
        cachedValue.Set(actualValue);
        renderer.EnqueueTask([weak_this{ get_weak() }, actualValue]
            {
                auto strong_this = weak_this.get();
                if (!strong_this)
                    return;

                CelestiaExtension::SetCelestiaInt32Value(strong_this->appCore, strong_this->entry, actualValue);
                strong_this->cachedValue.Complete();
            });
        auto key = CelestiaExtension::GetNameByInt32Entry(entry);
        if (!key.empty())
            localSettings.Values().Insert(key, box_value(actualValue));
        RaisePropertyChanged(L"Value");
    }

    hstring SettingDoubleItem::FormatValue(double position)
    {
        if (auto converter = ThumbToolTipValueConverter())
            return unbox_value<hstring>(converter.Convert(box_value(position), {}, nullptr, L""));

        Windows::Globalization::NumberFormatting::DecimalFormatter formatter;
        formatter.FractionDigits(0);
        return formatter.FormatDouble(std::round(position * 100.0) / 100.0);
    }

    hstring AppCoreInt32SliderItem::Title()
    {
        return title;
    }

    double AppCoreInt32SliderItem::MinValue()
    {
        return static_cast<double>(minValue);
    }

    double AppCoreInt32SliderItem::MaxValue()
    {
        return static_cast<double>(maxValue);
    }

    double AppCoreInt32SliderItem::Step()
    {
        return static_cast<double>(step);
    }

    hstring AppCoreInt32SliderItem::Note()
    {
        return note;
    }

    bool AppCoreInt32SliderItem::NoteVisibility()
    {
        return !note.empty();
    }

    Microsoft::UI::Xaml::Data::IValueConverter AppCoreInt32SliderItem::ThumbToolTipValueConverter()
    {
        return nullptr;
    }

    // A zero minimum reserves the first tick for Off, followed by four decades.
    static constexpr int LogStepsPerDecade = 20;
    static constexpr int LogSliderMax = 1 + 4 * LogStepsPerDecade;

    static double LogSliderPosition(double value, double minimum, double maximum)
    {
        if (minimum == 0.0)
        {
            if (value <= 0.0)
                return 0.0;
            return (std::max)(1.0, LogSliderMax + LogStepsPerDecade * std::log10(value / maximum));
        }
        return (std::log(value) - std::log(minimum)) / (std::log(maximum) - std::log(minimum));
    }

    static double LogSliderValue(double position, double minimum, double maximum)
    {
        if (minimum == 0.0)
            return position == 0.0 ? 0.0 : maximum * std::pow(10.0, (position - LogSliderMax) / LogStepsPerDecade);
        return std::exp(std::log(minimum) + position * (std::log(maximum) - std::log(minimum)));
    }

    AppCoreSingleItem::AppCoreSingleItem(hstring const& title, CelestiaAppCore const& appCore, CelestiaRenderer const& renderer, CelestiaSettingSingleEntry entry, float minValue, float maxValue, float step, Microsoft::Windows::Storage::ApplicationDataContainer const& localSettings, hstring const& note, bool isLogarithmic) : appCore(appCore), renderer(renderer), title(title), entry(entry), minValue(minValue), maxValue(maxValue), step(step), isLogarithmic(isLogarithmic), localSettings(localSettings), note(note)
    {
    }

    double AppCoreSingleItem::Value()
    {
        auto savedValue = cachedValue.Get();
        auto actual = savedValue ? *savedValue : CelestiaExtension::GetCelestiaSingleValue(appCore, entry);
        lastValue = std::clamp(actual, minValue, maxValue);
        if (isLogarithmic)
            return LogSliderPosition(*lastValue, minValue, maxValue);
        return *lastValue;
    }

    void AppCoreSingleItem::Value(double value)
    {
        if (isLogarithmic)
            value = LogSliderValue(value, minValue, maxValue);
        auto actual = static_cast<float>(value);
        if (!AcceptChange(lastValue, static_cast<double>(actual)))
            return;
        cachedValue.Set(actual);
        renderer.EnqueueTask([weak_this{ get_weak() }, actual]
            {
                auto strong_this = weak_this.get();
                if (!strong_this)
                    return;

                CelestiaExtension::SetCelestiaSingleValue(strong_this->appCore, strong_this->entry, actual);
                strong_this->cachedValue.Complete();
            });
        auto key = CelestiaExtension::GetNameBySingleEntry(entry);
        if (!key.empty())
            localSettings.Values().Insert(key, box_value(actual));
        RaisePropertyChanged(L"Value");
    }

    hstring AppCoreSingleItem::Title()
    {
        return title;
    }

    double AppCoreSingleItem::MinValue()
    {
        return isLogarithmic ? 0.0 : static_cast<double>(minValue);
    }

    double AppCoreSingleItem::MaxValue()
    {
        if (isLogarithmic && minValue == 0.0f)
            return LogSliderMax;
        return isLogarithmic ? 1.0 : static_cast<double>(maxValue);
    }

    double AppCoreSingleItem::Step()
    {
        return isLogarithmic && minValue > 0.0f ? 0.001 : static_cast<double>(step);
    }

    hstring AppCoreSingleItem::Note()
    {
        return note;
    }

    bool AppCoreSingleItem::NoteVisibility()
    {
        return !note.empty();
    }

    Microsoft::UI::Xaml::Data::IValueConverter AppCoreSingleItem::ThumbToolTipValueConverter()
    {
        if (!isLogarithmic)
            return nullptr;
        return make<LogarithmicSliderValueConverter>(static_cast<double>(minValue), static_cast<double>(maxValue));
    }

    AppSettingsBooleanItem::AppSettingsBooleanItem(hstring const& title, AppSettings const& appSettings, AppSettingBooleanEntry entry, Microsoft::Windows::Storage::ApplicationDataContainer const& localSettings, hstring const& note) : title(title), appSettings(appSettings), entry(entry), localSettings(localSettings), note(note)
    {
    }

    bool AppSettingsBooleanItem::IsEnabled()
    {
        return lastValue.emplace(appSettings.GetBoolean(entry));
    }

    void AppSettingsBooleanItem::IsEnabled(bool value)
    {
        if (!AcceptChange(lastValue, value))
            return;
        appSettings.SetBoolean(entry, value);
        appSettings.Save(localSettings);
        RaisePropertyChanged(L"IsEnabled");
    }

    hstring AppSettingsBooleanItem::Title()
    {
        return title;
    }

    hstring AppSettingsBooleanItem::Note()
    {
        return note;
    }

    bool AppSettingsBooleanItem::NoteVisibility()
    {
        return !note.empty();
    }

    void AppSettingsBooleanItem::ResetToDefault()
    {
        appSettings.ResetBoolean(entry);
        RaisePropertyChanged(L"IsEnabled");
    }

    void AppSettingsBooleanItem::Save()
    {
        appSettings.Save(localSettings);
    }

    AppSettingsInt32Item::AppSettingsInt32Item(hstring const& title, AppSettings const& appSettings, AppSettingInt32Entry entry, Collections::IVector<CelestiaAppComponent::OptionPair> const& options, Microsoft::Windows::Storage::ApplicationDataContainer const& localSettings, hstring const& note) : appSettings(appSettings), title(title), entry(entry), options(options), localSettings(localSettings), note(note)
    {
        itemTitles = single_threaded_observable_vector<hstring>();
        for (auto&& option : options)
            itemTitles.Append(option.Name());
    }

    int32_t AppSettingsInt32Item::Value()
    {
        int32_t value = appSettings.GetInt32(entry);
        for (uint32_t i = 0; i < options.Size(); i += 1)
            if (options.GetAt(i).Value() == value)
                return lastValue.emplace(static_cast<int32_t>(i));
        return lastValue.emplace(0);
    }

    void AppSettingsInt32Item::Value(int32_t value)
    {
        if (!ShouldUpdateSelection(value))
            return;

        auto actualValue = options.GetAt(value).Value();
        appSettings.SetInt32(entry, actualValue);
        appSettings.Save(localSettings);
        RaisePropertyChanged(L"Value");
    }

    hstring AppSettingsInt32Item::Title()
    {
        return title;
    }

    Collections::IObservableVector<hstring> AppSettingsInt32Item::Options()
    {
        return itemTitles;
    }

    hstring AppSettingsInt32Item::Note()
    {
        return note;
    }

    bool AppSettingsInt32Item::NoteVisibility()
    {
        return !note.empty();
    }

    void AppSettingsInt32Item::ResetToDefault()
    {
        appSettings.ResetInt32(entry);
        RaisePropertyChanged(L"Value");
    }

    void AppSettingsInt32Item::Save()
    {
        appSettings.Save(localSettings);
    }

    AppSettingsDoubleItem::AppSettingsDoubleItem(hstring const& title, AppSettings const& appSettings, AppSettingDoubleEntry entry, double minValue, double maxValue, double step, Microsoft::Windows::Storage::ApplicationDataContainer const& localSettings, hstring const& note) : appSettings(appSettings), title(title), entry(entry), minValue(minValue), maxValue(maxValue), step(step), localSettings(localSettings), note(note)
    {
    }

    double AppSettingsDoubleItem::Value()
    {
        return lastValue.emplace(std::clamp(appSettings.GetDouble(entry), minValue, maxValue));
    }

    void AppSettingsDoubleItem::Value(double value)
    {
        if (!AcceptChange(lastValue, value))
            return;

        appSettings.SetDouble(entry, value);
        appSettings.Save(localSettings);
        RaisePropertyChanged(L"Value");
    }

    double AppSettingsDoubleItem::MinValue()
    {
        return minValue;
    }

    double AppSettingsDoubleItem::MaxValue()
    {
        return maxValue;
    }

    double AppSettingsDoubleItem::Step()
    {
        return step;
    }

    hstring AppSettingsDoubleItem::Title()
    {
        return title;
    }

    hstring AppSettingsDoubleItem::Note()
    {
        return note;
    }

    bool AppSettingsDoubleItem::NoteVisibility()
    {
        return !note.empty();
    }

    Microsoft::UI::Xaml::Data::IValueConverter AppSettingsDoubleItem::ThumbToolTipValueConverter()
    {
        return nullptr;
    }

    void AppSettingsDoubleItem::ResetToDefault()
    {
        appSettings.ResetDouble(entry);
        RaisePropertyChanged(L"Value");
    }

    void AppSettingsDoubleItem::Save()
    {
        appSettings.Save(localSettings);
    }

    LogarithmicSliderValueConverter::LogarithmicSliderValueConverter(double minValue, double maxValue) : minValue(minValue), maxValue(maxValue)
    {
        numberFormatter.IsGrouped(true);
    }

    Windows::Foundation::IInspectable LogarithmicSliderValueConverter::Convert(Windows::Foundation::IInspectable const& value, Windows::UI::Xaml::Interop::TypeName const&, Windows::Foundation::IInspectable const&, hstring const&)
    {
        auto position = unbox_value<double>(value);
        double actual = static_cast<float>(LogSliderValue(position, minValue, maxValue));
        if (minValue == 0.0)
        {
            numberFormatter.FractionDigits(0);
            return box_value(numberFormatter.FormatDouble(std::round(actual * 100000.0) / 100000.0));
        }
        int fractionDigits;
        if (actual >= 100.0)
            fractionDigits = 0;
        else if (actual >= 10.0)
            fractionDigits = 1;
        else if (actual >= 1.0)
            fractionDigits = 2;
        else
            fractionDigits = 3;
        // FractionDigits sets a minimum, not a rounding limit.
        static constexpr double scales[] = { 1.0, 10.0, 100.0, 1000.0 };
        double scale = scales[fractionDigits];
        numberFormatter.FractionDigits(fractionDigits);
        return box_value(numberFormatter.FormatDouble(std::round(actual * scale) / scale));
    }

    Windows::Foundation::IInspectable LogarithmicSliderValueConverter::ConvertBack(Windows::Foundation::IInspectable const&, Windows::UI::Xaml::Interop::TypeName const&, Windows::Foundation::IInspectable const&, hstring const&)
    {
        throw hresult_not_implemented();
    }

    LanguageInt32Item::LanguageInt32Item(hstring const& title, AppSettings const& appSettings, Collections::IVector<hstring> const& availableLanguages, Microsoft::Windows::Storage::ApplicationDataContainer const& localSettings) : title(title), appSettings(appSettings), localSettings(localSettings), availableLanguages(availableLanguages)
    {
        itemTitles = single_threaded_observable_vector<hstring>();
        itemTitles.Append(L"System");
        for (const auto& language : availableLanguages)
        {
            auto lang = language;
            if (lang == L"zh_CN")
            {
                lang = L"zh-Hans";
            }
            else if (lang == L"zh_TW")
            {
                lang = L"zh-Hant";
            }
            else
            {
                lang = LocalizationHelper::ToWindowsTag(lang);
            }
            auto culture = Language(lang);
            itemTitles.Append(culture.NativeName());
        }
    }

    int32_t LanguageInt32Item::Value()
    {
        hstring selectedLang;
        if (AppDataHelper::IsPackaged())
        {
            auto windowsTag = Windows::Globalization::ApplicationLanguages::PrimaryLanguageOverride();
            if (windowsTag.empty()) return lastValue.emplace(0);
            selectedLang = LocalizationHelper::FromWindowsTag(windowsTag);
        }
        else
        {
            selectedLang = appSettings.LanguageOverride();
            if (selectedLang.empty()) return lastValue.emplace(0);
        }
        uint32_t index;
        if (availableLanguages.IndexOf(selectedLang, index))
            return lastValue.emplace(static_cast<int32_t>(index + 1));
        return lastValue.emplace(0);
    }

    void LanguageInt32Item::Value(int32_t value)
    {
        if (!ShouldUpdateSelection(value))
            return;
        hstring newOverride = value == 0 ? L"" : availableLanguages.GetAt(value - 1);
        if (AppDataHelper::IsPackaged())
        {
            try
            {
                if (newOverride.empty())
                    // Note: Microsoft::Globalization::ApplicationLanguages::PrimaryLanguageOverride does not accept L"" to reset, so we use the Windows::Globalization variant here.
                    Windows::Globalization::ApplicationLanguages::PrimaryLanguageOverride(L"");
                else
                    Windows::Globalization::ApplicationLanguages::PrimaryLanguageOverride(LocalizationHelper::ToWindowsTag(newOverride));
            }
            catch (hresult_error const&) {}
        }
        else
        {
            appSettings.LanguageOverride(newOverride);
            appSettings.Save(localSettings);
        }
        RaisePropertyChanged(L"Value");
    }

    hstring LanguageInt32Item::Title()
    {
        return title;
    }

    Collections::IObservableVector<hstring> LanguageInt32Item::Options()
    {
        return itemTitles;
    }

    hstring LanguageInt32Item::Note()
    {
        return L"";
    }

    bool LanguageInt32Item::NoteVisibility()
    {
        return false;
    }

    FrameRateInt32Item::FrameRateInt32Item(hstring const& title, AppSettings const& appSettings, CelestiaRenderer const& renderer, int32_t maximumDisplayFrequency, DisplayInformation const& displayInformation, Microsoft::Windows::Storage::ApplicationDataContainer const& localSettings) : title(title), appSettings(appSettings), renderer(renderer), localSettings(localSettings), maximumDisplayFrequency(maximumDisplayFrequency), displayInformation(displayInformation)
    {
        itemTitles = single_threaded_observable_vector<hstring>();
        Windows::Globalization::NumberFormatting::DecimalFormatter numberFormatter;
        numberFormatter.IsGrouped(true);
        numberFormatter.FractionDigits(0);
        for (int32_t i = 1; i <= displayInformation.MaximumSwapInterval(); i += 1)
        {
            hstring optionDisplayTitle;
            if (i == 1)
                optionDisplayTitle = to_hstring(fmt::sprintf(to_string(LocalizationHelper::Localize(L"Maximum (%s FPS)", L"")), to_string(numberFormatter.FormatInt(maximumDisplayFrequency))));
            else
                optionDisplayTitle = to_hstring(fmt::sprintf(to_string(LocalizationHelper::Localize(L"%s FPS", L"")), to_string(numberFormatter.FormatInt(maximumDisplayFrequency / i))));
            itemTitles.Append(optionDisplayTitle);
        }
    }

    int32_t FrameRateInt32Item::Value()
    {
        auto swapInterval = appSettings.SwapInterval();
        return lastValue.emplace(std::clamp(swapInterval - 1, 0, displayInformation.MaximumSwapInterval() - 1));
    }

    void FrameRateInt32Item::Value(int32_t value)
    {
        if (!ShouldUpdateSelection(value))
            return;

        appSettings.SwapInterval(value + 1);
        appSettings.Save(localSettings);
        RaisePropertyChanged(L"Value");
    }

    hstring FrameRateInt32Item::Title()
    {
        return title;
    }

    Collections::IObservableVector<hstring> FrameRateInt32Item::Options()
    {
        return itemTitles;
    }

    hstring FrameRateInt32Item::Note()
    {
        return L"";
    }

    bool FrameRateInt32Item::NoteVisibility()
    {
        return false;
    }
}
