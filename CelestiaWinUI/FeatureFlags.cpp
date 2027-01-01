// FeatureFlags.cpp
//
// Copyright (C) 2025, Celestia Development Team
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.

#include "pch.h"
#include "FeatureFlags.h"
#if __has_include("FeatureFlags.g.cpp")
#include "FeatureFlags.g.cpp"
#endif

#include <random>
#include <fmt/format.h>

using namespace std;
using namespace winrt;
using namespace CelestiaAppComponent;
using namespace Windows::Foundation;
using namespace Windows::Foundation::Collections;
using namespace Windows::Data::Json;
using namespace Windows::Web::Http;

namespace winrt::CelestiaWinUI::implementation
{
    // Add new flag keys here
    const vector<hstring> FeatureFlags::flagKeys = { L"dummy", L"systemFonts", L"interactionInertia", L"meshLod", L"reverseZ", L"diffractionSpikes", L"lensFlare" };

    FeatureFlags::FeatureFlags() {}

    FeatureFlags::FeatureFlags(unordered_map<hstring, bool> const& flags) : flags(flags)
    {
    }

    bool FeatureFlags::Lookup(hstring const& key)
    {
        auto it = flags.find(key);
        return it != flags.end() ? it->second : false;
    }

    bool FeatureFlags::Dummy() { return Lookup(L"dummy"); }
    bool FeatureFlags::SystemFonts() { return Lookup(L"systemFonts"); }
    bool FeatureFlags::InteractionInertia() { return Lookup(L"interactionInertia"); }
    bool FeatureFlags::MeshLod() { return Lookup(L"meshLod"); }
    bool FeatureFlags::ReverseZ() { return Lookup(L"reverseZ"); }
    bool FeatureFlags::DiffractionSpikes() { return Lookup(L"diffractionSpikes"); }
    bool FeatureFlags::LensFlare() { return Lookup(L"lensFlare"); }

    bool FeatureFlags::LabVisible()
    {
        static const bool visible = AppDataHelper::LocalSettings().Values().HasKey(labKey);
        return visible;
    }

    JsonObject FeatureFlags::ReadFlags(Microsoft::Windows::Storage::ApplicationDataContainer const& settings, hstring const& storageKey)
    {
        JsonObject json{ nullptr };
        auto stored = settings.Values().TryLookup(storageKey);
        if (stored && JsonObject::TryParse(unbox_value_or(stored, L""), json))
            return json;
        return JsonObject();
    }

    CelestiaWinUI::FeatureFlags FeatureFlags::Get(Microsoft::Windows::Storage::ApplicationDataContainer const& settings)
    {
        auto server = ReadFlags(settings, L"FeatureFlags");
        LabVisible(); // Snapshot visibility before About can change the next launch's preference.
        static const auto overrides = ReadFlags(settings, overridesKey);
        unordered_map<hstring, bool> evaluated;
        for (auto const& key : flagKeys)
        {
            auto value = overrides.TryLookup(key);
            if (key == L"dummy" || !value || value.ValueType() != JsonValueType::Boolean)
                value = server.TryLookup(key);
            if (value && value.ValueType() == JsonValueType::Boolean)
                evaluated[key] = value.GetBoolean();
        }
        return make<FeatureFlags>(evaluated);
    }

    IAsyncAction FeatureFlags::UpdateAsync(bool isXbox, Microsoft::Windows::Storage::ApplicationDataContainer settings)
    {
        auto version = SystemInformation::Instance().ApplicationVersion();
        auto versionText = to_hstring(fmt::format("{0}.{1}.{2}", version.Major, version.Minor, version.Build));

        HttpClient client;
        HttpFormUrlEncodedContent query({ {L"platform", isXbox ? L"xbox" : L"uwp"}, {L"lang", LocalizationHelper::Locale()}, {L"version", versionText} });
        auto url = hstring(L"https://celestia.mobi/api/2") + L"/resource/features" + L"?" + query.ToString();
        auto content = co_await client.GetStringAsync(Uri(url));

        // Load or generate a stable device ID
        hstring deviceId;
        auto storedDeviceId = settings.Values().TryLookup(L"FeatureFlagsDeviceID");
        if (storedDeviceId)
        {
            deviceId = unbox_value<hstring>(storedDeviceId);
        }
        else
        {
            mt19937_64 rng(random_device{}());
            uniform_int_distribution<uint64_t> dist;
            deviceId = to_hstring(dist(rng));
            settings.Values().Insert(L"FeatureFlagsDeviceID", box_value(deviceId));
        }

        auto object = JsonObject::Parse(content);
        unordered_map<hstring, bool> evaluated;
        for (auto const& key : flagKeys)
        {
            auto jsonValue = object.TryLookup(key);
            if (jsonValue && jsonValue.ValueType() == JsonValueType::Number)
            {
                auto progress = jsonValue.GetNumber();
                auto combined = to_string(deviceId) + to_string(key);
                double seed = static_cast<double>(hash<string>{}(combined)) / static_cast<double>(SIZE_MAX);
                evaluated[key] = seed < progress;
            }
        }

        JsonObject json;
        for (auto const& key : flagKeys)
        {
            auto it = evaluated.find(key);
            json.SetNamedValue(key, JsonValue::CreateBooleanValue(it != evaluated.end() && it->second));
        }

        settings.Values().Insert(L"FeatureFlags", box_value(json.Stringify()));
    }
}
