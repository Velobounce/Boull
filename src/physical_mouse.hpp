#pragma once
#include <windows.h>
#include <atomic>
#include <future>
#include <thread>

// Physical state remains valid across our synthetic release/press phases.
class PhysicalMouse {
public:
    ~PhysicalMouse() { Stop(); }
    bool Start(HMODULE module) {
        Stop();
        std::promise<bool> ready;
        auto result = ready.get_future();
        thread_ = std::thread([this, module, ready = std::move(ready)]() mutable {
            current_ = this;
            MSG message{};
            PeekMessageW(&message, nullptr, WM_USER, WM_USER, PM_NOREMOVE);
            threadId_ = GetCurrentThreadId();
            HHOOK hook = SetWindowsHookExW(WH_MOUSE_LL, Callback, module, 0);
            if (!hook) { ready.set_value(false); current_ = nullptr; return; }
            down_ = GetAsyncKeyState(VK_LBUTTON) < 0;
            ready.set_value(true);
            while (GetMessageW(&message, nullptr, 0, 0) > 0) {
                TranslateMessage(&message);
                DispatchMessageW(&message);
            }
            UnhookWindowsHookEx(hook);
            current_ = nullptr;
        });
        const bool ok = result.get();
        if (!ok) thread_.join();
        return ok;
    }
    void Stop() {
        if (!thread_.joinable()) return;
        PostThreadMessageW(threadId_, WM_QUIT, 0, 0);
        thread_.join();
    }
    bool Down() const { return down_.load(std::memory_order_relaxed); }
    void Observe(WPARAM message, DWORD flags) {
        if (flags & LLMHF_INJECTED) return;
        if (message == WM_LBUTTONDOWN) down_ = true;
        if (message == WM_LBUTTONUP) down_ = false;
    }
private:
    static LRESULT CALLBACK Callback(int code, WPARAM message, LPARAM data) {
        if (code >= 0 && current_ && data)
            current_->Observe(message, reinterpret_cast<const MSLLHOOKSTRUCT*>(data)->flags);
        return CallNextHookEx(nullptr, code, message, data);
    }
    inline static thread_local PhysicalMouse* current_ = nullptr;
    std::atomic<bool> down_{false};
    DWORD threadId_ = 0;
    std::thread thread_;
};
