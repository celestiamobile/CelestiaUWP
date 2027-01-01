// CelestiaAppCore.cpp
//
// Copyright (C) 2025, Celestia Development Team
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.

#include "pch.h"
#include <algorithm>
#include <cmath>
#include <string_view>
#include <celengine/glsupport.h>
#include <celengine/location.h>
#include <celscript/common/textrequest.h>
#include <celestia/celestiastate.h>
#include <celestia/configfile.h>
#include <celestia/helper.h>
#include <celestia/progressnotifier.h>
#include <celutil/flag.h>
#ifdef ENABLE_NLS
#include <celutil/gettext.h>
#include <celutil/localeutil.h>
#include <fmt/format.h>
#endif
#include <icu.h>
#include "CelestiaAppCore.h"
#include "ScriptHttpRequest.h"
#include "SystemFonts.h"
#include "CelestiaSelection.h"
#if __has_include("CelestiaAppCore.g.cpp")
#include "CelestiaAppCore.g.cpp"
#endif

using namespace std;

namespace winrt::CelestiaComponent::implementation
{
    class ScriptTextRequest final : public celestia::scripts::TextRequest
    {
    public:
        explicit ScriptTextRequest(Windows::Foundation::IAsyncOperation<hstring> const& operation) : operation(operation) {}

        ~ScriptTextRequest() override
        {
            try
            {
                operation.Cancel();
            }
            catch (hresult_error const&) {}
        }

        std::optional<celestia::scripts::TextResponse> takeResponse() override
        {
            using namespace Windows::Foundation;
            using celestia::scripts::TextRequestError;
            try
            {
                switch (operation.Status())
                {
                case AsyncStatus::Started:
                    return nullopt;
                case AsyncStatus::Completed:
                    return to_string(operation.GetResults());
                case AsyncStatus::Canceled:
                    return TextRequestError::Cancelled;
                default:
                    return TextRequestError::Failed;
                }
            }
            catch (hresult_error const&)
            {
                return TextRequestError::Failed;
            }
        }

    private:
        Windows::Foundation::IAsyncOperation<hstring> operation;
    };

    class AppCoreProgressWatcher : public ProgressNotifier
    {
    public:
        AppCoreProgressWatcher(CelestiaComponent::CelestiaLoadCallback const& loadCallback) : ProgressNotifier(), loadCallback(loadCallback) {};
        void update(const string& status) override
        {
            loadCallback(to_hstring(status));
        }
    private:
        CelestiaComponent::CelestiaLoadCallback loadCallback;
    };

    class AppCoreContextMenuHandler : public CelestiaCore::ContextMenuHandler
    {
    public:
        AppCoreContextMenuHandler(weak_ref<CelestiaAppCore> const& weakAppCore) : CelestiaCore::ContextMenuHandler(), weakAppCore(weakAppCore) {};

        void requestContextMenu(float x, float y, Selection sel) override
        {
            auto appCore = weakAppCore.get();
            if (appCore == nullptr) return;

            appCore->showContextMenuEvent(*appCore, make<ShowContextMenuArgs>(x, y, make<CelestiaSelection>(sel)));
        }
    private:
        weak_ref<CelestiaAppCore> weakAppCore;
    };

    class AppCoreAlerter : public CelestiaCore::Alerter
    {
    public:
        AppCoreAlerter(weak_ref<CelestiaAppCore> const& weakAppCore) : CelestiaCore::Alerter(), weakAppCore(weakAppCore) {};

        void fatalError(const std::string& message)
        {
            auto appCore = weakAppCore.get();
            if (appCore == nullptr) return;

            appCore->fatalErrorEvent(*appCore, make<FatalErrorArgs>(to_hstring(message)));
        }
    private:
        weak_ref<CelestiaAppCore> weakAppCore;
    };

    class AppCoreCursorHandler : public CelestiaCore::CursorHandler
    {
    public:
        AppCoreCursorHandler(weak_ref<CelestiaAppCore> const& weakAppCore) : CelestiaCore::CursorHandler(), weakAppCore(weakAppCore) {};

        void setCursorShape(CelestiaCore::CursorShape cursorShape)
        {
            auto appCore = weakAppCore.get();
            if (appCore == nullptr) return;

            appCore->changeCursorEvent(*appCore, make<ChangeCursorArgs>(static_cast<CelestiaComponent::Cursor>(cursorShape)));
        }

        CelestiaCore::CursorShape getCursorShape() const { return CelestiaCore::ArrowCursor; }

        bool warpsCursor() const override
        {
            auto appCore = weakAppCore.get();
            return appCore != nullptr && appCore->CursorWarping();
        }
    private:
        weak_ref<CelestiaAppCore> weakAppCore;
    };

    CelestiaAppCore::CelestiaAppCore() : CelestiaAppCoreT<CelestiaAppCore>(), sim(nullptr)
    {
        core = new CelestiaCore;
        auto touchRegionCache = luaTouchRegionCache;
        core->setLuaTouchRegionsChangedHandler([touchRegionCache](std::vector<CelestiaCore::LuaTouchRegion> regions)
            {
                std::lock_guard lock(touchRegionCache->mutex);
                touchRegionCache->regions = std::move(regions);
            });
        core->setHttpRequestHandler(CreateScriptHttpRequestHandler());
        core->setContextMenuHandler(new AppCoreContextMenuHandler(get_weak()));
        core->setAlerter(new AppCoreAlerter(get_weak()));
        core->setCursorHandler(new AppCoreCursorHandler(get_weak()));
        auto weak_this{ get_weak() };
        core->setScriptSystemAccessHandler([weak_this](const std::string& scriptPath)
            {
                auto strong_this{ weak_this.get() };
                if (strong_this == nullptr)
                    return CelestiaCore::ScriptSystemAccessPolicy::Ask;
                auto args = make<SystemAccessRequestArgs>(to_hstring(scriptPath));
                strong_this->systemAccessRequestEvent(*strong_this, args);
                switch (args.Result())
                {
                case CelestiaComponent::SystemAccessRequestResult::Unknown:
                    return CelestiaCore::ScriptSystemAccessPolicy::Ask;
                case CelestiaComponent::SystemAccessRequestResult::Granted:
                    return CelestiaCore::ScriptSystemAccessPolicy::Allow;
                case CelestiaComponent::SystemAccessRequestResult::Denied:
                    return CelestiaCore::ScriptSystemAccessPolicy::Deny;
                }
                return CelestiaCore::ScriptSystemAccessPolicy::Ask;
            });
    }

    void CelestiaAppCore::SetScriptTextRequestHandler(CelestiaComponent::ScriptTextRequestHandler const& handler)
    {
        if (!handler)
        {
            core->setTextRequestHandler({});
            return;
        }
        core->setTextRequestHandler([handler](celestia::scripts::TextRequestOptions const& options) -> unique_ptr<celestia::scripts::TextRequest>
            {
                try
                {
                    auto operation = handler(to_hstring(options.scriptPath), to_hstring(options.title),
                        to_hstring(options.message), to_hstring(options.placeholder), to_hstring(options.initial));
                    if (operation)
                        return make_unique<ScriptTextRequest>(operation);
                }
                catch (hresult_error const&) {}
                return nullptr;
            });
    }

    bool CelestiaAppCore::StartSimulation(hstring const& configFileName, array_view<hstring const> extraDirectories, CelestiaComponent::CelestiaLoadCallback const& callback)
    {
        return StartSimulation(configFileName, extraDirectories, {}, callback);
    }

    bool CelestiaAppCore::StartSimulation(hstring const& configFileName, array_view<hstring const> extraDirectories, array_view<hstring const> luaHooks, CelestiaComponent::CelestiaLoadCallback const& callback)
    {
        return StartSimulation(configFileName, extraDirectories, luaHooks, false, callback);
    }

    bool CelestiaAppCore::StartSimulation(hstring const& configFileName, array_view<hstring const> extraDirectories, array_view<hstring const> luaHooks, bool meshLod, CelestiaComponent::CelestiaLoadCallback const& callback)
    {
        return StartSimulation(configFileName, extraDirectories, luaHooks, meshLod, false, callback);
    }

    bool CelestiaAppCore::StartSimulation(hstring const& configFileName, array_view<hstring const> extraDirectories, array_view<hstring const> luaHooks, bool meshLod, bool reverseZ, CelestiaComponent::CelestiaLoadCallback const& callback)
    {
        AppCoreProgressWatcher watcher(callback);
        string config = to_string(configFileName);
        vector<std::filesystem::path> extraPaths;

        for (auto const& directory : extraDirectories)
            extraPaths.emplace_back(to_string(directory));
        vector<std::filesystem::path> hookPaths;
        for (auto const& hook : luaHooks)
            hookPaths.emplace_back(to_string(hook));
        return core->initSimulation(config, extraPaths, hookPaths, &watcher, meshLod, {}, reverseZ ? std::optional{true} : std::nullopt);
    }

    bool CelestiaAppCore::StartRenderer(int32_t shadowMapSize, int32_t samples, bool systemFonts)
    {
        core->setFontProvider(systemFonts ? CreateSystemFontProvider() : nullptr);
        bool success = core->initRenderer(celestia::engine::TextureResolution::medres,
                                         samples > 1 ? static_cast<unsigned int>(samples) : 1u);

        // start with default values
        constexpr auto DEFAULT_ORBIT_MASK = BodyClassification::Planet | BodyClassification::Moon | BodyClassification::Stellar;
        constexpr auto DEFAULT_LABEL_MODE = RenderLabels::I18nConstellationLabels | RenderLabels::LocationLabels;
        constexpr float DEFAULT_AMBIENT_LIGHT_LEVEL = 0.1f;
        constexpr float DEFAULT_VISUAL_MAGNITUDE = 8.0f;
        constexpr auto DEFAULT_STAR_STYLE = ::StarStyle::FuzzyPointStars;
        constexpr ColorTableType DEFAULT_STARS_COLOR = ColorTableType::SunWhite;
        constexpr float DEFAULT_TINT_SATURATION = 0.5f;

        core->getRenderer()->setRenderFlags(RenderFlags::DefaultRenderFlags);
        core->getRenderer()->setOrbitMask(DEFAULT_ORBIT_MASK);
        core->getRenderer()->setLabelMode(DEFAULT_LABEL_MODE);
        core->getRenderer()->setAmbientLightLevel(DEFAULT_AMBIENT_LIGHT_LEVEL);
        core->getRenderer()->setTintSaturation(DEFAULT_TINT_SATURATION);
        core->getRenderer()->setStarStyle(DEFAULT_STAR_STYLE);
        core->getRenderer()->setStarColorTable(DEFAULT_STARS_COLOR);

        core->getSimulation()->setFaintestVisible(DEFAULT_VISUAL_MAGNITUDE);

        core->getRenderer()->setSolarSystemMaxDistance((core->getConfig()->renderDetails.SolarSystemMaxDistance));
        core->getRenderer()->setShadowMapSize(static_cast<unsigned>(shadowMapSize));

        return success;
    }

    void CelestiaAppCore::Tick()
    {
        core->tick();
    }

    void CelestiaAppCore::Draw()
    {
        core->draw();
    }

    void CelestiaAppCore::Resize(int32_t width, int32_t height)
    {
        core->resize(width, height);
    }

    int32_t CelestiaAppCore::GetWidth()
    {
        auto [width, _] = core->getWindowDimension();
        return static_cast<int32_t>(width);
    }

    int32_t CelestiaAppCore::GetHeight()
    {
        auto [_, height] = core->getWindowDimension();
        return static_cast<int32_t>(height);
    }

    void CelestiaAppCore::Start()
    {
        core->start();
    }

    int32_t CelestiaAppCore::ScreenDPI()
    {
        return core->getScreenDpi();
    }

    void CelestiaAppCore::ScreenDPI(int32_t dpi)
    {
        core->setScreenDpi(dpi);
    }

    float CelestiaAppCore::TextScaleFactor()
    {
        return core->getTextScaleFactor();
    }

    void CelestiaAppCore::TextScaleFactor(float textScaleFactor)
    {
        core->setTextScaleFactor(textScaleFactor);
    }

    void CelestiaAppCore::SetSafeAreaInsets(int32_t left, int32_t top, int32_t right, int32_t bottom)
    {
        core->setSafeAreaInsets(left, top, right, bottom);
    }

    bool CelestiaAppCore::CursorWarping()
    {
        return cursorWarping;
    }

    void CelestiaAppCore::CursorWarping(bool enabled)
    {
        cursorWarping = enabled;
    }

    bool CelestiaAppCore::HasLuaTouchRegionAt(float x, float y)
    {
        std::lock_guard lock(luaTouchRegionCache->mutex);
        for (const auto& r : luaTouchRegionCache->regions)
        {
            if (r.contains(x, y))
                return true;
        }
        return false;
    }

    void CelestiaAppCore::MouseMove(float x, float y, CelestiaComponent::CelestiaMouseButton button)
    {
        core->mouseMove(x, y, static_cast<int>(button));
    }

    void CelestiaAppCore::MouseButtonUp(float x, float y, CelestiaComponent::CelestiaMouseButton button)
    {
        core->mouseButtonUp(x, y, static_cast<int>(button));
    }

    void CelestiaAppCore::MouseButtonCancel(float x, float y, CelestiaComponent::CelestiaMouseButton button)
    {
        core->mouseButtonCancel(x, y, static_cast<int>(button));
    }

    void CelestiaAppCore::MouseButtonDown(float x, float y, CelestiaComponent::CelestiaMouseButton button)
    {
        core->mouseButtonDown(x, y, static_cast<int>(button));
    }

    void CelestiaAppCore::MouseWheel(float motion, int32_t modifiers)
    {
        core->mouseWheel(motion, modifiers);
    }

    void CelestiaAppCore::InteractionUpdate(CelestiaComponent::CelestiaInteractionPhase phase, double timestamp, double inputAge)
    {
        core->interactionUpdate(static_cast<CelestiaCore::InteractionPhase>(phase), timestamp, inputAge);
    }

    void CelestiaAppCore::CharEnter(int16_t input)
    {
        core->charEntered(static_cast<char>(input));
    }

    void CelestiaAppCore::CharEnter(int16_t input, int32_t modifiers)
    {
        core->charEntered(static_cast<char>(input), modifiers);
    }

    static int convert_key_code_to_celestia_key(int key)
    {
        int celestiaKey = -1;
        if (key >= static_cast<int>(Windows::System::VirtualKey::NumberPad0) && key <= static_cast<int>(Windows::System::VirtualKey::NumberPad9))
            celestiaKey = CelestiaCore::Key_NumPad0 + (key - static_cast<int>(Windows::System::VirtualKey::NumberPad0));
        else if (key >= static_cast<int>(Windows::System::VirtualKey::F1) && key <= static_cast<int>(Windows::System::VirtualKey::F12))
            celestiaKey = CelestiaCore::Key_F1 + (key - static_cast<int>(Windows::System::VirtualKey::F1));
        else if (key >= static_cast<int>(Windows::System::VirtualKey::A) && key <= static_cast<int>(Windows::System::VirtualKey::Z))
            celestiaKey = 'A' + (key - static_cast<int>(Windows::System::VirtualKey::A));
        else
            switch (key)
            {
            case static_cast<int>(Windows::System::VirtualKey::Up):
                celestiaKey = CelestiaCore::Key_Up;
                break;
            case static_cast<int>(Windows::System::VirtualKey::Down):
                celestiaKey = CelestiaCore::Key_Down;
                break;
            case static_cast<int>(Windows::System::VirtualKey::Left):
                celestiaKey = CelestiaCore::Key_Left;
                break;
            case static_cast<int>(Windows::System::VirtualKey::Right):
                celestiaKey = CelestiaCore::Key_Right;
                break;
            case static_cast<int>(Windows::System::VirtualKey::PageUp):
                celestiaKey = CelestiaCore::Key_PageUp;
                break;
            case static_cast<int>(Windows::System::VirtualKey::PageDown):
                celestiaKey = CelestiaCore::Key_PageDown;
                break;
            case static_cast<int>(Windows::System::VirtualKey::Home):
                celestiaKey = CelestiaCore::Key_Home;
                break;
            case static_cast<int>(Windows::System::VirtualKey::End):
                celestiaKey = CelestiaCore::Key_End;
                break;
            case static_cast<int>(Windows::System::VirtualKey::Insert):
                celestiaKey = CelestiaCore::Key_Insert;
                break;
            case static_cast<int>(Windows::System::VirtualKey::Back):
                celestiaKey = celestiaKey;
                break;
            case static_cast<int>(Windows::System::VirtualKey::Delete):
                celestiaKey = 127;
                break;
            default:
                break;
            }

        return celestiaKey;
    }

    void CelestiaAppCore::KeyUp(int32_t key, int32_t modifiers)
    {
        int celestiaKey = convert_key_code_to_celestia_key(key);
        if (celestiaKey < 0) return;
        core->keyUp(celestiaKey, modifiers);
    }

    void CelestiaAppCore::KeyDown(int32_t key, int32_t modifiers)
    {
        int celestiaKey = convert_key_code_to_celestia_key(key);
        if (celestiaKey < 0) return;
        core->keyDown(celestiaKey, modifiers);
    }

    void CelestiaAppCore::JoystickButtonDown(CelestiaComponent::CelestiaJoystickButton button)
    {
        core->joystickButton(static_cast<int>(button), true);
    }

    void CelestiaAppCore::JoystickButtonUp(CelestiaComponent::CelestiaJoystickButton button)
    {
        core->joystickButton(static_cast<int>(button), false);
    }

    void CelestiaAppCore::JoystickAxis(CelestiaComponent::CelestiaJoystickAxis axis, float amount)
    {
        core->joystickAxis(static_cast<CelestiaCore::JoyAxis>(axis), amount);
    }

    void CelestiaAppCore::Perform(CelestiaComponent::CelestiaAction action)
    {
        if (core->getTextEnterMode() != celestia::Hud::TextEnterMode::Normal)
            core->setTextEnterMode(celestia::Hud::TextEnterMode::Normal);

        core->charEntered(static_cast<char>(action));
    }

    void CelestiaAppCore::SetHudFont(hstring const& fontPath, int32_t collectionIndex, int32_t fontSize)
    {
        core->setHudFont(to_string(fontPath), collectionIndex, fontSize);
    }

    void CelestiaAppCore::SetHudTitleFont(hstring const& fontPath, int32_t collectionIndex, int32_t fontSize)
    {
        core->setHudTitleFont(to_string(fontPath), collectionIndex, fontSize);
    }

    void CelestiaAppCore::SetRenderFont(hstring const& fontPath, int32_t collectionIndex, int32_t fontSize, CelestiaComponent::CelestiaFontStyle fontStyle)
    {
        core->setRendererFont(to_string(fontPath), collectionIndex, fontSize, static_cast<Renderer::FontStyle>(fontStyle));
    }

    void CelestiaAppCore::RunScript(hstring const& path)
    {
        RunScript(path, CelestiaComponent::CelestiaScriptRunMode::Default);
    }

    void CelestiaAppCore::RunScript(hstring const& path, CelestiaComponent::CelestiaScriptRunMode mode)
    {
        core->runScript(to_string(path), static_cast<CelestiaCore::ScriptRunMode>(mode));
    }

    void CelestiaAppCore::RunDemo()
    {
        const auto& demoScriptFile = core->getConfig()->paths.demoScriptFile;
        if (!demoScriptFile.empty())
        {
            core->runScript(demoScriptFile);
        }
    }

    void CelestiaAppCore::GoToURL(hstring const& url)
    {
        core->goToUrl(to_string(url));
    }

    bool CelestiaAppCore::SaveScreenshot(hstring const& filePath)
    {
        return core->saveScreenShot(to_string(filePath), ContentType::PNG);
    }

    com_array<CelestiaComponent::CelestiaDestination> CelestiaAppCore::Destinations()
    {
        auto destinations = core->getDestinations();
        std::vector<CelestiaComponent::CelestiaDestination> vector;
        for (const auto& destination : destinations)
        {
            vector.emplace_back(make<implementation::CelestiaDestination>(&destination));
        }
        return com_array(vector);
    }

    CelestiaComponent::CelestiaSimulation CelestiaAppCore::Simulation()
    {
        if (sim == nullptr)
            sim = make<implementation::CelestiaSimulation>(core->getSimulation());
        return sim;
    }

    hstring CelestiaAppCore::CurrentURL()
    {
        return to_hstring(celestia::CelestiaState::capture(*core).createURL());
    }

    hstring CelestiaAppCore::RenderInfo()
    {
        return to_hstring(Helper::getRenderInfo(core->getRenderer()));
    }

    int64_t CelestiaAppCore::Pointer()
    {
        return reinterpret_cast<int64_t>(core);
    }

    int32_t CelestiaAppCore::ApiVersion()
    {
        return CelestiaCore::apiVersion();
    }

    void CelestiaAppCore::InitGL()
    {
        celestia::gl::expandRGB8ToRGBA8 = true;
        celestia::gl::expandLuminanceToRGBA8 = true;
        celestia::gl::init();
    }

    hstring CelestiaAppCore::Language()
    {
#ifdef ENABLE_NLS
        const char* lang = dgettext("celestia", "LANGUAGE");
        if (std::string_view(lang) == "LANGUAGE")
            return L"en";
        return to_hstring(lang);
#else
        return L"en";
#endif
    }

    void CelestiaAppCore::SetLocaleDirectory(hstring const& localeDirectory, hstring const& locale)
    {
        hstring uloc = locale;
        bool shouldAppendCountryCode = false;
        UErrorCode status = U_ZERO_ERROR;
        if (uloc == L"zh_CN")
        {
            uloc = L"zh_Hans";
            shouldAppendCountryCode = true;
        }
        else if (uloc == L"zh_TW")
        {
            uloc = L"zh_Hant";
            shouldAppendCountryCode = true;
        }
        else
        {
            shouldAppendCountryCode = std::wstring(uloc).find(L'_') == std::wstring::npos;
        }
        if (shouldAppendCountryCode)
        {
            Windows::Globalization::GeographicRegion region;
            hstring code = region.CodeTwoLetter();
            if (code.size() == 2 && code != L"ZZ")
            {
                auto fullLoc = fmt::format("{}_{}", to_string(uloc), to_string(code));
                uloc_setDefault(fullLoc.c_str(), &status);
            }
            else
            {
                uloc_setDefault(to_string(locale).c_str(), &status);
            }
        }
        else
        {
            uloc_setDefault(to_string(locale).c_str(), &status);
        }
#ifdef ENABLE_NLS
        _wputenv_s(L"LANG", locale.c_str());
        wbindtextdomain("celestia", localeDirectory.c_str());
        bind_textdomain_codeset("celestia", "UTF-8");
        wbindtextdomain("celestia-data", localeDirectory.c_str());
        bind_textdomain_codeset("celestia-data", "UTF-8");
        wbindtextdomain("celestia_ui", localeDirectory.c_str());
        bind_textdomain_codeset("celestia_ui", "UTF-8");
        textdomain("celestia");
#endif
    }

    void CelestiaAppCore::SetUpLocale()
    {
#ifdef ENABLE_NLS
        static bool isLocaleSet = false;
        if (isLocaleSet)
            return;

        isLocaleSet = true;
        CelestiaCore::initLocale();
#endif
    }

    hstring CelestiaAppCore::LocalizedString(hstring const& original, hstring const& domain)
    {
#ifdef ENABLE_NLS
        if (original.empty())
            return original;
        return to_hstring(dgettext(to_string(domain).c_str(), to_string(original).c_str()));
#else
        return original;
#endif
    }

    hstring CelestiaAppCore::LocalizedString(hstring const& original, hstring const& context, hstring const& domain)
    {
#ifdef ENABLE_NLS
        if (original.empty())
            return original;
        std::string auxStr = fmt::format("{}\004{}", to_string(context), to_string(original));
        const char *aux = auxStr.c_str();
        const char *translation = dgettext(to_string(domain).c_str(), aux);
        return translation == aux ? original : to_hstring(translation);
#else
        return original;
#endif
    }

    com_array<CelestiaComponent::CelestiaScript> CelestiaAppCore::ReadScripts(hstring const& directory, bool deepScan)
    {
        auto results = ScanScriptsDirectory(to_string(directory), deepScan ? true : false);
        std::vector<CelestiaComponent::CelestiaScript> vector;
        for (const auto &result : results)
        {
            vector.emplace_back(make<implementation::CelestiaScript>(result));
        }
        return com_array(vector);
    }


    static uint64_t bit_mask_value_update(bool value, uint64_t bit, uint64_t set)
    {
        uint64_t result = value ? ((bit & set) ? set : (set | bit)) : ((bit & set) ? (set ^ bit) : set);
        return result;
    }

#define RENDERMETHODS(flag) \
bool CelestiaAppCore::Show##flag() \
{ \
    return celestia::util::is_set(core->getRenderer()->getRenderFlags(), RenderFlags::Show##flag); \
} \
void CelestiaAppCore::Show##flag(bool value) \
{ \
    auto flags = core->getRenderer()->getRenderFlags(); \
    celestia::util::set_or_unset(flags, RenderFlags::Show##flag, value); \
    core->getRenderer()->setRenderFlags(flags); \
} \

    RENDERMETHODS(Stars)
    RENDERMETHODS(Planets)
    RENDERMETHODS(DwarfPlanets)
    RENDERMETHODS(Moons)
    RENDERMETHODS(MinorMoons)
    RENDERMETHODS(Asteroids)
    RENDERMETHODS(Comets)
    RENDERMETHODS(Spacecrafts)
    RENDERMETHODS(Galaxies)
    RENDERMETHODS(Globulars)
    RENDERMETHODS(Nebulae)
    RENDERMETHODS(OpenClusters)
    RENDERMETHODS(Diagrams)
    RENDERMETHODS(Boundaries)
    RENDERMETHODS(CloudMaps)
    RENDERMETHODS(NightMaps)
    RENDERMETHODS(Atmospheres)
    RENDERMETHODS(CometTails)
    RENDERMETHODS(PlanetRings)
    RENDERMETHODS(Markers)
    RENDERMETHODS(Orbits)
    RENDERMETHODS(FadingOrbits)
    RENDERMETHODS(Ecliptic)
    RENDERMETHODS(PartialTrajectories)
    RENDERMETHODS(SmoothLines)
    RENDERMETHODS(EclipseShadows)
    RENDERMETHODS(RingShadows)
    RENDERMETHODS(CloudShadows)
    RENDERMETHODS(AutoMag)
    RENDERMETHODS(CelestialSphere)
    RENDERMETHODS(EclipticGrid)
    RENDERMETHODS(HorizonGrid)
    RENDERMETHODS(GalacticGrid)

#define LABELMETHODS(flag) \
bool CelestiaAppCore::Show##flag##Labels() \
{ \
    return celestia::util::is_set(core->getRenderer()->getLabelMode(), RenderLabels::flag##Labels); \
} \
void CelestiaAppCore::Show##flag##Labels(bool value) \
{ \
    auto flags = core->getRenderer()->getLabelMode(); \
    celestia::util::set_or_unset(flags, RenderLabels::flag##Labels, value); \
    core->getRenderer()->setLabelMode(flags); \
}
    LABELMETHODS(Star)
    LABELMETHODS(Planet)
    LABELMETHODS(Moon)
    LABELMETHODS(Constellation)
    LABELMETHODS(Galaxy)
    LABELMETHODS(Globular)
    LABELMETHODS(Nebula)
    LABELMETHODS(OpenCluster)
    LABELMETHODS(Asteroid)
    LABELMETHODS(Spacecraft)
    LABELMETHODS(Location)
    LABELMETHODS(Comet)
    LABELMETHODS(DwarfPlanet)
    LABELMETHODS(MinorMoon)
    LABELMETHODS(I18nConstellation)


    bool CelestiaAppCore::ShowLatinConstellationLabels()
    {
        return !ShowI18nConstellationLabels();
    }

    void CelestiaAppCore::ShowLatinConstellationLabels(bool showLatinConstellationLabels)
    {
        ShowI18nConstellationLabels(!showLatinConstellationLabels);
    }

#define ORBITMETHODS(flag) \
bool CelestiaAppCore::Show##flag##Orbits() \
{ \
    return celestia::util::is_set(core->getRenderer()->getOrbitMask(), BodyClassification::flag); \
} \
void CelestiaAppCore::Show##flag##Orbits(bool value) \
{ \
    auto flags = core->getRenderer()->getOrbitMask(); \
    celestia::util::set_or_unset(flags, BodyClassification::flag, value); \
    core->getRenderer()->setOrbitMask(flags); \
}

    ORBITMETHODS(Planet)
    ORBITMETHODS(Moon)
    ORBITMETHODS(Asteroid)
    ORBITMETHODS(Spacecraft)
    ORBITMETHODS(Comet)
    ORBITMETHODS(Stellar)
    ORBITMETHODS(DwarfPlanet)
    ORBITMETHODS(MinorMoon)

#define FEATUREMETHODS(flag) \
bool CelestiaAppCore::Show##flag##Labels() \
{ \
    return (core->getSimulation()->getObserver().getLocationFilter() & Location::flag) != 0; \
} \
void CelestiaAppCore::Show##flag##Labels(bool value) \
{ \
    core->getSimulation()->getObserver().setLocationFilter(bit_mask_value_update(value, Location::flag, core->getSimulation()->getObserver().getLocationFilter())); \
}
    FEATUREMETHODS(City)
    FEATUREMETHODS(Observatory)
    FEATUREMETHODS(LandingSite)
    FEATUREMETHODS(Crater)
    FEATUREMETHODS(Vallis)
    FEATUREMETHODS(Mons)
    FEATUREMETHODS(Planum)
    FEATUREMETHODS(Chasma)
    FEATUREMETHODS(Patera)
    FEATUREMETHODS(Mare)
    FEATUREMETHODS(Rupes)
    FEATUREMETHODS(Tessera)
    FEATUREMETHODS(Regio)
    FEATUREMETHODS(Chaos)
    FEATUREMETHODS(Terra)
    FEATUREMETHODS(Astrum)
    FEATUREMETHODS(Corona)
    FEATUREMETHODS(Dorsum)
    FEATUREMETHODS(Fossa)
    FEATUREMETHODS(Catena)
    FEATUREMETHODS(Mensa)
    FEATUREMETHODS(Rima)
    FEATUREMETHODS(Undae)
    FEATUREMETHODS(Tholus)
    FEATUREMETHODS(Reticulum)
    FEATUREMETHODS(Planitia)
    FEATUREMETHODS(Linea)
    FEATUREMETHODS(Fluctus)
    FEATUREMETHODS(Farrum)
    FEATUREMETHODS(EruptiveCenter)
    FEATUREMETHODS(Insula)
    FEATUREMETHODS(Albedo)
    FEATUREMETHODS(Arcus)
    FEATUREMETHODS(Cavus)
    FEATUREMETHODS(Colles)
    FEATUREMETHODS(Facula)
    FEATUREMETHODS(Flexus)
    FEATUREMETHODS(Flumen)
    FEATUREMETHODS(Fretum)
    FEATUREMETHODS(Labes)
    FEATUREMETHODS(Labyrinthus)
    FEATUREMETHODS(Lacuna)
    FEATUREMETHODS(Lacus)
    FEATUREMETHODS(LargeRinged)
    FEATUREMETHODS(Lobus)
    FEATUREMETHODS(Lingula)
    FEATUREMETHODS(Macula)
    FEATUREMETHODS(Oceanus)
    FEATUREMETHODS(Palus)
    FEATUREMETHODS(Plume)
    FEATUREMETHODS(Promontorium)
    FEATUREMETHODS(Satellite)
    FEATUREMETHODS(Scopulus)
    FEATUREMETHODS(Serpens)
    FEATUREMETHODS(Sinus)
    FEATUREMETHODS(Sulcus)
    FEATUREMETHODS(Vastitas)
    FEATUREMETHODS(Virga)
    FEATUREMETHODS(Saxum)
    FEATUREMETHODS(Collum)
    FEATUREMETHODS(Cosmodrome)
    FEATUREMETHODS(Ring)
    FEATUREMETHODS(Other)

#define INTERACTIONMETHODS(flag) \
bool CelestiaAppCore::Enable##flag() \
{ \
    return celestia::util::is_set(core->getInteractionFlags(), CelestiaCore::InteractionFlags::flag); \
} \
void CelestiaAppCore::Enable##flag(bool value) \
{ \
    auto flags = core->getInteractionFlags(); \
    celestia::util::set_or_unset(flags, CelestiaCore::InteractionFlags::flag, value); \
    core->setInteractionFlags(flags); \
}

    INTERACTIONMETHODS(ReverseWheel)
    INTERACTIONMETHODS(RayBasedDragging)
    INTERACTIONMETHODS(FocusZooming)
    INTERACTIONMETHODS(InteractionInertia)

#define OBSERVERMETHODS(flag) \
bool CelestiaAppCore::Enable##flag() \
{ \
    return celestia::util::is_set(core->getObserverFlags(), celestia::engine::ObserverFlags::flag); \
} \
void CelestiaAppCore::Enable##flag(bool value) \
{ \
    auto flags = core->getObserverFlags(); \
    celestia::util::set_or_unset(flags, celestia::engine::ObserverFlags::flag, value); \
    core->setObserverFlags(flags); \
}

    OBSERVERMETHODS(AlignCameraToSurfaceOnLand)

    int32_t CelestiaAppCore::Resolution()
    {
        return static_cast<int32_t>(core->getRenderer()->getResolution());
    }

    void CelestiaAppCore::Resolution(int32_t resolution)
    {
        core->getRenderer()->setResolution(static_cast<celestia::engine::TextureResolution>(resolution));
    }

    int32_t CelestiaAppCore::AtmosphereSegmentCount()
    {
        return static_cast<int32_t>(core->getRenderer()->getAtmosphereSegmentCount());
    }

    void CelestiaAppCore::AtmosphereSegmentCount(int32_t count)
    {
        core->getRenderer()->setAtmosphereSegmentCount(static_cast<unsigned int>(std::clamp(count, 1, 16)));
    }

    int32_t CelestiaAppCore::CloudSegmentCount()
    {
        return static_cast<int32_t>(core->getRenderer()->getCloudSegmentCount());
    }

    void CelestiaAppCore::CloudSegmentCount(int32_t count)
    {
        core->getRenderer()->setCloudSegmentCount(static_cast<unsigned int>(std::clamp(count, 1, 16)));
    }

    int32_t CelestiaAppCore::StarStyle()
    {
        return static_cast<int32_t>(core->getRenderer()->getStarStyle());
    }

    void CelestiaAppCore::StarStyle(int32_t starStyle)
    {
        core->getRenderer()->setStarStyle(static_cast<::StarStyle>(starStyle));
    }

    int32_t CelestiaAppCore::StarColors()
    {
        return static_cast<int32_t>(core->getRenderer()->getStarColorTable());
    }

    void CelestiaAppCore::StarColors(int32_t starColors)
    {
        core->getRenderer()->setStarColorTable(static_cast<ColorTableType>(starColors));
    }

    int32_t CelestiaAppCore::HudDetail()
    {
        return core->getHudDetail();
    }

    void CelestiaAppCore::HudDetail(int32_t hudDetail)
    {
        core->setHudDetail(hudDetail);
    }

    int32_t CelestiaAppCore::DateFormat()
    {
        return static_cast<int32_t>(core->getDateFormat());
    }

    void CelestiaAppCore::DateFormat(int32_t dateFormat)
    {
        core->setDateFormat(static_cast<celestia::astro::Date::Format>(dateFormat));
    }

    float CelestiaAppCore::AmbientLightLevel()
    {
        return core->getRenderer()->getAmbientLightLevel();
    }

    void CelestiaAppCore::AmbientLightLevel(float ambientLightLevel)
    {
        core->getRenderer()->setAmbientLightLevel(ambientLightLevel);
    }

    float CelestiaAppCore::FaintestVisible()
    {
        if (!celestia::util::is_set(core->getRenderer()->getRenderFlags(), RenderFlags::ShowAutoMag))
        {
            return core->getSimulation()->getFaintestVisible();
        }
        else
        {
            return core->getRenderer()->getFaintestAM45deg();
        }
    }

    void CelestiaAppCore::FaintestVisible(float faintestVisible)
    {
        if (!celestia::util::is_set(core->getRenderer()->getRenderFlags(), RenderFlags::ShowAutoMag))
        {
            core->setFaintest(faintestVisible);
        }
        else
        {
            core->getRenderer()->setFaintestAM45deg(faintestVisible);
            core->setFaintestAutoMag();
        }
    }

    float CelestiaAppCore::GalaxyBrightness()
    {
        return Galaxy::getLightGain();
    }

    void CelestiaAppCore::GalaxyBrightness(float galaxyBrightness)
    {
        Galaxy::setLightGain(galaxyBrightness);
    }

    float CelestiaAppCore::MinimumFeatureSize()
    {
        return core->getRenderer()->getMinimumFeatureSize();
    }

    void CelestiaAppCore::MinimumFeatureSize(float minimumFeatureSize)
    {
        core->getRenderer()->setMinimumFeatureSize(minimumFeatureSize);
    }

    float CelestiaAppCore::DistanceLimit()
    {
        return core->getRenderer()->getDistanceLimit();
    }

    void CelestiaAppCore::DistanceLimit(float distanceLimit)
    {
        core->getRenderer()->setDistanceLimit(distanceLimit);
    }

    float CelestiaAppCore::TintSaturation()
    {
        return core->getRenderer()->getTintSaturation();
    }

    void CelestiaAppCore::TintSaturation(float tintSaturation)
    {
        core->getRenderer()->setTintSaturation(tintSaturation);
    }

    float CelestiaAppCore::StarPointRadius()
    {
        return core->getRenderer()->getStarPointRadius();
    }

    void CelestiaAppCore::StarPointRadius(float starPointRadius)
    {
        core->getRenderer()->setStarPointRadius(starPointRadius);
    }

    float CelestiaAppCore::StarOptimization()
    {
        return core->getRenderer()->getStarOptimization();
    }

    void CelestiaAppCore::StarOptimization(float starOptimization)
    {
        core->getRenderer()->setStarOptimization(starOptimization);
    }

    float CelestiaAppCore::StarMaxIrradiance()
    {
        return core->getRenderer()->getStarMaxIrradiance();
    }

    void CelestiaAppCore::StarMaxIrradiance(float starMaxIrradiance)
    {
        core->getRenderer()->setStarMaxIrradiance(starMaxIrradiance);
    }

    float CelestiaAppCore::StarDimClipFactor()
    {
        return core->getRenderer()->getStarDimClipFactor();
    }

    void CelestiaAppCore::StarDimClipFactor(float starDimClipFactor)
    {
        core->getRenderer()->setStarDimClipFactor(starDimClipFactor);
    }

    float CelestiaAppCore::StarExposure()
    {
        return core->getRenderer()->getStarExposure();
    }

    void CelestiaAppCore::StarExposure(float starExposure)
    {
        core->getRenderer()->setStarExposure(starExposure);
    }

    bool CelestiaAppCore::SupportsBloom()
    {
        return core->getRenderer()->supportsBloom();
    }

    float CelestiaAppCore::BloomStrength()
    {
        return core->getRenderer()->getBloomStrength();
    }

    void CelestiaAppCore::BloomStrength(float strength)
    {
        core->getRenderer()->setBloomStrength(strength);
    }

    float CelestiaAppCore::BloomRadius()
    {
        return core->getRenderer()->getBloomRadius();
    }

    void CelestiaAppCore::BloomRadius(float radius)
    {
        core->getRenderer()->setBloomRadius(radius);
    }

    bool CelestiaAppCore::DiffractionSpikes()
    {
        return core->getRenderer()->getDiffractionSpikes();
    }

    void CelestiaAppCore::DiffractionSpikes(bool enabled)
    {
        core->getRenderer()->setDiffractionSpikes(enabled);
    }

    bool CelestiaAppCore::LensFlare()
    {
        return core->getRenderer()->getLensFlare();
    }

    void CelestiaAppCore::LensFlare(bool enabled)
    {
        core->getRenderer()->setLensFlare(enabled);
    }

    int32_t CelestiaAppCore::ExposureMode()
    {
        return static_cast<int32_t>(core->getRenderer()->getExposureMode());
    }

    void CelestiaAppCore::ExposureMode(int32_t mode)
    {
        core->getRenderer()->setExposureMode(static_cast<::ExposureMode>(mode));
    }

    float CelestiaAppCore::CameraExposureEV()
    {
        return std::log2(core->getRenderer()->getCameraExposure());
    }

    void CelestiaAppCore::CameraExposureEV(float ev)
    {
        core->getRenderer()->setCameraExposure(std::exp2(ev));
    }

    float CelestiaAppCore::AutoExposureCompensation()
    {
        return core->getRenderer()->getAutoExposureCompensation();
    }

    void CelestiaAppCore::AutoExposureCompensation(float ev)
    {
        core->getRenderer()->setAutoExposureCompensation(ev);
    }

    int32_t CelestiaAppCore::AutoExposureMeteringRate()
    {
        return core->getRenderer()->getAutoExposureMeteringRate();
    }

    void CelestiaAppCore::AutoExposureMeteringRate(int32_t hz)
    {
        core->getRenderer()->setAutoExposureMeteringRate(hz);
    }

    int32_t CelestiaAppCore::ToneMapping()
    {
        return static_cast<int32_t>(core->getRenderer()->getToneMappingMode());
    }

    void CelestiaAppCore::ToneMapping(int32_t toneMapping)
    {
        core->getRenderer()->setToneMappingMode(static_cast<ToneMappingMode>(toneMapping));
    }

    bool CelestiaAppCore::TransparentBackground()
    {
        return core->getRenderer()->getTransparentBackground();
    }

    void CelestiaAppCore::TransparentBackground(bool enabled)
    {
        core->getRenderer()->setTransparentBackground(enabled);
    }

    bool CelestiaAppCore::SceneMSAA()
    {
        return core->getSceneMSAASamples() > 1;
    }

    void CelestiaAppCore::SceneMSAA(bool enabled)
    {
        core->setSceneMSAASamples(enabled ? 4u : 1u);
    }

    float CelestiaAppCore::Exposure()
    {
        return core->getRenderer()->getToneMappingExposure();
    }

    void CelestiaAppCore::Exposure(float exposure)
    {
        core->getRenderer()->setToneMappingExposure(exposure);
    }

    bool CelestiaAppCore::ShowBodyAxes()
    {
        return core->referenceMarkEnabled("body axes");
    }

    void CelestiaAppCore::ShowBodyAxes(bool showBodyAxes)
    {
        core->toggleReferenceMark("body axes");
    }

    bool CelestiaAppCore::ShowFrameAxes()
    {
        return core->referenceMarkEnabled("frame axes");
    }

    void CelestiaAppCore::ShowFrameAxes(bool showFrameAxes)
    {
        core->toggleReferenceMark("frame axes");
    }

    bool CelestiaAppCore::ShowSunDirection()
    {
        return core->referenceMarkEnabled("sun direction");
    }

    void CelestiaAppCore::ShowSunDirection(bool showSunDirection)
    {
        core->toggleReferenceMark("sun direction");
    }

    bool CelestiaAppCore::ShowVelocityVector()
    {
        return core->referenceMarkEnabled("velocity vector");
    }

    void CelestiaAppCore::ShowVelocityVector(bool showVelocityVector)
    {
        core->toggleReferenceMark("velocity vector");
    }

    bool CelestiaAppCore::ShowPlanetographicGrid()
    {
        return core->referenceMarkEnabled("planetographic grid");
    }

    void CelestiaAppCore::ShowPlanetographicGrid(bool showPlanetographicGrid)
    {
        core->toggleReferenceMark("planetographic grid");
    }

    bool CelestiaAppCore::ShowTerminator()
    {
        return core->referenceMarkEnabled("terminator");
    }

    void CelestiaAppCore::ShowTerminator(bool showTerminator)
    {
        core->toggleReferenceMark("terminator");
    }

    int32_t CelestiaAppCore::TimeZone()
    {
        return core->getTimeZoneBias() == 0 ? 1 : 0;
    }

    void CelestiaAppCore::TimeZone(int32_t timeZone)
    {
        core->setTimeZoneBias(0 == timeZone ? 1 : 0);
    }

    int32_t CelestiaAppCore::MeasurementSystem()
    {
        return static_cast<int32_t>(core->getMeasurementSystem());
    }

    void CelestiaAppCore::MeasurementSystem(int32_t measurementSystem)
    {
        core->setMeasurementSystem(static_cast<celestia::MeasurementSystem>(measurementSystem));
    }

    int32_t CelestiaAppCore::TemperatureScale()
    {
        return static_cast<int32_t>(core->getTemperatureScale());
    }

    void CelestiaAppCore::TemperatureScale(int32_t temperatureScale)
    {
        core->setTemperatureScale(static_cast<celestia::TemperatureScale>(temperatureScale));
    }

    int32_t CelestiaAppCore::ScriptSystemAccessPolicy()
    {
        return static_cast<int32_t>(core->getScriptSystemAccessPolicy());
    }

    void CelestiaAppCore::ScriptSystemAccessPolicy(int32_t scriptSystemAccessPolicy)
    {
        core->setScriptSystemAccessPolicy(static_cast<CelestiaCore::ScriptSystemAccessPolicy>(scriptSystemAccessPolicy));
    }

    int32_t CelestiaAppCore::ScriptRunMode()
    {
        return static_cast<int32_t>(core->getScriptRunMode());
    }

    void CelestiaAppCore::ScriptRunMode(int32_t scriptRunMode)
    {
        core->setScriptRunMode(static_cast<CelestiaCore::ScriptRunMode>(scriptRunMode));
    }

    CelestiaComponent::CelestiaLayoutDirection CelestiaAppCore::LayoutDirection()
    {
        return static_cast<CelestiaComponent::CelestiaLayoutDirection>(core->getLayoutDirection());
    }

    void CelestiaAppCore::LayoutDirection(CelestiaComponent::CelestiaLayoutDirection layoutDirection)
    {
        core->setLayoutDirection(static_cast<celestia::LayoutDirection>(layoutDirection));
    }

    float CelestiaAppCore::PickTolerance()
    {
        return 1.0f;
    }

    void CelestiaAppCore::PickTolerance(float pickTolerance)
    {
        core->setPickTolerance(pickTolerance);
    }

    event_token CelestiaAppCore::ShowContextMenu(Windows::Foundation::EventHandler<CelestiaComponent::ShowContextMenuArgs> const& handler)
    {
        return showContextMenuEvent.add(handler);
    }

    void CelestiaAppCore::ShowContextMenu(event_token const& token)
    {
        showContextMenuEvent.remove(token);
    }

    event_token CelestiaAppCore::ChangeCursor(Windows::Foundation::EventHandler<CelestiaComponent::ChangeCursorArgs> const& handler)
    {
        return changeCursorEvent.add(handler);
    }

    void CelestiaAppCore::ChangeCursor(event_token const& token)
    {
        changeCursorEvent.remove(token);
    }

    event_token CelestiaAppCore::FatalError(Windows::Foundation::EventHandler<CelestiaComponent::FatalErrorArgs> const& handler)
    {
        return fatalErrorEvent.add(handler);
    }

    void CelestiaAppCore::FatalError(event_token const& token)
    {
        fatalErrorEvent.remove(token);
    }

    event_token CelestiaAppCore::SystemAccessRequest(Windows::Foundation::EventHandler<CelestiaComponent::SystemAccessRequestArgs> const& handler)
    {
        return systemAccessRequestEvent.add(handler);
    }

    void CelestiaAppCore::SystemAccessRequest(event_token const& token)
    {
        systemAccessRequestEvent.remove(token);
    }
}
