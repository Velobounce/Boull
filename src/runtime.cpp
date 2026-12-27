#include <windows.h>
#include <mmsystem.h>
#include <jni.h>
#include <jvmti.h>
#include <d3d11.h>
#include <dcomp.h>
#include <windowsx.h>
#include <wrl/client.h>
#include <imgui.h>
#include <imgui_impl_win32.h>
#include <imgui_impl_dx11.h>
#include <array>
#include <chrono>
#include <string>
#include <random>
#include <deque>
#ifdef BOULL_DIAGNOSTIC
#include <filesystem>
#include <fstream>
#endif
#include "click_timing.hpp"
#include "right_click_guard.hpp"
#include "notification_animation.hpp"
#include "module_settings.hpp"
#include "offline_session.hpp"
#include "presence.hpp"
#include "party_badge.hpp"
#include "hud/HudCards.h"
#include "hud/inter_regular_font.h"
#include "assets/logo_rgba.hpp"
#include "sakura/ui.hpp"

namespace AnimeUI { void RenderAutoClickMenu(bool&,bool&,bool&,bool&,bool,bool,bool,int&,bool&,const std::string&,const std::string&,bool&,bool&); ImVec2 UnprojectTiltMouse(ImVec2); }

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND,UINT,WPARAM,LPARAM);
namespace {
HMODULE self{}; HWND panel{}, game{};
HWND hudWindow{};
bool hudReady=false;
ImGuiContext* menuImGuiContext{};
ImGuiContext* hudImGuiContext{};
bool capturingBind=false, hotkeyRegistered=false, leftEnabled=false, rightEnabled=false, delayEnabled=false, jumpEnabled=false, unloadRequested=false;
bool badgeSafeToUnload=true;
std::chrono::steady_clock::time_point nextBadgeAttempt{};
bool mapped=false; int cps=8; UINT clickerKey=VK_F6; bool mouseBindWasDown=false;
std::string bindLabel="F6", statusText="AutoClicker keybind";
Microsoft::WRL::ComPtr<ID3D11Device> device;
Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> logoTexture;
Microsoft::WRL::ComPtr<ID3D11DeviceContext> context;
Microsoft::WRL::ComPtr<IDXGISwapChain> swapChain;
Microsoft::WRL::ComPtr<IDCompositionDevice> composition;
Microsoft::WRL::ComPtr<IDCompositionTarget> compositionTarget;
Microsoft::WRL::ComPtr<IDCompositionVisual> compositionVisual;
Microsoft::WRL::ComPtr<ID3D11RenderTargetView> target;
Microsoft::WRL::ComPtr<IDXGISwapChain1> hudChain;
Microsoft::WRL::ComPtr<IDCompositionTarget> hudCompositionTarget;
Microsoft::WRL::ComPtr<IDCompositionVisual> hudVisual;
Microsoft::WRL::ComPtr<ID3D11RenderTargetView> hudTarget;
int hudWidth=0,hudHeight=0;
struct Notification {std::string text;std::chrono::steady_clock::time_point created,until;float renderY=0;bool positioned=false;};
std::deque<Notification> hudNotifications;
JavaVM* vm{}; JNIEnv* env{}; jclass minecraft{}; jfieldID instance{}, world{}, player{}, screen{}, delay{};
jclass jumpPlayerClass{}; jfieldID jumpTicks{}; bool obfuscatedMapping=false;
jclass usePlayerClass{};jfieldID itemInUseField{};
jfieldID debugFpsField{};int gameFps=-1;
std::chrono::steady_clock::time_point nextLeft{};
RightClickGuard rightClickGuard;
std::mt19937 clickRng{std::random_device{}()};
double smoothCps=0,targetCps=0;int targetClicks=0;bool cpsInitialized=false;
std::chrono::steady_clock::time_point nextMappingAttempt{};
std::chrono::steady_clock::time_point nextJavaCheck{};
std::chrono::steady_clock::time_point nextFpsCheck{};
std::chrono::steady_clock::time_point nextItemUseCheck{};
ItemUseState cachedItemUse=ItemUseState::Unknown;
bool cachedWorldReady=false;
ClickTiming::BandSequence leftBands,rightBands;
std::chrono::steady_clock::duration rightPeriod{};
std::chrono::steady_clock::time_point dispatchSampleStart{};
int leftDispatched=0,rightDispatched=0;
void RecordDispatch(bool right){if(right)++rightDispatched;else ++leftDispatched;}
void UpdateDispatchSample(std::chrono::steady_clock::time_point now){
 if(dispatchSampleStart==std::chrono::steady_clock::time_point{})dispatchSampleStart=now;
 const double seconds=std::chrono::duration<double>(now-dispatchSampleStart).count();
 if(seconds<1.0)return;
 moduleSettings.leftSentCps=static_cast<int>(std::lround(leftDispatched/seconds));
 moduleSettings.rightSentCps=static_cast<int>(std::lround(rightDispatched/seconds));
 leftDispatched=rightDispatched=0;dispatchSampleStart=now;
}
struct Mapping {const char* cls; const char* singleton; const char* world; const char* worldSig; const char* player; const char* playerSig; const char* screen; const char* screenSig; const char* delay; const char* fpsName=nullptr; const char* jumpName=nullptr; const char* useName=nullptr; const char* itemSig=nullptr; bool pacedInput=false;};
const Mapping* activeMapping=nullptr;
constexpr Mapping mappings[]={
 {"Lnet/minecraft/client/Minecraft;","theMinecraft","theWorld","Lnet/minecraft/client/multiplayer/WorldClient;","thePlayer","Lnet/minecraft/client/entity/EntityPlayerSP;","currentScreen","Lnet/minecraft/client/gui/GuiScreen;","leftClickCounter"},
 {"Lave;","S","f","Lbdb;","h","Lbew;","m","Laxu;","ag"},
#include "cheatbreaker_mapping.inc"
#include "cmclient_mapping.inc"
 // CheatBreaker 1.8.9 patch SHA-256 7ca8f60e14fd2a6306b0931774833415bbf3b82562c4f1051e6f4c1426f1175a.
 // Delay candidates match vanilla decrement/reset bytecode; validate in the client before release.
 {"LIlIIIIlIIIIllIIIIIIIIlllI;", "IllIIIIllllIIlIlIIllIIIlI",
  "IllIlllIlIIIlIIllIllIIIll", "LIllIIIlIlIIllIlIIlIlIIIlI;",
  "IlllllIllIlIIIIIlIlllIIll", "LIlIIIIlIIIlIllIIIlIIlIlII;",
  "IlllIllIIlIlllllIIllIIIII", "LIlIllIlllIlllIIlIIIIlIlll;",
  "IlllllllIlIlIIIlIlIIlllIl", "IlllIllIIIllIllIlIlIIlllI", "IlIIIIlIIllIIllIlIllIlIll", "IllIIlIIIllIIIlIlIllIlllI", "LIlIIIlllllllIlllIllIlIIlI;", true},
 // CheatBreaker patch CC9651643ED094973B33F3C59591D00E6BE6B217AEF465FA324C15A4657E0D5F.
 // Delay fields checked against bytecode; functionality confirmed in-game by the owner.
 {"LIlIIIIIllllIlIIIIIlIlllIl;", "IlllllIIlIIlIlllIIIlIIlIl",
  "IlllIIIllIIIlIllIIlllIlIl", "LIlllIlllIlllIllIlIllIIllI;",
  "IllIlIllIllIllIIlIlIIlIll", "LIlIIIlIIIlIllIIlIlIllIlIl;",
  "IlIlIIlllIlIlIlllIlIllIll", "LIllIIIIlIIlllIlllIIIlllIl;",
  "IlllIlIllllIlIlIllIlllllI", "IlIIlIllllllIIIllllIIIIll", "IllllIlllIlIllllIIIIIllII", "IlllllllIIIllIIIIIIllllll", "LIlIlIllIIIIIIIlIIIIIlllll;", true},
};
// All resolved profiles share the corrected input scheduler.
bool IsPacedMapping(){return activeMapping!=nullptr;}
bool ClearException(){if(!env->ExceptionCheck())return false;env->ExceptionClear();return true;}
#ifdef BOULL_DIAGNOSTIC
void DiagnoseMappings(jvmtiEnv* ti, jint count, jclass* classes) {
 static bool written=false; if(written) return;
 wchar_t base[32768]{}; const DWORD n=GetEnvironmentVariableW(L"LOCALAPPDATA",base,32768);
 if(!n || n>=32768) return;
 const auto dir=std::filesystem::path(base)/L"Boull"/L"Diagnostico";
 std::error_code ec; std::filesystem::create_directories(dir,ec); if(ec) return;
 std::ofstream out(dir/L"mapeamento.txt",std::ios::trunc); if(!out) return;
 out << "Boull diagnostic: class and field signatures only; no field values.\n";
 const char* candidates[]={mappings[2].cls,"LIlIIIIlIIIIllIIIIIIIIlllI;"};
 bool candidateFound=false;
 for(const char* target:candidates) {
  bool found=false;
  for(jint i=0;i<count;++i) {
   char* signature=nullptr;
   if(ti->GetClassSignature(classes[i],&signature,nullptr)!=JVMTI_ERROR_NONE || !signature) continue;
   const bool match=std::string(signature)==target; ti->Deallocate(reinterpret_cast<unsigned char*>(signature));
   if(!match) continue;
   found=true; if(target==candidates[1]) candidateFound=true; out << "class " << target << " found\n";
   const auto check=[&](const char* label,const char* name,const char* type,bool isStatic) {
    const jfieldID id=isStatic ? env->GetStaticFieldID(classes[i],name,type) : env->GetFieldID(classes[i],name,type);
    const bool exception=ClearException();
    out << "expected " << label << " " << ((!exception && id) ? "recognized" : "not recognized") << '\n';
   };
   const auto& profile=(target==candidates[1]) ? mappings[4] : mappings[2];
   check("singleton",profile.singleton,profile.cls,true);
   check("world",profile.world,profile.worldSig,false);
   check("player",profile.player,profile.playerSig,false);
   check("screen",profile.screen,profile.screenSig,false);
   if(profile.delay) check("left_click_delay",profile.delay,"I",false);
   else out << "expected left_click_delay unresolved; no write enabled\n";
   jint fieldCount=0; jfieldID* fields=nullptr;
   const auto result=ti->GetClassFields(classes[i],&fieldCount,&fields);
   out << "field_enumeration=" << static_cast<int>(result) << " count=" << fieldCount << '\n';
   if(result==JVMTI_ERROR_NONE && fields) {
    for(jint f=0;f<fieldCount;++f) {
     char *name=nullptr,*type=nullptr; jint modifiers=0;
     const auto fieldResult=ti->GetFieldName(classes[i],fields[f],&name,&type,nullptr);
     const auto modifierResult=ti->GetFieldModifiers(classes[i],fields[f],&modifiers);
     if(fieldResult==JVMTI_ERROR_NONE && name && type)
      out << "field " << name << ' ' << type << " static=" << (modifierResult==JVMTI_ERROR_NONE ? ((modifiers&8)!=0 ? "yes" : "no") : "unknown") << '\n';
     if(name) ti->Deallocate(reinterpret_cast<unsigned char*>(name));
     if(type) ti->Deallocate(reinterpret_cast<unsigned char*>(type));
    }
    ti->Deallocate(reinterpret_cast<unsigned char*>(fields));
   }
  }
  if(!found) out << "class " << target << " not loaded\n";
 }
 written=candidateFound;
}
#endif
void ResetJumpMapping(){if(jumpPlayerClass&&env)env->DeleteGlobalRef(jumpPlayerClass);jumpPlayerClass=nullptr;jumpTicks=nullptr;}
void ResetUseMapping(){if(usePlayerClass&&env)env->DeleteGlobalRef(usePlayerClass);usePlayerClass=nullptr;itemInUseField=nullptr;moduleSettings.rightGuardAvailable=false;cachedItemUse=ItemUseState::Unknown;rightClickGuard.Reset();}
void ResetFields(){OriginalSession::Reset(env);ResetJumpMapping();ResetUseMapping();if(minecraft&&env)env->DeleteGlobalRef(minecraft);minecraft=nullptr;instance=world=player=screen=delay=debugFpsField=nullptr;gameFps=-1;activeMapping=nullptr;}
bool TryMapping(jclass cls,const Mapping& m) {
    const std::string singletonSig=m.cls;
    const auto getStatic=[&](const char* n,const char* s){auto f=env->GetStaticFieldID(cls,n,s);if(ClearException())return static_cast<jfieldID>(nullptr);return f;};
    const auto get=[&](const char* n,const char* s){auto f=env->GetFieldID(cls,n,s);if(ClearException())return static_cast<jfieldID>(nullptr);return f;};
    jfieldID i=getStatic(m.singleton,singletonSig.c_str()),w=get(m.world,m.worldSig),p=get(m.player,m.playerSig),s=get(m.screen,m.screenSig),d=m.delay?get(m.delay,"I"):nullptr;
    if(!i||!w||!p||!s||(m.delay&&!d))return false;
    auto ref=static_cast<jclass>(env->NewGlobalRef(cls)); if(!ref || ClearException())return false;
    ResetFields();minecraft=ref;instance=i;world=w;player=p;screen=s;delay=d;obfuscatedMapping=(&m==&mappings[1]);activeMapping=&m;
    if(m.fpsName)debugFpsField=getStatic(m.fpsName,"I");
    else if(obfuscatedMapping)debugFpsField=getStatic("ao","I");
    else {debugFpsField=getStatic("debugFPS","I");if(!debugFpsField)debugFpsField=getStatic("field_71470_ab","I");}
    return true;
}
void RefreshJumpMapping(){
 if(!env||!minecraft)return;
 jobject mc=env->GetStaticObjectField(minecraft,instance);if(ClearException()||!mc)return;
 jobject p=env->GetObjectField(mc,player);const bool failed=ClearException();env->DeleteLocalRef(mc);
 if(failed||!p)return;
 if(jumpPlayerClass&&env->IsInstanceOf(p,jumpPlayerClass)){env->DeleteLocalRef(p);return;}
 ResetJumpMapping();jclass cls=env->GetObjectClass(p);env->DeleteLocalRef(p);if(ClearException()||!cls)return;
 const char* namesNormal[]={"jumpTicks","field_70773_bE"};const char* namesObfuscated[]={"bn"};
 const auto find=[&](const char* name){jfieldID f=env->GetFieldID(cls,name,"I");if(ClearException())return static_cast<jfieldID>(nullptr);return f;};
 if(activeMapping&&activeMapping->jumpName)jumpTicks=find(activeMapping->jumpName);
 else if(obfuscatedMapping){for(const char* name:namesObfuscated)if((jumpTicks=find(name)))break;}
 else {for(const char* name:namesNormal)if((jumpTicks=find(name)))break;}
 if(jumpTicks){jumpPlayerClass=static_cast<jclass>(env->NewGlobalRef(cls));if(ClearException()||!jumpPlayerClass)jumpTicks=nullptr;}
 env->DeleteLocalRef(cls);
}
void RefreshUseMapping(){
 if(!env||!minecraft)return;
 jobject mc=env->GetStaticObjectField(minecraft,instance);if(ClearException()||!mc)return;
 jobject p=env->GetObjectField(mc,player);const bool failed=ClearException();env->DeleteLocalRef(mc);
 if(failed||!p)return;
 if(usePlayerClass&&env->IsInstanceOf(p,usePlayerClass)){env->DeleteLocalRef(p);return;}
 ResetUseMapping();jclass cls=env->GetObjectClass(p);env->DeleteLocalRef(p);if(ClearException()||!cls)return;
 const char* signature=activeMapping&&activeMapping->itemSig?activeMapping->itemSig:obfuscatedMapping?"Lzx;":"Lnet/minecraft/item/ItemStack;";
 const char* namesNormal[]={"itemInUse","field_71074_e"};const char* namesObfuscated[]={"g"};
 const auto find=[&](const char* name){jfieldID field=env->GetFieldID(cls,name,signature);if(ClearException())return static_cast<jfieldID>(nullptr);return field;};
 if(activeMapping&&activeMapping->useName)itemInUseField=find(activeMapping->useName);
 else if(obfuscatedMapping){for(const char* name:namesObfuscated)if((itemInUseField=find(name)))break;}
 else {for(const char* name:namesNormal)if((itemInUseField=find(name)))break;}
 if(itemInUseField){usePlayerClass=static_cast<jclass>(env->NewGlobalRef(cls));if(ClearException()||!usePlayerClass)itemInUseField=nullptr;}
 moduleSettings.rightGuardAvailable=itemInUseField!=nullptr;env->DeleteLocalRef(cls);
}
ItemUseState ReadItemUseState(){
 if(!env||!minecraft||!itemInUseField||!usePlayerClass)return ItemUseState::Unknown;
 jobject mc=env->GetStaticObjectField(minecraft,instance);if(ClearException()||!mc)return ItemUseState::Unknown;
 jobject p=env->GetObjectField(mc,player);bool error=ClearException();env->DeleteLocalRef(mc);
 if(error||!p)return ItemUseState::Unknown;
 if(!env->IsInstanceOf(p,usePlayerClass)){env->DeleteLocalRef(p);return ItemUseState::Unknown;}
 jobject item=env->GetObjectField(p,itemInUseField);error=ClearException();env->DeleteLocalRef(p);
 if(error)return ItemUseState::Unknown;
 const ItemUseState state=item?ItemUseState::Active:ItemUseState::Idle;if(item)env->DeleteLocalRef(item);return state;
}
bool FindMinecraft() {
    if(!env||!vm)return false; jvmtiEnv* ti=nullptr;
    if(vm->GetEnv(reinterpret_cast<void**>(&ti),JVMTI_VERSION_1_2)!=JNI_OK||!ti)return false;
    jint count=0; jclass* classes=nullptr; if(ti->GetLoadedClasses(&count,&classes)!=JVMTI_ERROR_NONE||!classes)return false;
#ifdef BOULL_DIAGNOSTIC
    DiagnoseMappings(ti,count,classes);
#endif
    bool found=false;
    for(jint i=0;i<count;++i){char* sig=nullptr; if(!found&&ti->GetClassSignature(classes[i],&sig,nullptr)==JVMTI_ERROR_NONE&&sig){for(const auto& m:mappings)if(std::string(sig)==m.cls&&TryMapping(classes[i],m)){found=true;break;}}if(sig)ti->Deallocate(reinterpret_cast<unsigned char*>(sig));env->DeleteLocalRef(classes[i]);}
    ti->Deallocate(reinterpret_cast<unsigned char*>(classes));return found;
}
bool AttachJvm(){HMODULE jvm=GetModuleHandleW(L"jvm.dll");if(!jvm)return false;using GetVMs=jint(JNICALL*)(JavaVM**,jsize,jsize*);auto get=reinterpret_cast<GetVMs>(GetProcAddress(jvm,"JNI_GetCreatedJavaVMs"));jsize count=0;if(!get||get(&vm,1,&count)!=JNI_OK||count!=1||!vm)return false;return vm->AttachCurrentThread(reinterpret_cast<void**>(&env),nullptr)==JNI_OK;}
void ResetDelay(){
 if(!minecraft||!env||!delay)return; jobject mc=env->GetStaticObjectField(minecraft,instance); if(ClearException()||!mc)return;
 jobject w=env->GetObjectField(mc,world);bool error=ClearException(); jobject p=error?nullptr:env->GetObjectField(mc,player);error=ClearException()||error;
 jobject s=error?nullptr:env->GetObjectField(mc,screen);error=ClearException()||error;
 if(!error&&w&&p&&!s){env->SetIntField(mc,delay,0);ClearException();}
 if(s)env->DeleteLocalRef(s);if(p)env->DeleteLocalRef(p);if(w)env->DeleteLocalRef(w);env->DeleteLocalRef(mc);
}
// Recover from misses while AutoClicker is actively producing input.
// HitDelayFix additionally provides this behavior without AutoClicker.
void MaintainAttackDelay(bool autoClickActive=false){
 if(delayEnabled||autoClickActive)ResetDelay();
}
void ResetJumpDelay(){
 if(!minecraft||!env||!jumpTicks||!jumpPlayerClass)return;
 jobject mc=env->GetStaticObjectField(minecraft,instance);if(ClearException()||!mc)return;
 jobject w=env->GetObjectField(mc,world);bool error=ClearException();
 jobject p=error?nullptr:env->GetObjectField(mc,player);error=ClearException()||error;
 jobject s=error?nullptr:env->GetObjectField(mc,screen);error=ClearException()||error;
 if(!error&&w&&p&&!s&&env->IsInstanceOf(p,jumpPlayerClass)){env->SetIntField(p,jumpTicks,0);ClearException();}
 if(s)env->DeleteLocalRef(s);if(p)env->DeleteLocalRef(p);if(w)env->DeleteLocalRef(w);env->DeleteLocalRef(mc);
}
void Click(bool right,bool releaseAfterDown=true){POINT pt{};if(!GetCursorPos(&pt)||!ScreenToClient(game,&pt))return;const LPARAM pos=MAKELPARAM(static_cast<short>(pt.x),static_cast<short>(pt.y));if(PostMessageW(game,right?WM_RBUTTONDOWN:WM_LBUTTONDOWN,right?MK_RBUTTON:MK_LBUTTON,pos))RecordDispatch(right);if(releaseAfterDown)PostMessageW(game,right?WM_RBUTTONUP:WM_LBUTTONUP,0,pos);}
// Repeating DOWN without UP leaves an unchanged button state in some clients.
// UP/DOWN ends in the physical held state and retains block breaking.
void ClickHeldLeft(bool held){
 POINT pt{};if(!GetCursorPos(&pt)||!ScreenToClient(game,&pt))return;
 const LPARAM pos=MAKELPARAM(static_cast<short>(pt.x),static_cast<short>(pt.y));
 if(held&&moduleSettings.breakBlocks){
  if(!PostMessageW(game,WM_LBUTTONUP,0,pos))return;
  if(PostMessageW(game,WM_LBUTTONDOWN,MK_LBUTTON,pos))RecordDispatch(false);
 }else Click(false,true);
}
// SDL consumes system mouse transitions. End each pair in the original
// button state so that a physical hold still ends on the physical release.
void ClickLocalLeft(HWND window, bool requireHold, bool right=false) {
    if (GetForegroundWindow()!=window) return;
    GUITHREADINFO gui{sizeof(gui)};
    POINT pt{};
    const DWORD thread=GetWindowThreadProcessId(window,nullptr);
    const bool captured=thread && GetGUIThreadInfo(thread,&gui) && gui.hwndCapture;
    const HWND recipient=captured ? gui.hwndCapture :
        (GetCursorPos(&pt) ? WindowFromPoint(pt) : nullptr);
    if (!recipient || GetAncestor(recipient,GA_ROOT)!=window) {
        statusText="Click paused: mouse outside game";
        return;
    }
    const bool held=GetAsyncKeyState(right ? VK_RBUTTON : VK_LBUTTON)<0;
    if ((requireHold && !held) || GetForegroundWindow()!=window) return;
    INPUT events[2]{};
    events[0].type=events[1].type=INPUT_MOUSE;
    const DWORD up=right ? MOUSEEVENTF_RIGHTUP : MOUSEEVENTF_LEFTUP;
    const DWORD down=right ? MOUSEEVENTF_RIGHTDOWN : MOUSEEVENTF_LEFTDOWN;
    events[0].mi.dwFlags=held ? up : down;
    events[1].mi.dwFlags=held ? down : up;
    const UINT sent=SendInput(2,events,sizeof(INPUT));
    if (sent!=2) {
        // If only DOWN was submitted, release it even if focus has changed.
        if (sent==1 && !held) SendInput(1,&events[1],sizeof(INPUT));
        if(right)rightEnabled=false;else leftEnabled=false;
        statusText="Click paused: Windows input error";
        return;
    }
    RecordDispatch(right);
    static unsigned count=0;
    statusText="Sent to Windows: "+std::to_string(++count);
}
void ReleaseRightClick(){POINT pt{};if(!GetCursorPos(&pt)||!ScreenToClient(game,&pt))return;PostMessageW(game,WM_RBUTTONUP,0,MAKELPARAM(static_cast<short>(pt.x),static_cast<short>(pt.y)));}
bool IsWorldReady(){
#ifdef BOULL_LOCAL_PANEL
 // Some SDL modes confine a visible cursor instead of hiding it.
 if (!game || GetForegroundWindow()!=game) return false;
 CURSORINFO cursor{sizeof(CURSORINFO)};
 if (GetCursorInfo(&cursor) && !(cursor.flags & CURSOR_SHOWING)) return true;
 RECT clip{}, client{};
 if (!GetClipCursor(&clip) || !GetClientRect(game,&client)) return false;
 POINT origin{};
 if (!ClientToScreen(game,&origin)) return false;
 OffsetRect(&client,origin.x,origin.y);
 RECT desktop{GetSystemMetrics(SM_XVIRTUALSCREEN),GetSystemMetrics(SM_YVIRTUALSCREEN),0,0};
 desktop.right=desktop.left+GetSystemMetrics(SM_CXVIRTUALSCREEN);
 desktop.bottom=desktop.top+GetSystemMetrics(SM_CYVIRTUALSCREEN);
 return !EqualRect(&clip,&desktop) && !IsRectEmpty(&clip) &&
     clip.left>=client.left && clip.right<=client.right &&
     clip.top>=client.top && clip.bottom<=client.bottom;
#else
 if(!env||!minecraft)return false;
 jobject mc=env->GetStaticObjectField(minecraft,instance);if(ClearException()||!mc)return false;
 jobject w=env->GetObjectField(mc,world);bool error=ClearException();
 jobject p=error?nullptr:env->GetObjectField(mc,player);error=ClearException()||error;
 jobject s=error?nullptr:env->GetObjectField(mc,screen);error=ClearException()||error;
 const bool ready=!error&&w&&p&&!s;
 if(s)env->DeleteLocalRef(s);if(p)env->DeleteLocalRef(p);if(w)env->DeleteLocalRef(w);env->DeleteLocalRef(mc);return ready;
#endif
}
BOOL CALLBACK FindGame(HWND window,LPARAM){if(!IsWindowVisible(window))return TRUE;DWORD pid=0;GetWindowThreadProcessId(window,&pid);if(pid!=GetCurrentProcessId())return TRUE;wchar_t cls[128]{};if(GetClassNameW(window,cls,128)&&(wcsstr(cls,L"LWJGL")||wcsstr(cls,L"GLFW")||wcscmp(cls,L"SDL_app")==0)){game=window;return FALSE;}return TRUE;}
void UpdateMouseBind(bool down,bool focused){if(down&&!mouseBindWasDown&&!capturingBind&&focused)leftEnabled=!leftEnabled;mouseBindWasDown=down;}
constexpr bool LeftClickTriggered(bool held,bool onlyWhileHolding){return held||!onlyWhileHolding;}
std::chrono::steady_clock::duration NextLeftInterval(){
 if(IsPacedMapping())return leftBands.Next<std::chrono::steady_clock>(moduleSettings.leftMin,moduleSettings.leftMax,clickRng);
 return ClickTiming::Next<std::chrono::steady_clock>(moduleSettings.leftMin,moduleSettings.leftMax,clickRng,smoothCps,targetCps,targetClicks,cpsInitialized);
}
#include "presence_game.inc"
void Tick(){const auto now=std::chrono::steady_clock::now();
 if(mapped&&env&&minecraft&&Presence::enabled&&!PartyBadge::running&&now>=nextBadgeAttempt){
  PartyBadge::Start(vm,env,minecraft,instance,static_cast<size_t>(activeMapping-mappings));nextBadgeAttempt=now+std::chrono::seconds(5);
 }
 if(game&&GetForegroundWindow()==game)UpdateDispatchSample(now);
 else {dispatchSampleStart={};leftDispatched=rightDispatched=0;}
 moduleSettings.cheatBreakerProfile=activeMapping==&mappings[2]||activeMapping==&mappings[4];
 moduleSettings.cmClientProfile=activeMapping==&mappings[3];
 if(!mapped&&env&&now>=nextMappingAttempt){mapped=FindMinecraft();nextMappingAttempt=now+std::chrono::seconds(5);}
 if(mapped&&now>=nextMappingAttempt){RefreshJumpMapping();RefreshUseMapping();nextMappingAttempt=now+std::chrono::seconds(5);}
 if(moduleSettings.watermark&&debugFpsField&&env&&minecraft&&now>=nextFpsCheck){const jint value=env->GetStaticIntField(minecraft,debugFpsField);if(!ClearException())gameFps=value>=0&&value<10000?value:-1;nextFpsCheck=now+std::chrono::seconds(1);}
#ifdef BOULL_LOCAL_PANEL
 if(!IsWindow(game)){PostMessageW(panel,WM_CLOSE,0,0);return;}
#else
 if(!game||!IsWindow(game)){game=nullptr;EnumWindows(FindGame,0);}
#endif
 UpdatePresence();
 UpdateMouseBind((GetAsyncKeyState(static_cast<int>(clickerKey))&0x8000)!=0,game&&GetForegroundWindow()==game);
 if(!game||GetForegroundWindow()!=game){nextLeft={};rightClickGuard.Reset();cpsInitialized=false;cachedWorldReady=false;cachedItemUse=ItemUseState::Unknown;nextJavaCheck={};nextItemUseCheck={};return;}
 const bool heldLeft=(GetAsyncKeyState(VK_LBUTTON)&0x8000)!=0;
 const bool heldRight=(GetAsyncKeyState(VK_RBUTTON)&0x8000)!=0;
 const bool leftTriggered=LeftClickTriggered(heldLeft,moduleSettings.onlyWhileHolding);
 const bool needWorld=(leftEnabled&&leftTriggered&&moduleSettings.inventory)||(rightEnabled&&heldRight);
 if(now>=nextJavaCheck){cachedWorldReady=IsWorldReady();nextJavaCheck=now+std::chrono::milliseconds(50);if(jumpEnabled)ResetJumpDelay();}
 const bool inWorld=!needWorld||cachedWorldReady;
 const bool leftActive=leftEnabled&&leftTriggered&&(!moduleSettings.inventory||inWorld);
 MaintainAttackDelay(leftActive);
 if(leftActive){
  if(nextLeft==std::chrono::steady_clock::time_point{})nextLeft=now+NextLeftInterval();
  if(now>=nextLeft){
   MaintainAttackDelay(true);
#ifdef BOULL_LOCAL_PANEL
   ClickLocalLeft(game,moduleSettings.onlyWhileHolding);
#else
   wchar_t windowClass[64]{};
   if(GetClassNameW(game,windowClass,64) && wcscmp(windowClass,L"SDL_app")==0)
       ClickLocalLeft(game,moduleSettings.onlyWhileHolding);
   else if(IsPacedMapping())ClickHeldLeft(heldLeft);
   else Click(false,!moduleSettings.breakBlocks||!heldLeft);
#endif
   const auto interval=NextLeftInterval();
   nextLeft=IsPacedMapping() ? ClickTiming::AdvanceDeadline(nextLeft,now,interval) : now+interval;}
 }else{
#ifdef BOULL_LOCAL_PANEL
  if(leftEnabled && leftTriggered && moduleSettings.inventory && !inWorld)
      statusText="Click paused: inventory / cursor visible";
#endif
  nextLeft={};cpsInitialized=false;}
 if(rightEnabled&&heldRight&&inWorld){
  if(now>=nextItemUseCheck){cachedItemUse=ReadItemUseState();nextItemUseCheck=now+std::chrono::milliseconds(10);}
  const auto interval=[&]{const double rate=std::uniform_real_distribution<double>(moduleSettings.rightMin,moduleSettings.rightMax)(clickRng);return std::chrono::duration_cast<std::chrono::steady_clock::duration>(std::chrono::duration<double>(1.0/rate));};
  wchar_t windowClass[64]{};
  const bool sdl=GetClassNameW(game,windowClass,64) && wcscmp(windowClass,L"SDL_app")==0;
  const bool paced=IsPacedMapping();
  if(paced&&rightPeriod==std::chrono::steady_clock::duration{})
      rightPeriod=rightBands.Next<std::chrono::steady_clock>(moduleSettings.rightMin,moduleSettings.rightMax,clickRng);
  const auto period=paced ? rightPeriod : interval();
  const auto hold=RightClickGuard::ProbeHold(period);
  const auto action=rightClickGuard.Update(now,true,true,true,cachedItemUse,period,hold);
  if(paced&&action==RightClickAction::Down&&cachedItemUse==ItemUseState::Idle)
      rightPeriod=rightBands.Next<std::chrono::steady_clock>(moduleSettings.rightMin,moduleSettings.rightMax,clickRng);
  if(sdl) {
      // Preserve the physical hold while food, bows or other held items are active.
      if(action==RightClickAction::Down && cachedItemUse==ItemUseState::Idle)
          ClickLocalLeft(game,true,true);
  } else {
      if(action==RightClickAction::Down)Click(true,false);
      else if(action==RightClickAction::Up)ReleaseRightClick();
  }
 }else {rightClickGuard.Reset();rightPeriod={};cachedItemUse=ItemUseState::Unknown;nextItemUseCheck={};}
}
void RegisterClickerKey(HWND w,UINT key){
    if(hotkeyRegistered)UnregisterHotKey(w,1);hotkeyRegistered=false;
    if(key==VK_XBUTTON1||key==VK_XBUTTON2){clickerKey=key;mouseBindWasDown=true;bindLabel=key==VK_XBUTTON1?"Mouse 4":"Mouse 5";statusText="AutoClicker keybind";return;}
    clickerKey=key;mouseBindWasDown=(GetAsyncKeyState(static_cast<int>(key))&0x8000)!=0;wchar_t wide[80]{};char utf8[160]{};
    const UINT scan=MapVirtualKeyW(key,MAPVK_VK_TO_VSC);const LONG code=static_cast<LONG>(scan<<16);
    if(GetKeyNameTextW(code,wide,80)&&WideCharToMultiByte(CP_UTF8,0,wide,-1,utf8,160,nullptr,nullptr))bindLabel=utf8;else bindLabel="Key "+std::to_string(key);
    statusText="AutoClicker keybind";
}
bool CreateTarget(){Microsoft::WRL::ComPtr<ID3D11Texture2D> buffer;if(FAILED(swapChain->GetBuffer(0,IID_PPV_ARGS(buffer.GetAddressOf()))))return false;return SUCCEEDED(device->CreateRenderTargetView(buffer.Get(),nullptr,target.ReleaseAndGetAddressOf()));}
LRESULT CALLBACK WindowProc(HWND w,UINT msg,WPARAM wp,LPARAM lp){
 if(msg==WM_NCHITTEST){POINT pt{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};if(ScreenToClient(w,&pt)){const ImVec2 p=AnimeUI::UnprojectTiltMouse(ImVec2(static_cast<float>(pt.x),static_cast<float>(pt.y)));if(p.x>=0&&p.x<820&&p.y>=0&&p.y<58)return HTCAPTION;}return HTCLIENT;}
 if(msg==WM_XBUTTONDOWN&&capturingBind){capturingBind=false;RegisterClickerKey(w,GET_XBUTTON_WPARAM(wp)==XBUTTON1?VK_XBUTTON1:VK_XBUTTON2);return TRUE;}
 if(msg==WM_KEYDOWN&&capturingBind){capturingBind=false;RegisterClickerKey(w,wp==VK_ESCAPE?clickerKey:static_cast<UINT>(wp));return 0;}
 if(msg==WM_HOTKEY&&wp==1){leftEnabled=!leftEnabled;return 0;}
 if(ImGui::GetCurrentContext()&&ImGui_ImplWin32_WndProcHandler(w,msg,wp,lp))return 1;
 switch(msg){case WM_SIZE:if(swapChain&&wp!=SIZE_MINIMIZED){target.Reset();if(SUCCEEDED(swapChain->ResizeBuffers(0,LOWORD(lp),HIWORD(lp),DXGI_FORMAT_UNKNOWN,0)))CreateTarget();}return 0;
 case WM_CLOSE:DestroyWindow(w);return 0;case WM_DESTROY:if(hotkeyRegistered)UnregisterHotKey(w,1);PostQuitMessage(0);return 0;default:return DefWindowProcW(w,msg,wp,lp);}
}
bool CreateGraphics(HWND w){
 D3D_FEATURE_LEVEL level{};const D3D_FEATURE_LEVEL levels[]={D3D_FEATURE_LEVEL_11_0,D3D_FEATURE_LEVEL_10_0};
 if(FAILED(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,D3D11_CREATE_DEVICE_BGRA_SUPPORT,levels,2,D3D11_SDK_VERSION,device.ReleaseAndGetAddressOf(),&level,context.ReleaseAndGetAddressOf())))return false;
 Microsoft::WRL::ComPtr<IDXGIDevice> dxgi;Microsoft::WRL::ComPtr<IDXGIAdapter> adapter;Microsoft::WRL::ComPtr<IDXGIFactory2> factory;Microsoft::WRL::ComPtr<IDXGISwapChain1> chain;
 if(FAILED(device.As(&dxgi))||FAILED(dxgi->GetAdapter(&adapter))||FAILED(adapter->GetParent(IID_PPV_ARGS(factory.GetAddressOf()))))return false;
 DXGI_SWAP_CHAIN_DESC1 desc{};desc.Width=820;desc.Height=540;desc.Format=DXGI_FORMAT_B8G8R8A8_UNORM;desc.SampleDesc.Count=1;desc.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;desc.BufferCount=2;desc.SwapEffect=DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;desc.AlphaMode=DXGI_ALPHA_MODE_PREMULTIPLIED;
 if(FAILED(factory->CreateSwapChainForComposition(device.Get(),&desc,nullptr,&chain))||FAILED(chain.As(&swapChain)))return false;
 if(FAILED(DCompositionCreateDevice(dxgi.Get(),IID_PPV_ARGS(composition.GetAddressOf())))||FAILED(composition->CreateTargetForHwnd(w,TRUE,&compositionTarget))||FAILED(composition->CreateVisual(&compositionVisual))||FAILED(compositionVisual->SetContent(chain.Get()))||FAILED(compositionTarget->SetRoot(compositionVisual.Get()))||FAILED(composition->Commit()))return false;
 return CreateTarget();
}
LRESULT CALLBACK HudWindowProc(HWND w,UINT msg,WPARAM wp,LPARAM lp){
 if(msg==WM_NCHITTEST)return HTTRANSPARENT;
 if(msg==WM_MOUSEACTIVATE)return MA_NOACTIVATE;
 return DefWindowProcW(w,msg,wp,lp);
}
bool CreateHud(){
 WNDCLASSW wc{};wc.hInstance=self;wc.lpfnWndProc=HudWindowProc;wc.lpszClassName=L"Boull.Hud";
 if(!RegisterClassW(&wc))return false;
 hudWindow=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|WS_EX_LAYERED|WS_EX_TRANSPARENT|WS_EX_NOREDIRECTIONBITMAP,wc.lpszClassName,L"Boull HUD",WS_POPUP,0,0,1,1,nullptr,nullptr,self,nullptr);
 if(!hudWindow)return false;
 if(!SetLayeredWindowAttributes(hudWindow,0,255,LWA_ALPHA))return false;
 Microsoft::WRL::ComPtr<IDXGIDevice> dxgi;Microsoft::WRL::ComPtr<IDXGIAdapter> adapter;Microsoft::WRL::ComPtr<IDXGIFactory2> factory;
 if(FAILED(device.As(&dxgi))||FAILED(dxgi->GetAdapter(&adapter))||FAILED(adapter->GetParent(IID_PPV_ARGS(factory.GetAddressOf()))))return false;
 DXGI_SWAP_CHAIN_DESC1 d{};d.Width=1;d.Height=1;d.Format=DXGI_FORMAT_B8G8R8A8_UNORM;d.SampleDesc.Count=1;d.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;d.BufferCount=2;d.SwapEffect=DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;d.AlphaMode=DXGI_ALPHA_MODE_PREMULTIPLIED;
 if(FAILED(factory->CreateSwapChainForComposition(device.Get(),&d,nullptr,&hudChain))||FAILED(composition->CreateTargetForHwnd(hudWindow,TRUE,&hudCompositionTarget))||FAILED(composition->CreateVisual(&hudVisual))||FAILED(hudVisual->SetContent(hudChain.Get()))||FAILED(hudCompositionTarget->SetRoot(hudVisual.Get()))||FAILED(composition->Commit()))return false;
 return true;
}
bool InitializeHudImGui(){
 menuImGuiContext=ImGui::GetCurrentContext();
 hudImGuiContext=ImGui::CreateContext();if(!hudImGuiContext){ImGui::SetCurrentContext(menuImGuiContext);return false;}
 ImGui::SetCurrentContext(hudImGuiContext);ImGuiIO& io=ImGui::GetIO();io.IniFilename=nullptr;io.LogFilename=nullptr;
 ImFontConfig fontConfig{};fontConfig.FontDataOwnedByAtlas=false;
 io.FontDefault=io.Fonts->AddFontFromMemoryTTF(const_cast<unsigned char*>(fonts::inter_regular_data),fonts::inter_regular_size,15.0f,&fontConfig);
 const bool initialized=ImGui_ImplDX11_Init(device.Get(),context.Get());
 if(!initialized){ImGui::DestroyContext(hudImGuiContext);hudImGuiContext=nullptr;}
 ImGui::SetCurrentContext(menuImGuiContext);return initialized;
}
bool UpdateHudBounds(){
 const HWND foreground=GetForegroundWindow();
 if(!hudWindow||!game||!IsWindow(game)||IsIconic(game)||(foreground!=game&&foreground!=panel)){if(hudWindow && IsWindowVisible(hudWindow))ShowWindow(hudWindow,SW_HIDE);return false;}
 RECT client{};POINT origin{};if(!GetClientRect(game,&client)||!ClientToScreen(game,&origin))return false;
 const int width=client.right-client.left,height=client.bottom-client.top;if(width<=0||height<=0)return false;
 if(width!=hudWidth||height!=hudHeight){
  hudTarget.Reset();if(FAILED(hudChain->ResizeBuffers(0,width,height,DXGI_FORMAT_UNKNOWN,0)))return false;
  Microsoft::WRL::ComPtr<ID3D11Texture2D> buffer;
  if(FAILED(hudChain->GetBuffer(0,IID_PPV_ARGS(buffer.GetAddressOf())))||FAILED(device->CreateRenderTargetView(buffer.Get(),nullptr,hudTarget.ReleaseAndGetAddressOf())))return false;
  hudWidth=width;hudHeight=height;
 }
 RECT bounds{};
 const RECT wanted{origin.x,origin.y,origin.x+width,origin.y+height};
 const bool moved=!GetWindowRect(hudWindow,&bounds) || !EqualRect(&bounds,&wanted);
 const bool topmost=(GetWindowLongPtrW(hudWindow,GWL_EXSTYLE)&WS_EX_TOPMOST)!=0;
 if((moved || !topmost) &&
    !SetWindowPos(hudWindow,HWND_TOPMOST,origin.x,origin.y,width,height,SWP_NOACTIVATE))
     return false;
 return true;
}
void NotifyHud(const std::string& text){
 if(!moduleSettings.notifications)return;
 const auto now=std::chrono::steady_clock::now();
 if(hudNotifications.size()>=4){auto& oldest=hudNotifications[hudNotifications.size()-4];oldest.until=(std::min)(oldest.until,now+std::chrono::milliseconds(320));}
 hudNotifications.push_back({text,now,now+std::chrono::seconds(3)});if(hudNotifications.size()>8)hudNotifications.pop_front();
}
void TrackModuleChanges(){
 static std::array<bool,7> previous{};static bool initialized=false;
 const std::array<bool,7> current{leftEnabled,rightEnabled,delayEnabled,jumpEnabled,moduleSettings.arrayList,moduleSettings.notifications,moduleSettings.watermark};
 static const char* names[]={"AutoClicker","RightClicker","HitDelayFix","NoJumpDelay","ArrayList","Notifications","Watermark"};
 if(initialized&&moduleSettings.notifications)for(size_t i=0;i<current.size();++i)if(current[i]!=previous[i]){
  NotifyHud(std::string(names[i])+(current[i]?" enabled":" disabled"));
 }
 previous=current;initialized=true;
 if(!moduleSettings.notifications)hudNotifications.clear();
}
ImU32 HudBackground(int opacity){return HudCards::Alpha(7,14,18,((std::clamp)(opacity,0,100)*255+50)/100);}
float HudTextSize(){return (std::max)(10.0f,std::floor(14.0f*moduleSettings.hudTextScale/100.0f+0.5f));}
void DrawWatermark(ImDrawList* draw,ImFont* font,ImVec2 viewport,ImU32 accent,int fps){
 const float fontSize=HudTextSize();
 const char* name=moduleSettings.watermarkName[0]?moduleSettings.watermarkName:"Boull";
 char fpsText[32]{};if(moduleSettings.watermarkFps&&fps>=0)std::snprintf(fpsText,sizeof(fpsText),"%d fps",fps);
 const ImVec2 size=HudCards::WatermarkSize(font,fontSize,name,fpsText,"",nullptr);
 const ImVec2 pos=HudCards::WatermarkPosition(viewport,size,moduleSettings.watermarkX,moduleSettings.watermarkY);
 HudCards::Watermark(draw,font,pos,fontSize,name,fpsText,"",accent,moduleSettings.watermarkBackground,HudBackground(moduleSettings.watermarkOpacity),moduleSettings.watermarkShadow,nullptr);
}
bool hudHadContent=false;
void RenderHud(){
 TrackModuleChanges();
 const auto now=std::chrono::steady_clock::now();std::erase_if(hudNotifications,[&](const Notification& notification){return notification.until<=now;});
 // Keep a transparent surface between notifications. Showing and hiding
 // a full-monitor topmost window per toast disrupts fullscreen composition.
 if(!moduleSettings.arrayList&&!moduleSettings.watermark&&!moduleSettings.notifications){
  if(hudWindow && IsWindowVisible(hudWindow))ShowWindow(hudWindow,SW_HIDE);
  return;
 }
 const bool hasContent=moduleSettings.watermark || !hudNotifications.empty() ||
     (moduleSettings.arrayList &&
      ((leftEnabled&&!moduleSettings.hideLeftFromArray) ||
       (rightEnabled&&!moduleSettings.hideRightFromArray) ||
       (delayEnabled&&!moduleSettings.hideHitDelayFromArray) ||
       (jumpEnabled&&!moduleSettings.hideJumpDelayFromArray)));
 if(!hasContent && !hudHadContent)return;
 if(!UpdateHudBounds())return;
 if(!hasContent) {
     const float transparent[4]={0,0,0,0};
     context->ClearRenderTargetView(hudTarget.Get(),transparent);
     if(SUCCEEDED(hudChain->Present(0,DXGI_PRESENT_DO_NOT_WAIT)))hudHadContent=false;
     return;
 }
 ImGui::SetCurrentContext(hudImGuiContext);
 ImGui_ImplDX11_NewFrame();ImGuiIO& io=ImGui::GetIO();io.DisplaySize=ImVec2(static_cast<float>(hudWidth),static_cast<float>(hudHeight));io.DeltaTime=1.0f/60.0f;ImGui::NewFrame();
 ImDrawList* dl=ImGui::GetBackgroundDrawList();ImFont* font=ImGui::GetFont();
 const double seconds=std::chrono::duration<double>(now.time_since_epoch()).count();const float blend=static_cast<float>((1.0-std::cos(seconds*6.283185307179586/10.0))*0.5*0.28);
 const ImVec4 color=AnimeUI::g_accent_f;const ImU32 accent=ImGui::ColorConvertFloat4ToU32(ImVec4(color.x+(1-color.x)*blend,color.y+(1-color.y)*blend,color.z+(1-color.z)*blend,1));
 if(moduleSettings.watermark)DrawWatermark(dl,font,io.DisplaySize,accent,gameFps);
 if(moduleSettings.arrayList){
  struct Entry{std::string name,tag;float width,nameWidth;int id;};std::vector<Entry> entries;
  const float fontSize=HudTextSize();
  const float spacing=HudCards::TextWidth(font,fontSize," ");
  const auto add=[&](const char* name,bool enabled,int id,std::string tag){if(!enabled)return;if(!moduleSettings.arrayTags)tag.clear();const float nw=HudCards::TextWidth(font,fontSize,name);const float w=nw+(tag.empty()?0:spacing+HudCards::TextWidth(font,fontSize,tag.c_str()));entries.push_back({name,std::move(tag),w,nw,id});};
  const auto cpsTag=[](int min,int max){return min==max?std::to_string(min)+"cps":std::to_string(min)+"-"+std::to_string(max)+"cps";};
  add("AutoClicker",leftEnabled&&!moduleSettings.hideLeftFromArray,0,cpsTag(moduleSettings.leftMin,moduleSettings.leftMax));add("RightClicker",rightEnabled&&!moduleSettings.hideRightFromArray,1,cpsTag(moduleSettings.rightMin,moduleSettings.rightMax));add("HitDelayFix",delayEnabled&&!moduleSettings.hideHitDelayFromArray,2,"");add("NoJumpDelay",jumpEnabled&&!moduleSettings.hideJumpDelayFromArray,3,"");
  std::sort(entries.begin(),entries.end(),[](const Entry& a,const Entry& b){return a.width>b.width;});
  const float right=static_cast<float>(hudWidth)-(moduleSettings.arrayModern?4.0f:8.0f);
  const float top=(std::max)(2.0f,4.0f+moduleSettings.arrayPositionY*(hudHeight-8.0f)/100.0f-8.0f);
  const float advance=moduleSettings.arrayModern?HudCards::ModernArrayListRowLayout(right,top,0,fontSize).advance:fontSize+2.0f;
  static std::array<float,4> rows{};const float rowBlend=1.0f-std::exp(-16.0f*io.DeltaTime);
  for(size_t i=0;i<entries.size();++i){const auto& e=entries[i];rows[e.id]+=(static_cast<float>(i)-rows[e.id])*rowBlend;const float y=top+rows[e.id]*advance;
   HudCards::ArrayListRowLayout layout{};
   if(moduleSettings.arrayModern){layout=HudCards::ModernArrayListRowLayout(right,y,e.width,fontSize);HudCards::ModernArrayListBackground(dl,layout,HudBackground(moduleSettings.arrayOpacity));}
   else {const float inset=3*fontSize/14;layout={ImVec2(right-e.width-inset,y-1),ImVec2(right+inset,y+fontSize+1),ImVec2(right-e.width,y),advance,inset};}
   HudCards::ShadowedText(dl,font,fontSize,layout.text,accent,e.name.c_str(),moduleSettings.arrayShadow);
   if(!e.tag.empty())HudCards::ShadowedText(dl,font,fontSize,ImVec2(layout.text.x+e.nameWidth+spacing,layout.text.y),HudCards::ArrayListTagColor(),e.tag.c_str(),moduleSettings.arrayShadow);
  }
 }
 static auto lastNotificationFrame=now;const float delta=(std::clamp)(std::chrono::duration<float>(now-lastNotificationFrame).count(),0.0f,0.1f);lastNotificationFrame=now;
 const float movement=1.0f-std::exp(-14.0f*delta);
 float y=static_cast<float>(hudHeight)-25.0f;
 for(auto it=hudNotifications.rbegin();it!=hudNotifications.rend();++it){
  if(!it->positioned){it->renderY=y;it->positioned=true;}else it->renderY+=(y-it->renderY)*movement;
  const auto animation=NotificationAnimation::Evaluate(now,it->created,it->until);
  const ImVec2 size=ImGui::CalcTextSize(it->text.c_str());const float x=static_cast<float>(hudWidth)-size.x-35+animation.offsetX;
  dl->AddRectFilled(ImVec2(x,it->renderY-25),ImVec2(x+size.x+23,it->renderY+1),HudCards::Alpha(16,17,22,190,animation.opacity),5);
  dl->AddText(ImVec2(x+8,it->renderY-20),HudCards::Alpha(255,255,255,255,animation.opacity),it->text.c_str());y-=32;
 }
 ImGui::Render();const float clear[4]={0,0,0,0};ID3D11RenderTargetView* view=hudTarget.Get();context->OMSetRenderTargets(1,&view,nullptr);context->ClearRenderTargetView(view,clear);ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());const HRESULT presented=hudChain->Present(0,DXGI_PRESENT_DO_NOT_WAIT);
 if(SUCCEEDED(presented))hudHadContent=true;
 // Publish the window only after its first initialized transparent frame.
 if(SUCCEEDED(presented) && !IsWindowVisible(hudWindow))
     SetWindowPos(hudWindow,HWND_TOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE|SWP_SHOWWINDOW);
 ImGui::SetCurrentContext(menuImGuiContext);
}
bool CreateLogoTexture(){
 D3D11_TEXTURE2D_DESC desc{};desc.Width=360;desc.Height=78;desc.MipLevels=1;desc.ArraySize=1;desc.Format=DXGI_FORMAT_R8G8B8A8_UNORM;desc.SampleDesc.Count=1;desc.Usage=D3D11_USAGE_IMMUTABLE;desc.BindFlags=D3D11_BIND_SHADER_RESOURCE;
 D3D11_SUBRESOURCE_DATA data{};data.pSysMem=boullLogoRgba;data.SysMemPitch=360*4;
 Microsoft::WRL::ComPtr<ID3D11Texture2D> texture;
 if(FAILED(device->CreateTexture2D(&desc,&data,&texture)))return false;
 if(FAILED(device->CreateShaderResourceView(texture.Get(),nullptr,&logoTexture)))return false;
 AnimeUI::g_logoTexture=static_cast<ImTextureID>(reinterpret_cast<uintptr_t>(logoTexture.Get()));return true;
}
void RenderPanel(){
 bool requestBind=false,requestUnload=false;
 AnimeUI::RenderAutoClickMenu(leftEnabled,rightEnabled,delayEnabled,jumpEnabled,mapped&&delay!=nullptr,jumpTicks!=nullptr,hudReady,cps,capturingBind,bindLabel,statusText,requestBind,requestUnload);
 if(!OfflineProfiles::requested.empty()){auto name=std::move(OfflineProfiles::requested);OfflineProfiles::requested.clear();if(ApplyOfflineProfile(vm,env,minecraft,instance,world,name,OfflineProfiles::status)){OfflineProfiles::current=name;NotifyHud("Profile "+name+" applied");}}
 if(OfflineProfiles::restoreRequested){OfflineProfiles::restoreRequested=false;if(RestoreOriginalSession(env,minecraft,instance,world,OfflineProfiles::status)){OfflineProfiles::current.clear();NotifyHud("Original profile restored");}}
 if(requestBind){capturingBind=true;if(hotkeyRegistered){UnregisterHotKey(panel,1);hotkeyRegistered=false;}statusText="Press a key or Mouse 4/5; Esc cancels.";SetFocus(panel);}
 if(requestUnload){leftEnabled=false;rightEnabled=false;delayEnabled=false;jumpEnabled=false;unloadRequested=true;}
}
DWORD WINAPI Run(void*){
 struct TimerResolution {
     bool active=timeBeginPeriod(1)==TIMERR_NOERROR;
     ~TimerResolution(){if(active)timeEndPeriod(1);}
 } timerResolution;
#ifdef BOULL_LOCAL_PANEL
 const bool attached=false;
#else
 const bool attached=AttachJvm();mapped=attached&&FindMinecraft();
 statusText=!attached?"JVM unavailable":mapped?"JVM connected / mappings ready":"JVM connected / mappings unresolved";
#endif
 WNDCLASSW wc{};wc.lpfnWndProc=WindowProc;wc.hInstance=self;wc.lpszClassName=L"Boull.Window";wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.hIcon=LoadIconW(self,MAKEINTRESOURCEW(2));wc.hbrBackground=reinterpret_cast<HBRUSH>(COLOR_WINDOW+1);
 if(!RegisterClassW(&wc)){ResetFields();if(attached)vm->DetachCurrentThread();return 1;}
 panel=CreateWindowExW(WS_EX_NOREDIRECTIONBITMAP,wc.lpszClassName,L"Boull",WS_POPUP,CW_USEDEFAULT,CW_USEDEFAULT,820,540,nullptr,nullptr,self,nullptr);
 if(!panel||!CreateGraphics(panel)){MessageBoxW(nullptr,L"Could not start the DirectX 11 window.",L"Boull",MB_OK|MB_ICONERROR);if(panel)DestroyWindow(panel);target.Reset();swapChain.Reset();context.Reset();device.Reset();UnregisterClassW(wc.lpszClassName,self);ResetFields();if(attached)vm->DetachCurrentThread();return 1;}
 if(!CreateLogoTexture())MessageBoxW(nullptr,L"Could not load the Boull logo.",L"Boull",MB_OK|MB_ICONWARNING);
 IMGUI_CHECKVERSION();ImGui::CreateContext();
 char winDir[MAX_PATH]{};const UINT winDirLen=GetWindowsDirectoryA(winDir,MAX_PATH);
 if(winDirLen>0&&winDirLen<MAX_PATH){
  const std::string fontDir=std::string(winDir)+"\\Fonts\\";
  const std::string regular=fontDir+"segoeui.ttf",bold=fontDir+"seguisb.ttf";
  ImGuiIO& io=ImGui::GetIO();
  if(GetFileAttributesA(regular.c_str())!=INVALID_FILE_ATTRIBUTES)io.FontDefault=io.Fonts->AddFontFromFileTTF(regular.c_str(),16.0f);
  if(GetFileAttributesA(bold.c_str())!=INVALID_FILE_ATTRIBUTES)AnimeUI::g_font_bold=io.Fonts->AddFontFromFileTTF(bold.c_str(),16.0f);
 }
 AnimeUI::g_drag_widget=false;AnimeUI::ApplyTheme();
 if(!ImGui_ImplWin32_Init(panel)){ImGui::DestroyContext();DestroyWindow(panel);target.Reset();swapChain.Reset();context.Reset();device.Reset();UnregisterClassW(wc.lpszClassName,self);ResetFields();if(attached)vm->DetachCurrentThread();return 1;}
 if(!ImGui_ImplDX11_Init(device.Get(),context.Get())){ImGui_ImplWin32_Shutdown();ImGui::DestroyContext();DestroyWindow(panel);target.Reset();swapChain.Reset();context.Reset();device.Reset();UnregisterClassW(wc.lpszClassName,self);ResetFields();if(attached)vm->DetachCurrentThread();return 1;}
 hudReady=CreateHud()&&InitializeHudImGui();
 Presence::Load();Presence::client.Start();
 RegisterClickerKey(panel,VK_F6);ShowWindow(panel,SW_SHOW);SetWindowPos(panel,nullptr,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOZORDER|SWP_SHOWWINDOW);UpdateWindow(panel);
 bool running=true;MSG msg{};auto nextFrame=std::chrono::steady_clock::now();while(running){while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){if(msg.message==WM_QUIT){running=false;break;}TranslateMessage(&msg);DispatchMessageW(&msg);}if(!running)break;
  Tick();const auto frameNow=std::chrono::steady_clock::now();if(frameNow<nextFrame){Sleep(1);continue;}nextFrame=frameNow+std::chrono::milliseconds(16);
  if(GetForegroundWindow()!=panel || IsIconic(panel)) {
      TrackModuleChanges();
      if(hudReady)RenderHud();
      continue;
  }
  ImGui_ImplDX11_NewFrame();ImGui_ImplWin32_NewFrame();
  POINT mouse{};if(GetForegroundWindow()==panel&&GetCursorPos(&mouse)&&ScreenToClient(panel,&mouse)){const ImVec2 pos=AnimeUI::UnprojectTiltMouse(ImVec2(static_cast<float>(mouse.x),static_cast<float>(mouse.y)));ImGui::GetIO().AddMousePosEvent(pos.x,pos.y);}
  ImGui::NewFrame();RenderPanel();ImGui::Render();
  if(unloadRequested){if(!PostMessageW(panel,WM_CLOSE,0,0)){unloadRequested=false;statusText="Could not close the window.";}}
  if(target){const float clear[4]={0,0,0,0};ID3D11RenderTargetView* view=target.Get();context->OMSetRenderTargets(1,&view,nullptr);context->ClearRenderTargetView(view,clear);ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());}
 #ifdef BOULL_LOCAL_PANEL
  // Keep input ticking when the game covers the panel.
  swapChain->Present(0,DXGI_PRESENT_DO_NOT_WAIT);
#else
  swapChain->Present(0,DXGI_PRESENT_DO_NOT_WAIT);
#endif
  if(hudReady)RenderHud();
 }
 Presence::client.Stop();badgeSafeToUnload=PartyBadge::Stop(env);
 if(hudWindow)DestroyWindow(hudWindow);hudTarget.Reset();hudVisual.Reset();hudCompositionTarget.Reset();hudChain.Reset();UnregisterClassW(L"Boull.Hud",self);
 if(hudImGuiContext){ImGui::SetCurrentContext(hudImGuiContext);ImGui_ImplDX11_Shutdown();ImGui::DestroyContext(hudImGuiContext);hudImGuiContext=nullptr;ImGui::SetCurrentContext(menuImGuiContext);}
 ImGui_ImplDX11_Shutdown();ImGui_ImplWin32_Shutdown();ImGui::DestroyContext();AnimeUI::g_logoTexture=ImTextureID_Invalid;logoTexture.Reset();target.Reset();compositionVisual.Reset();compositionTarget.Reset();composition.Reset();swapChain.Reset();context.Reset();device.Reset();ResetFields();if(attached)vm->DetachCurrentThread();UnregisterClassW(wc.lpszClassName,self);return 0;
}
}
#ifdef BOULL_LOCAL_PANEL
int RunLocalBoull(HWND gameWindow) {
    self=GetModuleHandleW(nullptr);
    game=gameWindow;
    return static_cast<int>(Run(nullptr));
}
#else
DWORD WINAPI RunDll(void* arg) {
    const DWORD rc=Run(arg);
    if(badgeSafeToUnload)FreeLibraryAndExitThread(self,rc);
    ExitThread(rc);
}
BOOL APIENTRY DllMain(HMODULE module,DWORD reason,LPVOID){if(reason==DLL_PROCESS_ATTACH){self=module;DisableThreadLibraryCalls(module);HANDLE thread=CreateThread(nullptr,0,RunDll,nullptr,0,nullptr);if(!thread)return FALSE;CloseHandle(thread);}return TRUE;}
#endif









