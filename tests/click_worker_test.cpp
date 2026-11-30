#define NOMINMAX
#include <windows.h>
#include <mmsystem.h>
#include "../src/click_worker.hpp"
#include "../src/physical_mouse.hpp"
#include "../src/left_click_pulse.hpp"
#include <cstdio>
#include <vector>

int main() {
    using namespace std::chrono_literals;
    struct TimerResolution {
        bool active = timeBeginPeriod(1) == TIMERR_NOERROR;
        ~TimerResolution() { if (active) timeEndPeriod(1); }
    } timerResolution;
    std::vector<int> edges;
    auto send=[&](bool down){edges.push_back(down?1:0);return true;};
    auto wait=[&]{edges.push_back(2);};
    if(!SendLeftClickPulse(true,send,wait,[]{return true;}) ||
       edges!=std::vector<int>{0,2,1})return 8;
    edges.clear();
    if(SendLeftClickPulse(true,send,wait,[]{return false;}) ||
       edges!=std::vector<int>{0,2})return 9;
    edges.clear();
    if(!SendLeftClickPulse(false,send,wait,[]{return false;}) ||
       edges!=std::vector<int>{1,2,0})return 10;
    edges.clear();
    if(SendLeftClickPulse(true,[](bool){return false;},wait,[]{return true;}) ||
       !edges.empty())return 11;
    PhysicalMouse physical;
    physical.Observe(WM_LBUTTONDOWN,0);
    physical.Observe(WM_LBUTTONUP,LLMHF_INJECTED);
    if(!physical.Down())return 5;
    physical.Observe(WM_LBUTTONUP,0);
    physical.Observe(WM_LBUTTONDOWN,LLMHF_INJECTED);
    if(physical.Down())return 6;
    if(!physical.Start(GetModuleHandleW(nullptr)))return 7;
    physical.Stop();
    std::mutex mutex;
    std::vector<ClickWorker::Clock::time_point> sends;
    ClickWorker worker;
    worker.Start([&](const ClickWorker::Snapshot&) {
        { std::lock_guard lock(mutex); sends.push_back(ClickWorker::Clock::now()); }
        std::this_thread::sleep_for(8ms);
        return true;
    });
    ClickWorker::Snapshot state;
    state.enabled = true;
    state.minCps = state.maxCps = 50;
    // Simulate a rendering thread blocked for 160 ms per frame.
    for (int i = 0; i < 6; ++i) {
        worker.Publish(state);
        std::this_thread::sleep_for(160ms);
    }
    worker.Publish({});
    std::this_thread::sleep_for(60ms);
    const auto stopped = worker.Sent();
    std::this_thread::sleep_for(60ms);
    std::printf("Observed sends: %lu\n", stopped);
    if (worker.Sent() != stopped || stopped < 40 || stopped > 49) return 1;
    {
        std::lock_guard lock(mutex);
        for (std::size_t i = 1; i < sends.size(); ++i) {
            const auto gap = sends[i] - sends[i-1];
            if (gap < 19ms || gap > 90ms) return 2;
        }
    }
    worker.Publish(state);
    std::this_thread::sleep_for(330ms);
    const auto expired = worker.Sent();
    std::this_thread::sleep_for(100ms);
    if (expired <= stopped || worker.Sent() != expired) return 3;
    worker.Stop();
    if (worker.Running()) return 4;
    std::printf("PASS: %lu sends during 960 ms with 160 ms rendering stalls; disable and stale-state stop\n", stopped);
}
