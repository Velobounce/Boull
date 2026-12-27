#include "../src/runtime.cpp"
#include <iostream>
#include <filesystem>

bool CheckPartyBadge(JNIEnv* e){
 if(!PartyBadge::Matches(u"\u00a7a[\u2605] Premium_2 [Clan]",{"premium_2"})||PartyBadge::Matches(u"Welcome Premium_2",{"premium_2"})||PartyBadge::Matches(u"OtherPlayer",{"premium_2"}))return false;
 HWND window=CreateWindowW(L"STATIC",L"Party icon fixture",WS_POPUP,0,0,32,32,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
 HDC dc=window?GetDC(window):nullptr;HGLRC gl=nullptr;
 struct Cleanup {JNIEnv* e;HWND& w;HDC& dc;HGLRC& gl;~Cleanup(){PartyBadge::Stop(e);wglMakeCurrent(nullptr,nullptr);if(gl)wglDeleteContext(gl);if(dc)ReleaseDC(w,dc);if(w)DestroyWindow(w);}} cleanup{e,window,dc,gl};
 if(!dc)return false;
 PIXELFORMATDESCRIPTOR format{};format.nSize=sizeof(format);format.nVersion=1;format.dwFlags=PFD_DRAW_TO_WINDOW|PFD_SUPPORT_OPENGL;format.iPixelType=PFD_TYPE_RGBA;format.cColorBits=24;
 const int pixel=ChoosePixelFormat(dc,&format);if(!pixel||!SetPixelFormat(dc,pixel,&format))return false;
 gl=wglCreateContext(dc);if(!gl||!wglMakeCurrent(dc,gl))return false;
 auto cls=e->FindClass("net/minecraft/client/Minecraft");if(!cls||!TryMapping(cls,mappings[0]))return false;
 auto fc=e->FindClass("net/minecraft/client/gui/FontRenderer"),tab=e->FindClass("net/minecraft/client/gui/GuiPlayerTabOverlay"),chat=e->FindClass("net/minecraft/client/gui/GuiChat"),render=e->FindClass("net/minecraft/client/renderer/entity/Render");
 auto tc=e->FindClass("net/minecraft/client/renderer/texture/DynamicTexture");if(!fc||!tab||!chat||!render||!tc)return false;
 jobject mc=e->GetStaticObjectField(cls,instance);auto fontField=e->GetFieldID(cls,"fontRendererObj","Lnet/minecraft/client/gui/FontRenderer;");jobject font=e->GetObjectField(mc,fontField);
 PartyBadge::SetMembers({"Premium_2"},std::chrono::steady_clock::now()+std::chrono::seconds(45));
 if(!PartyBadge::Start(vm,e,minecraft,instance,0)){std::cerr<<"Badge start failed: "<<PartyBadge::Status()<<"\n";return false;}
 auto width=e->GetStaticMethodID(tab,"width","(Lnet/minecraft/client/gui/FontRenderer;Ljava/lang/String;)I");auto draw=e->GetStaticMethodID(tab,"draw","(Lnet/minecraft/client/gui/FontRenderer;Ljava/lang/String;)I");
 auto last=e->GetStaticFieldID(fc,"lastDrawn","Ljava/lang/String;");jstring name=e->NewStringUTF("Premium_2");
 const int measured=e->CallStaticIntMethod(tab,width,font,name);
 if(e->ExceptionCheck()||measured!=67){std::cerr<<"Badge width failed: "<<measured<<"; "<<PartyBadge::Status()<<"\n";return false;}
 const int icon=PartyBadge::glyph;if(icon<0xe000||icon>0xf8ff)return false;
 const auto captured=[&]{auto str=static_cast<jstring>(e->GetStaticObjectField(fc,last));std::u16string out(static_cast<size_t>(e->GetStringLength(str)),0);e->GetStringRegion(str,0,static_cast<jsize>(out.size()),reinterpret_cast<jchar*>(out.data()));e->DeleteLocalRef(str);return out;};
 e->CallStaticIntMethod(tab,draw,font,name);auto decorated=captured();
 if(std::count(decorated.begin(),decorated.end(),static_cast<char16_t>(icon))!=1)return false;
 auto chatDraw=e->GetStaticMethodID(chat,"draw","(Lnet/minecraft/client/gui/FontRenderer;Ljava/lang/String;)I");e->CallStaticIntMethod(chat,chatDraw,font,name);
 if(captured()!=u"Premium_2")return false;
 auto label=e->GetStaticMethodID(render,"label","(Lnet/minecraft/client/gui/FontRenderer;Ljava/lang/String;)V");e->CallStaticVoidMethod(render,label,font,name);
 if(captured().back()!=static_cast<char16_t>(icon))return false;
 jstring stranger=e->NewStringUTF("OtherPlayer");e->CallStaticIntMethod(tab,draw,font,stranger);if(captured()!=u"OtherPlayer")return false;
 PartyBadge::SetMembers({},std::chrono::steady_clock::now()+std::chrono::seconds(45));e->CallStaticIntMethod(tab,draw,font,name);if(captured()!=u"Premium_2")return false;
 if(!PartyBadge::Stop(e))return false;
 auto bytes=static_cast<jbyteArray>(e->GetObjectField(font,e->GetFieldID(fc,"glyphWidth","[B")));jbyte restored=1;e->GetByteArrayRegion(bytes,icon,1,&restored);if(restored!=0)return false;
 auto tm=e->FindClass("net/minecraft/client/renderer/texture/TextureManager");if(e->GetStaticIntField(tm,e->GetStaticFieldID(tm,"deleted","I"))!=1)return false;
 for(jobject ref:{static_cast<jobject>(cls),static_cast<jobject>(fc),static_cast<jobject>(tab),static_cast<jobject>(chat),static_cast<jobject>(render),static_cast<jobject>(tc),mc,font,static_cast<jobject>(name),static_cast<jobject>(stranger),static_cast<jobject>(bytes),static_cast<jobject>(tm)})e->DeleteLocalRef(ref);
 return !e->ExceptionCheck();
}

int main(){
    wchar_t home[32768]{};char classes[32768]{};
    const DWORD hn=GetEnvironmentVariableW(L"JAVA_HOME",home,32768);
    const DWORD cn=GetEnvironmentVariableA("AUTOCLICKV_TEST_CLASSES",classes,32768);
    if(!hn||hn>=32768||!cn||cn>=32768){std::cerr<<"Missing test paths\n";return 1;}
    std::filesystem::path bin=std::filesystem::path(home)/L"jre"/L"bin";
    if(!std::filesystem::exists(bin/L"server"/L"jvm.dll"))bin=std::filesystem::path(home)/L"bin";
    if(!SetDllDirectoryW(bin.c_str()))return 2;
    HMODULE lib=LoadLibraryW((bin/L"server"/L"jvm.dll").c_str());if(!lib)return 3;
    using CreateVM=jint(JNICALL*)(JavaVM**,void**,void*);
    auto create=reinterpret_cast<CreateVM>(GetProcAddress(lib,"JNI_CreateJavaVM"));if(!create)return 4;
    std::string cp="-Djava.class.path="+std::string(classes);JavaVMOption opt{};opt.optionString=cp.data();
    JavaVMInitArgs args{};args.version=JNI_VERSION_1_8;args.nOptions=1;args.options=&opt;
    JavaVM* testVm{};JNIEnv* testEnv{};
    if(create(&testVm,reinterpret_cast<void**>(&testEnv),&args)!=JNI_OK)return 5;
    jclass cls=testEnv->FindClass("net/minecraft/client/Minecraft");if(!cls)return 6;
    auto staticId=testEnv->GetStaticFieldID(cls,"theMinecraft","Lnet/minecraft/client/Minecraft;");if(!staticId)return 7;
    jobject object=testEnv->GetStaticObjectField(cls,staticId);if(!object)return 8;
    if(!AttachJvm())return 9;
    if(TryMapping(cls,mappings[1])||testEnv->ExceptionCheck()){std::cerr<<"Invalid mapping was accepted or left an exception\n";return 9;}
    Mapping withoutDelay=mappings[0];withoutDelay.delay=nullptr;
    if(!TryMapping(cls,withoutDelay)||delay||testEnv->ExceptionCheck()){std::cerr<<"Mapping without a verified delay field failed\n";return 71;}
    ResetFields();
    if(!FindMinecraft()){std::cerr<<"Mapping was not found\n";return 9;}
    if(!debugFpsField||testEnv->GetStaticIntField(cls,debugFpsField)!=144){std::cerr<<"Game FPS field was not mapped\n";return 25;}
    if(!IsWorldReady()){std::cerr<<"Expected an active world\n";return 22;}
    std::string altStatus;
    if(ApplyOfflineProfile(vm,env,minecraft,instance,world,"TestUser",altStatus)){std::cerr<<"Accepted change while world open\n";return 34;}
    if(ApplyOfflineProfile(vm,env,minecraft,instance,world,"bad!",altStatus)){std::cerr<<"Accepted invalid nickname\n";return 35;}
    jobject savedWorld=testEnv->GetObjectField(object,world);testEnv->SetObjectField(object,world,nullptr);
    if(!ApplyOfflineProfile(vm,env,minecraft,instance,world,"TestUser",altStatus)){std::cerr<<"Profile apply failed: "<<altStatus<<"\n";return 36;}
    jfieldID sid=testEnv->GetFieldID(cls,"session","Lnet/minecraft/util/Session;");jobject sess=testEnv->GetObjectField(object,sid);jclass sc=testEnv->GetObjectClass(sess);jfieldID uname=testEnv->GetFieldID(sc,"username","Ljava/lang/String;");auto jname=static_cast<jstring>(testEnv->GetObjectField(sess,uname));const char* chars=testEnv->GetStringUTFChars(jname,nullptr);bool good=std::string(chars)=="TestUser";testEnv->ReleaseStringUTFChars(jname,chars);if(!good)return 37;
    testEnv->DeleteLocalRef(jname);testEnv->DeleteLocalRef(sc);testEnv->DeleteLocalRef(sess);
    if(!ApplyOfflineProfile(vm,env,minecraft,instance,world,"OtherUser",altStatus))return 39;
    testEnv->SetObjectField(object,world,savedWorld);if(RestoreOriginalSession(env,minecraft,instance,world,altStatus))return 40;
    testEnv->SetObjectField(object,world,nullptr);if(!RestoreOriginalSession(env,minecraft,instance,world,altStatus))return 41;
    sess=testEnv->GetObjectField(object,sid);sc=testEnv->GetObjectClass(sess);uname=testEnv->GetFieldID(sc,"username","Ljava/lang/String;");jname=static_cast<jstring>(testEnv->GetObjectField(sess,uname));chars=testEnv->GetStringUTFChars(jname,nullptr);good=std::string(chars)=="Original";testEnv->ReleaseStringUTFChars(jname,chars);if(!good)return 42;
    testEnv->DeleteLocalRef(jname);testEnv->DeleteLocalRef(sc);testEnv->DeleteLocalRef(sess);testEnv->SetObjectField(object,world,savedWorld);testEnv->DeleteLocalRef(savedWorld);
    RefreshJumpMapping();if(!jumpTicks||!jumpPlayerClass){std::cerr<<"Jump mapping was not found\n";return 17;}
    jobject testPlayer=testEnv->GetObjectField(object,player);if(!testPlayer)return 18;
    RefreshUseMapping();if(!itemInUseField||ReadItemUseState()!=ItemUseState::Idle){std::cerr<<"Item-use mapping was not found\n";return 27;}
    jclass itemClass=testEnv->FindClass("net/minecraft/item/ItemStack");if(!itemClass)return 28;
    jobject testItem=testEnv->NewObject(itemClass,testEnv->GetMethodID(itemClass,"<init>","()V"));if(!testItem)return 29;
    testEnv->SetObjectField(testPlayer,itemInUseField,testItem);
    if(ReadItemUseState()!=ItemUseState::Active){std::cerr<<"Active item use was not detected\n";return 30;}
    testEnv->SetObjectField(testPlayer,itemInUseField,nullptr);if(ReadItemUseState()!=ItemUseState::Idle)return 31;
    testEnv->SetIntField(testPlayer,jumpTicks,7);ResetJumpDelay();
    if(testEnv->GetIntField(testPlayer,jumpTicks)!=0){std::cerr<<"Jump delay was not reset\n";return 19;}
    testEnv->SetIntField(object,delay,7);ResetDelay();
    if(testEnv->GetIntField(object,delay)!=0){std::cerr<<"Delay was not reset\n";return 10;}
    jclass screenClass=testEnv->FindClass("net/minecraft/client/gui/GuiScreen");if(!screenClass)return 11;
    auto ctor=testEnv->GetMethodID(screenClass,"<init>","()V");if(!ctor)return 12;
    jobject openScreen=testEnv->NewObject(screenClass,ctor);if(!openScreen)return 13;
    testEnv->SetObjectField(object,screen,openScreen);testEnv->SetIntField(object,delay,7);ResetDelay();
    if(IsWorldReady()){std::cerr<<"Open screen was treated as gameplay\n";return 23;}
    testEnv->SetIntField(testPlayer,jumpTicks,7);ResetJumpDelay();
    if(testEnv->GetIntField(testPlayer,jumpTicks)!=7){std::cerr<<"Jump delay changed with a screen open\n";return 20;}
    if(testEnv->GetIntField(object,delay)!=7){std::cerr<<"Delay changed with a screen open\n";return 14;}
    testEnv->SetObjectField(object,screen,nullptr);testEnv->SetObjectField(object,world,nullptr);ResetDelay();
    if(IsWorldReady()){std::cerr<<"Missing world was treated as gameplay\n";return 24;}
    ResetJumpDelay();if(testEnv->GetIntField(testPlayer,jumpTicks)!=7){std::cerr<<"Jump delay changed without a world\n";return 21;}
    if(testEnv->GetIntField(object,delay)!=7){std::cerr<<"Delay changed without a world\n";return 15;}
    jclass obfuscated=testEnv->FindClass("ave");if(!obfuscated||!TryMapping(obfuscated,mappings[1])||!debugFpsField||testEnv->GetStaticIntField(obfuscated,debugFpsField)!=165){std::cerr<<"Obfuscated game FPS field was not mapped\n";return 26;}
    jobject omc=testEnv->GetStaticObjectField(obfuscated,instance);jobject ow=testEnv->GetObjectField(omc,world);testEnv->SetObjectField(omc,world,nullptr);
    if(!ApplyOfflineProfile(vm,env,minecraft,instance,world,"SecondUser",altStatus)){std::cerr<<"Obfuscated profile failed: "<<altStatus<<"\n";return 38;}
    testEnv->SetObjectField(omc,world,ow);testEnv->DeleteLocalRef(ow);testEnv->DeleteLocalRef(omc);
    RefreshUseMapping();if(!itemInUseField||ReadItemUseState()!=ItemUseState::Idle){std::cerr<<"Obfuscated item-use mapping failed\n";return 32;}
    jobject obfMc=testEnv->GetStaticObjectField(obfuscated,instance);jobject obfPlayer=testEnv->GetObjectField(obfMc,player);jclass obfItemClass=testEnv->FindClass("zx");
    jobject obfItem=testEnv->NewObject(obfItemClass,testEnv->GetMethodID(obfItemClass,"<init>","()V"));testEnv->SetObjectField(obfPlayer,itemInUseField,obfItem);
    if(ReadItemUseState()!=ItemUseState::Active){std::cerr<<"Obfuscated active item use was not detected\n";return 33;}
    // A miss re-arms the delay while waiting for the next scheduled click.
    // AutoClicker handles misses independently; an inactive clicker preserves delay.
    delayEnabled=false;
    testEnv->SetIntField(obfMc,delay,10);MaintainAttackDelay();
    if(testEnv->GetIntField(obfMc,delay)!=10)return 51;
    for(int miss=0;miss<5;++miss){
        testEnv->SetIntField(obfMc,delay,10);MaintainAttackDelay(true);
        if(testEnv->GetIntField(obfMc,delay)!=0)return 52;
    }
    delayEnabled=true;testEnv->SetIntField(obfMc,delay,10);MaintainAttackDelay();
    if(testEnv->GetIntField(obfMc,delay)!=0)return 53;
    delayEnabled=false;
    const std::string cbName=std::string(mappings[2].cls).substr(1,std::string(mappings[2].cls).size()-2);
    jclass cb=testEnv->FindClass(cbName.c_str());
    if(!cb||!TryMapping(cb,mappings[2])||!debugFpsField||testEnv->GetStaticIntField(cb,debugFpsField)!=177)return 43;
    RefreshJumpMapping();RefreshUseMapping();
    if(!jumpTicks||!itemInUseField||!IsWorldReady()||ReadItemUseState()!=ItemUseState::Idle)return 44;
    jobject cbMc=testEnv->GetStaticObjectField(cb,instance),cbPlayer=testEnv->GetObjectField(cbMc,player);
    ResetDelay();ResetJumpDelay();
    if(testEnv->GetIntField(cbMc,delay)!=0||testEnv->GetIntField(cbPlayer,jumpTicks)!=0)return 45;
    delayEnabled=false;
    for(int miss=0;miss<5;++miss){
        testEnv->SetIntField(cbMc,delay,10);MaintainAttackDelay(true);
        if(testEnv->GetIntField(cbMc,delay)!=0)return 54;
    }
    jobject cbWorld=testEnv->GetObjectField(cbMc,world);
    testEnv->SetObjectField(cbMc,world,nullptr);testEnv->SetIntField(cbMc,delay,10);
    MaintainAttackDelay(true);if(testEnv->GetIntField(cbMc,delay)!=10)return 55;
    testEnv->SetObjectField(cbMc,world,cbWorld);testEnv->DeleteLocalRef(cbWorld);
    delayEnabled=false;
    testEnv->DeleteLocalRef(cbPlayer);testEnv->DeleteLocalRef(cbMc);testEnv->DeleteLocalRef(cb);
    jclass cm=testEnv->FindClass("iE");
    if(!cm||!TryMapping(cm,mappings[3])||!IsPacedMapping()||!debugFpsField||testEnv->GetStaticIntField(cm,debugFpsField)!=188)return 46;
    RefreshJumpMapping();RefreshUseMapping();
    if(!jumpTicks||!itemInUseField||!IsWorldReady()||ReadItemUseState()!=ItemUseState::Idle)return 47;
    jobject cmMc=testEnv->GetStaticObjectField(cm,instance),cmPlayer=testEnv->GetObjectField(cmMc,player);
    ResetDelay();ResetJumpDelay();
    if(testEnv->GetIntField(cmMc,delay)!=0||testEnv->GetIntField(cmPlayer,jumpTicks)!=0)return 48;
    jclass cmItemClass=testEnv->FindClass("HL"),cmScreenClass=testEnv->FindClass("kR");
    jobject cmItem=testEnv->NewObject(cmItemClass,testEnv->GetMethodID(cmItemClass,"<init>","()V"));
    testEnv->SetObjectField(cmPlayer,itemInUseField,cmItem);if(ReadItemUseState()!=ItemUseState::Active)return 49;
    jobject cmScreen=testEnv->NewObject(cmScreenClass,testEnv->GetMethodID(cmScreenClass,"<init>","()V"));
    testEnv->SetObjectField(cmMc,screen,cmScreen);testEnv->SetIntField(cmMc,delay,7);testEnv->SetIntField(cmPlayer,jumpTicks,7);
    MaintainAttackDelay(true);ResetJumpDelay();
    if(IsWorldReady()||testEnv->GetIntField(cmMc,delay)!=7||testEnv->GetIntField(cmPlayer,jumpTicks)!=7)return 50;
    for(jobject ref:{cmScreen,cmItem,static_cast<jobject>(cmScreenClass),static_cast<jobject>(cmItemClass),cmPlayer,cmMc,static_cast<jobject>(cm)})testEnv->DeleteLocalRef(ref);
    for(size_t i=0;i<4;++i){
        const std::string name=std::string(mappings[i].cls).substr(1,std::string(mappings[i].cls).size()-2);
        jclass presenceClass=testEnv->FindClass(name.c_str());if(!presenceClass||!TryMapping(presenceClass,mappings[i]))return 60;
        jobject mc=testEnv->GetStaticObjectField(presenceClass,instance);
        testEnv->SetObjectField(mc,screen,nullptr);
        // Earlier tests intentionally leave the normal fixture without a world.
        const std::string worldName=std::string(mappings[i].worldSig).substr(1,std::string(mappings[i].worldSig).size()-2);
        jclass worldClass=testEnv->FindClass(worldName.c_str());jobject newWorld=testEnv->NewObject(worldClass,testEnv->GetMethodID(worldClass,"<init>","()V"));
        testEnv->SetObjectField(mc,world,newWorld);
        Presence::Game snapshot;if(!ReadPresenceGame(snapshot)||snapshot.name!="Offline_1"||snapshot.server!="Play.Example.test:25565"||snapshot.visible.size()!=2||snapshot.visible[0]!="Premium_2")return 61;
        testEnv->SetObjectField(mc,world,nullptr);Presence::Game absent;if(ReadPresenceGame(absent))return 62;
        testEnv->DeleteLocalRef(newWorld);testEnv->DeleteLocalRef(worldClass);testEnv->DeleteLocalRef(mc);testEnv->DeleteLocalRef(presenceClass);
    }
    jclass partial=testEnv->FindClass("IlIIIIlIIIIllIIIIIIIIlllI");
    if(!partial||!TryMapping(partial,mappings[4])||!delay||!debugFpsField||
        testEnv->GetStaticIntField(partial,debugFpsField)!=143||!IsWorldReady())return 70;
    jobject partialMc=testEnv->GetStaticObjectField(partial,instance);
    jfieldID untouched=testEnv->GetFieldID(partial,"untouched","I");
    if(!partialMc||!untouched)return 71;
    MaintainAttackDelay(true);
    if(testEnv->ExceptionCheck()||testEnv->GetIntField(partialMc,untouched)!=27||testEnv->GetIntField(partialMc,delay)!=0)return 72;
    RefreshJumpMapping();RefreshUseMapping();
    if(!jumpTicks||!itemInUseField||ReadItemUseState()!=ItemUseState::Idle)return 73;
    jclass partialItemClass=testEnv->FindClass("IlIIIlllllllIlllIllIlIIlI");
    jobject partialItem=testEnv->NewObject(partialItemClass,testEnv->GetMethodID(partialItemClass,"<init>","()V"));
    jobject partialPlayer=testEnv->GetObjectField(partialMc,player);
    ResetJumpDelay();
    if(testEnv->GetIntField(partialPlayer,jumpTicks)!=0)return 76;
    testEnv->SetObjectField(partialPlayer,itemInUseField,partialItem);
    if(ReadItemUseState()!=ItemUseState::Active)return 74;
    jclass partialScreenClass=testEnv->FindClass("IlIllIlllIlllIIlIIIIlIlll");
    jobject partialScreen=testEnv->NewObject(partialScreenClass,testEnv->GetMethodID(partialScreenClass,"<init>","()V"));
    testEnv->SetObjectField(partialMc,screen,partialScreen);
    if(IsWorldReady())return 75;
    for(jobject ref:{partialScreen,static_cast<jobject>(partialScreenClass),partialPlayer,partialItem,static_cast<jobject>(partialItemClass),partialMc,static_cast<jobject>(partial)})testEnv->DeleteLocalRef(ref);
    ResetFields();
    std::cout<<"PASS: current CB fixture mapping, item use, delay and jump fields\n";
    std::cout<<"PASS: presence snapshots across all mappings, offline names and world exit\n";
    if(!CheckPartyBadge(testEnv))return 63;
    std::cout<<"PASS: party glyph layout, Tab/nametag scope, no chat decoration, member filtering and cleanup\n";
    ResetFields();testEnv->DeleteLocalRef(obfItem);testEnv->DeleteLocalRef(obfItemClass);testEnv->DeleteLocalRef(obfPlayer);testEnv->DeleteLocalRef(obfMc);testEnv->DeleteLocalRef(obfuscated);testEnv->DeleteLocalRef(testItem);testEnv->DeleteLocalRef(itemClass);testEnv->DeleteLocalRef(testPlayer);testEnv->DeleteLocalRef(openScreen);testEnv->DeleteLocalRef(screenClass);testEnv->DeleteLocalRef(object);testEnv->DeleteLocalRef(cls);
    if(testVm->DestroyJavaVM()!=JNI_OK)return 16;
    std::cout<<"PASS: mapping, in-world reset, open-screen and missing-world checks\n";return 0;
}



