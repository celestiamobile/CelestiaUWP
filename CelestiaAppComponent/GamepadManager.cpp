// GamepadManager.cpp
//
// Copyright (C) 2025, Celestia Development Team
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.

#include "pch.h"
#include "GamepadManager.h"
#if __has_include("GamepadManager.g.cpp")
#include "GamepadManager.g.cpp"
#endif

using namespace std;
using namespace winrt;
using namespace CelestiaComponent;
using namespace Windows::Foundation;
using namespace Windows::Gaming::Input;

namespace winrt::CelestiaAppComponent::implementation
{
    GamepadManager::GamepadManager(CelestiaAppComponent::AppSettings const& appSettings) : appSettings(appSettings)
    {
        connectedGamepads = single_threaded_vector<Gamepad>();
        for (const auto& gamepad : Gamepad::Gamepads())
            connectedGamepads.Append(gamepad);

        Gamepad::GamepadAdded([weak_this{ get_weak() }](IInspectable const&, Gamepad const& gamepad)
            {
                auto strong_this{ weak_this.get() };
                if (strong_this == nullptr) return;
                strong_this->connectedGamepadMutex.lock();
                uint32_t index;
                if (!strong_this->connectedGamepads.IndexOf(gamepad, index))
                    strong_this->connectedGamepads.Append(gamepad);
                strong_this->connectedGamepadMutex.unlock();
            });

        Gamepad::GamepadRemoved([weak_this{ get_weak() }](IInspectable const&, Gamepad const& gamepad)
            {
                auto strong_this{ weak_this.get() };
                if (strong_this == nullptr) return;
                strong_this->connectedGamepadMutex.lock();
                uint32_t index;
                if (strong_this->connectedGamepads.IndexOf(gamepad, index))
                    strong_this->connectedGamepads.RemoveAt(index);
                strong_this->connectedGamepadMutex.unlock();
            });
    }

    void GamepadManager::GamepadButtonAction(CelestiaAppCore const& appCore, CelestiaComponent::CelestiaGamepadAction action, bool pressed, std::optional<CelestiaComponent::CelestiaJoystickButton> defaultButton)
    {
        if (action == CelestiaComponent::CelestiaGamepadAction::Default)
        {
            if (defaultButton.has_value())
                pressed ? appCore.JoystickButtonDown(*defaultButton) : appCore.JoystickButtonUp(*defaultButton);
            return;
        }
        CelestiaExtension::InvokeCelestiaGamepadAction(appCore, action, !pressed);
    }

    void GamepadManager::GamepadJoystickAction(CelestiaAppCore const& appCore, CelestiaJoystickAxis axis, double amount)
    {
        appCore.JoystickAxis(axis, static_cast<float>(amount));
    }

    void GamepadManager::UpdateGamepad()
    {
        // Update the current gamepad if necessary.
        if (currentGamepad == nullptr)
        {
            currentGamepad = GetFirstGamepad();
        }
    }

    void GamepadManager::PollGamepad(CelestiaAppCore const& appCore)
    {
        UpdateGamepad();
        auto gamepad = currentGamepad;
        if (gamepad == nullptr) return;

        auto reading = gamepad.GetCurrentReading();
        bool isAPressedNew = static_cast<int>(reading.Buttons & GamepadButtons::A) != 0;
        bool isBPressedNew = static_cast<int>(reading.Buttons & GamepadButtons::B) != 0;
        bool isXPressedNew = static_cast<int>(reading.Buttons & GamepadButtons::X) != 0;
        bool isYPressedNew = static_cast<int>(reading.Buttons & GamepadButtons::Y) != 0;
        bool isLeftTriggerPressedNew = reading.LeftTrigger >= 0.5;
        bool isRightTriggerPressedNew = reading.RightTrigger >= 0.5;
        bool isLeftBumperPressedNew = static_cast<int>(reading.Buttons & GamepadButtons::LeftShoulder) != 0;
        bool isRightBumperPressedNew = static_cast<int>(reading.Buttons & GamepadButtons::RightShoulder) != 0;
        bool isLeftThumbstickPressedNew = static_cast<int>(reading.Buttons & GamepadButtons::LeftThumbstick) != 0;
        bool isRightThumbstickPressedNew = static_cast<int>(reading.Buttons & GamepadButtons::RightThumbstick) != 0;
        bool isDpadUpPressedNew = static_cast<int>(reading.Buttons & GamepadButtons::DPadUp) != 0;
        bool isDpadDownPressedNew = static_cast<int>(reading.Buttons & GamepadButtons::DPadDown) != 0;
        bool isDpadLeftPressedNew = static_cast<int>(reading.Buttons & GamepadButtons::DPadLeft) != 0;
        bool isDpadRightPressedNew = static_cast<int>(reading.Buttons & GamepadButtons::DPadRight) != 0;
        double thumbstickXLeft = 0.0;
        double thumbstickYLeft = 0.0;
        double thumbstickXRight = 0.0;
        double thumbstickYRight = 0.0;
        if (appSettings.GamepadEnableLeftThumbstick())
        {
            thumbstickXLeft = reading.LeftThumbstickX;
            thumbstickYLeft = reading.LeftThumbstickY;
        }
        if (appSettings.GamepadEnableRightThumbstick())
        {
            thumbstickXRight = reading.RightThumbstickX;
            thumbstickYRight = reading.RightThumbstickY;
        }
        if (isAPressedNew != isAPressed)
        {
            isAPressed = isAPressedNew;
            GamepadButtonAction(appCore, appSettings.GamepadRemapA(), isAPressed);
        }
        if (isBPressedNew != isBPressed)
        {
            isBPressed = isBPressedNew;
            GamepadButtonAction(appCore, appSettings.GamepadRemapB(), isBPressed, CelestiaJoystickButton::Button3);
        }
        if (isXPressedNew != isXPressed)
        {
            isXPressed = isXPressedNew;
            GamepadButtonAction(appCore, appSettings.GamepadRemapX(), isXPressed);
        }
        if (isYPressedNew != isYPressed)
        {
            isYPressed = isYPressedNew;
            GamepadButtonAction(appCore, appSettings.GamepadRemapY(), isYPressed, CelestiaJoystickButton::Button4);
        }
        if (isLeftTriggerPressedNew != isLeftTriggerPressed)
        {
            isLeftTriggerPressed = isLeftTriggerPressedNew;
            GamepadButtonAction(appCore, appSettings.GamepadRemapLT(), isLeftTriggerPressed);
        }
        if (isRightTriggerPressedNew != isRightTriggerPressed)
        {
            isRightTriggerPressed = isRightTriggerPressedNew;
            GamepadButtonAction(appCore, appSettings.GamepadRemapRT(), isRightTriggerPressed);
        }
        if (isLeftBumperPressedNew != isLeftBumperPressed)
        {
            isLeftBumperPressed = isLeftBumperPressedNew;
            GamepadButtonAction(appCore, appSettings.GamepadRemapLB(), isLeftBumperPressed, CelestiaJoystickButton::Button5);
        }
        if (isRightBumperPressedNew != isRightBumperPressed)
        {
            isRightBumperPressed = isRightBumperPressedNew;
            GamepadButtonAction(appCore, appSettings.GamepadRemapRB(), isRightBumperPressed, CelestiaJoystickButton::Button6);
        }
        if (isLeftThumbstickPressedNew != isLeftThumbstickPressed)
        {
            isLeftThumbstickPressed = isLeftThumbstickPressedNew;
            GamepadButtonAction(appCore, appSettings.GamepadRemapL3(), isLeftThumbstickPressed, CelestiaJoystickButton::Button9);
        }
        if (isRightThumbstickPressedNew != isRightThumbstickPressed)
        {
            isRightThumbstickPressed = isRightThumbstickPressedNew;
            GamepadButtonAction(appCore, appSettings.GamepadRemapR3(), isRightThumbstickPressed, CelestiaJoystickButton::Button10);
        }
        if (isDpadUpPressedNew != isDpadUpPressed)
        {
            isDpadUpPressed = isDpadUpPressedNew;
            GamepadButtonAction(appCore, appSettings.GamepadRemapDpadUp(), isDpadUpPressed);
        }
        if (isDpadDownPressedNew != isDpadDownPressed)
        {
            isDpadDownPressed = isDpadDownPressedNew;
            GamepadButtonAction(appCore, appSettings.GamepadRemapDpadDown(), isDpadDownPressed);
        }
        if (isDpadLeftPressedNew != isDpadLeftPressed)
        {
            isDpadLeftPressed = isDpadLeftPressedNew;
            GamepadButtonAction(appCore, appSettings.GamepadRemapDpadLeft(), isDpadLeftPressed);
        }
        if (isDpadRightPressedNew != isDpadRightPressed)
        {
            isDpadRightPressed = isDpadRightPressedNew;
            GamepadButtonAction(appCore, appSettings.GamepadRemapDpadRight(), isDpadRightPressed);
        }
        if (appSettings.GamepadInvertX())
        {
            thumbstickXLeft = -thumbstickXLeft;
            thumbstickXRight = -thumbstickXRight;
        }
        if (appSettings.GamepadInvertY())
        {
            thumbstickYLeft = -thumbstickYLeft;
            thumbstickYRight = -thumbstickYRight;
        }
        if (thumbstickXLeft != 0.0)
        {
            GamepadJoystickAction(appCore, CelestiaJoystickAxis::X, thumbstickXLeft);
        }
        if (thumbstickYLeft != 0.0)
        {
            GamepadJoystickAction(appCore, CelestiaJoystickAxis::Y, thumbstickYLeft);
        }
        if (thumbstickXRight != 0.0)
        {
            GamepadJoystickAction(appCore, CelestiaJoystickAxis::RX, thumbstickXRight);
        }
        if (thumbstickYRight != 0.0)
        {
            GamepadJoystickAction(appCore, CelestiaJoystickAxis::RY, thumbstickYRight);
        }
    }

    Gamepad GamepadManager::GetFirstGamepad()
    {
        Gamepad gamepad = nullptr;
        connectedGamepadMutex.lock();
        if (connectedGamepads.Size() > 0)
        {
            gamepad = connectedGamepads.GetAt(0);
        }
        connectedGamepadMutex.unlock();
        return gamepad;
    }
}
