// SettingsUserControl.xaml.cpp
//
// Copyright (C) 2025, Celestia Development Team
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.

#include "pch.h"
#include <winrt/Microsoft.UI.Xaml.Automation.h>
#include "FeatureFlags.h"
#include "SettingsUserControl.xaml.h"
#if __has_include("SettingsUserControl.g.cpp")
#include "SettingsUserControl.g.cpp"
#endif
#if __has_include("SettingsNavigationItemGroup.g.cpp")
#include "SettingsNavigationItemGroup.g.cpp"
#endif

using namespace winrt;
using namespace CelestiaAppComponent;
using namespace CelestiaComponent;
using namespace Windows::Foundation;
using namespace Windows::Data::Json;
using namespace Microsoft::UI::Xaml;
using namespace Microsoft::UI::Xaml::Controls;

namespace
{
    template<typename Predicate, typename... SourceItems>
    void BindVisibility(SettingBaseItem const& target, Predicate predicate, SourceItems const&... sourceItems)
    {
        auto weakTarget = make_weak(target);
        auto update = [weakTarget, predicate]
            {
                if (auto strongTarget = weakTarget.get())
                    strongTarget.IsVisible(predicate());
            };
        (sourceItems.PropertyChanged([update](IInspectable const&, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs const&)
            {
                update();
            }), ...);
        update();
    }
}

namespace winrt::CelestiaWinUI::implementation
{
    SettingsNavigationItemGroup::SettingsNavigationItemGroup(hstring const& title, Symbol icon, Collections::IObservableVector<IInspectable> const& items) : title(title), icon(icon), items(items) {};

    hstring SettingsNavigationItemGroup::Title()
    {
        return title;
    }

    Symbol SettingsNavigationItemGroup::Icon()
    {
        return icon;
    }

    Collections::IObservableVector<IInspectable> SettingsNavigationItemGroup::Items()
    {
        return items;
    }

    SettingsUserControl::SettingsUserControl(CelestiaAppCore const& appCore, CelestiaRenderer const& renderer, AppSettings const& appSettings, Microsoft::Windows::Storage::ApplicationDataContainer const& localSettings, Collections::IVector<hstring> const& availableLanguages, IReference<int32_t> maximumDisplayFrequency, DisplayInformation const& displayInformation, CelestiaWinUI::FeatureFlags const& featureFlags, CelestiaWinUI::SettingParameter const& parameter) : parameter(parameter)
    {
        itemGroups = single_threaded_observable_vector<CelestiaWinUI::SettingsNavigationItemGroup>();
        std::vector<IInspectable> displaySettingItems =
        {
            SettingHeaderItem(LocalizationHelper::Localize(L"Objects", L"")),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Stars", L"Tab for stars in Star Browser"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowStars, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Planets", L""), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowPlanets, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Dwarf Planets", L""), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowDwarfPlanets, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Moons", L""), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowMoons, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Minor Moons", L""), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowMinorMoons, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Asteroids", L""), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowAsteroids, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Comets", L""), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowComets, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Spacecraft", L"Plural"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowSpacecrafts, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Galaxies", L""), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowGalaxies, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Nebulae", L""), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowNebulae, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Globulars", L""), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowGlobulars, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Open Clusters", L""), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowOpenClusters, localSettings),
            SettingHeaderItem(LocalizationHelper::Localize(L"Features", L"")),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Clouds", L""), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowCloudMaps, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Atmospheres", L""), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowAtmospheres, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Comet Tails", L""), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowCometTails, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Planet Rings", L""), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowPlanetRings, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Ring Shadows", L""), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowRingShadows, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Eclipse Shadows", L""), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowEclipseShadows, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Cloud Shadows", L""), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowCloudShadows, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Night Lights", L""), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowNightMaps, localSettings),
        };
        auto displaySettingItemGroupItems = single_threaded_observable_vector<IInspectable>();
        displaySettingItemGroupItems.ReplaceAll(displaySettingItems);
        itemGroups.Append(CelestiaWinUI::SettingsNavigationItemGroup(LocalizationHelper::Localize(L"Display", L"Display settings"), Symbol::View, displaySettingItemGroupItems));

        std::vector<IInspectable> guidesSettingItems =
        {
             SettingHeaderItem(LocalizationHelper::Localize(L"Orbits", L"")),
             AppCoreBooleanItem(LocalizationHelper::Localize(L"Show Orbits", L""), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowOrbits, localSettings),
             CelestiaWinUI::SettingGroupSeparator(),
             AppCoreBooleanItem(LocalizationHelper::Localize(L"Fading Orbits", L""), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowFadingOrbits, localSettings),
             AppCoreBooleanItem(LocalizationHelper::Localize(L"Partial Trajectories", L""), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowPartialTrajectories, localSettings),
             CelestiaWinUI::SettingGroupSeparator(),
             AppCoreBooleanItem(LocalizationHelper::Localize(L"Stars", L"Tab for stars in Star Browser"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowStellarOrbits, localSettings),
             AppCoreBooleanItem(LocalizationHelper::Localize(L"Planets", L""), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowPlanetOrbits, localSettings),
             AppCoreBooleanItem(LocalizationHelper::Localize(L"Dwarf Planets", L""), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowDwarfPlanetOrbits, localSettings),
             AppCoreBooleanItem(LocalizationHelper::Localize(L"Moons", L""), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowMoonOrbits, localSettings),
             AppCoreBooleanItem(LocalizationHelper::Localize(L"Minor Moons", L""), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowMinorMoonOrbits, localSettings),
             AppCoreBooleanItem(LocalizationHelper::Localize(L"Asteroids", L""), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowAsteroidOrbits, localSettings),
             AppCoreBooleanItem(LocalizationHelper::Localize(L"Comets", L""), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowCometOrbits, localSettings),
             AppCoreBooleanItem(LocalizationHelper::Localize(L"Spacecraft", L"Plural"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowSpacecraftOrbits, localSettings),

             SettingHeaderItem(LocalizationHelper::Localize(L"Constellations", L"")),
             AppCoreBooleanItem(LocalizationHelper::Localize(L"Show Diagrams", L"Show constellation diagrams"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowDiagrams, localSettings),
             CelestiaWinUI::SettingGroupSeparator(),
             AppCoreBooleanItem(LocalizationHelper::Localize(L"Show Labels", L"Constellation labels"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowConstellationLabels, localSettings),
             AppCoreBooleanItem(LocalizationHelper::Localize(L"Show Labels in Latin", L"Constellation labels in Latin"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowLatinConstellationLabels, localSettings),
             CelestiaWinUI::SettingGroupSeparator(),
             AppCoreBooleanItem(LocalizationHelper::Localize(L"Show Boundaries", L"Show constellation boundaries"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowBoundaries, localSettings),

             SettingHeaderItem(LocalizationHelper::Localize(L"Grids", L"")),
             AppCoreBooleanItem(LocalizationHelper::Localize(L"Equatorial", L"Grids"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowCelestialSphere, localSettings),
             AppCoreBooleanItem(LocalizationHelper::Localize(L"Ecliptic", L"Grids"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowEclipticGrid, localSettings),
             AppCoreBooleanItem(LocalizationHelper::Localize(L"Horizontal", L"Grids"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowHorizonGrid, localSettings),
             AppCoreBooleanItem(LocalizationHelper::Localize(L"Galactic", L"Grids"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowGalacticGrid, localSettings),

             SettingHeaderItem(LocalizationHelper::Localize(L"Miscellaneous", L"")),
             AppCoreBooleanItem(LocalizationHelper::Localize(L"Markers", L""), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowMarkers, localSettings),
             AppCoreBooleanItem(LocalizationHelper::Localize(L"Ecliptic Line", L""), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowEcliptic, localSettings),
        };
        auto guidesSettingItemGroupItems = single_threaded_observable_vector<IInspectable>();
        guidesSettingItemGroupItems.ReplaceAll(guidesSettingItems);
        itemGroups.Append(CelestiaWinUI::SettingsNavigationItemGroup(LocalizationHelper::Localize(L"Guides", L"Grids, labels, orbits, markers"), Symbol::Map, guidesSettingItemGroupItems));

        std::vector<IInspectable> labelsSettingItems =
        {
            SettingHeaderItem(LocalizationHelper::Localize(L"Objects", L"")),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Stars", L"Tab for stars in Star Browser"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowStarLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Planets", L""), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowPlanetLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Dwarf Planets", L""), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowDwarfPlanetLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Moons", L""), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowMoonLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Minor Moons", L""), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowMinorMoonLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Asteroids", L""), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowAsteroidLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Comets", L""), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowCometLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Spacecraft", L"Plural"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowSpacecraftLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Galaxies", L""), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowGalaxyLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Nebulae", L""), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowNebulaLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Globulars", L""), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowGlobularLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Open Clusters", L""), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowOpenClusterLabels, localSettings),

            SettingHeaderItem(LocalizationHelper::Localize(L"Locations", L"Location labels to display")),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Show Locations", L""), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowLocationLabels, localSettings),
            CelestiaWinUI::SettingGroupSeparator(),
            AppCoreSingleItem(LocalizationHelper::Localize(L"Minimum Labeled Feature Size", L"Minimum feature size that we should display a label for"), appCore, renderer, CelestiaComponent::CelestiaSettingSingleEntry::MinimumFeatureSize, 0.0f, 99.0f, 1.0f, localSettings),
            CelestiaWinUI::SettingGroupSeparator(),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Cities", L""), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowCityLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Observatories", L"Location labels"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowObservatoryLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Landing Sites", L"Location labels"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowLandingSiteLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Craters", L"Location labels"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowCraterLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Valles (Valleys)", L"Location labels"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowVallisLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Montes (Mountains)", L"Location labels"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowMonsLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Plana (Plateaus)", L"Location labels"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowPlanumLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Chasmata (Canyons)", L"Location labels"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowChasmaLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Paterae (Irregular Craters)", L"Location labels"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowPateraLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Maria (Seas)", L"Location labels"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowMareLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Rupes (Scarps)", L"Location labels"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowRupesLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Tesserae (Tile-like Terrain)", L"Location labels"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowTesseraLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Regiones (Regions)", L"Location labels"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowRegioLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Chaos (Chaotic Terrain)", L"Location labels"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowChaosLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Terrae (Land Masses)", L"Location labels"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowTerraLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Astra (Radial Features)", L"Location labels"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowAstrumLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Coronae (Oval Features)", L"Location labels"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowCoronaLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Dorsa (Ridges)", L"Location labels"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowDorsumLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Fossae (Long Depressions)", L"Location labels"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowFossaLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Catenae (Crater Chains)", L"Location labels"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowCatenaLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Mensae (Flat-Topped Hills)", L"Location labels"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowMensaLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Rimae (Fissures)", L"Location labels"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowRimaLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Undae (Dunes)", L"Location labels"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowUndaeLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Tholi (Small Domes)", L"Location labels"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowTholusLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Reticula (Reticular Patterns)", L"Location labels"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowReticulumLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Planitiae (Plains)", L"Location labels"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowPlanitiaLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Lineae (Elongate Markings)", L"Location labels"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowLineaLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Fluctus (Flow Terrain)", L"Location labels"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowFluctusLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Farra (Pancake-like Structures)", L"Location labels"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowFarrumLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Volcanoes", L"Location labels"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowEruptiveCenterLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Insulae (Islands)", L"Location labels"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowInsulaLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Albedo Features", L"Location labels"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowAlbedoLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Arcus (Arc-Shaped Features)", L"Location labels"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowArcusLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Cavi (Hollows)", L"Location labels"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowCavusLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Colles (Small Hills)", L"Location labels"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowCollesLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Faculae (Bright Spots)", L"Location labels"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowFaculaLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Flexus (Cuspate Features)", L"Location labels"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowFlexusLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Flumina (Channels)", L"Location labels"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowFlumenLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Freta (Straits)", L"Location labels"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowFretumLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Labes (Landslides)", L"Location labels"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowLabesLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Labyrinthi (Valley Complexes)", L"Location labels"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowLabyrinthusLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Lacunae (Irregular Depressions)", L"Location labels"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowLacunaLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Lacus (Lakes)", L"Location labels"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowLacusLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Large Ringed Features", L"Location labels"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowLargeRingedLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Lobi (Lobate Features)", L"Location labels"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowLobusLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Lingulae (Tongue-Shaped Features)", L"Location labels"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowLingulaLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Maculae (Dark Spots)", L"Location labels"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowMaculaLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Oceani (Oceans)", L"Location labels"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowOceanusLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Paludes (Swamps)", L"Location labels"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowPalusLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Plumes", L"Location labels"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowPlumeLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Promontoria (Capes)", L"Location labels"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowPromontoriumLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Satellite Features", L"Location labels"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowSatelliteLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Scopuli (Irregular Scarps)", L"Location labels"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowScopulusLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Serpentes (Serpentine Features)", L"Location labels"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowSerpensLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Sinus (Bays)", L"Location labels"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowSinusLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Sulci (Parallel Grooves)", L"Location labels"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowSulcusLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Vastitates (Widespread Lowlands)", L"Location labels"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowVastitasLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Virgae (Streaks)", L"Location labels"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowVirgaLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Saxa (Boulders)", L"Location labels"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowSaxumLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Colla (Necks)", L"Location labels"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowCollumLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Cosmodromes", L"Location labels"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowCosmodromeLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Rings", L"Location labels"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowRingLabels, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Other", L"Other location labels; Android/iOS, Other objects to choose from in Eclipse Finder"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowOtherLabels, localSettings),
        };
        auto labelsSettingItemGroupItems = single_threaded_observable_vector<IInspectable>();
        labelsSettingItemGroupItems.ReplaceAll(labelsSettingItems);
        itemGroups.Append(CelestiaWinUI::SettingsNavigationItemGroup(LocalizationHelper::Localize(L"Labels", L"Labels to display"), Symbol::Font, labelsSettingItemGroupItems));

        Windows::Globalization::NumberFormatting::DecimalFormatter shadowMapSizeFormatter;
        shadowMapSizeFormatter.IsGrouped(true);
        shadowMapSizeFormatter.FractionDigits(0);
        auto shadowMapSizeOptions = single_threaded_vector<OptionPair>();
        for (int32_t size : { 0, 1024, 2048, 4096, 8192 })
            shadowMapSizeOptions.Append(OptionPair(size, shadowMapSizeFormatter.FormatInt(size)));

        AppCoreInt32Item toneMappingItem(LocalizationHelper::Localize(L"Tone Mapping", L""), appCore, renderer, CelestiaComponent::CelestiaSettingInt32Entry::ToneMapping, single_threaded_vector<OptionPair>
        ({
            OptionPair(0, LocalizationHelper::Localize(L"Off", L"Tone mapping mode")),
            OptionPair(1, LocalizationHelper::Localize(L"Exponential", L"Tone mapping mode")),
            OptionPair(2, LocalizationHelper::Localize(L"ACES (fitted)", L"Tone mapping mode")),
            OptionPair(3, LocalizationHelper::Localize(L"Reinhard", L"Tone mapping mode")),
        }), localSettings);
        AppCoreSingleItem exposureItem(LocalizationHelper::Localize(L"Exposure", L"Output rendering setting"), appCore, renderer, CelestiaComponent::CelestiaSettingSingleEntry::Exposure, 0.01f, 100.0f, 0.01f, localSettings, L"", true);

        AppCoreSingleItem bloomStrengthItem(LocalizationHelper::Localize(L"Bloom Strength", L"Output rendering setting"), appCore, renderer, CelestiaComponent::CelestiaSettingSingleEntry::BloomStrength, 0.0f, 1.0f, 1.0f, localSettings,
            LocalizationHelper::Localize(L"Adds a glow around bright objects. Set to 0 to turn it off or 1 to show only the glow.", L"Bloom strength description"), true);
        AppCoreSingleItem bloomRadiusItem(LocalizationHelper::Localize(L"Bloom Radius", L"Output rendering setting"), appCore, renderer, CelestiaComponent::CelestiaSettingSingleEntry::BloomRadius, 0.0f, 0.9f, 0.01f, localSettings,
            LocalizationHelper::Localize(L"Higher values spread the glow farther from bright objects.", L"Bloom radius description"));
        AppCoreBooleanItem diffractionSpikesItem(LocalizationHelper::Localize(L"Diffraction Spikes", L"Output rendering setting"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::DiffractionSpikes, localSettings);
        AppCoreBooleanItem lensFlareItem(LocalizationHelper::Localize(L"Lens Flare", L"Output rendering setting"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::LensFlare, localSettings);
        auto bloomEnabled = [weakStrength = make_weak(bloomStrengthItem), supported = appCore.SupportsBloom()]
            {
                auto strength = weakStrength.get();
                return supported && strength && strength.Value() > 0;
            };
        BindVisibility(bloomRadiusItem, bloomEnabled, bloomStrengthItem);
        BindVisibility(diffractionSpikesItem, [bloomEnabled, enabled = featureFlags.DiffractionSpikes()]
            {
                return enabled && bloomEnabled();
            }, bloomStrengthItem);
        BindVisibility(lensFlareItem, [weakSpikes = make_weak(diffractionSpikesItem), enabled = featureFlags.LensFlare()]
            {
                auto spikes = weakSpikes.get();
                return enabled && spikes && spikes.IsVisible() && spikes.IsEnabled();
            }, diffractionSpikesItem);
        SettingHeaderItem cameraExposureHeader(LocalizationHelper::Localize(L"Camera Exposure (Experimental)", L"Output rendering settings"));
        AppCoreInt32Item exposureModeItem(LocalizationHelper::Localize(L"Exposure Mode", L"Camera exposure setting"), appCore, renderer, CelestiaComponent::CelestiaSettingInt32Entry::ExposureMode, single_threaded_vector<OptionPair>
        ({
            OptionPair(0, LocalizationHelper::Localize(L"Legacy", L"Exposure mode")),
            OptionPair(1, LocalizationHelper::Localize(L"Manual", L"Exposure mode")),
            OptionPair(2, LocalizationHelper::Localize(L"Auto", L"Exposure mode")),
        }), localSettings);
        AppCoreSingleItem cameraExposureItem(LocalizationHelper::Localize(L"Camera Exposure (EV)", L"Camera exposure setting"), appCore, renderer, CelestiaComponent::CelestiaSettingSingleEntry::CameraExposureEV, -40.0f, 40.0f, 0.5f, localSettings,
            LocalizationHelper::Localize(L"Set exposure for the entire scene. Each increase of 1 EV doubles the exposure.", L"Manual exposure description"));
        AppCoreSingleItem compensationItem(LocalizationHelper::Localize(L"Exposure Compensation (EV)", L"Camera exposure setting"), appCore, renderer, CelestiaComponent::CelestiaSettingSingleEntry::AutoExposureCompensation, -6.0f, 6.0f, 0.25f, localSettings,
            LocalizationHelper::Localize(L"Use positive values to brighten the automatic exposure or negative values to darken it.", L"Exposure compensation description"));
        AppCoreInt32SliderItem meteringRateItem(LocalizationHelper::Localize(L"Metering Rate (Hz)", L"Camera exposure setting"), appCore, renderer, CelestiaComponent::CelestiaSettingInt32Entry::AutoExposureMeteringRate, 1, 30, 1, localSettings,
            LocalizationHelper::Localize(L"How often to measure scene brightness. Higher rates detect changes sooner but use more GPU power.", L"Metering rate description"));
        auto exposureModeIs = [weakMode = make_weak(exposureModeItem)](int32_t mode)
            {
                auto item = weakMode.get();
                return item && item.Value() == mode;
            };
        BindVisibility(cameraExposureItem, [exposureModeIs] { return exposureModeIs(1); }, exposureModeItem);
        BindVisibility(compensationItem, [exposureModeIs] { return exposureModeIs(2); }, exposureModeItem);
        BindVisibility(meteringRateItem, [exposureModeIs] { return exposureModeIs(2); }, exposureModeItem);
        auto weakToneMappingItem = make_weak(toneMappingItem);
        BindVisibility(exposureItem, [weakToneMappingItem]
            {
                auto strongToneMappingItem = weakToneMappingItem.get();
                return strongToneMappingItem && strongToneMappingItem.Value() > 0;
            }, toneMappingItem);

        AppCoreInt32Item starStyleItem(LocalizationHelper::Localize(L"Star Style", L""), appCore, renderer, CelestiaComponent::CelestiaSettingInt32Entry::StarStyle, single_threaded_vector<OptionPair>
        ({
            OptionPair(0, LocalizationHelper::Localize(L"Fuzzy Points", L"Star style")),
            OptionPair(1, LocalizationHelper::Localize(L"Points", L"Star style")),
            OptionPair(2, LocalizationHelper::Localize(L"Scaled Discs", L"Star style")),
            OptionPair(3, LocalizationHelper::Localize(L"Point Spread Function", L"Star style"))
        }), localSettings);
        AppCoreSingleItem starPointRadiusItem(LocalizationHelper::Localize(L"Point Radius", L"PSF star setting"), appCore, renderer, CelestiaComponent::CelestiaSettingSingleEntry::StarPointRadius, 1.0f, 10.0f, 0.5f, localSettings, LocalizationHelper::Localize(L"Pixel radius of a unit-irradiance star sprite.", L"PSF star setting footnote"));
        AppCoreSingleItem starOptimizationItem(LocalizationHelper::Localize(L"Bloom Compactness", L"PSF star setting"), appCore, renderer, CelestiaComponent::CelestiaSettingSingleEntry::StarOptimization, 0.05f, 1.0f, 0.05f, localSettings, LocalizationHelper::Localize(L"Extent of the eye PSF glow around bright stars. Lower values widen the glow at higher GPU cost.", L"PSF star setting footnote"));
        AppCoreSingleItem starMaxIrradianceItem(LocalizationHelper::Localize(L"Max Irradiance", L"PSF star setting"), appCore, renderer, CelestiaComponent::CelestiaSettingSingleEntry::StarMaxIrradiance, 1.0f, 1000000.0f, 10.0f, localSettings, LocalizationHelper::Localize(L"Soft upper limit on per-star peak irradiance to prevent bloom saturation.", L"PSF star setting footnote"), true);
        AppCoreSingleItem starDimClipFactorItem(LocalizationHelper::Localize(L"Dim Clip Factor", L"PSF star setting"), appCore, renderer, CelestiaComponent::CelestiaSettingSingleEntry::StarDimClipFactor, 1.0f, 100.0f, 1.0f, localSettings, LocalizationHelper::Localize(L"Soft-clips dim stars below this multiple of the perceptual visibility floor.", L"PSF star setting footnote"));
        AppCoreSingleItem starExposureItem(LocalizationHelper::Localize(L"Exposure", L"PSF star setting"), appCore, renderer, CelestiaComponent::CelestiaSettingSingleEntry::StarExposure, 0.01f, 1000000.0f, 1.0f, localSettings, LocalizationHelper::Localize(L"Brightness multiplier applied to every star, extending the visible magnitude limit.", L"PSF star setting footnote"), true);

        auto weakStarStyleItem = make_weak(starStyleItem);
        auto isPointSpreadFunction = [weakStarStyleItem]
            {
                auto strongStarStyleItem = weakStarStyleItem.get();
                return strongStarStyleItem && strongStarStyleItem.Value() == 3;
            };
        BindVisibility(starPointRadiusItem, isPointSpreadFunction, starStyleItem);
        BindVisibility(starOptimizationItem, isPointSpreadFunction, starStyleItem);
        BindVisibility(starMaxIrradianceItem, isPointSpreadFunction, starStyleItem);
        BindVisibility(starDimClipFactorItem, isPointSpreadFunction, starStyleItem);
        BindVisibility(starExposureItem, [isPointSpreadFunction, exposureModeIs]
            {
                return isPointSpreadFunction() && exposureModeIs(0);
            }, starStyleItem, exposureModeItem);

        auto qualitySettingItemGroupItems = single_threaded_observable_vector<IInspectable>();
        qualitySettingItemGroupItems.ReplaceAll(std::vector<IInspectable>
        {
            SettingHeaderItem(LocalizationHelper::Localize(L"Textures", L"Texture rendering quality settings")),
            AppCoreInt32Item(LocalizationHelper::Localize(L"Texture Resolution", L""), appCore, renderer, CelestiaComponent::CelestiaSettingInt32Entry::Resolution, single_threaded_vector<OptionPair>
            ({
                OptionPair(0, LocalizationHelper::Localize(L"Low", L"Low resolution")),
                OptionPair(1, LocalizationHelper::Localize(L"Medium", L"Medium resolution")),
                OptionPair(2, LocalizationHelper::Localize(L"High", L"High resolution"))
            }), localSettings),
            SettingHeaderItem(LocalizationHelper::Localize(L"Shadows", L"Shadow rendering quality settings")),
            CelestiaWinUI::SettingInfoItem(LocalizationHelper::Localize(L"Shadow resolution changes take effect after a restart.", L"Change requires a restart")),
            AppSettingsInt32Item(LocalizationHelper::Localize(L"Shadow Resolution", L"Resolution of shadow maps"), appSettings, AppSettingInt32Entry::ShadowMapSize, shadowMapSizeOptions, localSettings, LocalizationHelper::Localize(L"A value of 0 disables self-shadowing. Higher values produce sharper shadows at a greater performance cost.", L"Shadow resolution setting footnote")),
            SettingHeaderItem(LocalizationHelper::Localize(L"Display", L"Display quality settings")),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Scene anti-aliasing", L"Anti-aliasing for the rendered scene"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::SceneMSAA, localSettings),
            CelestiaWinUI::SettingInfoItem(LocalizationHelper::Localize(L"Configuration will take effect after a restart.", L"Change requires a restart")),
            AppSettingsInt32Item(LocalizationHelper::Localize(L"Rendering Scale", L"Resolution scale for rendering"), appSettings, AppSettingInt32Entry::RenderingScale, single_threaded_vector<OptionPair>
            ({
                OptionPair(0, LocalizationHelper::Localize(L"Native", L"Use the display's native rendering scale")),
                OptionPair(1, L"1\u00D7"),
                OptionPair(2, L"2\u00D7"),
                OptionPair(3, L"3\u00D7"),
                OptionPair(4, L"4\u00D7")
            }), localSettings),
            AppSettingsBooleanItem(LocalizationHelper::Localize(L"Overlay anti-aliasing", L"Anti-aliasing for labels, markers, and other overlays"), appSettings, AppSettingBooleanEntry::EnablePresentationMSAA, localSettings),
            SettingHeaderItem(LocalizationHelper::Localize(L"Atmosphere", L"Atmosphere rendering quality settings")),
            AppCoreInt32SliderItem(LocalizationHelper::Localize(L"Atmosphere Segment Count", L"Atmosphere rendering quality setting"), appCore, renderer, CelestiaComponent::CelestiaSettingInt32Entry::AtmosphereSegmentCount, 1, 16, 1, localSettings, LocalizationHelper::Localize(L"Number of segments used to integrate atmospheric scattering. Higher values improve quality at a greater performance cost.", L"Atmosphere segment count setting description")),
            AppCoreInt32SliderItem(LocalizationHelper::Localize(L"Cloud Segment Count", L"Cloud rendering quality setting"), appCore, renderer, CelestiaComponent::CelestiaSettingInt32Entry::CloudSegmentCount, 1, 16, 1, localSettings, LocalizationHelper::Localize(L"Number of segments used to render clouds. Higher values improve quality at a greater performance cost.", L"Cloud segment count setting description")),
        });
        itemGroups.Append(CelestiaWinUI::SettingsNavigationItemGroup(LocalizationHelper::Localize(L"Quality", L"Rendering quality settings"), Symbol::Setting, qualitySettingItemGroupItems));

        auto starSettingItemGroupItems = single_threaded_observable_vector<IInspectable>();
        starSettingItemGroupItems.ReplaceAll(std::vector<IInspectable>
        {
            starStyleItem,
            starPointRadiusItem,
            starOptimizationItem,
            starMaxIrradianceItem,
            starDimClipFactorItem,
            starExposureItem,

            CelestiaWinUI::SettingGroupSeparator(),
            AppCoreInt32Item(LocalizationHelper::Localize(L"Star Colors", L""), appCore, renderer, CelestiaComponent::CelestiaSettingInt32Entry::StarColors, single_threaded_vector<OptionPair>
            ({
                OptionPair(0, LocalizationHelper::Localize(L"Classic Colors", L"Star colors option")),
                OptionPair(1, LocalizationHelper::Localize(L"Blackbody Illuminant E", L"Star colors option")),
                OptionPair(2, LocalizationHelper::Localize(L"Blackbody D65", L"Star colors option")),
                OptionPair(3, LocalizationHelper::Localize(L"Blackbody (Solar Whitepoint)", L"Star colors option")),
                OptionPair(4, LocalizationHelper::Localize(L"Blackbody (Vega Whitepoint)", L"Star colors option")),
            }), localSettings),
            AppCoreSingleItem(LocalizationHelper::Localize(L"Tinted Illumination Saturation", L""), appCore, renderer, CelestiaComponent::CelestiaSettingSingleEntry::TintSaturation, 0.0f, 1.0f, 0.01f, localSettings, LocalizationHelper::Localize(L"Tinted illumination saturation setting is only effective with Blackbody star colors.", L"")),

            CelestiaWinUI::SettingGroupSeparator(),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Auto Mag", L"Auto mag for star display"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowAutoMag, localSettings),
            AppCoreSingleItem(LocalizationHelper::Localize(L"Faintest Stars", L"Control the faintest star that Celestia should display"), appCore, renderer, CelestiaComponent::CelestiaSettingSingleEntry::FaintestVisible, 3.0f, 12.0f, 1.0f, localSettings),
        });
        itemGroups.Append(CelestiaWinUI::SettingsNavigationItemGroup(LocalizationHelper::Localize(L"Stars", L"Star rendering settings"), Symbol::Favorite, starSettingItemGroupItems));

        std::vector<IInspectable> rendererSettingItems =
        {
            SettingHeaderItem(LocalizationHelper::Localize(L"Rendering", L"Rendering settings")),
            AppCoreSingleItem(LocalizationHelper::Localize(L"Ambient Light", L"In setting"), appCore, renderer, CelestiaComponent::CelestiaSettingSingleEntry::AmbientLightLevel, 0.0f, 0.99f, 0.01f, localSettings),
            AppCoreSingleItem(LocalizationHelper::Localize(L"Galaxy Brightness", L"Render parameter"), appCore, renderer, CelestiaComponent::CelestiaSettingSingleEntry::GalaxyBrightness, 0.0f, 1.0f, 0.01f, localSettings),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Smooth Lines", L"Smooth lines for rendering"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::ShowSmoothLines, localSettings),

            SettingHeaderItem(LocalizationHelper::Localize(L"Tone Mapping", L"Tone mapping setting")),
            toneMappingItem,
            exposureItem,

            SettingHeaderItem(LocalizationHelper::Localize(L"Bloom", L"Output rendering settings")),
            bloomStrengthItem,
            bloomRadiusItem,
            diffractionSpikesItem,
            lensFlareItem,

            cameraExposureHeader,
            exposureModeItem,
            cameraExposureItem,
            compensationItem,
            meteringRateItem,
        };

        if (maximumDisplayFrequency && displayInformation != nullptr && displayInformation.MaximumSwapInterval() > 1)
        {
            rendererSettingItems.emplace_back(SettingHeaderItem(LocalizationHelper::Localize(L"Frame Rate", L"Frame rate of simulation")));
            rendererSettingItems.emplace_back(CelestiaWinUI::SettingInfoItem(LocalizationHelper::Localize(L"Changes to frame rate take effect after a restart.", L"Frame rate setting restart notice")));
            rendererSettingItems.emplace_back(FrameRateInt32Item(LocalizationHelper::Localize(L"Frame Rate", L"Frame rate of simulation"), appSettings, renderer, maximumDisplayFrequency.Value(), displayInformation, localSettings));
        }

        auto rendererSettingItemGroupItems = single_threaded_observable_vector<IInspectable>();
        rendererSettingItemGroupItems.ReplaceAll(rendererSettingItems);
        itemGroups.Append(CelestiaWinUI::SettingsNavigationItemGroup(LocalizationHelper::Localize(L"Renderer", L"In settings"), Symbol::Pictures, rendererSettingItemGroupItems));

        std::vector<IInspectable> regionSettingItems =
        {
            AppCoreInt32Item(LocalizationHelper::Localize(L"Info Display", L"HUD display"), appCore, renderer, CelestiaComponent::CelestiaSettingInt32Entry::HudDetail, single_threaded_vector<OptionPair>
            ({
                OptionPair(0, LocalizationHelper::Localize(L"None", L"Empty HUD display")),
                OptionPair(1, LocalizationHelper::Localize(L"Terse", L"Terse HUD display")),
                OptionPair(2, LocalizationHelper::Localize(L"Verbose", L"Verbose HUD display"))
            }), localSettings),

            SettingHeaderItem(LocalizationHelper::Localize(L"Time", L"")),
            AppCoreInt32Item(LocalizationHelper::Localize(L"Time Zone", L""), appCore, renderer, CelestiaComponent::CelestiaSettingInt32Entry::TimeZone, single_threaded_vector<OptionPair>
            ({
                OptionPair(0, LocalizationHelper::Localize(L"Local Time", L"")),
                OptionPair(1, LocalizationHelper::Localize(L"UTC", L"")),
            }), localSettings),
            AppCoreInt32Item(LocalizationHelper::Localize(L"Date Format", L""), appCore, renderer, CelestiaComponent::CelestiaSettingInt32Entry::DateFormat, single_threaded_vector<OptionPair>
            ({
                OptionPair(0, LocalizationHelper::Localize(L"Default", L"")),
                OptionPair(1, LocalizationHelper::Localize(L"YYYY MMM DD HH:MM:SS TZ", L"")),
                OptionPair(2, LocalizationHelper::Localize(L"UTC Offset", L"")),
                OptionPair(3, LocalizationHelper::Localize(L"ISO 8601", L""))
            }), localSettings),

            SettingHeaderItem(LocalizationHelper::Localize(L"Region", L"Regions settings")),
            AppCoreInt32Item(LocalizationHelper::Localize(L"Measure Units", L"Measurement system"), appCore, renderer, CelestiaComponent::CelestiaSettingInt32Entry::MeasurementSystem, single_threaded_vector<OptionPair>
            ({
                OptionPair(0, LocalizationHelper::Localize(L"Metric", L"Metric measurement system")),
                OptionPair(1, LocalizationHelper::Localize(L"Imperial", L"Imperial measurement system"))
            }), localSettings),
            AppCoreInt32Item(LocalizationHelper::Localize(L"Temperature Scale", L""), appCore, renderer, CelestiaComponent::CelestiaSettingInt32Entry::TemperatureScale, single_threaded_vector<OptionPair>
            ({
                OptionPair(0, LocalizationHelper::Localize(L"Kelvin", L"Temperature scale")),
                OptionPair(1, LocalizationHelper::Localize(L"Celsius", L"Temperature scale")),
                OptionPair(2, LocalizationHelper::Localize(L"Fahrenheit", L"Temperature scale"))
            }), localSettings),
            SettingHeaderItem(LocalizationHelper::Localize(L"Language", L"Display language setting")),
            CelestiaWinUI::SettingInfoItem(LocalizationHelper::Localize(L"Changes to language take effect after a restart.", L"Language setting restart notice")),
            LanguageInt32Item(LocalizationHelper::Localize(L"Language", L"Display language setting"), appSettings, availableLanguages, localSettings),
        };

        auto regionSettingItemGroupItems = single_threaded_observable_vector<IInspectable>();
        regionSettingItemGroupItems.ReplaceAll(regionSettingItems);
        itemGroups.Append(CelestiaWinUI::SettingsNavigationItemGroup(LocalizationHelper::Localize(L"Time & Region", L"time and region related settings"), Symbol::Clock, regionSettingItemGroupItems));

        auto interactionSettingItemGroupItems = single_threaded_observable_vector<IInspectable>();
        interactionSettingItemGroupItems.ReplaceAll(std::vector<IInspectable>
        {
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Reverse Mouse Wheel", L""), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::EnableReverseWheel, localSettings),
            CelestiaWinUI::SettingGroupSeparator(),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Ray-Based Dragging", L""), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::EnableRayBasedDragging, localSettings, LocalizationHelper::Localize(L"Dragging behavior based on change of pick rays instead of screen coordinates", L"")),
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Focus Zooming", L""), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::EnableFocusZooming, localSettings, LocalizationHelper::Localize(L"Zooming behavior keeping the original focus location on screen", L"")),
            CelestiaWinUI::SettingGroupSeparator(),
            CelestiaWinUI::SettingInfoItem(LocalizationHelper::Localize(L"Changes to sensitivity take effect after a restart.", L"Selection sensitivity setting restart notice")),
            AppSettingsDoubleItem(LocalizationHelper::Localize(L"Sensitivity", L"Setting for sensitivity for selecting an object"), appSettings, AppSettingDoubleEntry::PickSensitivity, 1.0, 20.0, 1.0, localSettings, LocalizationHelper::Localize(L"Sensitivity for object selection", L"Notes for the sensitivity setting")),
            CelestiaWinUI::SettingGroupSeparator(),
            AppSettingsBooleanItem(LocalizationHelper::Localize(L"Hide Cursor During Dragging", L""), appSettings, AppSettingBooleanEntry::HideCursorDuringDragging, localSettings, LocalizationHelper::Localize(L"Hide the mouse cursor during dragging", L"")),
            AppSettingsBooleanItem(LocalizationHelper::Localize(L"Infinite Dragging", L""), appSettings, AppSettingBooleanEntry::InfiniteDragging, localSettings, LocalizationHelper::Localize(L"Mouse cursor is warped to the location when the dragging starts. Only effective when the cursor is hidden during dragging", L"")),
        });
        if (featureFlags.InteractionInertia())
        {
            interactionSettingItemGroupItems.InsertAt(4, AppCoreBooleanItem(LocalizationHelper::Localize(L"Interaction Inertia", L""), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::EnableInteractionInertia, localSettings, LocalizationHelper::Localize(L"Continue camera movement after releasing a drag", L"")));
        }
        itemGroups.Append(CelestiaWinUI::SettingsNavigationItemGroup(LocalizationHelper::Localize(L"Interaction", L"Settings for interaction"), Symbol::TouchPointer, interactionSettingItemGroupItems));

        auto cameraSettingItemGroupItems = single_threaded_observable_vector<IInspectable>();
        cameraSettingItemGroupItems.ReplaceAll(std::vector<IInspectable>
        {
            AppCoreBooleanItem(LocalizationHelper::Localize(L"Align to Surface on Landing", L"Option to align camera to surface when landing"), appCore, renderer, CelestiaComponent::CelestiaSettingBooleanEntry::EnableAlignCameraToSurfaceOnLand, localSettings),
        });
        itemGroups.Append(CelestiaWinUI::SettingsNavigationItemGroup(LocalizationHelper::Localize(L"Camera", L"Settings for camera control"), Symbol::Camera, cameraSettingItemGroupItems));

        auto allActions = single_threaded_vector<OptionPair>
            ({
                OptionPair(0, LocalizationHelper::Localize(L"None", L"Empty HUD display")),
                OptionPair(1, LocalizationHelper::Localize(L"Travel Faster", L"Game controller action")),
                OptionPair(2, LocalizationHelper::Localize(L"Travel Slower", L"Game controller action")),
                OptionPair(3, LocalizationHelper::Localize(L"Stop", L"Interupt the process of finding eclipse/Set traveling speed to 0")),
                OptionPair(4, LocalizationHelper::Localize(L"Reverse Travel Direction", L"Game controller action")),
                OptionPair(5, LocalizationHelper::Localize(L"Reverse Observer Orientation", L"Game controller action")),
                OptionPair(6, LocalizationHelper::Localize(L"Tap Center", L"Game controller action")),
                OptionPair(7, LocalizationHelper::Localize(L"Go to Object", L"")),
                OptionPair(8, LocalizationHelper::Localize(L"Esc", L"Game controller action")),
                OptionPair(9, LocalizationHelper::Localize(L"Pitch Up", L"Game controller action")),
                OptionPair(10, LocalizationHelper::Localize(L"Pitch Down", L"Game controller action")),
                OptionPair(11, LocalizationHelper::Localize(L"Yaw Left", L"Game controller action")),
                OptionPair(12, LocalizationHelper::Localize(L"Yaw Right", L"Game controller action")),
                OptionPair(13, LocalizationHelper::Localize(L"Roll Left", L"Game controller action")),
                OptionPair(14, LocalizationHelper::Localize(L"Roll Right", L"Game controller action")),
            });
        auto allActionsWithDefault = single_threaded_vector<OptionPair>();
        allActionsWithDefault.Append(OptionPair(static_cast<int32_t>(CelestiaComponent::CelestiaGamepadAction::Default), LocalizationHelper::Localize(L"Default", L"")));
        for (auto const& option : allActions)
            allActionsWithDefault.Append(option);
        auto gamepadSettingItemGroupItems = single_threaded_observable_vector<IInspectable>();
        gamepadSettingItemGroupItems.ReplaceAll(std::vector<IInspectable>
            {
                SettingHeaderItem(LocalizationHelper::Localize(L"Buttons", L"Settings for game controller buttons")),
                AppSettingsInt32Item(LocalizationHelper::Localize(L"A / X", L"Game controller button"), appSettings, AppSettingInt32Entry::GamepadRemapA, allActions, localSettings),
                AppSettingsInt32Item(LocalizationHelper::Localize(L"B / Circle", L"Game controller button"), appSettings, AppSettingInt32Entry::GamepadRemapB, allActionsWithDefault, localSettings),
                AppSettingsInt32Item(LocalizationHelper::Localize(L"X / Square", L"Game controller button"), appSettings, AppSettingInt32Entry::GamepadRemapX, allActions, localSettings),
                AppSettingsInt32Item(LocalizationHelper::Localize(L"Y / Triangle", L"Game controller button"), appSettings, AppSettingInt32Entry::GamepadRemapY, allActionsWithDefault, localSettings),
                AppSettingsInt32Item(LocalizationHelper::Localize(L"LB / L1", L"Game controller button"), appSettings, AppSettingInt32Entry::GamepadRemapLB, allActionsWithDefault, localSettings),
                AppSettingsInt32Item(LocalizationHelper::Localize(L"LT / L2", L"Game controller button"), appSettings, AppSettingInt32Entry::GamepadRemapLT, allActions, localSettings),
                AppSettingsInt32Item(LocalizationHelper::Localize(L"LS / L3", L"Game controller button"), appSettings, AppSettingInt32Entry::GamepadRemapL3, allActionsWithDefault, localSettings),
                AppSettingsInt32Item(LocalizationHelper::Localize(L"RB / R1", L"Game controller button"), appSettings, AppSettingInt32Entry::GamepadRemapRB, allActionsWithDefault, localSettings),
                AppSettingsInt32Item(LocalizationHelper::Localize(L"RT / R2", L"Game controller button"), appSettings, AppSettingInt32Entry::GamepadRemapRT, allActions, localSettings),
                AppSettingsInt32Item(LocalizationHelper::Localize(L"RS / R3", L"Game controller button"), appSettings, AppSettingInt32Entry::GamepadRemapR3, allActionsWithDefault, localSettings),
                AppSettingsInt32Item(LocalizationHelper::Localize(L"D-pad Up", L"Game controller button"), appSettings, AppSettingInt32Entry::GamepadRemapDpadUp, allActions, localSettings),
                AppSettingsInt32Item(LocalizationHelper::Localize(L"D-pad Down", L"Game controller button"), appSettings, AppSettingInt32Entry::GamepadRemapDpadDown, allActions, localSettings),
                AppSettingsInt32Item(LocalizationHelper::Localize(L"D-pad Left", L"Game controller button"), appSettings, AppSettingInt32Entry::GamepadRemapDpadLeft, allActions, localSettings),
                AppSettingsInt32Item(LocalizationHelper::Localize(L"D-pad Right", L"Game controller button"), appSettings, AppSettingInt32Entry::GamepadRemapDpadRight, allActions, localSettings),
                SettingHeaderItem(LocalizationHelper::Localize(L"Thumbsticks", L"Settings for game controller thumbsticks")),
                AppSettingsBooleanItem(LocalizationHelper::Localize(L"Enable Left Thumbstick", L"Setting item to control whether left thumbstick should be enabled"), appSettings, AppSettingBooleanEntry::GamepadEnableLeftThumbstick, localSettings),
                AppSettingsBooleanItem(LocalizationHelper::Localize(L"Enable Right Thumbstick", L"Setting item to control whether right thumbstick should be enabled"), appSettings, AppSettingBooleanEntry::GamepadEnableRightThumbstick, localSettings),
                CelestiaWinUI::SettingGroupSeparator(),
                AppSettingsBooleanItem(LocalizationHelper::Localize(L"Invert Horizontally", L"Invert game controller thumbstick axis horizontally"), appSettings, AppSettingBooleanEntry::GamepadInvertX, localSettings),
                AppSettingsBooleanItem(LocalizationHelper::Localize(L"Invert Vertically", L"Invert game controller thumbstick axis vertically"), appSettings, AppSettingBooleanEntry::GamepadInvertY, localSettings),
                CelestiaWinUI::SettingResetItem(LocalizationHelper::Localize(L"Reset to Default", L"Reset celestia.cfg, data directory location")),
            });
        itemGroups.Append(CelestiaWinUI::SettingsNavigationItemGroup(LocalizationHelper::Localize(L"Game Controller", L"Settings for game controller"), Symbol::XboxOneConsole, gamepadSettingItemGroupItems));

        auto dataLocationSettingItemGroupItems = single_threaded_observable_vector<IInspectable>();
        dataLocationSettingItemGroupItems.ReplaceAll(std::vector<IInspectable>
        {
            CelestiaWinUI::SettingInfoItem(LocalizationHelper::Localize(L"Changes to data location settings take effect after a restart.", L"Data location settings restart notice")),
            SettingDataDirectoryItem(appSettings, localSettings),
            SettingConfigFileItem(appSettings, localSettings),
        });
        itemGroups.Append(CelestiaWinUI::SettingsNavigationItemGroup(LocalizationHelper::Localize(L"Data Location", L"Title for celestia.cfg, data location setting"), Symbol::Folder, dataLocationSettingItemGroupItems));

        auto advancedSettingItemGroupItems = single_threaded_observable_vector<IInspectable>();
        advancedSettingItemGroupItems.ReplaceAll(std::vector<IInspectable>
        {
            SettingHeaderItem(LocalizationHelper::Localize(L"Scripts", L"Script settings section")),
            AppCoreInt32Item(LocalizationHelper::Localize(L"Script Run Mode", L"Setting for replacing scripts or running them concurrently"), appCore, renderer, CelestiaComponent::CelestiaSettingInt32Entry::ScriptRunMode, single_threaded_vector<OptionPair>
            ({
                OptionPair(0, LocalizationHelper::Localize(L"Replace Existing Scripts", L"Script run mode option")),
                OptionPair(1, LocalizationHelper::Localize(L"Run Concurrently", L"Script run mode option"))
            }), localSettings),
            AppCoreInt32Item(LocalizationHelper::Localize(L"Script System Access Policy", L"Policy for managing lua script's access to the system"), appCore, renderer, CelestiaComponent::CelestiaSettingInt32Entry::ScriptSystemAccessPolicy, single_threaded_vector<OptionPair>
            ({
                OptionPair(0, LocalizationHelper::Localize(L"Ask", L"Script system access policy option")),
                OptionPair(1, LocalizationHelper::Localize(L"Allow", L"Script system access policy option")),
                OptionPair(2, LocalizationHelper::Localize(L"Deny", L"Script system access policy option"))
            }), localSettings, LocalizationHelper::Localize(L"Lua scripts' access to the file system", L"Note for Script System Access Policy")),
        });
        itemGroups.Append(CelestiaWinUI::SettingsNavigationItemGroup(LocalizationHelper::Localize(L"Advanced", L"Advanced setting items"), Symbol::Admin, advancedSettingItemGroupItems));
    }

    void SettingsUserControl::InitializeComponent()
    {
        SettingsUserControlT::InitializeComponent();
        WindowTitle().Text(LocalizationHelper::Localize(L"Settings", L""));
        auto navigationTitle = LocalizationHelper::Localize(L"Navigation", L"Navigation menu");
        Automation::AutomationProperties::SetName(PaneToggleButton(), navigationTitle);
        ToolTipService::SetToolTip(PaneToggleButton(), box_value(navigationTitle));
        PaneToggleButton().Visibility(Nav().DisplayMode() == NavigationViewDisplayMode::Expanded ? Visibility::Collapsed : Visibility::Visible);
        Nav().SelectedItem(itemGroups.GetAt(0));
        if (!FeatureFlags::LabVisible()) return;

        LabRestart().Title(LocalizationHelper::Localize(L"Configuration will take effect after a restart.", L"Change requires a restart"));
        ResetLab().Content(box_value(LocalizationHelper::Localize(L"Reset All Overrides", L"")));
        HideLab().Content(box_value(LocalizationHelper::Localize(L"Hide Lab", L"Lab settings")));
        auto settings = AppDataHelper::LocalSettings();
        auto savedOverrides = FeatureFlags::ReadFlags(settings, FeatureFlags::overridesKey);
        for (auto const& key : FeatureFlags::flagKeys)
        {
            if (key == L"dummy") continue;
            ComboBox selector;
            selector.Header(box_value(key));
            selector.MinWidth(180);
            selector.Items().Append(box_value(LocalizationHelper::Localize(L"Default", L"Feature flag option")));
            selector.Items().Append(box_value(LocalizationHelper::Localize(L"On", L"")));
            selector.Items().Append(box_value(LocalizationHelper::Localize(L"Off", L"")));
            auto value = savedOverrides.TryLookup(key);
            selector.SelectedIndex(value && value.ValueType() == JsonValueType::Boolean ? (value.GetBoolean() ? 1 : 2) : 0);
            selector.SelectionChanged([settings, key](IInspectable const& sender, SelectionChangedEventArgs const&)
                {
                    auto index = sender.as<ComboBox>().SelectedIndex();
                    if (index < 0) return;
                    auto overrides = FeatureFlags::ReadFlags(settings, FeatureFlags::overridesKey);
                    if (index == 0)
                    {
                        if (!overrides.TryRemove(key)) return;
                    }
                    else
                    {
                        overrides.SetNamedValue(key, JsonValue::CreateBooleanValue(index == 1));
                    }
                    settings.Values().Insert(FeatureFlags::overridesKey, box_value(overrides.Stringify()));
                });
            LabSelectors().Children().Append(selector);
        }

        labGroup = CelestiaWinUI::SettingsNavigationItemGroup(LocalizationHelper::Localize(L"Lab", L"Experimental settings"), Symbol::Flag, single_threaded_observable_vector<IInspectable>());
        itemGroups.Append(labGroup);
    }

    void SettingsUserControl::ResetLab_Click(IInspectable const&, RoutedEventArgs const&)
    {
        AppDataHelper::LocalSettings().Values().TryRemove(FeatureFlags::overridesKey);
        for (auto const& child : LabSelectors().Children())
            child.as<ComboBox>().SelectedIndex(0);
    }

    void SettingsUserControl::HideLab_Click(IInspectable const&, RoutedEventArgs const&)
    {
        AppDataHelper::LocalSettings().Values().TryRemove(FeatureFlags::labKey);
        ContentDialogHelper::ShowAlert(*this, LocalizationHelper::Localize(L"Restart Celestia to hide Lab.", L"Lab hide instructions"),
            LocalizationHelper::Localize(L"Your overrides will remain active.", L"Lab settings"));
    }

    Collections::IObservableVector<CelestiaWinUI::SettingsNavigationItemGroup> SettingsUserControl::ItemGroups()
    {
        return itemGroups;
    }

    UIElement SettingsUserControl::TitleBarElement()
    {
        return TitleBarDragRegion();
    }

    void SettingsUserControl::NavigationView_SelectionChanged(IInspectable const&, NavigationViewSelectionChangedEventArgs const& args)
    {
        auto selectedItem = args.SelectedItem();
        if (selectedItem == nullptr) return;
        auto itemGroup = selectedItem.try_as<CelestiaWinUI::SettingsNavigationItemGroup>();
        if (itemGroup == nullptr) return;
        ItemGroupSelected(itemGroup);
    }

    void SettingsUserControl::NavigationView_DisplayModeChanged(NavigationView const&, NavigationViewDisplayModeChangedEventArgs const& args)
    {
        PaneToggleButton().Visibility(args.DisplayMode() == NavigationViewDisplayMode::Expanded ? Visibility::Collapsed : Visibility::Visible);
    }

    void SettingsUserControl::PaneToggleButton_Click(IInspectable const&, RoutedEventArgs const&)
    {
        Nav().IsPaneOpen(!Nav().IsPaneOpen());
    }

    void SettingsUserControl::ItemGroupSelected(CelestiaWinUI::SettingsNavigationItemGroup const& itemGroup)
    {
        PageTitle().Text(itemGroup.Title());
        Container().Children().Clear();
        LabPage().Visibility(itemGroup == labGroup ? Visibility::Visible : Visibility::Collapsed);
        if (itemGroup == labGroup) return;

        SettingCommonUserControl userControl{ itemGroup.Items(), parameter };
        Container().Children().Append(userControl);
        Container().SetAlignTopWithPanel(userControl, true);
        Container().SetAlignBottomWithPanel(userControl, true);
        Container().SetAlignLeftWithPanel(userControl, true);
        Container().SetAlignRightWithPanel(userControl, true);
    }
}
