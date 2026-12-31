// SettingItem.h
//
// Copyright (C) 2025, Celestia Development Team
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.

#pragma once

#include <mutex>
#include <optional>

#include "SettingBaseItem.g.h"
#include "SettingBooleanItem.g.h"
#include "SettingInt32Item.g.h"
#include "SettingDoubleItem.g.h"
#include "SettingHeaderItem.g.h"
#include "SettingDataDirectoryItem.g.h"
#include "SettingConfigFileItem.g.h"
#include "OptionPair.g.h"
#include "AppCoreBooleanItem.g.h"
#include "AppCoreInt32Item.g.h"
#include "AppCoreInt32SliderItem.g.h"
#include "AppCoreSingleItem.g.h"
#include "AppSettingsBooleanItem.g.h"
#include "AppSettingsInt32Item.g.h"
#include "AppSettingsDoubleItem.g.h"
#include "LanguageInt32Item.g.h"
#include "FrameRateInt32Item.g.h"
#include "LogarithmicSliderValueConverter.g.h"

namespace winrt::CelestiaAppComponent::implementation
{
    struct SettingBaseItem : SettingBaseItemT<SettingBaseItem>
    {
        bool IsVisible();
        void IsVisible(bool);

        event_token PropertyChanged(Microsoft::UI::Xaml::Data::PropertyChangedEventHandler const& handler);
        void PropertyChanged(event_token const& token) noexcept;

    protected:
        void RaisePropertyChanged(hstring const& propertyName);

    private:
        bool isVisible{ true };
        event<Microsoft::UI::Xaml::Data::PropertyChangedEventHandler> propertyChangedEvent;
    };

    struct SettingBooleanItem : SettingBooleanItemT<SettingBooleanItem, SettingBaseItem>
    {
        virtual bool IsEnabled() = 0;
        virtual void IsEnabled(bool) = 0;
        virtual hstring Title() = 0;
        virtual hstring Note() = 0;
        virtual bool NoteVisibility() = 0;

    protected:
        std::optional<bool> lastValue;
    };

    struct SettingInt32Item : SettingInt32ItemT<SettingInt32Item, SettingBaseItem>
    {
        virtual int32_t Value() = 0;
        virtual void Value(int32_t) = 0;
        virtual hstring Title() = 0;
        virtual Windows::Foundation::Collections::IObservableVector<hstring> Options() = 0;
        virtual hstring Note() = 0;
        virtual bool NoteVisibility() = 0;

    protected:
        bool ShouldUpdateSelection(int32_t index);
        std::optional<int32_t> lastValue;
    };

    struct SettingDoubleItem : SettingDoubleItemT<SettingDoubleItem, SettingBaseItem>
    {
        virtual double Value() = 0;
        virtual void Value(double) = 0;
        hstring FormatValue(double position);
        virtual hstring Title() = 0;
        virtual double MinValue() = 0;
        virtual double MaxValue() = 0;
        virtual double Step() = 0;
        virtual hstring Note() = 0;
        virtual bool NoteVisibility() = 0;
        virtual Microsoft::UI::Xaml::Data::IValueConverter ThumbToolTipValueConverter() = 0;

    protected:
        std::optional<double> lastValue;
    };

    struct LogarithmicSliderValueConverter : LogarithmicSliderValueConverterT<LogarithmicSliderValueConverter>
    {
        LogarithmicSliderValueConverter(double minValue, double maxValue);

        Windows::Foundation::IInspectable Convert(Windows::Foundation::IInspectable const& value, Windows::UI::Xaml::Interop::TypeName const& targetType, Windows::Foundation::IInspectable const& parameter, hstring const& language);
        Windows::Foundation::IInspectable ConvertBack(Windows::Foundation::IInspectable const& value, Windows::UI::Xaml::Interop::TypeName const& targetType, Windows::Foundation::IInspectable const& parameter, hstring const& language);

    private:
        double minValue;
        double maxValue;
        double logMin;
        double logMax;
        Windows::Globalization::NumberFormatting::DecimalFormatter numberFormatter;
    };

    struct SettingDataDirectoryItem : SettingDataDirectoryItemT<SettingDataDirectoryItem, SettingBaseItem>
    {
        SettingDataDirectoryItem(CelestiaAppComponent::AppSettings const& appSettings, Microsoft::Windows::Storage::ApplicationDataContainer const& localSettings);
        hstring Title();
        hstring DisplayValue();
        hstring ChangeButtonTitle();
        hstring ResetButtonTitle();
        hstring Path();
        void Path(hstring const&);

    private:
        CelestiaAppComponent::AppSettings appSettings;
        Microsoft::Windows::Storage::ApplicationDataContainer localSettings;
    };

    struct SettingConfigFileItem : SettingConfigFileItemT<SettingConfigFileItem, SettingBaseItem>
    {
        SettingConfigFileItem(CelestiaAppComponent::AppSettings const& appSettings, Microsoft::Windows::Storage::ApplicationDataContainer const& localSettings);
        hstring Title();
        hstring DisplayValue();
        hstring ChangeButtonTitle();
        hstring ResetButtonTitle();
        hstring Path();
        void Path(hstring const&);

    private:
        CelestiaAppComponent::AppSettings appSettings;
        Microsoft::Windows::Storage::ApplicationDataContainer localSettings;
    };

    struct SettingHeaderItem : SettingHeaderItemT<SettingHeaderItem, SettingBaseItem>
    {
        SettingHeaderItem(hstring const& title);
        SettingHeaderItem(hstring const& title, hstring const& description);
        hstring Title();
        hstring Description();
        bool DescriptionVisibility();

    private:
        hstring title;
        hstring description;
    };

    struct OptionPair : OptionPairT<OptionPair>
    {
        OptionPair(int32_t value, hstring const& name);
        int32_t Value();
        hstring Name();
    private:
        int32_t value;
        hstring name;
    };

    template<typename T>
    struct PendingSettingValue
    {
        std::optional<T> Get()
        {
            std::lock_guard lock(mutex);
            return value;
        }

        void Set(T next)
        {
            std::lock_guard lock(mutex);
            value = next;
            ++pending;
        }

        void Complete()
        {
            std::lock_guard lock(mutex);
            // Earlier renderer tasks must not clear a newer edit, even for A -> B -> A.
            if (--pending == 0)
                value.reset();
        }

    private:
        std::mutex mutex;
        std::optional<T> value;
        size_t pending{ 0 };
    };

    struct AppCoreBooleanItem : AppCoreBooleanItemT<AppCoreBooleanItem, SettingBooleanItem>
    {
        AppCoreBooleanItem(hstring const& title, CelestiaComponent::CelestiaAppCore const& appCore, CelestiaComponent::CelestiaRenderer const &renderer, CelestiaComponent::CelestiaSettingBooleanEntry entry, Microsoft::Windows::Storage::ApplicationDataContainer const& localSettings, hstring const& note = L"");
        bool IsEnabled();
        void IsEnabled(bool);
        hstring Title();
        hstring Note();
        bool NoteVisibility();

    private:
        CelestiaComponent::CelestiaAppCore appCore;
        CelestiaComponent::CelestiaRenderer renderer;
        hstring title;
        CelestiaComponent::CelestiaSettingBooleanEntry entry;
        Microsoft::Windows::Storage::ApplicationDataContainer localSettings;
        hstring note;
        PendingSettingValue<bool> cachedValue;
    };

    struct AppCoreInt32Item : AppCoreInt32ItemT<AppCoreInt32Item, SettingInt32Item>
    {
        AppCoreInt32Item(hstring const& title, CelestiaComponent::CelestiaAppCore const& appCore, CelestiaComponent::CelestiaRenderer const &renderer, CelestiaComponent::CelestiaSettingInt32Entry entry, Windows::Foundation::Collections::IVector<CelestiaAppComponent::OptionPair> const& options, Microsoft::Windows::Storage::ApplicationDataContainer const& localSettings, hstring const& note = L"");
        int32_t Value();
        void Value(int32_t);
        hstring Title();
        Windows::Foundation::Collections::IObservableVector<hstring> Options();
        hstring Note();
        bool NoteVisibility();

    private:
        CelestiaComponent::CelestiaAppCore appCore;
        CelestiaComponent::CelestiaRenderer renderer;
        hstring title;
        CelestiaComponent::CelestiaSettingInt32Entry entry;
        Windows::Foundation::Collections::IVector<CelestiaAppComponent::OptionPair> options;
        Windows::Foundation::Collections::IObservableVector<hstring> itemTitles;
        Microsoft::Windows::Storage::ApplicationDataContainer localSettings;
        hstring note;
        PendingSettingValue<int32_t> cachedValue;
    };

    struct AppCoreInt32SliderItem : AppCoreInt32SliderItemT<AppCoreInt32SliderItem, SettingDoubleItem>
    {
        AppCoreInt32SliderItem(hstring const& title, CelestiaComponent::CelestiaAppCore const& appCore, CelestiaComponent::CelestiaRenderer const& renderer, CelestiaComponent::CelestiaSettingInt32Entry entry, int32_t minValue, int32_t maxValue, int32_t step, Microsoft::Windows::Storage::ApplicationDataContainer const& localSettings, hstring const& note = L"");
        double Value();
        void Value(double);
        hstring Title();
        double MinValue();
        double MaxValue();
        double Step();
        hstring Note();
        bool NoteVisibility();
        Microsoft::UI::Xaml::Data::IValueConverter ThumbToolTipValueConverter();

    private:
        CelestiaComponent::CelestiaAppCore appCore;
        CelestiaComponent::CelestiaRenderer renderer;
        hstring title;
        CelestiaComponent::CelestiaSettingInt32Entry entry;
        int32_t minValue;
        int32_t maxValue;
        int32_t step;
        Microsoft::Windows::Storage::ApplicationDataContainer localSettings;
        hstring note;
        PendingSettingValue<int32_t> cachedValue;
    };

    struct AppCoreSingleItem : AppCoreSingleItemT<AppCoreSingleItem, SettingDoubleItem>
    {
        AppCoreSingleItem(hstring const& title, CelestiaComponent::CelestiaAppCore const& appCore, CelestiaComponent::CelestiaRenderer const &renderer, CelestiaComponent::CelestiaSettingSingleEntry entry, float minValue, float maxValue, float step, Microsoft::Windows::Storage::ApplicationDataContainer const& localSettings, hstring const& note = L"", bool isLogarithmic = false);
        double Value();
        void Value(double);
        hstring Title();
        double MinValue();
        double MaxValue();
        double Step();
        hstring Note();
        bool NoteVisibility();
        Microsoft::UI::Xaml::Data::IValueConverter ThumbToolTipValueConverter();

    private:
        CelestiaComponent::CelestiaAppCore appCore;
        CelestiaComponent::CelestiaRenderer renderer;
        hstring title;
        CelestiaComponent::CelestiaSettingSingleEntry entry;
        float minValue;
        float maxValue;
        float step;
        bool isLogarithmic;
        Microsoft::Windows::Storage::ApplicationDataContainer localSettings;
        hstring note;
        PendingSettingValue<float> cachedValue;
    };

    struct AppSettingsBooleanItem : AppSettingsBooleanItemT<AppSettingsBooleanItem, SettingBooleanItem>
    {
        AppSettingsBooleanItem(hstring const& title, CelestiaAppComponent::AppSettings const& appSettings, CelestiaAppComponent::AppSettingBooleanEntry entry, Microsoft::Windows::Storage::ApplicationDataContainer const& localSettings, hstring const& note = L"");
        bool IsEnabled();
        void IsEnabled(bool);
        hstring Title();
        hstring Note();
        bool NoteVisibility();
        void ResetToDefault();
        void Save();

    private:
        hstring title;
        CelestiaAppComponent::AppSettings appSettings;
        CelestiaAppComponent::AppSettingBooleanEntry entry;
        Microsoft::Windows::Storage::ApplicationDataContainer localSettings;
        hstring note;
    };

    struct AppSettingsInt32Item : AppSettingsInt32ItemT<AppSettingsInt32Item, SettingInt32Item>
    {
        AppSettingsInt32Item(hstring const& title, CelestiaAppComponent::AppSettings const& appSettings, CelestiaAppComponent::AppSettingInt32Entry entry, Windows::Foundation::Collections::IVector<CelestiaAppComponent::OptionPair> const& options, Microsoft::Windows::Storage::ApplicationDataContainer const& localSettings, hstring const& note = L"");
        int32_t Value();
        void Value(int32_t);
        hstring Title();
        Windows::Foundation::Collections::IObservableVector<hstring> Options();
        hstring Note();
        bool NoteVisibility();
        void ResetToDefault();
        void Save();

    private:
        CelestiaAppComponent::AppSettings appSettings;
        hstring title;
        CelestiaAppComponent::AppSettingInt32Entry entry;
        Windows::Foundation::Collections::IVector<CelestiaAppComponent::OptionPair> options;
        Windows::Foundation::Collections::IObservableVector<hstring> itemTitles;
        Microsoft::Windows::Storage::ApplicationDataContainer localSettings;
        hstring note;
    };

    struct AppSettingsDoubleItem : AppSettingsDoubleItemT<AppSettingsDoubleItem, SettingDoubleItem>
    {
        AppSettingsDoubleItem(hstring const& title, CelestiaAppComponent::AppSettings const& appSettings, CelestiaAppComponent::AppSettingDoubleEntry entry, double minValue, double maxValue, double step, Microsoft::Windows::Storage::ApplicationDataContainer const& localSettings, hstring const& note = L"");
        double Value();
        void Value(double);
        double MinValue();
        double MaxValue();
        double Step();
        hstring Title();
        hstring Note();
        bool NoteVisibility();
        Microsoft::UI::Xaml::Data::IValueConverter ThumbToolTipValueConverter();
        void ResetToDefault();
        void Save();

    private:
        CelestiaAppComponent::AppSettings appSettings;
        hstring title;
        double minValue;
        double maxValue;
        double step;
        CelestiaAppComponent::AppSettingDoubleEntry entry;
        Microsoft::Windows::Storage::ApplicationDataContainer localSettings;
        hstring note;
    };

    struct LanguageInt32Item : LanguageInt32ItemT<LanguageInt32Item, SettingInt32Item>
    {
        LanguageInt32Item(hstring const& title, CelestiaAppComponent::AppSettings const& appSettings, Windows::Foundation::Collections::IVector<hstring> const& availableLanguages, Microsoft::Windows::Storage::ApplicationDataContainer const& localSettings);
        int32_t Value();
        void Value(int32_t);
        hstring Title();
        Windows::Foundation::Collections::IObservableVector<hstring> Options();
        hstring Note();
        bool NoteVisibility();

    private:
        hstring title;
        CelestiaAppComponent::AppSettings appSettings;
        Microsoft::Windows::Storage::ApplicationDataContainer localSettings;
        Windows::Foundation::Collections::IVector<hstring> availableLanguages;
        Windows::Foundation::Collections::IObservableVector<hstring> itemTitles;
    };

    struct FrameRateInt32Item : FrameRateInt32ItemT<FrameRateInt32Item, SettingInt32Item>
    {
        FrameRateInt32Item(hstring const& title, CelestiaAppComponent::AppSettings const& appSettings, CelestiaComponent::CelestiaRenderer const& renderer, int32_t maximumDisplayFrequency, CelestiaComponent::DisplayInformation const& displayInformation, Microsoft::Windows::Storage::ApplicationDataContainer const& localSettings);
        int32_t Value();
        void Value(int32_t);
        hstring Title();
        Windows::Foundation::Collections::IObservableVector<hstring> Options();
        hstring Note();
        bool NoteVisibility();

    private:
        hstring title;
        CelestiaAppComponent::AppSettings appSettings;
        CelestiaComponent::CelestiaRenderer renderer;
        int32_t maximumDisplayFrequency;
        CelestiaComponent::DisplayInformation displayInformation;
        Microsoft::Windows::Storage::ApplicationDataContainer localSettings;
        Windows::Foundation::Collections::IObservableVector<hstring> itemTitles;
    };
}

namespace winrt::CelestiaAppComponent::factory_implementation
{
    struct SettingDataDirectoryItem : SettingDataDirectoryItemT<SettingDataDirectoryItem, implementation::SettingDataDirectoryItem>
    {
    };

    struct SettingConfigFileItem : SettingConfigFileItemT<SettingConfigFileItem, implementation::SettingConfigFileItem>
    {
    };

    struct SettingHeaderItem : SettingHeaderItemT<SettingHeaderItem, implementation::SettingHeaderItem>
    {
    };

    struct OptionPair : OptionPairT<OptionPair, implementation::OptionPair>
    {
    };

    struct AppCoreBooleanItem : AppCoreBooleanItemT<AppCoreBooleanItem, implementation::AppCoreBooleanItem>
    {
    };

    struct AppCoreInt32Item : AppCoreInt32ItemT<AppCoreInt32Item, implementation::AppCoreInt32Item>
    {
    };

    struct AppCoreInt32SliderItem : AppCoreInt32SliderItemT<AppCoreInt32SliderItem, implementation::AppCoreInt32SliderItem>
    {
    };

    struct AppCoreSingleItem : AppCoreSingleItemT<AppCoreSingleItem, implementation::AppCoreSingleItem>
    {
    };

    struct AppSettingsBooleanItem : AppSettingsBooleanItemT<AppSettingsBooleanItem, implementation::AppSettingsBooleanItem>
    {
    };

    struct AppSettingsInt32Item : AppSettingsInt32ItemT<AppSettingsInt32Item, implementation::AppSettingsInt32Item>
    {
    };

    struct AppSettingsDoubleItem : AppSettingsDoubleItemT<AppSettingsDoubleItem, implementation::AppSettingsDoubleItem>
    {
    };

    struct LanguageInt32Item : LanguageInt32ItemT<LanguageInt32Item, implementation::LanguageInt32Item>
    {
    };

    struct FrameRateInt32Item : FrameRateInt32ItemT<FrameRateInt32Item, implementation::FrameRateInt32Item>
    {
    };

    struct LogarithmicSliderValueConverter : LogarithmicSliderValueConverterT<LogarithmicSliderValueConverter, implementation::LogarithmicSliderValueConverter>
    {
    };
}
