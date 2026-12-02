#include "../src/party_classfile.hpp"
#include <fstream>
#include <iostream>
#include <iterator>

int main(int argc,char** argv){
 using namespace PartyClassFile;
 try{
  if(StackMap(Bytes{0,1,60})!=Bytes{0,1,251,0,68})return 1;
  if(StackMap(Bytes{0,1,125,7,0,12})!=Bytes{0,1,247,0,69,7,0,12})return 2;
  if(StackMap(Bytes{0,1,64,8,0,30})!=Bytes{0,1,72,8,0,38})return 3;
  bool rejected=false;try{StackMap(Bytes{0,1,128});}catch(const std::exception&){rejected=true;}if(!rejected)return 4;
  const std::pair<const char*,const char*> names[]={{"drawString","getStringWidth"},{"a","a"},{"IllIIIllIIlIIIIIllllIIlII","IllIIIllIIlIIIIIllllIIlII"},{"w","P"}};
  for(int i=1;i<argc;++i){if(i>4)return 5;std::ifstream file(argv[i],std::ios::binary);Bytes input((std::istreambuf_iterator<char>(file)),std::istreambuf_iterator<char>());if(input.empty())return 6;
   const auto result=Instrument(input.data(),input.size(),{{names[i-1].first,"(Ljava/lang/String;FFIZ)I"},{names[i-1].second,"(Ljava/lang/String;)I"}});
   if(result.size()<=input.size())return 7;std::cout<<"PASS: font class transform "<<i<<" ("<<input.size()<<" -> "<<result.size()<<" bytes)\n";
  }
  std::cout<<"PASS: stack-map relocation, uninitialized offsets and malformed input checks\n";return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 8;}
}
