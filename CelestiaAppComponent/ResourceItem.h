// ResourceItem.h
//
// Copyright (C) 2025, Celestia Development Team
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.

#pragma once

#include "ResourceItem.g.h"
#include <vector>

namespace winrt::CelestiaAppComponent::implementation
{
    struct ResourceItem : ResourceItemT<ResourceItem>
    {
        ResourceItem(hstring const& name, hstring const& id, hstring const& url, hstring const& checksum, hstring const& type, hstring const& demoObjectName, hstring const& mainScriptName);
        hstring Name();
        hstring ID();
        hstring URL();
        hstring Checksum();
        hstring Type();
        hstring DemoObjectName();
        hstring MainScriptName();
        Windows::Foundation::Collections::IVectorView<hstring> PreservedPaths();

        static CelestiaAppComponent::ResourceItem TryParse(hstring const& data);

        Windows::Data::Json::JsonObject JSONRepresentation();
        bool SupportsApiVersion(int32_t version);

    private:
        hstring name;
        hstring id;
        hstring url;
        hstring checksum;
        hstring type;
        hstring demoObjectName;
        hstring mainScriptName;
        std::vector<hstring> preservedPaths;
        Windows::Data::Json::IJsonValue minVersion{ nullptr };
        Windows::Data::Json::IJsonValue maxVersion{ nullptr };
    };
}

namespace winrt::CelestiaAppComponent::factory_implementation
{
    struct ResourceItem : ResourceItemT<ResourceItem, implementation::ResourceItem>
    {
    };
}
