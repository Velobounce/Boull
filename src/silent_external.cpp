#define NOMINMAX
#include <windows.h>
#include <d3d11.h>
#include <wrl/client.h>
#include <chrono>
#include <string_view>
#include "imgui.h"
#include "imgui_impl_win32.h"
#include "imgui_impl_dx11.h"

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND,UINT,WPARAM,LPARAM);
using Microsoft::WRL::ComPtr;
using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;

namespace {
bool silentWindow(HWND w) {
    wchar_t cls[64]{}, title[256]{};
    return w && IsWindowVisible(w) && GetClassNameW(w,cls,64) &&
        std::wstring_view(cls)==L"SDL_app" && GetWindowTextW(w,title,256) &&
        std::wstring_view(title).starts_with(L"Silent Client 1.8.9 (");
}
bool ownsMouse(HWND w) {
    GUITHREADINFO g{};
    g.cbSize=sizeof(g);
    if (GetGUIThreadInfo(GetWindowThreadProcessId(w,nullptr),&g) && g.hwndCapture)
        return GetAncestor(g.hwndCapture,GA_ROOT)==w;
    POINT pt{};
    return GetCursorPos(&pt) && GetAncestor(WindowFromPoint(pt),GA_ROOT)==w;
}
bool button(DWORD flag) {
    INPUT event{};
    event.type=INPUT_MOUSE;
    event.mi.dwFlags=flag;
    return SendInput(1,&event,sizeof(event))==1;
}
struct Clicker {
    bool enabled=false, down=false, previousKey=false;
    int cps=12;
    unsigned count=0;
    DWORD error=0;
    const char* status="Desativado";
    Clock::time_point release{}, next{};
    void stopPress() {
        if (!down) return;
        if (button(MOUSEEVENTF_LEFTUP)) down=false;
        else {error=GetLastError(); enabled=false; status="Falha ao soltar o botao";}
    }
    void tick() {
        auto now=Clock::now();
        HWND w=GetForegroundWindow();
        bool focus=silentWindow(w);
        bool toggle=GetAsyncKeyState(VK_F6)<0;
        if (focus && toggle && !previousKey) enabled=!enabled;
        previousKey=toggle;
        bool trigger=GetAsyncKeyState(VK_F8)<0;
        if (!enabled || !focus || !trigger || !ownsMouse(w)) {
            status=!enabled?"Desativado":!focus?"Aguardando foco no Silent":!trigger?"Pronto":"Cursor fora do jogo";
            stopPress();
            next={};
            return;
        }
        if (down) {
            if (now>=release) stopPress();
            return;
        }
        if (now<next) return;
        if (GetAsyncKeyState(VK_LBUTTON)<0) {status="Solte o botao esquerdo para usar F8";return;}
        if (GetForegroundWindow()!=w || !button(MOUSEEVENTF_LEFTDOWN)) {
            error=GetLastError();enabled=false;status="Envio interrompido";return;
        }
        down=true;
        ++count;
        status="Enviando";
        auto interval=std::chrono::milliseconds(1000/cps);
        release=now+interval/2;
        next=now+interval;
    }
};
LRESULT CALLBACK proc(HWND w,UINT m,WPARAM a,LPARAM b) {
    if(ImGui::GetCurrentContext() && ImGui_ImplWin32_WndProcHandler(w,m,a,b)) return 1;
    if(m==WM_DESTROY){PostQuitMessage(0);return 0;}
    return DefWindowProcW(w,m,a,b);
}
int panel(HWND w) {
    DXGI_SWAP_CHAIN_DESC desc{};
    desc.BufferCount=2; desc.BufferDesc.Format=DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;desc.OutputWindow=w;
    desc.SampleDesc.Count=1;desc.Windowed=TRUE;
    ComPtr<IDXGISwapChain> swap;
    ComPtr<ID3D11Device> dev;
    ComPtr<ID3D11DeviceContext> ctx;
    for(auto driver:{D3D_DRIVER_TYPE_HARDWARE,D3D_DRIVER_TYPE_WARP}) {
        if(SUCCEEDED(D3D11CreateDeviceAndSwapChain(nullptr,driver,nullptr,0,nullptr,0,
            D3D11_SDK_VERSION,&desc,&swap,&dev,nullptr,&ctx))) break;
    }
    ComPtr<ID3D11Texture2D> buffer;
    ComPtr<ID3D11RenderTargetView> view;
    if(!swap || FAILED(swap->GetBuffer(0,IID_PPV_ARGS(&buffer))) ||
        FAILED(dev->CreateRenderTargetView(buffer.Get(),nullptr,&view))) return 1;
    IMGUI_CHECKVERSION(); ImGui::CreateContext();
    ImGui::GetIO().IniFilename=nullptr;
    ImGui::StyleColorsDark();
    if(!ImGui_ImplWin32_Init(w)){ImGui::DestroyContext();return 1;}
    if(!ImGui_ImplDX11_Init(dev.Get(),ctx.Get())){ImGui_ImplWin32_Shutdown();ImGui::DestroyContext();return 1;}
    ShowWindow(w,SW_SHOW);
    Clicker clicker;
    auto frame=Clock::now();
    MSG msg{};
    while(msg.message!=WM_QUIT) {
        while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){
            if(msg.message==WM_QUIT)break;
            TranslateMessage(&msg);DispatchMessageW(&msg);
        }
        if(msg.message==WM_QUIT)break;
        clicker.tick();
        if(Clock::now()>=frame && !IsIconic(w)){
            frame=Clock::now()+33ms;
            ImGui_ImplDX11_NewFrame();ImGui_ImplWin32_NewFrame();ImGui::NewFrame();
            ImGui::SetNextWindowPos({0,0});ImGui::SetNextWindowSize(ImGui::GetIO().DisplaySize);
            ImGui::Begin("Boull",nullptr,ImGuiWindowFlags_NoDecoration);
            ImGui::TextUnformatted("Boull  /  Silent Client 1.8.9");
            ImGui::Separator();ImGui::Spacing();
            ImGui::Checkbox("AutoClicker",&clicker.enabled);
            ImGui::SliderInt("CPS",&clicker.cps,1,20);
            ImGui::TextWrapped("F6 ativa ou pausa. No jogo, segure F8 com o mouse solto.");
            ImGui::Spacing();ImGui::Separator();
            ImGui::Text("Estado: %s",clicker.status);
            ImGui::Text("Cliques iniciados no Windows: %u",clicker.count);
            if(clicker.error)ImGui::Text("Ultimo erro do Windows: %lu",clicker.error);
            ImGui::End();ImGui::Render();
            const float bg[]={0.06f,0.06f,0.06f,1};
            ctx->OMSetRenderTargets(1,view.GetAddressOf(),nullptr);
            ctx->ClearRenderTargetView(view.Get(),bg);ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
            if(FAILED(swap->Present(0,0))) break;
        }
        MsgWaitForMultipleObjects(0,nullptr,FALSE,4,QS_ALLINPUT);
    }
    clicker.stopPress();
    ImGui_ImplDX11_Shutdown();ImGui_ImplWin32_Shutdown();ImGui::DestroyContext();
    return 0;
}
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR,int) {
    WNDCLASSW wc{};wc.lpfnWndProc=proc;wc.hInstance=instance;
    wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.lpszClassName=L"BoullSilentPanel";
    if(!RegisterClassW(&wc))return 1;
    HWND w=CreateWindowW(wc.lpszClassName,L"Boull - Silent Client",WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX,
        CW_USEDEFAULT,CW_USEDEFAULT,470,270,nullptr,nullptr,instance,nullptr);
    if(!w)return 1;
    int rc=panel(w);
    if(rc)MessageBoxW(w,L"Falha ao iniciar o painel ImGui / Direct3D.",L"Boull",MB_ICONERROR);
    if(IsWindow(w))DestroyWindow(w);
    return rc;
}
