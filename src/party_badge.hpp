#pragma once
#include <windows.h>
#include <jni.h>
#include <jvmti.h>
#include <atomic>
#include <chrono>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include <unordered_set>
#include "assets/party_badge.hpp"
#include "party_classfile.hpp"

namespace PartyBadge {
struct Profile {const char* font;const char* texture;const char* manager;const char* resource;const char* tab;const char* entity;const char* draw;const char* width;const char* erase;};
// Names checked against installed 1.8.9/Silent/CMClient JARs and supplied CheatBreaker tiny mappings.
inline constexpr Profile profiles[]={
 {"net/minecraft/client/gui/FontRenderer","net/minecraft/client/renderer/texture/DynamicTexture","net/minecraft/client/renderer/texture/TextureManager","net/minecraft/util/ResourceLocation","net/minecraft/client/gui/GuiPlayerTabOverlay","net/minecraft/entity/Entity","drawString","getStringWidth","deleteTexture"},
 {"avn","blz","bmj","jy","awh","pk","a","a","c"},
 {"IlIIlIlllIlIlllIllIllllII","IlllIllllllIlllIlIllIlllI","IlIllIllIlIIIlIIllIllIIIl","IllIllIllIIIllIIllIlIIIIl","IllIlllIllllllIlIIllIlIlI","IllIIlllIIlIIIlllIIlIIlll","IllIIIllIIlIIIIIllllIIlII","IllIIIllIIlIIIIIllllIIlII","IlllIIIlIIIlIlIIlIIIlIllI"},
 {"jE","ur","uG","Qx","kM","zY","w","P","h"}
};
struct Members {std::unordered_set<std::string> names;std::chrono::steady_clock::time_point expires;};
inline std::atomic<std::shared_ptr<const Members>> members;
inline std::atomic<bool> running=false;
inline std::atomic<unsigned> callbacks=0;
inline std::atomic<int> transformResult=0;
inline std::mutex mutex;
inline std::string status="Waiting for font mappings";
inline jvmtiEnv* ti{};inline const Profile* profile{};
inline jclass mcClass{},fontClass{},textureClass{},cleanupClass{},bridgeClass{};
inline jfieldID singleton{},managerField{},widthsField{},pagesField{};
inline jmethodID drawMethod{},widthMethod{},uploadMethod{},dataMethod{},registerMethod{},deleteMethod{},scheduleMethod{};
inline jobject manager{},resource{},originalPage{};inline jobjectArray pages{};
inline std::vector<jbyteArray> changedWidths;
inline int glyph=0;inline bool permanentlyUnavailable=false,textureAttempted=false,hooksInstalled=false,eventsEnabled=false,nativeRegistered=false;

inline bool Clear(JNIEnv* env){if(!env->ExceptionCheck())return false;env->ExceptionClear();return true;}
inline std::string Sig(const char* cls){return std::string("L")+cls+";";}
inline std::string Lower(std::string s){for(auto& c:s)if(c>='A'&&c<='Z')c=static_cast<char>(c-'A'+'a');return s;}
inline std::string Plain(const std::u16string& text){std::string s;for(size_t i=0;i<text.size();++i){if(text[i]==0x00a7&&i+1<text.size()){++i;continue;}s+=text[i]>127?'?':static_cast<char>(text[i]);}return s;}
inline std::string Trim(std::string s){auto a=s.find_first_not_of(' ');if(a==std::string::npos)return {};return s.substr(a,s.find_last_not_of(' ')-a+1);}
inline bool Matches(std::u16string text,const std::unordered_set<std::string>& names){
 std::string s=Trim(Plain(text));
 // Accept scoreboard bracket tags, without matching arbitrary chat sentences.
 for(int i=0;i<4&&!s.empty();++i){char close=s[0]=='['?']':s[0]=='('?')':s[0]=='<'?'>':0;if(!close)break;auto end=s.find(close);if(end==std::string::npos||end>32)break;s=Trim(s.substr(end+1));}
 for(int i=0;i<4&&!s.empty();++i){char open=s.back()==']'?'[':s.back()==')'?'(':s.back()=='>'?'<':0;if(!open)break;auto begin=s.rfind(open);if(begin==std::string::npos||s.size()-begin>32)break;s=Trim(s.substr(0,begin));}
 return names.contains(Lower(s));
}
inline void SetMembers(std::vector<std::string> names,std::chrono::steady_clock::time_point expires){auto snapshot=std::make_shared<Members>();snapshot->expires=expires;for(auto& name:names)snapshot->names.insert(Lower(std::move(name)));members.store(std::move(snapshot));}
inline std::string Status(){std::lock_guard guard(mutex);return status;}

inline jmethodID UniqueMethod(jclass cls,const std::string& signature){
 jint count=0;jmethodID* methods=nullptr;jmethodID found=nullptr;bool duplicate=false;
 if(ti->GetClassMethods(cls,&count,&methods)!=JVMTI_ERROR_NONE||!methods)return nullptr;
 for(jint i=0;i<count;++i){char* name=nullptr;char* sig=nullptr;jint flags=0;
  if(ti->GetMethodName(methods[i],&name,&sig,nullptr)==JVMTI_ERROR_NONE&&name&&sig&&name[0]!='<'&&signature==sig&&ti->GetMethodModifiers(methods[i],&flags)==JVMTI_ERROR_NONE&&(flags&1)&&!(flags&8)){if(found)duplicate=true;found=methods[i];}
  if(name)ti->Deallocate(reinterpret_cast<unsigned char*>(name));if(sig)ti->Deallocate(reinterpret_cast<unsigned char*>(sig));
 }
 ti->Deallocate(reinterpret_cast<unsigned char*>(methods));return duplicate?nullptr:found;
}
inline jfieldID UniqueField(jclass cls,const std::string& signature,bool isStatic){
 jint count=0;jfieldID* fields=nullptr;jfieldID found=nullptr;bool duplicate=false;
 if(ti->GetClassFields(cls,&count,&fields)!=JVMTI_ERROR_NONE||!fields)return nullptr;
 for(jint i=0;i<count;++i){char* sig=nullptr;jint flags=0;
  if(ti->GetFieldName(cls,fields[i],nullptr,&sig,nullptr)==JVMTI_ERROR_NONE&&sig&&signature==sig&&ti->GetFieldModifiers(cls,fields[i],&flags)==JVMTI_ERROR_NONE&&bool(flags&8)==isStatic){if(found)duplicate=true;found=fields[i];}
  if(sig)ti->Deallocate(reinterpret_cast<unsigned char*>(sig));
 }
 ti->Deallocate(reinterpret_cast<unsigned char*>(fields));return duplicate?nullptr:found;
}
inline bool InNameContext(JNIEnv* env,jthread thread){
 jvmtiFrameInfo frames[24]{};jint count=0;if(ti->GetStackTrace(thread,0,24,frames,&count)!=JVMTI_ERROR_NONE)return false;
 const std::string label="("+Sig(profile->entity)+"Ljava/lang/String;DDDI)V",tabSig=Sig(profile->tab);
 for(jint i=1;i<count;++i){char* sig=nullptr;
  if(ti->GetMethodName(frames[i].method,nullptr,&sig,nullptr)==JVMTI_ERROR_NONE&&sig){bool match=label==sig;ti->Deallocate(reinterpret_cast<unsigned char*>(sig));if(match)return true;}
  jclass owner=nullptr;if(ti->GetMethodDeclaringClass(frames[i].method,&owner)==JVMTI_ERROR_NONE&&owner){
   char* ownerSig=nullptr;bool match=false;
   if(ti->GetClassSignature(owner,&ownerSig,nullptr)==JVMTI_ERROR_NONE&&ownerSig){match=tabSig==ownerSig;ti->Deallocate(reinterpret_cast<unsigned char*>(ownerSig));}
   env->DeleteLocalRef(owner);
   if(match)return true;
  }
 }
 return false;
}

inline bool EnsureGlyph(JNIEnv* env,jobject font){
 auto widths=static_cast<jbyteArray>(env->GetObjectField(font,widthsField));if(Clear(env)||!widths||env->GetArrayLength(widths)!=65536)return false;
 for(auto array:changedWidths)if(env->IsSameObject(array,widths)){
  jbyte current=0;env->GetByteArrayRegion(widths,glyph,1,&current);if(Clear(env)||(current!=0&&current!=15))return false;
  const jbyte wanted=15;env->SetByteArrayRegion(widths,glyph,1,&wanted);
  env->SetObjectArrayElement(pages,glyph/256,resource);return !Clear(env);
 }
 if(!glyph){
  if(textureAttempted)return false;textureAttempted=true;
  int chosen=0;
  std::vector<jbyte> bytes(65536);env->GetByteArrayRegion(widths,0,65536,bytes.data());if(Clear(env))return false;
  for(int page=0xe0;page<=0xf8;++page){bool blank=true;for(int i=0;i<256;++i)if(bytes[page*256+i]){blank=false;break;}if(blank){chosen=page*256;break;}}
  if(!chosen){status="No unused private font page";return false;}
  jobject mc=env->GetStaticObjectField(mcClass,singleton);if(Clear(env)||!mc)return false;
  jobject tm=env->GetObjectField(mc,managerField);if(Clear(env)||!tm)return false;
  jmethodID ctor=env->GetMethodID(textureClass,"<init>","(II)V");if(Clear(env)||!ctor)return false;
  jobject texture=env->NewObject(textureClass,ctor,256,256);if(Clear(env)||!texture)return false;
  auto data=static_cast<jintArray>(env->CallObjectMethod(texture,dataMethod));if(Clear(env)||!data||env->GetArrayLength(data)!=65536)return false;
  std::vector<jint> pixels(65536,0);for(int y=0;y<16;++y)for(int x=0;x<16;++x)pixels[y*256+x]=static_cast<jint>(PartyAsset::pixels[y*16+x]);
  env->SetIntArrayRegion(data,0,65536,pixels.data());if(Clear(env))return false;
  env->CallVoidMethod(texture,uploadMethod);if(Clear(env))return false;
  jstring key=env->NewStringUTF("boull_party_badge");jobject location=env->CallObjectMethod(tm,registerMethod,key,texture);if(Clear(env)||!location)return false;
  auto pageArray=static_cast<jobjectArray>(env->GetStaticObjectField(fontClass,pagesField));if(Clear(env)||!pageArray||env->GetArrayLength(pageArray)!=256)return false;
  jobject previous=env->GetObjectArrayElement(pageArray,chosen/256);if(Clear(env))return false;
  manager=env->NewGlobalRef(tm);resource=env->NewGlobalRef(location);pages=static_cast<jobjectArray>(env->NewGlobalRef(pageArray));originalPage=previous?env->NewGlobalRef(previous):nullptr;
  if(Clear(env)||!manager||!resource||!pages)return false;
  env->SetObjectArrayElement(pages,chosen/256,resource);if(Clear(env))return false;glyph=chosen;
 }
 if(!pages||!resource)return false;
 jbyte previous=0;env->GetByteArrayRegion(widths,glyph,1,&previous);if(Clear(env)||previous!=0){status="Private glyph already occupied";return false;}
 auto ref=static_cast<jbyteArray>(env->NewGlobalRef(widths));if(Clear(env)||!ref)return false;
 const jbyte width=15;env->SetByteArrayRegion(widths,glyph,1,&width);if(Clear(env)){env->DeleteGlobalRef(ref);return false;}
 changedWidths.push_back(ref);status="Ready";return true;
}

inline jstring JNICALL Decorate(JNIEnv* env,jclass,jobject font,jstring text){
 callbacks.fetch_add(1);struct Exit{~Exit(){callbacks.fetch_sub(1);}} exit;
 if(!running.load()||env->ExceptionCheck()||!text||!font||!wglGetCurrentContext())return text;
 const auto current=members.load();if(!current||current->names.empty()||std::chrono::steady_clock::now()>=current->expires)return text;
 thread_local bool nested=false;if(nested)return text;nested=true;struct Nest{bool& value;~Nest(){value=false;}} nest{nested};
 const auto count=env->GetStringLength(text);if(count<=0||count>128)return text;
 if(env->PushLocalFrame(32)!=JNI_OK){Clear(env);return text;}
 jstring result=text;
 try{
  std::u16string value(static_cast<size_t>(count),0);env->GetStringRegion(text,0,count,reinterpret_cast<jchar*>(value.data()));
  jthread thread=nullptr;
  if(!Clear(env)&&Matches(value,current->names)&&ti->GetCurrentThread(&thread)==JVMTI_ERROR_NONE&&thread&&InNameContext(env,thread)){
   std::lock_guard guard(mutex);
   if(running.load()&&EnsureGlyph(env,font)){
    value+=u" \u00a7f";value.push_back(static_cast<char16_t>(glyph));
    auto decorated=env->NewString(reinterpret_cast<const jchar*>(value.data()),static_cast<jsize>(value.size()));
    if(!Clear(env)&&decorated)result=decorated;
   }else if(status=="Ready")status="Font texture unavailable";
  }
 }catch(const std::exception&){std::lock_guard guard(mutex);status="Icon rendering unavailable";}
 Clear(env);return static_cast<jstring>(env->PopLocalFrame(result));
}
inline void JNICALL Transform(jvmtiEnv* jvmti,JNIEnv* env,jclass redefining,jobject,const char* name,jobject,jint length,const unsigned char* bytes,jint* outputLength,unsigned char** output){
 callbacks.fetch_add(1);struct Exit{~Exit(){callbacks.fetch_sub(1);}} exit;
 if(!running.load()||!profile||!redefining||!fontClass||!env->IsSameObject(redefining,fontClass)||!name||std::string(name)!=profile->font)return;
 try{
  const auto patched=PartyClassFile::Instrument(bytes,static_cast<size_t>(length),{{profile->draw,"(Ljava/lang/String;FFIZ)I"},{profile->width,"(Ljava/lang/String;)I"}});
  unsigned char* allocated=nullptr;if(jvmti->Allocate(static_cast<jlong>(patched.size()),&allocated)!=JVMTI_ERROR_NONE||!allocated){transformResult=-1;return;}
  std::copy(patched.begin(),patched.end(),allocated);*outputLength=static_cast<jint>(patched.size());*output=allocated;transformResult=1;
 }catch(const std::exception&){transformResult=-1;}
}

inline jclass FindClass(JNIEnv* env,const char* name){
 jint count=0;jclass* classes=nullptr;jclass result=nullptr;if(ti->GetLoadedClasses(&count,&classes)!=JVMTI_ERROR_NONE||!classes)return nullptr;
 const auto expected=Sig(name);
 for(jint i=0;i<count;++i){char* sig=nullptr;if(!result&&ti->GetClassSignature(classes[i],&sig,nullptr)==JVMTI_ERROR_NONE&&sig){if(expected==sig)result=static_cast<jclass>(env->NewGlobalRef(classes[i]));}if(sig)ti->Deallocate(reinterpret_cast<unsigned char*>(sig));env->DeleteLocalRef(classes[i]);}
 ti->Deallocate(reinterpret_cast<unsigned char*>(classes));return result;
}
inline bool Start(JavaVM* vm,JNIEnv* env,jclass mc,jfieldID instance,size_t index){
 std::lock_guard guard(mutex);if(running.load())return true;if(permanentlyUnavailable||index>=std::size(profiles))return false;
 profile=&profiles[index];
 if(!ti){
  if(vm->GetEnv(reinterpret_cast<void**>(&ti),JVMTI_VERSION_1_2)!=JNI_OK||!ti){status="JVMTI unavailable";permanentlyUnavailable=true;return false;}
  jvmtiCapabilities wanted{};wanted.can_retransform_classes=1;
  if(ti->AddCapabilities(&wanted)!=JVMTI_ERROR_NONE){status="JVM does not permit render callbacks";permanentlyUnavailable=true;return false;}
  ti->SetEnvironmentLocalStorage(vm);
 }
 if(!fontClass)fontClass=FindClass(env,profile->font);if(!textureClass)textureClass=FindClass(env,profile->texture);
 if(!fontClass||!textureClass){status="Waiting for game font classes";return false;}
 if(!mcClass)mcClass=static_cast<jclass>(env->NewGlobalRef(mc));singleton=instance;
 drawMethod=env->GetMethodID(fontClass,profile->draw,"(Ljava/lang/String;FFIZ)I");if(Clear(env)||!drawMethod){status="Font draw method unavailable";permanentlyUnavailable=true;return false;}
 widthMethod=env->GetMethodID(fontClass,profile->width,"(Ljava/lang/String;)I");if(Clear(env)||!widthMethod){status="Font width method unavailable";permanentlyUnavailable=true;return false;}
 widthsField=UniqueField(fontClass,"[B",false);pagesField=UniqueField(fontClass,"["+Sig(profile->resource),true);
 managerField=UniqueField(mcClass,Sig(profile->manager),false);
 dataMethod=UniqueMethod(textureClass,"()[I");uploadMethod=UniqueMethod(textureClass,"()V");
 auto tm=FindClass(env,profile->manager);if(!tm){status="Waiting for texture manager";return false;}
 registerMethod=UniqueMethod(tm,"(Ljava/lang/String;"+Sig(profile->texture)+")"+Sig(profile->resource));
 deleteMethod=env->GetMethodID(tm,profile->erase,("("+Sig(profile->resource)+")V").c_str());Clear(env);env->DeleteGlobalRef(tm);
 scheduleMethod=UniqueMethod(mcClass,"(Ljava/lang/Runnable;)Lcom/google/common/util/concurrent/ListenableFuture;");
 if(!widthsField||!pagesField||!managerField||!dataMethod||!uploadMethod||!registerMethod||!deleteMethod||!scheduleMethod){status="Font texture mappings unavailable";permanentlyUnavailable=true;return false;}
 const auto helper=[&](const char* internal,const unsigned char* bytes,size_t size)->jclass{
  jclass classClass=env->FindClass("java/lang/Class");if(Clear(env)||!classClass)return nullptr;
  auto getLoader=env->GetMethodID(classClass,"getClassLoader","()Ljava/lang/ClassLoader;");if(Clear(env)||!getLoader)return nullptr;
  jobject loader=env->CallObjectMethod(fontClass,getLoader);if(Clear(env))return nullptr;
  jclass defined=env->DefineClass(internal,loader,reinterpret_cast<const jbyte*>(bytes),static_cast<jsize>(size));
  if(Clear(env)){
   auto forName=env->GetStaticMethodID(classClass,"forName","(Ljava/lang/String;ZLjava/lang/ClassLoader;)Ljava/lang/Class;");std::string dotted(internal);std::replace(dotted.begin(),dotted.end(),'/','.');jstring name=env->NewStringUTF(dotted.c_str());
   if(!Clear(env)&&forName)defined=static_cast<jclass>(env->CallStaticObjectMethod(classClass,forName,name,JNI_TRUE,loader));if(name)env->DeleteLocalRef(name);
  }
  jclass ref=!Clear(env)&&defined?static_cast<jclass>(env->NewGlobalRef(defined)):nullptr;
  if(defined)env->DeleteLocalRef(defined);if(loader)env->DeleteLocalRef(loader);env->DeleteLocalRef(classClass);return ref;
 };
 if(!cleanupClass)cleanupClass=helper("boull/PartyTextureCleanup",PartyAsset::cleanupClass,sizeof(PartyAsset::cleanupClass));
 if(!bridgeClass)bridgeClass=helper("boull/PartyTextBridge",PartyAsset::bridgeClass,sizeof(PartyAsset::bridgeClass));
 if(!cleanupClass||!bridgeClass){status="Font helper classes unavailable";permanentlyUnavailable=true;return false;}
 if(!nativeRegistered){
  JNINativeMethod method{const_cast<char*>("nativeDecorate"),const_cast<char*>("(Ljava/lang/Object;Ljava/lang/String;)Ljava/lang/String;"),reinterpret_cast<void*>(Decorate)};
  if(env->RegisterNatives(bridgeClass,&method,1)!=JNI_OK||Clear(env)){status="Font bridge unavailable";permanentlyUnavailable=true;return false;}nativeRegistered=true;
 }
 jboolean modifiable=JNI_FALSE;if(ti->IsModifiableClass(fontClass,&modifiable)!=JVMTI_ERROR_NONE||!modifiable){status="Font class cannot be transformed";permanentlyUnavailable=true;return false;}
 jvmtiEventCallbacks events{};events.ClassFileLoadHook=Transform;
 if(ti->SetEventCallbacks(&events,sizeof(events))!=JVMTI_ERROR_NONE||ti->SetEventNotificationMode(JVMTI_ENABLE,JVMTI_EVENT_CLASS_FILE_LOAD_HOOK,nullptr)!=JVMTI_ERROR_NONE){status="Font class events unavailable";permanentlyUnavailable=true;return false;}
 eventsEnabled=true;transformResult=0;running=true;
 const auto transformed=ti->RetransformClasses(1,&fontClass);
 if(transformed!=JVMTI_ERROR_NONE||transformResult.load()!=1){running=false;status="Font bytecode transformation unavailable";permanentlyUnavailable=true;return false;}
 hooksInstalled=true;status="Ready";return true;
}

inline bool Stop(JNIEnv* env){
 running=false;members.store(nullptr);
 bool detached=true;
 if(ti){
  if(hooksInstalled&&ti->RetransformClasses(1,&fontClass)!=JVMTI_ERROR_NONE)detached=false;
  if(eventsEnabled&&ti->SetEventNotificationMode(JVMTI_DISABLE,JVMTI_EVENT_CLASS_FILE_LOAD_HOOK,nullptr)!=JVMTI_ERROR_NONE)detached=false;
  jvmtiEventCallbacks empty{};if(ti->SetEventCallbacks(&empty,sizeof(empty))!=JVMTI_ERROR_NONE)detached=false;
 }
 if(detached&&env&&nativeRegistered&&bridgeClass){if(env->UnregisterNatives(bridgeClass)!=JNI_OK||Clear(env))detached=false;else nativeRegistered=false;}
 for(int i=0;i<2000&&callbacks.load();++i)std::this_thread::sleep_for(std::chrono::milliseconds(1));
 if(!detached||callbacks.load())return false;
 eventsEnabled=false;hooksInstalled=false; // Keep the DLL resident if callbacks could still reach it.
 std::lock_guard guard(mutex);
 if(env){
  const jbyte zero=0;for(auto array:changedWidths){env->SetByteArrayRegion(array,glyph,1,&zero);Clear(env);env->DeleteGlobalRef(array);}changedWidths.clear();
  if(pages&&glyph){env->SetObjectArrayElement(pages,glyph/256,originalPage);Clear(env);}
  if(manager&&resource&&cleanupClass&&scheduleMethod){
   jobject mc=env->GetStaticObjectField(mcClass,singleton);auto tm=env->GetObjectClass(manager);
   jobject reflected=env->ToReflectedMethod(tm,deleteMethod,JNI_FALSE);
   auto ctor=env->GetMethodID(cleanupClass,"<init>","(Ljava/lang/Object;Ljava/lang/Object;Ljava/lang/reflect/Method;)V");
   jobject task=ctor?env->NewObject(cleanupClass,ctor,manager,resource,reflected):nullptr;
   if(!Clear(env)&&mc&&task){jobject future=env->CallObjectMethod(mc,scheduleMethod,task);Clear(env);if(future)env->DeleteLocalRef(future);}
   for(jobject ref:{mc,static_cast<jobject>(tm),reflected,task})if(ref)env->DeleteLocalRef(ref);
  }
  for(jobject ref:{static_cast<jobject>(mcClass),static_cast<jobject>(fontClass),static_cast<jobject>(textureClass),static_cast<jobject>(cleanupClass),static_cast<jobject>(bridgeClass),manager,resource,originalPage,static_cast<jobject>(pages)})if(ref)env->DeleteGlobalRef(ref);
 }
 if(ti)ti->DisposeEnvironment();ti=nullptr;mcClass=fontClass=textureClass=cleanupClass=bridgeClass=nullptr;manager=resource=originalPage=nullptr;pages=nullptr;glyph=0;textureAttempted=false;drawMethod=widthMethod=nullptr;status="Stopped";return true;
}
}
