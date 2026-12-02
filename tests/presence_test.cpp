#include "../src/presence.hpp"
#include <iostream>

int main(int argc,char** argv){
 using namespace Presence;
 if(!enabled)return 13;
 if(Digest("abc")!="ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad")return 1;
 if(ServerKey(" Play.Example.test ")!=ServerKey("play.example.test:25565"))return 2;
 if(ServerKey("play.example.test.:25565")!=ServerKey("play.example.test:25565"))return 3;
 // Ports are limited to five decimal characters.
 if(!ServerKey("https://example.test").empty()||!ServerKey("a:0").empty()||!ServerKey("a:65536").empty())return 4;
 if(ServerKey("a:25566")==ServerKey("a:25565")||!ValidName("Offline_1")||ValidName("bad name"))return 5;
 std::cout<<"PASS: presence hashing, canonical server scope and offline names\n";
 if(argc!=2||std::string(argv[1])!="--online")return 0;
 std::array<unsigned char,32> random{};
 if(BCryptGenRandom(nullptr,random.data(),static_cast<ULONG>(random.size()),BCRYPT_USE_SYSTEM_PREFERRED_RNG)<0)return 6;
 const std::string server="presence-test-"+Hex(random.data(),random.size())+".invalid:25565";
 Client a,b;Game one{"Boull_TestA",server,"Silent",false,{}},two{"Boull_TestB",server,"CheatBreaker",true,{}};
 a.Publish(true,endpoint,one);b.Publish(true,endpoint,two);a.Start();b.Start();
 bool found=false;
 for(int i=0;i<250;++i){
  auto av=a.Read(),bv=b.Read();
  if(av.peers.size()==1&&bv.peers.size()==1&&av.peers[0].name==two.name&&av.peers[0].active&&bv.peers[0].name==one.name){found=true;break;}
  std::this_thread::sleep_for(std::chrono::milliseconds(100));
 }
 if(!found){std::cerr<<"Online presence failed: "<<a.Read().status<<" / "<<b.Read().status<<"\n";return 7;}
 Game moved=one;moved.server="moved-"+server;a.Publish(true,endpoint,moved);
 bool movedReady=false;
 for(int i=0;i<100;++i){auto v=a.Read();if(v.status=="Connected"&&v.peers.empty()){movedReady=true;break;}std::this_thread::sleep_for(std::chrono::milliseconds(100));}
 if(!movedReady)return 10;
 if(BCryptGenRandom(nullptr,random.data(),static_cast<ULONG>(random.size()),BCRYPT_USE_SYSTEM_PREFERRED_RNG)<0)return 11;
 const auto observer=Hex(random.data(),random.size());Json observed;
 const bool observedOk=Request(endpoint,observer,false,Json{{"server",ServerKey(server)},{"name","Boull_TestC"},{"client","Minecraft"},{"active",false}},observed);
 const bool isolated=observedOk&&observed.contains("peers")&&observed["peers"].size()==1&&observed["peers"][0]["name"]==two.name;
 Request(endpoint,observer,true,Json::object(),observed);
 if(!isolated)return 12;
 std::cout<<"PASS: changing server removes old membership and invalidates the local list\n";
 a.Stop();b.Stop();
 if(BCryptGenRandom(nullptr,random.data(),static_cast<ULONG>(random.size()),BCRYPT_USE_SYSTEM_PREFERRED_RNG)<0)return 8;
 const auto token=Hex(random.data(),random.size());Json response;
 const bool queried=Request(endpoint,token,false,Json{{"server",ServerKey(server)},{"name","Boull_TestC"},{"client","Minecraft"},{"active",false}},response);
 const bool clean=queried&&response.contains("peers")&&response["peers"].empty();
 Request(endpoint,token,true,Json::object(),response);
 if(!clean)return 9;
 std::cout<<"PASS: native HTTPS workers, cross-client activity and disconnect cleanup on the public relay\n";return 0;
}
