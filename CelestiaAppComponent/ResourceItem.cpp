// ResourceItem.cpp
//
// Copyright (C) 2025, Celestia Development Team
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.

#include "pch.h"
#include "ResourceItem.h"
#if __has_include("ResourceItem.g.cpp")
#include "ResourceItem.g.cpp"
#endif

using namespace std;
using namespace winrt;
using namespace Windows::Foundation;
using namespace Windows::Data::Json;

namespace winrt::CelestiaAppComponent::implementation
{
    ResourceItem::ResourceItem(hstring const& name, hstring const& id, hstring const& url, hstring const& checksum, hstring const& type, hstring const& demoObjectName, hstring const& mainScriptName) : name(name), id(id), url(url), checksum(checksum), type(type), demoObjectName(demoObjectName), mainScriptName(mainScriptName)
    {
    }

    hstring ResourceItem::Name()
    {
        return name;
    }

    hstring ResourceItem::ID()
    {
        return id;
    }

    hstring ResourceItem::URL()
    {
        return url;
    }

    hstring ResourceItem::Checksum()
    {
        return checksum;
    }

    hstring ResourceItem::Type()
    {
        return type;
    }

    hstring ResourceItem::DemoObjectName()
    {
        return demoObjectName;
    }

    hstring ResourceItem::MainScriptName()
    {
        return mainScriptName;
    }

    Windows::Foundation::Collections::IVectorView<hstring> ResourceItem::PreservedPaths()
    {
        return single_threaded_vector<hstring>(std::vector<hstring>(preservedPaths)).GetView();
    }

    CelestiaAppComponent::ResourceItem ResourceItem::TryParse(hstring const& data)
    {
        auto object = JsonObject::Parse(data);
        // Get mandatory fields
        auto name = object.GetNamedString(L"name");
        auto id = object.GetNamedString(L"id");
        auto url = object.GetNamedString(L"item");
        auto type = object.GetNamedString(L"type");
        // Get optional fields
        auto checksum = object.GetNamedString(L"checksum", L"");
        auto demoObjectName = object.GetNamedString(L"objectName", L"");
        auto mainScriptName = object.GetNamedString(L"mainScriptName", L"");
        auto item = make_self<ResourceItem>(name, id, url, checksum, type, demoObjectName, mainScriptName);
        auto preservedPaths = object.GetNamedValue(L"preservedPaths", nullptr);
        if (preservedPaths && preservedPaths.ValueType() != JsonValueType::Null)
        {
            for (auto const& path : preservedPaths.GetArray())
                item->preservedPaths.push_back(path.GetString());
        }
        auto readVersion = [&](hstring const& key) -> IJsonValue {
            auto value = object.GetNamedValue(key, nullptr);
            if (!value || value.ValueType() == JsonValueType::Null) return nullptr;
            if (value.ValueType() != JsonValueType::Number) throw hresult_invalid_argument();
            return value;
        };
        item->minVersion = readVersion(L"minVersion");
        item->maxVersion = readVersion(L"maxVersion");
        return item.as<CelestiaAppComponent::ResourceItem>();
    }

    bool ResourceItem::SupportsApiVersion(int32_t version)
    {
        return (!minVersion || version >= minVersion.GetNumber()) && (!maxVersion || version <= maxVersion.GetNumber());
    }

    JsonObject ResourceItem::JSONRepresentation()
    {
        JsonObject object;
        object.SetNamedValue(L"name", JsonValue::CreateStringValue(name));
        object.SetNamedValue(L"id", JsonValue::CreateStringValue(id));
        object.SetNamedValue(L"item", JsonValue::CreateStringValue(url));
        object.SetNamedValue(L"type", JsonValue::CreateStringValue(type));

        if (!checksum.empty())
            object.SetNamedValue(L"checksum", JsonValue::CreateStringValue(checksum));
        if (!demoObjectName.empty())
            object.SetNamedValue(L"objectName", JsonValue::CreateStringValue(demoObjectName));
        if (!mainScriptName.empty())
            object.SetNamedValue(L"mainScriptName", JsonValue::CreateStringValue(mainScriptName));
        if (!preservedPaths.empty())
        {
            JsonArray paths;
            for (auto const& path : preservedPaths)
                paths.Append(JsonValue::CreateStringValue(path));
            object.SetNamedValue(L"preservedPaths", paths);
        }
        if (minVersion)
            object.SetNamedValue(L"minVersion", minVersion);
        if (maxVersion)
            object.SetNamedValue(L"maxVersion", maxVersion);
        return object;
    }
}
