// Makes IDXGIOutput::WaitForVBlank fail on purpose, for every window of this process, a loaded plugin's too. On Windows it can
// fail by itself when a monitor goes away, and under Wine it always does. Also a watchdog: a program that hangs fails.
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "testing.h"
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <thread>
#if defined (_WIN32)
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
 #include <dxgi.h>
#endif

namespace vblank
{
inline std::atomic<bool> broken { false };
inline std::atomic<int> good { 0 }, bad { 0 }, lastError { 0 }; // calls that succeeded, that failed by themselves, and how
inline std::atomic<int> injected { 0 };

#if defined (_WIN32)
using Wait = HRESULT (STDMETHODCALLTYPE*) (IDXGIOutput*);
inline Wait real = nullptr;
inline HRESULT STDMETHODCALLTYPE wait (IDXGIOutput* o)
{
    if (broken) { ++injected; return DXGI_ERROR_NOT_CURRENTLY_AVAILABLE; }
    const HRESULT r = real (o); if (r == S_OK) ++good; else { ++bad; lastError = int (r); } return r;
}
// Puts wait() into the function table all outputs share. False when the computer has no monitor to ask.
inline bool install()
{
    if (real != nullptr) return true;
    const auto lib = LoadLibraryA ("dxgi.dll"); if (lib == nullptr) return false;
    using Create = HRESULT (WINAPI*) (REFIID, void**); const auto create = reinterpret_cast<Create> (reinterpret_cast<void*> (GetProcAddress (lib, "CreateDXGIFactory1")));
    IDXGIFactory1* f = nullptr; if (create == nullptr || FAILED (create (__uuidof (IDXGIFactory1), reinterpret_cast<void**> (&f)))) return false;
    IDXGIAdapter* a = nullptr;
    for (UINT i = 0; real == nullptr && f->EnumAdapters (i, &a) == S_OK; ++i)
    {
        IDXGIOutput* o = nullptr;
        if (a->EnumOutputs (0, &o) == S_OK)
        {
            constexpr int kWaitForVBlank = 10; // IUnknown 3, IDXGIObject 4, GetDesc, GetDisplayModeList, FindClosestMatchingMode
            auto** entry = *reinterpret_cast<void***> (o) + kWaitForVBlank; DWORD old = 0;
            if (VirtualProtect (entry, sizeof (void*), PAGE_READWRITE, &old)) { real = reinterpret_cast<Wait> (*entry); *entry = reinterpret_cast<void*> (&wait); VirtualProtect (entry, sizeof (void*), old, &old); }
            o->Release();
        }
        a->Release();
    }
    f->Release();
    return real != nullptr;
}
#else
inline bool install() { return false; }
#endif
}

// Ends the program with a FAIL when nothing was reported for too long.
struct Watchdog
{
    std::atomic<const char*> doing { "starting" };
    std::atomic<long long> since { now() };
    static long long now() { return std::chrono::duration_cast<std::chrono::milliseconds> (std::chrono::steady_clock::now().time_since_epoch()).count(); }
    explicit Watchdog (int seconds)
    {
        std::thread ([this, seconds] { for (;;) { std::this_thread::sleep_for (std::chrono::milliseconds (200)); if (now() - since > seconds * 1000) { std::printf ("  FAIL  HANGS for %d seconds while %s\n\n%d passed, %d failed\n", seconds, doing.load(), t::passed, t::failed + 1); std::fflush (stdout); std::_Exit (3); } } }).detach();
    }
    void now_ (const char* what) { doing = what; since = now(); }
    static Watchdog& of (int seconds = 20) { static auto* w = new Watchdog (seconds); return *w; } // lives until the process ends, so that leaving is watched too
};
