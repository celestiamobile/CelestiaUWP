// AppSettings.cpp
//
// Copyright (C) 2025, Celestia Development Team
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.

#include "pch.h"
#include "AppSettings.h"
#if __has_include("AppSettings.g.cpp")
#include "AppSettings.g.cpp"
#endif

using namespace std;
using namespace winrt;
using namespace CelestiaComponent;

namespace winrt::CelestiaAppComponent::implementation
{
    AppSettings::AppSettings(Microsoft::Windows::Storage::ApplicationDataContainer const& settings)
    {
        const auto& propertySet{ settings.Values() };
        auto fullDPIResult = propertySet.TryLookup(L"FullDPI");
        if (fullDPIResult)
            useFullDPI = unbox_value_or(fullDPIResult, useFullDPI);
        auto enableMSAAResult = propertySet.TryLookup(L"EnableMSAA");
        if (enableMSAAResult)
            enableMSAA = unbox_value_or(enableMSAAResult, enableMSAA);
        auto enablePresentationMSAAResult = propertySet.TryLookup(L"EnablePresentationMSAA");
        if (enablePresentationMSAAResult)
            enablePresentationMSAA = unbox_value_or(enablePresentationMSAAResult, enablePresentationMSAA);
        auto enableSRGBRenderingResult = propertySet.TryLookup(L"EnableSRGBRendering");
        if (enableSRGBRenderingResult)
            enableSRGBRendering = unbox_value_or(enableSRGBRenderingResult, enableSRGBRendering);
        auto ignoreXboxWelcomeMessageResult = propertySet.TryLookup(L"IgnoreXboxWelcomeMessage");
        if (ignoreXboxWelcomeMessageResult)
            ignoreXboxWelcomeMessage = unbox_value_or(ignoreXboxWelcomeMessageResult, ignoreXboxWelcomeMessage);
        auto onboardMessageDisplayedResult = propertySet.TryLookup(L"OnboardMessageDisplayed");
        if (onboardMessageDisplayedResult)
            onboardMessageDisplayed = unbox_value_or(onboardMessageDisplayedResult, onboardMessageDisplayed);
        auto hideCursorDuringDraggingResult = propertySet.TryLookup(L"HideCursorDuringDragging");
        if (hideCursorDuringDraggingResult)
            hideCursorDuringDragging = unbox_value_or(hideCursorDuringDraggingResult, hideCursorDuringDragging);
        auto infiniteDraggingResult = propertySet.TryLookup(L"InfiniteDragging");
        if (infiniteDraggingResult)
            infiniteDragging = unbox_value_or(infiniteDraggingResult, infiniteDragging);
        auto languageOverrideResult = propertySet.TryLookup(L"LanguageOverride");
        if (languageOverrideResult)
            languageOverride = unbox_value_or(languageOverrideResult, languageOverride);
        auto lastNewsIDResult = propertySet.TryLookup(L"LastNewsID");
        if (enableMSAAResult)
            lastNewsID = unbox_value_or(lastNewsIDResult, lastNewsID);
        auto dataDirectoryPathResult = propertySet.TryLookup(L"DataDirectoryPath");
        if (dataDirectoryPathResult)
            dataDirectoryPath = unbox_value_or(dataDirectoryPathResult, dataDirectoryPath);
        auto configFilePathResult = propertySet.TryLookup(L"ConfigFilePath");
        if (configFilePathResult)
            configFilePath = unbox_value_or(configFilePathResult, configFilePath);
        auto pickSensitivityResult = propertySet.TryLookup(L"PickSensitivity");
        if (pickSensitivityResult)
            pickSensitivity = unbox_value_or(pickSensitivityResult, pickSensitivity);
        auto gamepadRemapAResult = propertySet.TryLookup(L"GamepadRemapA");
        if (gamepadRemapAResult)
            gamepadRemapA = static_cast<CelestiaGamepadAction>(unbox_value_or(gamepadRemapAResult, static_cast<int>(gamepadRemapA)));
        auto gamepadRemapBResult = propertySet.TryLookup(L"GamepadRemapB");
        if (gamepadRemapBResult)
            gamepadRemapB = static_cast<CelestiaGamepadAction>(unbox_value_or(gamepadRemapBResult, static_cast<int>(gamepadRemapB)));
        auto gamepadRemapXResult = propertySet.TryLookup(L"GamepadRemapX");
        if (gamepadRemapXResult)
            gamepadRemapX = static_cast<CelestiaGamepadAction>(unbox_value_or(gamepadRemapXResult, static_cast<int>(gamepadRemapX)));
        auto gamepadRemapYResult = propertySet.TryLookup(L"GamepadRemapY");
        if (gamepadRemapYResult)
            gamepadRemapY = static_cast<CelestiaGamepadAction>(unbox_value_or(gamepadRemapYResult, static_cast<int>(gamepadRemapY)));
        auto gamepadRemapLTResult = propertySet.TryLookup(L"GamepadRemapLT");
        if (gamepadRemapLTResult)
            gamepadRemapLT = static_cast<CelestiaGamepadAction>(unbox_value_or(gamepadRemapLTResult, static_cast<int>(gamepadRemapLT)));
        auto gamepadRemapRTResult = propertySet.TryLookup(L"GamepadRemapRT");
        if (gamepadRemapRTResult)
            gamepadRemapRT = static_cast<CelestiaGamepadAction>(unbox_value_or(gamepadRemapRTResult, static_cast<int>(gamepadRemapRT)));
        auto gamepadRemapLBResult = propertySet.TryLookup(L"GamepadRemapLB");
        if (gamepadRemapLBResult)
            gamepadRemapLB = static_cast<CelestiaGamepadAction>(unbox_value_or(gamepadRemapLBResult, static_cast<int>(gamepadRemapLB)));
        auto gamepadRemapRBResult = propertySet.TryLookup(L"GamepadRemapRB");
        if (gamepadRemapRBResult)
            gamepadRemapRB = static_cast<CelestiaGamepadAction>(unbox_value_or(gamepadRemapRBResult, static_cast<int>(gamepadRemapRB)));
        auto gamepadRemapL3Result = propertySet.TryLookup(L"GamepadRemapL3");
        if (gamepadRemapL3Result)
            gamepadRemapL3 = static_cast<CelestiaGamepadAction>(unbox_value_or(gamepadRemapL3Result, static_cast<int>(gamepadRemapL3)));
        auto gamepadRemapR3Result = propertySet.TryLookup(L"GamepadRemapR3");
        if (gamepadRemapR3Result)
            gamepadRemapR3 = static_cast<CelestiaGamepadAction>(unbox_value_or(gamepadRemapR3Result, static_cast<int>(gamepadRemapR3)));
        auto gamepadRemapDpadLeftResult = propertySet.TryLookup(L"GamepadRemapDpadLeft");
        if (gamepadRemapDpadLeftResult)
            gamepadRemapDpadLeft = static_cast<CelestiaGamepadAction>(unbox_value_or(gamepadRemapDpadLeftResult, static_cast<int>(gamepadRemapDpadLeft)));
        auto gamepadRemapDpadRightResult = propertySet.TryLookup(L"GamepadRemapDpadRight");
        if (gamepadRemapDpadRightResult)
            gamepadRemapDpadRight = static_cast<CelestiaGamepadAction>(unbox_value_or(gamepadRemapDpadRightResult, static_cast<int>(gamepadRemapDpadRight)));
        auto gamepadRemapDpadUpResult = propertySet.TryLookup(L"GamepadRemapDpadUp");
        if (gamepadRemapDpadUpResult)
            gamepadRemapDpadUp = static_cast<CelestiaGamepadAction>(unbox_value_or(gamepadRemapDpadUpResult, static_cast<int>(gamepadRemapDpadUp)));
        auto gamepadRemapDpadDownResult = propertySet.TryLookup(L"GamepadRemapDpadDown");
        if (gamepadRemapDpadDownResult)
            gamepadRemapDpadDown = static_cast<CelestiaGamepadAction>(unbox_value_or(gamepadRemapDpadDownResult, static_cast<int>(gamepadRemapDpadDown)));
        auto gamepadInvertXResult = propertySet.TryLookup(L"GamepadInvertX");
        if (gamepadInvertXResult)
            gamepadInvertX = unbox_value_or(gamepadInvertXResult, gamepadInvertX);
        auto gamepadInvertYResult = propertySet.TryLookup(L"GamepadInvertY");
        if (gamepadInvertYResult)
            gamepadInvertY = unbox_value_or(gamepadInvertYResult, gamepadInvertY);
        auto gamepadEnableLeftThumbstickResult = propertySet.TryLookup(L"GamepadEnableLeftThumbstick");
        if (gamepadEnableLeftThumbstickResult)
            gamepadEnableLeftThumbstick = unbox_value_or(gamepadEnableLeftThumbstickResult, gamepadEnableLeftThumbstick);
        auto gamepadEnableRightThumbstickResult = propertySet.TryLookup(L"GamepadEnableRightThumbstick");
        if (gamepadEnableRightThumbstickResult)
            gamepadEnableRightThumbstick = unbox_value_or(gamepadEnableRightThumbstickResult, gamepadEnableRightThumbstick);
        auto swapIntervalResult = propertySet.TryLookup(L"SwapInterval");
        if (swapIntervalResult)
            swapInterval = unbox_value_or(swapIntervalResult, swapInterval);
        auto shadowMapSizeResult = propertySet.TryLookup(L"ShadowMapSize");
        if (shadowMapSizeResult)
            shadowMapSize = unbox_value_or(shadowMapSizeResult, shadowMapSize);
    }

    bool AppSettings::UseFullDPI()
    {
        return useFullDPI;
    }

    void AppSettings::UseFullDPI(bool value)
    {
        useFullDPI = value;
    }

    bool AppSettings::EnableMSAA()
    {
        return enableMSAA;
    }

    void AppSettings::EnableMSAA(bool value)
    {
        enableMSAA = value;
    }

    bool AppSettings::EnablePresentationMSAA()
    {
        return enablePresentationMSAA;
    }

    void AppSettings::EnablePresentationMSAA(bool value)
    {
        enablePresentationMSAA = value;
    }

    bool AppSettings::EnableSRGBRendering()
    {
        return enableSRGBRendering;
    }

    void AppSettings::EnableSRGBRendering(bool value)
    {
        enableSRGBRendering = value;
    }

    bool AppSettings::IgnoreXboxWelcomeMessage()
    {
        return ignoreXboxWelcomeMessage;
    }

    void AppSettings::IgnoreXboxWelcomeMessage(bool value)
    {
        ignoreXboxWelcomeMessage = value;
    }

    bool AppSettings::OnboardMessageDisplayed()
    {
        return onboardMessageDisplayed;
    }

    void AppSettings::OnboardMessageDisplayed(bool value)
    {
        onboardMessageDisplayed = value;
    }

    bool AppSettings::HideCursorDuringDragging()
    {
        return hideCursorDuringDragging;
    }

    void AppSettings::HideCursorDuringDragging(bool value)
    {
        hideCursorDuringDragging = value;
    }

    bool AppSettings::InfiniteDragging()
    {
        return infiniteDragging;
    }

    void AppSettings::InfiniteDragging(bool value)
    {
        infiniteDragging = value;
    }

    hstring AppSettings::LanguageOverride()
    {
        return languageOverride;
    }

    void AppSettings::LanguageOverride(hstring const& value)
    {
        languageOverride = value;
    }

    hstring AppSettings::LastNewsID()
    {
        return lastNewsID;
    }

    void AppSettings::LastNewsID(hstring const& value)
    {
        lastNewsID = value;
    }

    hstring AppSettings::DataDirectoryPath()
    {
        return dataDirectoryPath;
    }

    void AppSettings::DataDirectoryPath(hstring const& value)
    {
        dataDirectoryPath = value;
    }

    hstring AppSettings::ConfigFilePath()
    {
        return configFilePath;
    }

    void AppSettings::ConfigFilePath(hstring const& value)
    {
        configFilePath = value;
    }

    double AppSettings::PickSensitivity()
    {
        return pickSensitivity;
    }

    void AppSettings::PickSensitivity(double value)
    {
        pickSensitivity = value;
    }

    CelestiaGamepadAction AppSettings::GamepadRemapA()
    {
        return gamepadRemapA;
    }

    void AppSettings::GamepadRemapA(CelestiaGamepadAction value)
    {
        gamepadRemapA = value;
    }

    CelestiaGamepadAction AppSettings::GamepadRemapB()
    {
        return gamepadRemapB;
    }

    void AppSettings::GamepadRemapB(CelestiaGamepadAction value)
    {
        gamepadRemapB = value;
    }

    CelestiaGamepadAction AppSettings::GamepadRemapX()
    {
        return gamepadRemapX;
    }

    void AppSettings::GamepadRemapX(CelestiaGamepadAction value)
    {
        gamepadRemapX = value;
    }

    CelestiaGamepadAction AppSettings::GamepadRemapY()
    {
        return gamepadRemapY;
    }

    void AppSettings::GamepadRemapY(CelestiaGamepadAction value)
    {
        gamepadRemapY = value;
    }

    CelestiaGamepadAction AppSettings::GamepadRemapLT()
    {
        return gamepadRemapLT;
    }

    void AppSettings::GamepadRemapLT(CelestiaGamepadAction value)
    {
        gamepadRemapLT = value;
    }

    CelestiaGamepadAction AppSettings::GamepadRemapRT()
    {
        return gamepadRemapRT;
    }

    void AppSettings::GamepadRemapRT(CelestiaGamepadAction value)
    {
        gamepadRemapRT = value;
    }

    CelestiaGamepadAction AppSettings::GamepadRemapLB()
    {
        return gamepadRemapLB;
    }

    void AppSettings::GamepadRemapLB(CelestiaGamepadAction value)
    {
        gamepadRemapLB = value;
    }

    CelestiaGamepadAction AppSettings::GamepadRemapRB()
    {
        return gamepadRemapRB;
    }

    void AppSettings::GamepadRemapRB(CelestiaGamepadAction value)
    {
        gamepadRemapRB = value;
    }

    CelestiaGamepadAction AppSettings::GamepadRemapL3()
    {
        return gamepadRemapL3;
    }

    void AppSettings::GamepadRemapL3(CelestiaGamepadAction value)
    {
        gamepadRemapL3 = value;
    }

    CelestiaGamepadAction AppSettings::GamepadRemapR3()
    {
        return gamepadRemapR3;
    }

    void AppSettings::GamepadRemapR3(CelestiaGamepadAction value)
    {
        gamepadRemapR3 = value;
    }

    CelestiaGamepadAction AppSettings::GamepadRemapDpadUp()
    {
        return gamepadRemapDpadUp;
    }

    void AppSettings::GamepadRemapDpadUp(CelestiaGamepadAction value)
    {
        gamepadRemapDpadUp = value;
    }

    CelestiaGamepadAction AppSettings::GamepadRemapDpadDown()
    {
        return gamepadRemapDpadDown;
    }

    void AppSettings::GamepadRemapDpadDown(CelestiaGamepadAction value)
    {
        gamepadRemapDpadDown = value;
    }

    CelestiaGamepadAction AppSettings::GamepadRemapDpadLeft()
    {
        return gamepadRemapDpadLeft;
    }

    void AppSettings::GamepadRemapDpadLeft(CelestiaGamepadAction value)
    {
        gamepadRemapDpadLeft = value;
    }

    CelestiaGamepadAction AppSettings::GamepadRemapDpadRight()
    {
        return gamepadRemapDpadRight;
    }

    void AppSettings::GamepadRemapDpadRight(CelestiaGamepadAction value)
    {
        gamepadRemapDpadRight = value;
    }

    bool AppSettings::GamepadInvertX()
    {
        return gamepadInvertX;
    }

    void AppSettings::GamepadInvertX(bool value)
    {
        gamepadInvertX = value;
    }

    bool AppSettings::GamepadInvertY()
    {
        return gamepadInvertY;
    }

    void AppSettings::GamepadInvertY(bool value)
    {
        gamepadInvertY = value;
    }

    bool AppSettings::GamepadEnableLeftThumbstick()
    {
        return gamepadEnableLeftThumbstick;
    }

    void AppSettings::GamepadEnableLeftThumbstick(bool value)
    {
        gamepadEnableLeftThumbstick = value;
    }

    bool AppSettings::GamepadEnableRightThumbstick()
    {
        return gamepadEnableRightThumbstick;
    }

    void AppSettings::GamepadEnableRightThumbstick(bool value)
    {
        gamepadEnableRightThumbstick = value;
    }

    int32_t AppSettings::SwapInterval()
    {
        return swapInterval;
    }

    void AppSettings::SwapInterval(int32_t value)
    {
        swapInterval = value;
    }

    int32_t AppSettings::ShadowMapSize()
    {
        return shadowMapSize;
    }

    void AppSettings::ShadowMapSize(int32_t value)
    {
        shadowMapSize = value;
    }

    void AppSettings::SetBoolean(CelestiaAppComponent::AppSettingBooleanEntry entry, bool value)
    {
        switch (entry)
        {
        case CelestiaAppComponent::AppSettingBooleanEntry::UseFullDPI:
            UseFullDPI(value);
            break;
        case CelestiaAppComponent::AppSettingBooleanEntry::EnableMSAA:
            EnableMSAA(value);
            break;
        case CelestiaAppComponent::AppSettingBooleanEntry::EnablePresentationMSAA:
            EnablePresentationMSAA(value);
            break;
        case CelestiaAppComponent::AppSettingBooleanEntry::EnableSRGBRendering:
            EnableSRGBRendering(value);
            break;
        case CelestiaAppComponent::AppSettingBooleanEntry::IgnoreXboxWelcomeMessage:
            IgnoreXboxWelcomeMessage(value);
            break;
        case CelestiaAppComponent::AppSettingBooleanEntry::GamepadInvertX:
            GamepadInvertX(value);
            break;
        case CelestiaAppComponent::AppSettingBooleanEntry::GamepadInvertY:
            GamepadInvertY(value);
            break;
        case CelestiaAppComponent::AppSettingBooleanEntry::GamepadEnableLeftThumbstick:
            GamepadEnableLeftThumbstick(value);
            break;
        case CelestiaAppComponent::AppSettingBooleanEntry::GamepadEnableRightThumbstick:
            GamepadEnableRightThumbstick(value);
            break;
        case CelestiaAppComponent::AppSettingBooleanEntry::OnboardMessageDisplayed:
            OnboardMessageDisplayed(value);
            break;
        case CelestiaAppComponent::AppSettingBooleanEntry::HideCursorDuringDragging:
            HideCursorDuringDragging(value);
            break;
        case CelestiaAppComponent::AppSettingBooleanEntry::InfiniteDragging:
            InfiniteDragging(value);
            break;
        default:
            break;
        }
    }

    bool AppSettings::GetBoolean(CelestiaAppComponent::AppSettingBooleanEntry entry)
    {
        switch (entry)
        {
        case CelestiaAppComponent::AppSettingBooleanEntry::UseFullDPI:
            return UseFullDPI();
        case CelestiaAppComponent::AppSettingBooleanEntry::EnableMSAA:
            return EnableMSAA();
        case CelestiaAppComponent::AppSettingBooleanEntry::EnablePresentationMSAA:
            return EnablePresentationMSAA();
        case CelestiaAppComponent::AppSettingBooleanEntry::EnableSRGBRendering:
            return EnableSRGBRendering();
        case CelestiaAppComponent::AppSettingBooleanEntry::IgnoreXboxWelcomeMessage:
            return IgnoreXboxWelcomeMessage();
        case CelestiaAppComponent::AppSettingBooleanEntry::GamepadInvertX:
            return GamepadInvertX();
        case CelestiaAppComponent::AppSettingBooleanEntry::GamepadInvertY:
            return GamepadInvertY();
        case CelestiaAppComponent::AppSettingBooleanEntry::GamepadEnableLeftThumbstick:
            return GamepadEnableLeftThumbstick();
        case CelestiaAppComponent::AppSettingBooleanEntry::GamepadEnableRightThumbstick:
            return GamepadEnableRightThumbstick();
        case CelestiaAppComponent::AppSettingBooleanEntry::OnboardMessageDisplayed:
            return OnboardMessageDisplayed();
        case CelestiaAppComponent::AppSettingBooleanEntry::HideCursorDuringDragging:
            return HideCursorDuringDragging();
        case CelestiaAppComponent::AppSettingBooleanEntry::InfiniteDragging:
            return InfiniteDragging();
        default:
            return false;
        }
    }

    void AppSettings::SetInt32(CelestiaAppComponent::AppSettingInt32Entry entry, int32_t value)
    {
        switch (entry)
        {
        case CelestiaAppComponent::AppSettingInt32Entry::GamepadRemapA:
            GamepadRemapA(static_cast<CelestiaGamepadAction>(value));
            break;
        case CelestiaAppComponent::AppSettingInt32Entry::GamepadRemapB:
            GamepadRemapB(static_cast<CelestiaGamepadAction>(value));
            break;
        case CelestiaAppComponent::AppSettingInt32Entry::GamepadRemapX:
            GamepadRemapX(static_cast<CelestiaGamepadAction>(value));
            break;
        case CelestiaAppComponent::AppSettingInt32Entry::GamepadRemapY:
            GamepadRemapY(static_cast<CelestiaGamepadAction>(value));
            break;
        case CelestiaAppComponent::AppSettingInt32Entry::GamepadRemapLT:
            GamepadRemapLT(static_cast<CelestiaGamepadAction>(value));
            break;
        case CelestiaAppComponent::AppSettingInt32Entry::GamepadRemapRT:
            GamepadRemapRT(static_cast<CelestiaGamepadAction>(value));
            break;
        case CelestiaAppComponent::AppSettingInt32Entry::GamepadRemapLB:
            GamepadRemapLB(static_cast<CelestiaGamepadAction>(value));
            break;
        case CelestiaAppComponent::AppSettingInt32Entry::GamepadRemapRB:
            GamepadRemapRB(static_cast<CelestiaGamepadAction>(value));
            break;
        case CelestiaAppComponent::AppSettingInt32Entry::GamepadRemapL3:
            GamepadRemapL3(static_cast<CelestiaGamepadAction>(value));
            break;
        case CelestiaAppComponent::AppSettingInt32Entry::GamepadRemapR3:
            GamepadRemapR3(static_cast<CelestiaGamepadAction>(value));
            break;
        case CelestiaAppComponent::AppSettingInt32Entry::GamepadRemapDpadUp:
            GamepadRemapDpadUp(static_cast<CelestiaGamepadAction>(value));
            break;
        case CelestiaAppComponent::AppSettingInt32Entry::GamepadRemapDpadDown:
            GamepadRemapDpadDown(static_cast<CelestiaGamepadAction>(value));
            break;
        case CelestiaAppComponent::AppSettingInt32Entry::GamepadRemapDpadLeft:
            GamepadRemapDpadLeft(static_cast<CelestiaGamepadAction>(value));
            break;
        case CelestiaAppComponent::AppSettingInt32Entry::GamepadRemapDpadRight:
            GamepadRemapDpadRight(static_cast<CelestiaGamepadAction>(value));
            break;
        case CelestiaAppComponent::AppSettingInt32Entry::SwapInterval:
            SwapInterval(value);
            break;
        case CelestiaAppComponent::AppSettingInt32Entry::ShadowMapSize:
            ShadowMapSize(value);
            break;
        default:
            break;
        }
    }

    int32_t AppSettings::GetInt32(CelestiaAppComponent::AppSettingInt32Entry entry)
    {
        switch (entry)
        {
        case CelestiaAppComponent::AppSettingInt32Entry::GamepadRemapA:
            return static_cast<int32_t>(GamepadRemapA());
        case CelestiaAppComponent::AppSettingInt32Entry::GamepadRemapB:
            return static_cast<int32_t>(GamepadRemapB());
        case CelestiaAppComponent::AppSettingInt32Entry::GamepadRemapX:
            return static_cast<int32_t>(GamepadRemapX());
        case CelestiaAppComponent::AppSettingInt32Entry::GamepadRemapY:
            return static_cast<int32_t>(GamepadRemapY());
        case CelestiaAppComponent::AppSettingInt32Entry::GamepadRemapLT:
            return static_cast<int32_t>(GamepadRemapLT());
        case CelestiaAppComponent::AppSettingInt32Entry::GamepadRemapRT:
            return static_cast<int32_t>(GamepadRemapRT());
        case CelestiaAppComponent::AppSettingInt32Entry::GamepadRemapLB:
            return static_cast<int32_t>(GamepadRemapLB());
        case CelestiaAppComponent::AppSettingInt32Entry::GamepadRemapRB:
            return static_cast<int32_t>(GamepadRemapRB());
        case CelestiaAppComponent::AppSettingInt32Entry::GamepadRemapL3:
            return static_cast<int32_t>(GamepadRemapL3());
        case CelestiaAppComponent::AppSettingInt32Entry::GamepadRemapR3:
            return static_cast<int32_t>(GamepadRemapR3());
        case CelestiaAppComponent::AppSettingInt32Entry::GamepadRemapDpadUp:
            return static_cast<int32_t>(GamepadRemapDpadUp());
        case CelestiaAppComponent::AppSettingInt32Entry::GamepadRemapDpadDown:
            return static_cast<int32_t>(GamepadRemapDpadDown());
        case CelestiaAppComponent::AppSettingInt32Entry::GamepadRemapDpadLeft:
            return static_cast<int32_t>(GamepadRemapDpadLeft());
        case CelestiaAppComponent::AppSettingInt32Entry::GamepadRemapDpadRight:
            return static_cast<int32_t>(GamepadRemapDpadRight());
        case CelestiaAppComponent::AppSettingInt32Entry::SwapInterval:
            return SwapInterval();
        case CelestiaAppComponent::AppSettingInt32Entry::ShadowMapSize:
            return ShadowMapSize();
        default:
            return 0;
        }
    }

    void AppSettings::SetString(CelestiaAppComponent::AppSettingStringEntry entry, hstring const& value)
    {
        switch (entry)
        {
        case CelestiaAppComponent::AppSettingStringEntry::LanguageOverride:
            LanguageOverride(value);
            break;
        case CelestiaAppComponent::AppSettingStringEntry::LastNewsID:
            LastNewsID(value);
            break;
        case CelestiaAppComponent::AppSettingStringEntry::DataDirectoryPath:
            DataDirectoryPath(value);
            break;
        case CelestiaAppComponent::AppSettingStringEntry::ConfigFilePath:
            ConfigFilePath(value);
            break;
        default:
            break;
        }
    }

    hstring AppSettings::GetString(CelestiaAppComponent::AppSettingStringEntry entry)
    {
        switch (entry)
        {
        case CelestiaAppComponent::AppSettingStringEntry::LanguageOverride:
            return LanguageOverride();
        case CelestiaAppComponent::AppSettingStringEntry::LastNewsID:
            return LastNewsID();
        case CelestiaAppComponent::AppSettingStringEntry::DataDirectoryPath:
            return DataDirectoryPath();
        case CelestiaAppComponent::AppSettingStringEntry::ConfigFilePath:
            return ConfigFilePath();
        default:
            return L"";
        }
    }

    void AppSettings::SetDouble(CelestiaAppComponent::AppSettingDoubleEntry entry, double value)
    {
        switch (entry)
        {
        case CelestiaAppComponent::AppSettingDoubleEntry::PickSensitivity:
            PickSensitivity(value);
            break;
        default:
            break;
        }
    }

    double AppSettings::GetDouble(CelestiaAppComponent::AppSettingDoubleEntry entry)
    {
        switch (entry)
        {
        case CelestiaAppComponent::AppSettingDoubleEntry::PickSensitivity:
            return PickSensitivity();
        default:
            return 0.0;
        }
    }

    void AppSettings::ResetBoolean(CelestiaAppComponent::AppSettingBooleanEntry entry)
    {
        SetBoolean(entry, make_self<AppSettings>()->GetBoolean(entry));
    }

    void AppSettings::ResetInt32(CelestiaAppComponent::AppSettingInt32Entry entry)
    {
        SetInt32(entry, make_self<AppSettings>()->GetInt32(entry));
    }

    void AppSettings::ResetDouble(CelestiaAppComponent::AppSettingDoubleEntry entry)
    {
        SetDouble(entry, make_self<AppSettings>()->GetDouble(entry));
    }

    void AppSettings::Save(Microsoft::Windows::Storage::ApplicationDataContainer const& settings)
    {
        settings.Values().Insert(L"FullDPI", box_value(useFullDPI));
        settings.Values().Insert(L"EnableMSAA", box_value(enableMSAA));
        settings.Values().Insert(L"EnablePresentationMSAA", box_value(enablePresentationMSAA));
        settings.Values().Insert(L"EnableSRGBRendering", box_value(enableSRGBRendering));
        settings.Values().Insert(L"IgnoreXboxWelcomeMessage", box_value(ignoreXboxWelcomeMessage));
        settings.Values().Insert(L"OnboardMessageDisplayed", box_value(onboardMessageDisplayed));
        settings.Values().Insert(L"HideCursorDuringDragging", box_value(hideCursorDuringDragging));
        settings.Values().Insert(L"InfiniteDragging", box_value(infiniteDragging));
        settings.Values().Insert(L"LanguageOverride", box_value(languageOverride));
        settings.Values().Insert(L"LastNewsID", box_value(lastNewsID));
        settings.Values().Insert(L"DataDirectoryPath", box_value(dataDirectoryPath));
        settings.Values().Insert(L"ConfigFilePath", box_value(configFilePath));
        settings.Values().Insert(L"PickSensitivity", box_value(pickSensitivity));
        settings.Values().Insert(L"GamepadRemapA", box_value(static_cast<int>(gamepadRemapA)));
        settings.Values().Insert(L"GamepadRemapB", box_value(static_cast<int>(gamepadRemapB)));
        settings.Values().Insert(L"GamepadRemapX", box_value(static_cast<int>(gamepadRemapX)));
        settings.Values().Insert(L"GamepadRemapY", box_value(static_cast<int>(gamepadRemapY)));
        settings.Values().Insert(L"GamepadRemapLT", box_value(static_cast<int>(gamepadRemapLT)));
        settings.Values().Insert(L"GamepadRemapRT", box_value(static_cast<int>(gamepadRemapRT)));
        settings.Values().Insert(L"GamepadRemapLB", box_value(static_cast<int>(gamepadRemapLB)));
        settings.Values().Insert(L"GamepadRemapRB", box_value(static_cast<int>(gamepadRemapRB)));
        settings.Values().Insert(L"GamepadRemapL3", box_value(static_cast<int>(gamepadRemapL3)));
        settings.Values().Insert(L"GamepadRemapR3", box_value(static_cast<int>(gamepadRemapR3)));
        settings.Values().Insert(L"GamepadRemapDpadUp", box_value(static_cast<int>(gamepadRemapDpadUp)));
        settings.Values().Insert(L"GamepadRemapDpadDown", box_value(static_cast<int>(gamepadRemapDpadDown)));
        settings.Values().Insert(L"GamepadRemapDpadLeft", box_value(static_cast<int>(gamepadRemapDpadLeft)));
        settings.Values().Insert(L"GamepadRemapDpadRight", box_value(static_cast<int>(gamepadRemapDpadRight)));
        settings.Values().Insert(L"GamepadInvertX", box_value(gamepadInvertX));
        settings.Values().Insert(L"GamepadInvertY", box_value(gamepadInvertY));
        settings.Values().Insert(L"GamepadEnableLeftThumbstick", box_value(gamepadEnableLeftThumbstick));
        settings.Values().Insert(L"GamepadEnableRightThumbstick", box_value(gamepadEnableRightThumbstick));
        settings.Values().Insert(L"SwapInterval", box_value(swapInterval));
        settings.Values().Insert(L"ShadowMapSize", box_value(shadowMapSize));
    }
}
