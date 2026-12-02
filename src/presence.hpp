#pragma once
#include <windows.h>
#include <winhttp.h>
#include <bcrypt.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <condition_variable>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>
#include "../third_party/nlohmann/json.hpp"

namespace Presence {
using Json=nlohmann::json;
struct Game {std::string name,server,client;bool active=false;std::vector<std::string> visible;};
struct Peer {std::string id,name,client;bool active=false;};
struct View {std::vector<Peer> peers;std::string status="Presence disabled";std::chrono::steady_clock::time_point updated{};};
inline bool enabled=true;
inline char endpoint[256]="https://boull-presence.veeloo455.workers.dev";
inline std::string gameStatus="Join a multiplayer server";
inline Game game;
inline std::string Lower(std::string s){for(auto& c:s)c=static_cast<char>(std::tolower(static_cast<unsigned char>(c)));return s;}
inline bool ValidName(const std::string& s){return !s.empty()&&s.size()<=16&&std::all_of(s.begin(),s.end(),[](unsigned char c){return (c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_';});}
inline std::string Hex(const unsigned char* bytes,size_t count){std::string s;for(size_t i=0;i<count;++i){s+="0123456789abcdef"[bytes[i]>>4];s+="0123456789abcdef"[bytes[i]&15];}return s;}
inline std::string Digest(const std::string& s){
 std::array<unsigned char,32> bytes{};
 BCRYPT_ALG_HANDLE alg{};if(BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,nullptr,0)<0)return {};
 const auto result=BCryptHash(alg,nullptr,0,reinterpret_cast<PUCHAR>(const_cast<char*>(s.data())),static_cast<ULONG>(s.size()),bytes.data(),static_cast<ULONG>(bytes.size()));
 BCryptCloseAlgorithmProvider(alg,0);return result<0?std::string{}:Hex(bytes.data(),bytes.size());
}
inline std::string ServerKey(std::string s){
 s=Lower(s);const auto first=s.find_first_not_of(" \t\r\n"),last=s.find_last_not_of(" \t\r\n");
 if(first==std::string::npos)return {};s=s.substr(first,last-first+1);
 if(s.size()>255||s.find_first_of("/\\@?# \t\r\n")!=std::string::npos)return {};
 std::string host,port="25565";
 if(s.front()=='['){auto close=s.find(']');if(close==std::string::npos||close<2)return {};host=s.substr(0,close+1);if(close+1<s.size()){if(s[close+1]!=':')return {};port=s.substr(close+2);}}
 else {auto colon=s.find(':');if(colon==std::string::npos)host=s;else{if(s.find(':',colon+1)!=std::string::npos)return {};host=s.substr(0,colon);port=s.substr(colon+1);}if(!host.empty()&&host.back()=='.')host.pop_back();}
 if(host.empty()||port.empty()||port.size()>5||!std::all_of(port.begin(),port.end(),[](char c){return c>='0'&&c<='9';}))return {};
 const int number=std::stoi(port);if(number<1||number>65535)return {};
 return Digest("boull-presence-v1:"+host+":"+std::to_string(number));
}
inline std::wstring Wide(const std::string& s){int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),static_cast<int>(s.size()),nullptr,0);if(n<=0)return {};std::wstring w(n,0);MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),static_cast<int>(s.size()),w.data(),n);return w;}
struct Handle {HINTERNET h{};explicit Handle(HINTERNET p):h(p){}~Handle(){if(h)WinHttpCloseHandle(h);}Handle(const Handle&)=delete;};
inline bool Request(const std::string& base,const std::string& token,bool leave,const Json& body,Json& response){
 const auto url=Wide(base);URL_COMPONENTS c{};c.dwStructSize=sizeof(c);c.dwHostNameLength=DWORD(-1);c.dwUrlPathLength=DWORD(-1);c.dwExtraInfoLength=DWORD(-1);c.dwUserNameLength=DWORD(-1);c.dwPasswordLength=DWORD(-1);
 if(!WinHttpCrackUrl(url.c_str(),0,0,&c)||c.dwUserNameLength||c.dwPasswordLength||c.dwExtraInfoLength)return false;
 const std::wstring host(c.lpszHostName,c.dwHostNameLength);const bool secure=c.nScheme==INTERNET_SCHEME_HTTPS;
 if(!secure&&(c.nScheme!=INTERNET_SCHEME_HTTP||(host!=L"127.0.0.1"&&host!=L"localhost"&&host!=L"::1")))return false;
 std::wstring path(c.lpszUrlPath,c.dwUrlPathLength);while(!path.empty()&&path.back()==L'/')path.pop_back();path+=L"/v1/presence";
 Handle session(WinHttpOpen(L"BoullPresence/1",WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,nullptr,nullptr,0));if(!session.h)return false;
 if(!WinHttpSetTimeouts(session.h,1000,1000,1000,1500))return false;
 Handle connection(WinHttpConnect(session.h,host.c_str(),c.nPort,0));if(!connection.h)return false;
 Handle request(WinHttpOpenRequest(connection.h,leave?L"DELETE":L"POST",path.c_str(),nullptr,WINHTTP_NO_REFERER,WINHTTP_DEFAULT_ACCEPT_TYPES,secure?WINHTTP_FLAG_SECURE:0));if(!request.h)return false;
 DWORD redirects=WINHTTP_OPTION_REDIRECT_POLICY_NEVER;if(!WinHttpSetOption(request.h,WINHTTP_OPTION_REDIRECT_POLICY,&redirects,sizeof(redirects)))return false;
 const auto headers=L"Content-Type: application/json\r\nAuthorization: Bearer "+Wide(token)+L"\r\n";const std::string data=leave?"":body.dump();
 if(!WinHttpSendRequest(request.h,headers.c_str(),DWORD(-1),data.empty()?nullptr:const_cast<char*>(data.data()),static_cast<DWORD>(data.size()),static_cast<DWORD>(data.size()),0)||!WinHttpReceiveResponse(request.h,nullptr))return false;
 DWORD status=0,length=sizeof(status);if(!WinHttpQueryHeaders(request.h,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,nullptr,&status,&length,nullptr)||status!=200)return false;
 std::string result;for(;;){DWORD n=0;if(!WinHttpQueryDataAvailable(request.h,&n))return false;if(!n)break;if(result.size()+n>65536)return false;const auto offset=result.size();result.resize(offset+n);DWORD got=0;if(!WinHttpReadData(request.h,result.data()+offset,n,&got)||!got)return false;result.resize(offset+got);}
 response=Json::parse(result,nullptr,false);return !response.is_discarded()&&response.is_object();
}
inline std::filesystem::path ConfigPath(){wchar_t p[32768]{};auto n=GetEnvironmentVariableW(L"LOCALAPPDATA",p,32768);return n&&n<32768?std::filesystem::path(p)/L"Boull"/L"presence.json":std::filesystem::path{};}
inline void Load(){try{auto p=ConfigPath();if(p.empty())return;if(std::filesystem::file_size(p)>4096)return;std::ifstream f(p);Json j;if(f>>j){enabled=j.value("enabled",true);auto url=j.value("endpoint",std::string(endpoint));if(url.size()<sizeof(endpoint))strcpy_s(endpoint,url.c_str());}}catch(const std::exception&){} }
inline void Save(){try{auto p=ConfigPath();if(p.empty())return;std::filesystem::create_directories(p.parent_path());auto temp=p;temp+=L".tmp";{std::ofstream f(temp);f<<Json{{"endpoint",endpoint},{"enabled",enabled}}.dump(2);f.flush();if(!f)return;}MoveFileExW(temp.c_str(),p.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);}catch(const std::exception&){} }

class Client {
 std::mutex mutex_;std::condition_variable changed_;std::thread thread_;bool stopping_=false,on_=false;size_t revision_=0;
 std::string url_;Game input_;View view_;
 void Work(){
  std::array<unsigned char,32> random{};
  if(BCryptGenRandom(nullptr,random.data(),static_cast<ULONG>(random.size()),BCRYPT_USE_SYSTEM_PREFERRED_RNG)<0){std::lock_guard lock(mutex_);view_.status="Could not create presence identity";return;}
  const auto token=Hex(random.data(),random.size());std::string publishedUrl,publishedServer;
  for(;;){
   Game input;std::string url;bool on,stop;size_t revision;
   {std::lock_guard lock(mutex_);input=input_;url=url_;on=on_;stop=stopping_;revision=revision_;}
   const auto key=ServerKey(input.server);on=on&&ValidName(input.name)&&!key.empty();
   Json response;
   if(!publishedUrl.empty()&&(stop||!on||publishedUrl!=url||publishedServer!=key)){Request(publishedUrl,token,true,Json::object(),response);publishedUrl.clear();publishedServer.clear();}
   if(stop)break;
   View next;next.status=on?"Presence service unavailable":"Presence disabled or game unavailable";
   if(on){
    publishedUrl=url;publishedServer=key;
    try{
     if(Request(url,token,false,Json{{"server",key},{"name",input.name},{"client",input.client},{"active",input.active}},response)&&response.contains("peers")&&response["peers"].is_array()&&response["peers"].size()<=256){
      for(const auto& p:response["peers"]){Peer peer{p.at("id").get<std::string>(),p.at("name").get<std::string>(),p.at("client").get<std::string>(),p.at("active").get<bool>()};if(peer.id.size()!=64||!ValidName(peer.name)||peer.client.size()>32)throw std::runtime_error("Invalid peer");next.peers.push_back(std::move(peer));}
      next.status="Connected";next.updated=std::chrono::steady_clock::now();publishedUrl=url;
     }
    }catch(const std::exception&){next.peers.clear();next.status="Invalid presence response";}
   }
   {std::unique_lock lock(mutex_);if(revision==revision_)view_=std::move(next);changed_.wait_for(lock,std::chrono::seconds(15),[&]{return stopping_||revision_!=revision;});}
  }
 }
public:
 ~Client(){Stop();}
 void Start(){std::lock_guard lock(mutex_);if(thread_.joinable())return;stopping_=false;thread_=std::thread([this]{try{Work();}catch(const std::exception&){std::lock_guard guard(mutex_);view_={};view_.status="Presence worker stopped";}});}
 void Publish(bool on,const std::string& url,Game input){std::lock_guard lock(mutex_);bool change=on!=on_||url!=url_||input.name!=input_.name||input.server!=input_.server||input.client!=input_.client;on_=on;url_=url;input_=std::move(input);if(change){++revision_;view_={};changed_.notify_all();}}
 View Read(){std::lock_guard lock(mutex_);View v=view_;if(v.updated!=std::chrono::steady_clock::time_point{}&&std::chrono::steady_clock::now()-v.updated>std::chrono::seconds(45)){v.peers.clear();v.status="Presence expired";}return v;}
 void Stop(){{std::lock_guard lock(mutex_);stopping_=true;changed_.notify_all();}if(thread_.joinable())thread_.join();}
};
inline Client client;
}
