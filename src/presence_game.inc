// Included inside runtime.cpp's namespace: all JNI work stays on its attached thread.
// Normal/Notch: installed 1.8.9.jar and existing Mapper.cpp.
// CheatBreaker: supplied mappings.tiny. CMClient: javap iE/nz/Rw,
// build 2.8.16/d306514/beta (same JAR hash as cmclient_mapping.inc).
struct PresenceMapping {const char* server;const char* serverSig;const char* address;const char* players;};
constexpr PresenceMapping presenceMappings[]={
 {"currentServerData","Lnet/minecraft/client/multiplayer/ServerData;","serverIP","playerEntities"},
 {"Q","Lbde;","b","j"},
 {"IlIlIlIIlllIlIlIlllIIIllI","LIllIlIlIIIllllIlllIIIllIl;","IlIlllIlIlIllllIIlIIIllIl","IlIIIllIIIlllIIlIIIIlIlIl"},
 {"FE","Lnz;","adB","cbJ"}
};
std::chrono::steady_clock::time_point nextPresenceRead{};

std::string PresenceString(jstring value,size_t max){
 if(!value)return {};
 const auto length=env->GetStringUTFLength(value);if(ClearException()||length<=0||static_cast<size_t>(length)>max)return {};
 const char* chars=env->GetStringUTFChars(value,nullptr);if(ClearException()||!chars)return {};
 std::string s(chars,static_cast<size_t>(length));env->ReleaseStringUTFChars(value,chars);return s;
}

jmethodID PresenceProfileMethod(jobject playerObject,jclass& owner){
 jvmtiEnv* ti=nullptr;if(vm->GetEnv(reinterpret_cast<void**>(&ti),JVMTI_VERSION_1_2)!=JNI_OK||!ti)return nullptr;
 jclass cls=env->GetObjectClass(playerObject);jmethodID selected=nullptr;owner=nullptr;
 // Prefer the highest declaring player base so other player subclasses share it.
 for(int depth=0;cls&&depth<16;++depth){
  jint count=0;jmethodID* methods=nullptr;
  if(ti->GetClassMethods(cls,&count,&methods)==JVMTI_ERROR_NONE&&methods){
   for(jint i=0;i<count;++i){
    char* sig=nullptr;jint flags=0;
    if(ti->GetMethodName(methods[i],nullptr,&sig,nullptr)==JVMTI_ERROR_NONE&&sig){
     if(std::string(sig)=="()Lcom/mojang/authlib/GameProfile;"&&ti->GetMethodModifiers(methods[i],&flags)==JVMTI_ERROR_NONE&&!(flags&8)){
      if(owner)env->DeleteLocalRef(owner);owner=static_cast<jclass>(env->NewLocalRef(cls));selected=methods[i];
     }
     ti->Deallocate(reinterpret_cast<unsigned char*>(sig));
    }
   }
   ti->Deallocate(reinterpret_cast<unsigned char*>(methods));
  }
  jclass parent=env->GetSuperclass(cls);env->DeleteLocalRef(cls);cls=parent;if(ClearException())break;
 }
 if(cls)env->DeleteLocalRef(cls);return selected;
}

std::string PresencePlayerName(jobject playerObject,jmethodID profileMethod){
 jobject profile=env->CallObjectMethod(playerObject,profileMethod);if(ClearException()||!profile)return {};
 jclass cls=env->GetObjectClass(profile);if(ClearException()||!cls){env->DeleteLocalRef(profile);return {};}
 jmethodID getName=env->GetMethodID(cls,"getName","()Ljava/lang/String;");
 std::string name;
 if(!ClearException()&&getName){auto str=static_cast<jstring>(env->CallObjectMethod(profile,getName));if(!ClearException()){name=PresenceString(str,16);if(str)env->DeleteLocalRef(str);}}
 env->DeleteLocalRef(cls);env->DeleteLocalRef(profile);return Presence::ValidName(name)?name:std::string{};
}

bool ReadPresenceGame(Presence::Game& snapshot){
 if(!env||!vm||!minecraft||!activeMapping)return false;
 const size_t index=static_cast<size_t>(activeMapping-mappings);if(index>=std::size(presenceMappings))return false;
 const auto& m=presenceMappings[index];
 if(env->PushLocalFrame(32)!=JNI_OK){ClearException();return false;}
 bool valid=false;
 do {
  jobject mc=env->GetStaticObjectField(minecraft,instance);if(ClearException()||!mc)break;
  jobject w=env->GetObjectField(mc,world);if(ClearException()||!w)break;
  jobject p=env->GetObjectField(mc,player);if(ClearException()||!p)break;
  auto sf=env->GetFieldID(minecraft,m.server,m.serverSig);if(ClearException()||!sf)break;
  jobject server=env->GetObjectField(mc,sf);if(ClearException()||!server)break;
  jclass sc=env->GetObjectClass(server);if(ClearException()||!sc)break;
  auto ip=env->GetFieldID(sc,m.address,"Ljava/lang/String;");if(ClearException()||!ip)break;
  auto address=static_cast<jstring>(env->GetObjectField(server,ip));if(ClearException())break;
  snapshot.server=PresenceString(address,255);if(snapshot.server.empty())break;
  jclass playerBase=nullptr;auto profile=PresenceProfileMethod(p,playerBase);if(ClearException()||!profile||!playerBase)break;
  snapshot.name=PresencePlayerName(p,profile);if(snapshot.name.empty())break;
  jclass wc=env->GetObjectClass(w);if(ClearException()||!wc)break;
  auto pf=env->GetFieldID(wc,m.players,"Ljava/util/List;");if(ClearException()||!pf)break;
  jobject list=env->GetObjectField(w,pf);if(ClearException()||!list)break;
  jclass lc=env->GetObjectClass(list);if(ClearException()||!lc)break;
  auto size=env->GetMethodID(lc,"size","()I");if(ClearException()||!size)break;
  auto get=env->GetMethodID(lc,"get","(I)Ljava/lang/Object;");if(ClearException()||!get)break;
  const jint count=env->CallIntMethod(list,size);if(ClearException()||count<0||count>4096)break;
  for(jint i=0;i<(std::min)(count,static_cast<jint>(256));++i){
   jobject other=env->CallObjectMethod(list,get,i);if(ClearException())break;
   if(other){if(env->IsInstanceOf(other,playerBase)){auto name=PresencePlayerName(other,profile);if(!name.empty())snapshot.visible.push_back(std::move(name));}env->DeleteLocalRef(other);}
  }
  if(ClearException())break;
  wchar_t title[256]{};if(game)GetWindowTextW(game,title,256);
  std::wstring text(title);for(auto& c:text)c=static_cast<wchar_t>(towlower(c));
  snapshot.client=index==2?"CheatBreaker":index==3?"CMClient":text.find(L"silent")!=std::wstring::npos?"Silent":text.find(L"lunar")!=std::wstring::npos?"Lunar":text.find(L"badlion")!=std::wstring::npos?"Badlion":"Minecraft";
  snapshot.active=leftEnabled;valid=true;
 }while(false);
 ClearException();env->PopLocalFrame(nullptr);return valid;
}

void UpdatePresence(){
 const auto now=std::chrono::steady_clock::now();if(now<nextPresenceRead)return;
 nextPresenceRead=now+std::chrono::seconds(1);
 Presence::Game snapshot;
 const bool ready=Presence::enabled&&ReadPresenceGame(snapshot);
 Presence::gameStatus=!Presence::enabled?"Presence disabled":ready?"Game recognized":"Join a multiplayer server / mappings unavailable";
 std::vector<std::string> badgeNames;const auto presence=Presence::client.Read();
 if(ready&&presence.status=="Connected"){
  badgeNames.push_back(snapshot.name);
  for(const auto& peer:presence.peers)if(std::any_of(snapshot.visible.begin(),snapshot.visible.end(),[&](const std::string& name){return Presence::Lower(name)==Presence::Lower(peer.name);}))badgeNames.push_back(peer.name);
 }
 PartyBadge::SetMembers(std::move(badgeNames),presence.updated+std::chrono::seconds(45));
 Presence::game=snapshot;
 Presence::client.Publish(ready,Presence::endpoint,std::move(snapshot));
}
