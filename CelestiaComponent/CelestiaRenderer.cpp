// CelestiaRenderer.cpp
//
// Copyright (C) 2025, Celestia Development Team
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.

#include "pch.h"
#include "CelestiaRenderer.h"
#if __has_include("CelestiaRenderer.g.cpp")
#include "CelestiaRenderer.g.cpp"
#endif
#if __has_include("DisplayInformation.g.cpp")
#include "DisplayInformation.g.cpp"
#endif

#include "CelestiaLogger.h"
#include <exception>
#include <fmt/format.h>

template<typename... Args>
static void CelestiaLog(fmt::format_string<Args...> fmt, Args&&... args)
{
    auto msg = fmt::format("[CelestiaRenderer] {}", fmt::format(fmt, std::forward<Args>(args)...));
    winrt::CelestiaComponent::CelestiaLogger::Log(winrt::to_hstring(msg));
}

#ifndef EGL_EGLEXT_PROTOTYPES
#define EGL_EGLEXT_PROTOTYPES
#endif

#include <EGL/eglext.h>
#include <EGL/eglplatform.h>
#include <GLES2/gl2.h>
#include <GLES2/gl2ext.h>

#if defined(_DEBUG)
static void GL_APIENTRY CelestiaKHRDebugCallback(GLenum source,
                                                 GLenum type,
                                                 GLuint id,
                                                 GLenum severity,
                                                 GLsizei length,
                                                 const GLchar *message,
                                                 const void *userParam)
{
    const char *sourceStr;
    switch (source)
    {
        case GL_DEBUG_SOURCE_API_KHR:             sourceStr = "API"; break;
        case GL_DEBUG_SOURCE_WINDOW_SYSTEM_KHR:   sourceStr = "WINDOW_SYSTEM"; break;
        case GL_DEBUG_SOURCE_SHADER_COMPILER_KHR: sourceStr = "SHADER_COMPILER"; break;
        case GL_DEBUG_SOURCE_THIRD_PARTY_KHR:     sourceStr = "THIRD_PARTY"; break;
        case GL_DEBUG_SOURCE_APPLICATION_KHR:     sourceStr = "APPLICATION"; break;
        case GL_DEBUG_SOURCE_OTHER_KHR:           sourceStr = "OTHER"; break;
        default:                                  sourceStr = "UNKNOWN"; break;
    }
    const char *typeStr;
    switch (type)
    {
        case GL_DEBUG_TYPE_ERROR_KHR:               typeStr = "ERROR"; break;
        case GL_DEBUG_TYPE_DEPRECATED_BEHAVIOR_KHR: typeStr = "DEPRECATED"; break;
        case GL_DEBUG_TYPE_UNDEFINED_BEHAVIOR_KHR:  typeStr = "UNDEFINED"; break;
        case GL_DEBUG_TYPE_PORTABILITY_KHR:         typeStr = "PORTABILITY"; break;
        case GL_DEBUG_TYPE_PERFORMANCE_KHR:         typeStr = "PERFORMANCE"; break;
        case GL_DEBUG_TYPE_MARKER_KHR:              typeStr = "MARKER"; break;
        case GL_DEBUG_TYPE_PUSH_GROUP_KHR:          typeStr = "PUSH_GROUP"; break;
        case GL_DEBUG_TYPE_POP_GROUP_KHR:           typeStr = "POP_GROUP"; break;
        case GL_DEBUG_TYPE_OTHER_KHR:               typeStr = "OTHER"; break;
        default:                                    typeStr = "UNKNOWN"; break;
    }
    const char *severityStr;
    switch (severity)
    {
        case GL_DEBUG_SEVERITY_HIGH_KHR:         severityStr = "HIGH"; break;
        case GL_DEBUG_SEVERITY_MEDIUM_KHR:       severityStr = "MEDIUM"; break;
        case GL_DEBUG_SEVERITY_LOW_KHR:          severityStr = "LOW"; break;
        case GL_DEBUG_SEVERITY_NOTIFICATION_KHR: severityStr = "NOTIFICATION"; break;
        default:                                 severityStr = "UNKNOWN"; break;
    }
    fmt::print("[GL_KHR_debug] source={} type={} id={} severity={}: {}\n",
               sourceStr, typeStr, id, severityStr,
               std::string_view(message, static_cast<size_t>(length)));
}
#endif

static const wchar_t EGLNativeWindowTypeProperty[] = L"EGLNativeWindowTypeProperty";
static const wchar_t EGLRenderResolutionScaleProperty[] = L"EGLRenderResolutionScaleProperty";

#define EGL_PLATFORM_ANGLE_ANGLE 0x3202
#define EGL_PLATFORM_ANGLE_TYPE_ANGLE 0x3203
#define EGL_PLATFORM_ANGLE_MAX_VERSION_MAJOR_ANGLE 0x3204
#define EGL_PLATFORM_ANGLE_MAX_VERSION_MINOR_ANGLE 0x3205
#define EGL_PLATFORM_ANGLE_TYPE_DEFAULT_ANGLE 0x3206
#define EGL_PLATFORM_ANGLE_DEBUG_LAYERS_ENABLED_ANGLE 0x3451
#define EGL_PLATFORM_ANGLE_TYPE_D3D9_ANGLE 0x3207
#define EGL_PLATFORM_ANGLE_TYPE_D3D11_ANGLE 0x3208
#define EGL_PLATFORM_ANGLE_DEVICE_TYPE_ANGLE 0x3209
#define EGL_PLATFORM_ANGLE_DEVICE_TYPE_HARDWARE_ANGLE 0x320A
#define EGL_PLATFORM_ANGLE_DEVICE_TYPE_WARP_ANGLE 0x320B
#define EGL_PLATFORM_ANGLE_DEVICE_TYPE_REFERENCE_ANGLE 0x320C
#define EGL_PLATFORM_ANGLE_ENABLE_AUTOMATIC_TRIM_ANGLE 0x320F
#define EGL_EXPERIMENTAL_PRESENT_PATH_ANGLE 0x33A4
#define EGL_EXPERIMENTAL_PRESENT_PATH_FAST_ANGLE 0x33A9
#define EGL_EXPERIMENTAL_PRESENT_PATH_COPY_ANGLE 0x33AA

using namespace std;

namespace winrt::CelestiaComponent::implementation
{
    DisplayInformation::DisplayInformation(int32_t maximumSwapInterval, int32_t minimumSwapInterval) :
        maximumSwapInterval(maximumSwapInterval),
        minimumSwapInterval(minimumSwapInterval)
    {
    }

    int32_t DisplayInformation::MaximumSwapInterval()
    {
        return maximumSwapInterval;
    }

    int32_t DisplayInformation::MinimumSwapInterval()
    {
        return minimumSwapInterval;
    }

    CelestiaRenderer::CelestiaRenderer(bool enableMultisample, int32_t swapInterval, CelestiaComponent::CelestiaRendererEngineStartedHandler const& engineStarted) :
        CelestiaRendererT<CelestiaRenderer>(),
        engineStarted(engineStarted),
        enableMultisample(enableMultisample),
        swapInterval(swapInterval)
    {
        InitializeCriticalSection(&msgCritSection);
        InitializeConditionVariable(&resumeCond);
    }

    bool CelestiaRenderer::Initialize(Microsoft::UI::Xaml::Controls::SwapChainPanel const& panel, float scale)
    {
        bool tryMultisample = enableMultisample;
        while (context == EGL_NO_CONTEXT)
        {
            CelestiaLog("Initializing context");
            config = nullptr;
            sampleCount = 0;

            const EGLint multisampleAttribs[] =
            {
                EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT,
                EGL_BLUE_SIZE, 8,
                EGL_GREEN_SIZE, 8,
                EGL_RED_SIZE, 8,
                EGL_ALPHA_SIZE, 8,
                EGL_DEPTH_SIZE, 16,
                EGL_SAMPLES, 4,
                EGL_SAMPLE_BUFFERS, 1,
                EGL_NONE
            };
            const EGLint attribs[] =
            {
                EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT,
                EGL_BLUE_SIZE, 8,
                EGL_GREEN_SIZE, 8,
                EGL_RED_SIZE, 8,
                EGL_ALPHA_SIZE, 8,
                EGL_DEPTH_SIZE, 16,
                EGL_NONE
            };

            // EGL_EXPERIMENTAL_PRESENT_PATH_FAST_ANGLE is incompatible with MSAA (requires direct backbuffer rendering).
            const EGLint defaultDisplayAttributes[] =
            {
                // These are the default display attributes, used to request ANGLE's D3D11 renderer.
                // eglInitialize will only succeed with these attributes if the hardware supports D3D11 Feature Level 10_0+.
                EGL_PLATFORM_ANGLE_TYPE_ANGLE, EGL_PLATFORM_ANGLE_TYPE_D3D11_ANGLE,

                // EGL.PLATFORM_ANGLE_ENABLE_AUTOMATIC_TRIM_ANGLE is an option that enables ANGLE to automatically call
                // the IDXGIDevice3::Trim method on behalf of the application when it gets suspended.
                // Calling IDXGIDevice3::Trim when an application is suspended is a Windows Store application certification requirement.
                EGL_PLATFORM_ANGLE_ENABLE_AUTOMATIC_TRIM_ANGLE, EGL_TRUE,
                // Use fast present path https://github.com/microsoft/angle/wiki/Getting-Good-Performance-From-ANGLE#--use-the-fast-present-path-aka-render-to-backbuffer-flags
                // Not used for MSAA path as it requires direct backbuffer rendering.
                EGL_EXPERIMENTAL_PRESENT_PATH_ANGLE, tryMultisample ? EGL_EXPERIMENTAL_PRESENT_PATH_COPY_ANGLE : EGL_EXPERIMENTAL_PRESENT_PATH_FAST_ANGLE,
                EGL_NONE,
            };

            const EGLint fl9_3DisplayAttributes[] =
            {
                // These can be used to request ANGLE's D3D11 renderer, with D3D11 Feature Level 9_3.
                // These attributes are used if the call to eglInitialize fails with the default display attributes.
                EGL_PLATFORM_ANGLE_TYPE_ANGLE, EGL_PLATFORM_ANGLE_TYPE_D3D11_ANGLE,
                EGL_PLATFORM_ANGLE_MAX_VERSION_MAJOR_ANGLE, 9,
                EGL_PLATFORM_ANGLE_MAX_VERSION_MINOR_ANGLE, 3,
                EGL_PLATFORM_ANGLE_ENABLE_AUTOMATIC_TRIM_ANGLE, EGL_TRUE,
                EGL_EXPERIMENTAL_PRESENT_PATH_ANGLE, tryMultisample ? EGL_EXPERIMENTAL_PRESENT_PATH_COPY_ANGLE : EGL_EXPERIMENTAL_PRESENT_PATH_FAST_ANGLE,
                EGL_NONE,
            };

            const EGLint warpDisplayAttributes[] =
            {
                // These attributes can be used to request D3D11 WARP.
                // They are used if eglInitialize fails with both the default display attributes and the 9_3 display attributes.
                EGL_PLATFORM_ANGLE_TYPE_ANGLE, EGL_PLATFORM_ANGLE_TYPE_D3D11_ANGLE,
                EGL_PLATFORM_ANGLE_DEVICE_TYPE_ANGLE, EGL_PLATFORM_ANGLE_DEVICE_TYPE_WARP_ANGLE,
                EGL_PLATFORM_ANGLE_ENABLE_AUTOMATIC_TRIM_ANGLE, EGL_TRUE,
                EGL_EXPERIMENTAL_PRESENT_PATH_ANGLE, tryMultisample ? EGL_EXPERIMENTAL_PRESENT_PATH_COPY_ANGLE : EGL_EXPERIMENTAL_PRESENT_PATH_FAST_ANGLE,
                EGL_NONE,
            };

            display = eglGetPlatformDisplayEXT(EGL_PLATFORM_ANGLE_ANGLE, EGL_DEFAULT_DISPLAY, defaultDisplayAttributes);
            if (display == EGL_NO_DISPLAY)
            {
                CelestiaLog("eglGetPlatformDisplayEXT() failed for D3D11 default, error {}", eglGetError());
                return false;
            }

            if (eglInitialize(display, nullptr, nullptr) == EGL_FALSE)
            {
                // This tries to initialize EGL to D3D11 Feature Level 9_3, if 10_0+ is unavailable (e.g. on some mobile devices).
                Destroy();
                display = eglGetPlatformDisplayEXT(EGL_PLATFORM_ANGLE_ANGLE, EGL_DEFAULT_DISPLAY,
                    fl9_3DisplayAttributes);
                if (display == EGL_NO_DISPLAY)
                {
                    CelestiaLog("eglGetPlatformDisplayEXT() failed for D3D11 FL9_3, error {}", eglGetError());
                    return false;
                }

                if (eglInitialize(display, nullptr, nullptr) == EGL_FALSE)
                {
                    Destroy();

                    // This initializes EGL to D3D11 Feature Level 11_0 on WARP, if 9_3+ is unavailable on the default GPU.
                    display = eglGetPlatformDisplayEXT(EGL_PLATFORM_ANGLE_ANGLE, EGL_DEFAULT_DISPLAY,
                        warpDisplayAttributes);
                    if (display == EGL_NO_DISPLAY)
                    {
                        CelestiaLog("eglGetPlatformDisplayEXT() failed for D3D11 WARP, error {}", eglGetError());
                        return false;
                    }

                    if (eglInitialize(display, nullptr, nullptr) == EGL_FALSE)
                    {
                        // If all of the calls to eglInitialize returned EGL.FALSE then an error has occurred.
                        Destroy();
                        CelestiaLog("eglInitialize() failed for all display types, error {}", eglGetError());
                        return false;
                    }
                }
            }

            const EGLint configCount = 64;
            EGLConfig configs[configCount];
            EGLint numConfigs;
            if (tryMultisample) {
                // Try to enable multisample but fallback if not available
                if (eglChooseConfig(display, multisampleAttribs, configs, configCount, &numConfigs))
                {
                    for (EGLint i = 0; i < numConfigs; ++i)
                    {
                        if (eglGetConfigAttrib(display, configs[i], EGL_NATIVE_VISUAL_ID, &format))
                        {
                            EGLint numSamples;
                            if (!eglGetConfigAttrib(display, configs[i], EGL_SAMPLES, &numSamples))
                            {
                                CelestiaLog("eglGetConfigAttrib() failed for multisample sample count {}, error {}", i, eglGetError());
                                continue;
                            }
                            if (numSamples > 1)
                            {
                                config = configs[i];
                                sampleCount = numSamples;
                                break;
                            }
                        }
                        else
                        {
                            CelestiaLog("eglGetConfigAttrib() failed for multisample config {}, error {}", i, eglGetError());
                        }
                    }
                }
                else
                {
                    CelestiaLog("eglChooseConfig() failed for multisample, error {}", eglGetError());
                }

                if (config == nullptr)
                {
                    CelestiaLog("No suitable multisample EGLConfig found; retrying with fast presentation");
                    if (!eglTerminate(display))
                    {
                        CelestiaLog("eglTerminate() failed before non-MSAA fallback, error {}", eglGetError());
                        Destroy();
                        return false;
                    }
                    display = EGL_NO_DISPLAY;
                    tryMultisample = false;
                    continue;
                }
            }

            if (config == nullptr)
            {
                if (!eglChooseConfig(display, attribs, configs, configCount, &numConfigs))
                {
                    CelestiaLog("eglChooseConfig() failed, error {}", eglGetError());
                    Destroy();
                    return false;
                }

                for (EGLint i = 0; i < numConfigs; ++i)
                {
                    if (eglGetConfigAttrib(display, configs[i], EGL_NATIVE_VISUAL_ID, &format))
                    {
                        config = configs[i];
                        break;
                    }
                    else
                    {
                        CelestiaLog("eglGetConfigAttrib() failed for config {}, error {}", i, eglGetError());
                    }
                }
            }

            if (config == nullptr)
            {
                CelestiaLog("No suitable EGLConfig found");
                Destroy();
                return false;
            }

            const EGLint contextAttributes[] =
            {
                    EGL_CONTEXT_CLIENT_VERSION, 3,
#if defined(_DEBUG)
                    EGL_CONTEXT_FLAGS_KHR, EGL_CONTEXT_OPENGL_DEBUG_BIT_KHR,
#endif
                    EGL_NONE
            };

            if (!(context = eglCreateContext(display, config, nullptr, contextAttributes)))
            {
                CelestiaLog("eglCreateContext() returned error {}", eglGetError());
                Destroy();
                return false;
            }
        }

        if (surface != EGL_NO_SURFACE)
        {
            eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
            eglDestroySurface(display, surface);
            surface = EGL_NO_SURFACE;
        }

        if (panel)
        {
            auto surfaceFailed = [this](const char* operation)
            {
                const auto error = eglGetError();
                CelestiaLog("{}() returned error {}", operation, error);
                stopRequested = true;
                renderingFailedEvent(*this, error);
                return false;
            };
            const EGLint surfaceAttributes[] =
            {
                EGL_NONE
            };

            Windows::Foundation::Collections::PropertySet propertySet;
            propertySet.Insert(EGLNativeWindowTypeProperty, panel);
            propertySet.Insert(EGLRenderResolutionScaleProperty, Windows::Foundation::PropertyValue::CreateSingle(scale));
            EGLNativeWindowType win = reinterpret_cast<EGLNativeWindowType>(get_abi(propertySet));

            if (!(surface = eglCreateWindowSurface(display, config, win, surfaceAttributes)))
                return surfaceFailed("eglCreateWindowSurface");

            if (!eglMakeCurrent(display, surface, surface, context))
                return surfaceFailed("eglMakeCurrent");

#if defined(_DEBUG)
            {
                const char *extensions = reinterpret_cast<const char *>(glGetString(GL_EXTENSIONS));
                if (extensions != nullptr && strstr(extensions, "GL_KHR_debug") != nullptr)
                {
                    auto debugMessageCallback = reinterpret_cast<PFNGLDEBUGMESSAGECALLBACKKHRPROC>(eglGetProcAddress("glDebugMessageCallbackKHR"));
                    auto debugMessageControl = reinterpret_cast<PFNGLDEBUGMESSAGECONTROLKHRPROC>(eglGetProcAddress("glDebugMessageControlKHR"));
                    if (debugMessageCallback != nullptr)
                    {
                        glEnable(GL_DEBUG_OUTPUT_KHR);
                        glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS_KHR);
                        debugMessageCallback(CelestiaKHRDebugCallback, nullptr);
                        if (debugMessageControl != nullptr)
                            debugMessageControl(GL_DONT_CARE, GL_DONT_CARE, GL_DONT_CARE, 0, nullptr, GL_TRUE);
                    }
                }
            }
#endif

            if (!eglSwapInterval(display, static_cast<EGLint>(swapInterval)))
                return surfaceFailed("eglSwapInterval");
        }
        return true;
    }

    void CelestiaRenderer::Destroy()
    {
        if (context != EGL_NO_CONTEXT)
        {
            eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
            eglDestroyContext(display, context);
            if (surface != EGL_NO_SURFACE)
                eglDestroySurface(display, surface);
            eglTerminate(display);
        }
        display = EGL_NO_DISPLAY;
        surface = EGL_NO_SURFACE;
        context = EGL_NO_CONTEXT;
        currentWindowWidth = 0;
        currentWindowHeight = 0;
    }

    inline void CelestiaRenderer::ResizeIfNeeded()
    {
        EGLint windowWidth;
        EGLint windowHeight;
        if (!eglQuerySurface(display, surface, EGL_WIDTH, &windowWidth) || !eglQuerySurface(display, surface, EGL_HEIGHT, &windowHeight))
            return;

        if (currentWindowHeight != windowHeight || currentWindowWidth != windowWidth)
        {
            core->resize(static_cast<GLsizei>(windowWidth), static_cast<GLsizei>(windowHeight));
            currentWindowWidth = windowWidth;
            currentWindowHeight = windowHeight;
        }
    }

    inline void CelestiaRenderer::TickAndDraw() const
    {
        core->tick();
        core->draw();
    }

    DWORD CelestiaRenderer::Main(LPVOID context)
    {
        auto* renderer = reinterpret_cast<CelestiaRenderer*>(context);
        auto strong_this = renderer->get_strong();
        while (!renderer->stopRequested)
        {
            if (renderer->surface != EGL_NO_SURFACE && !renderer->engineStartedCalled)
            {
                bool started;
                try
                {
                    started = renderer->engineStarted(static_cast<int32_t>(renderer->sampleCount));
                }
                catch (winrt::hresult_error const& error)
                {
                    try
                    {
                        CelestiaLog("Engine startup failed: HRESULT=0x{:08X}, message={}",
                            static_cast<uint32_t>(error.code().value), winrt::to_string(error.message()));
                    }
                    catch (winrt::hresult_error const&)
                    {
                        OutputDebugStringW(L"[CelestiaRenderer] Unable to log startup failure; rethrowing the original exception.\n");
                    }
                    catch (std::exception const&)
                    {
                        OutputDebugStringW(L"[CelestiaRenderer] Unable to log startup failure; rethrowing the original exception.\n");
                    }
                    throw;
                }
                if (renderer->startCompletionSource != nullptr)
                {
                    renderer->startCompletionSource->set(started);
                    renderer->startCompletionSource = nullptr;
                }
                if (!started)
                    break;
                renderer->engineStartedCalled = true;
            }

            renderer->Lock();
            renderer->Wait();

            if (renderer->stopRequested)
            {
                renderer->Unlock();
                break;
            }

            if (renderer->msg == CelestiaRenderer::RenderThreadMessage::WindowSet)
            {
                auto panel = renderer->window;
                auto scale = renderer->windowScale;
                renderer->msg = CelestiaRenderer::RenderThreadMessage::None;
                renderer->Unlock();

                // ANGLE can wait for the UI thread, which also needs the message lock.
                if (!renderer->Initialize(panel, scale))
                    break;
                continue;
            }

            bool needsDrawn = false;
            if (renderer->engineStartedCalled && renderer->surface != EGL_NO_SURFACE && renderer->core != nullptr)
                needsDrawn = true;
            auto [tasks, prerenderTask] = renderer->RetrieveAndResetTasks();

            renderer->Unlock();

            if (renderer->stopRequested)
                break;

            for (const auto& task : tasks)
            {
                if (renderer->stopRequested)
                    break;
                task();
            }
            if (renderer->stopRequested)
                break;
            if (prerenderTask != nullptr)
                prerenderTask();

            if (needsDrawn)
            {
                renderer->ResizeIfNeeded();
                renderer->TickAndDraw();
                if (!eglSwapBuffers(renderer->display, renderer->surface))
                {
                    const auto error = eglGetError();
                    CelestiaLog("eglSwapBuffers() failed; stopping rendering, error {}", error);
                    renderer->stopRequested = true;
                    renderer->renderingFailedEvent(*renderer, error);
                    break;
                }
            }
        }
        renderer->stopRequested = true;
        renderer->Lock();
        renderer->tasks.clear();
        renderer->preRenderTask = nullptr;
        renderer->Unlock();
        renderer->Destroy();
        if (renderer->startCompletionSource != nullptr)
        {
            auto completion = renderer->startCompletionSource;
            renderer->startCompletionSource = nullptr;
            completion->set(false);
        }
        return 0;
    }

    Windows::Foundation::IAsyncAction CelestiaRenderer::Start()
	{
        if (stopRequested)
            co_return;
        threadHandle.attach(CreateThread(nullptr, 0, CelestiaRenderer::Main, this, CREATE_SUSPENDED, &threadID));
        if (!threadHandle)
            throw_last_error();
        SetThreadPriority(threadHandle.get(), THREAD_PRIORITY_TIME_CRITICAL);

        winrt::apartment_context context;
        completion_source<bool> completion;
        startCompletionSource = &completion;
        auto strong_this{ get_strong() };
        if (ResumeThread(threadHandle.get()) == -1)
        {
            startCompletionSource = nullptr;
            throw_last_error();
        }

        co_await completion;
        co_await context;
	}

    void CelestiaRenderer::Stop()
    {
        stopRequested = true;
        Lock();
        WakeAllConditionVariable(&resumeCond);
        Unlock();

        if (threadHandle && WaitForSingleObject(threadHandle.get(), INFINITE) == WAIT_FAILED)
            throw_last_error();
    }

    Windows::Foundation::IAsyncAction CelestiaRenderer::StopAsync()
    {
        auto strong_this = get_strong();
        stopRequested = true;
        // ANGLE may dispatch to the UI thread during initialization and destruction.
        co_await resume_background();
        Stop();
    }

    inline void CelestiaRenderer::Lock()
    {
        EnterCriticalSection(&msgCritSection);
    }

    inline void CelestiaRenderer::Unlock()
    {
        LeaveCriticalSection(&msgCritSection);
    }

    void CelestiaRenderer::Pause()
    {
        Lock();
        suspendedFlag = true;
        Unlock();
    }

    void CelestiaRenderer::Resume()
    {
        Lock();
        suspendedFlag = false;
        WakeConditionVariable(&resumeCond);
        Unlock();
    }

    inline void CelestiaRenderer::Wait()
    {
        while (suspendedFlag && !stopRequested)
        {
            SleepConditionVariableCS(&resumeCond, &msgCritSection, INFINITE);
        }
    }

    void CelestiaRenderer::SetSurface(Microsoft::UI::Xaml::Controls::SwapChainPanel const& surface, float scale)
    {
        Lock();
        msg = CelestiaRenderer::RenderThreadMessage::WindowSet;
        window = surface;
        windowScale = scale;
        Unlock();
    }

    void CelestiaRenderer::SetCorePointer(int64_t core)
    {
        Lock();
        this->core = reinterpret_cast<CelestiaCore*>(core);
        Unlock();
    }

    void CelestiaRenderer::EnqueueTask(CelestiaComponent::CelestiaRendererTask const& task)
    {
        Lock();
        if (stopRequested)
        {
            Unlock();
            CelestiaLog("Cannot enqueue a task after rendering has stopped");
            return;
        }
        tasks.emplace_back(task);
        Unlock();
    }

    void CelestiaRenderer::SetPreRenderTask(CelestiaComponent::CelestiaRendererTask const& task)
    {
        Lock();
        if (stopRequested)
        {
            Unlock();
            CelestiaLog("Cannot set a prerender task after rendering has stopped");
            return;
        }
        preRenderTask = task;
        Unlock();
    }

    std::pair<std::vector<CelestiaComponent::CelestiaRendererTask>, CelestiaComponent::CelestiaRendererTask> CelestiaRenderer::RetrieveAndResetTasks()
    {
        if (!engineStartedCalled)
            return { {}, nullptr };
        auto tasksCopy = tasks;
        tasks.clear();
        return {tasksCopy, preRenderTask};
    }

    CelestiaComponent::DisplayInformation CelestiaRenderer::DisplayInformation()
    {
        EGLint minInterval = 1, maxInterval = 1;
        if (eglGetConfigAttrib(display, config, EGL_MIN_SWAP_INTERVAL, &minInterval) == EGL_FALSE ||
            eglGetConfigAttrib(display, config, EGL_MAX_SWAP_INTERVAL, &maxInterval) == EGL_FALSE)
        {
            return nullptr;
        }
        return make<implementation::DisplayInformation>(static_cast<int32_t>(maxInterval), static_cast<int32_t>(minInterval));
    }

    void CelestiaRenderer::MakeContextCurrent()
    {
        eglMakeCurrent(display, surface, surface, context);
    }

    event_token CelestiaRenderer::RenderingFailed(Windows::Foundation::EventHandler<int32_t> const& handler)
    {
        return renderingFailedEvent.add(handler);
    }

    void CelestiaRenderer::RenderingFailed(event_token const& token)
    {
        renderingFailedEvent.remove(token);
    }
}
