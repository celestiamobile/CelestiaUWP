// CelestiaRenderer.h
//
// Copyright (C) 2025, Celestia Development Team
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.

#pragma once

#include <celestia/celestiacore.h>

#ifndef EGL_EGL_PROTOTYPES
#define EGL_EGL_PROTOTYPES 1
#endif

#include <epoxy/egl.h>
#include <atomic>
#include <thread>
#include <mutex>

#include "CelestiaRenderer.g.h"
#include "DisplayInformation.g.h"
#include "completion_source.h"

namespace winrt::CelestiaComponent::implementation
{
    struct DisplayInformation : DisplayInformationT<DisplayInformation>
    {
        DisplayInformation(int32_t maximumSwapInterval, int32_t minimumSwapInterval);
        int32_t MaximumSwapInterval();
        int32_t MinimumSwapInterval();
    private:
        int32_t maximumSwapInterval;
        int32_t minimumSwapInterval;
    };

    struct CelestiaRenderer : CelestiaRendererT<CelestiaRenderer>
    {
        CelestiaRenderer(bool enableMultisample, int32_t swapInterval, CelestiaComponent::CelestiaRendererEngineStartedHandler const& engineStarted);

        bool Initialize(Microsoft::UI::Xaml::Controls::SwapChainPanel const& panel, float scale);
        void Destroy();
        inline void ResizeIfNeeded();
        inline void TickAndDraw() const;
        Windows::Foundation::IAsyncAction Start();
        void Stop();
        Windows::Foundation::IAsyncAction StopAsync();
        inline void Lock();
        inline void Unlock();
        void Pause();
        void Resume();
        inline void Wait();
        void SetSurface(Microsoft::UI::Xaml::Controls::SwapChainPanel const& surface, float scale);
        void SetCorePointer(int64_t core);
        void EnqueueTask(CelestiaComponent::CelestiaRendererTask const& task);
        void SetPreRenderTask(CelestiaComponent::CelestiaRendererTask const& task);
        std::pair<std::vector<CelestiaComponent::CelestiaRendererTask>, CelestiaComponent::CelestiaRendererTask> RetrieveAndResetTasks();

        CelestiaComponent::DisplayInformation DisplayInformation();
        static DWORD WINAPI Main(LPVOID context);

        void MakeContextCurrent();
        event_token RenderingFailed(Windows::Foundation::EventHandler<int32_t> const& handler);
        void RenderingFailed(event_token const& token);

        CelestiaCore* core = nullptr;

        enum class RenderThreadMessage {
            None,
            WindowSet,
        };

        RenderThreadMessage msg = RenderThreadMessage::None;

        bool enableMultisample = false;
        bool engineStartedCalled = false;

        EGLDisplay display = EGL_NO_DISPLAY;
        EGLSurface surface = EGL_NO_SURFACE;
        EGLContext context = EGL_NO_CONTEXT;
        EGLConfig config { nullptr };
        EGLint format{};

    private:
        bool suspendedFlag = false;
        std::atomic<bool> stopRequested{ false };
        CRITICAL_SECTION msgCritSection;
        CONDITION_VARIABLE resumeCond;

        int currentWindowWidth { 0 };
        int currentWindowHeight { 0 };
        float windowScale { 1.0f };
        int sampleCount { 0 };

        Microsoft::UI::Xaml::Controls::SwapChainPanel window{ nullptr };

        DWORD threadID{ 0 };
        winrt::handle threadHandle;

        std::vector<CelestiaComponent::CelestiaRendererTask> tasks;
        CelestiaComponent::CelestiaRendererTask preRenderTask;

        CelestiaComponent::CelestiaRendererEngineStartedHandler engineStarted;
        event<Windows::Foundation::EventHandler<int32_t>> renderingFailedEvent;
        int32_t swapInterval;

        completion_source<bool> *startCompletionSource{ nullptr };
    };
}

namespace winrt::CelestiaComponent::factory_implementation
{
    struct CelestiaRenderer : CelestiaRendererT<CelestiaRenderer, implementation::CelestiaRenderer>
    {
    };
}
