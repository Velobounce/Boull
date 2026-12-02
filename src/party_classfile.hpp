#pragma once
#include <algorithm>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace PartyClassFile {
using Bytes=std::vector<unsigned char>;
struct Reader {
 const Bytes& data;size_t pos=0;
 void Need(size_t n)const{if(pos>data.size()||n>data.size()-pos)throw std::runtime_error("Truncated class file");}
 unsigned U1(){Need(1);return data[pos++];}
 unsigned U2(){const auto a=U1();return (a<<8)|U1();}
 std::uint32_t U4(){const auto a=U2();return (a<<16)|U2();}
 Bytes Take(size_t n){Need(n);Bytes out(data.begin()+pos,data.begin()+pos+n);pos+=n;return out;}
 void Skip(size_t n){Need(n);pos+=n;}
};
inline void U1(Bytes& out,unsigned v){if(v>255)throw std::runtime_error("Byte overflow");out.push_back(static_cast<unsigned char>(v));}
inline void U2(Bytes& out,unsigned v){if(v>65535)throw std::runtime_error("Short overflow");U1(out,v>>8);U1(out,v&255);}
inline void U4(Bytes& out,std::uint32_t v){U2(out,v>>16);U2(out,v&65535);}
inline void Add(Bytes& out,const Bytes& bytes){out.insert(out.end(),bytes.begin(),bytes.end());}
inline void Utf(Bytes& out,const std::string& text){U1(out,1);U2(out,static_cast<unsigned>(text.size()));out.insert(out.end(),text.begin(),text.end());}
inline void Verification(Reader& in,Bytes& out){const auto tag=in.U1();U1(out,tag);if(tag==7)U2(out,in.U2());else if(tag==8)U2(out,in.U2()+8);else if(tag>8)throw std::runtime_error("Bad stack verification type");}
inline Bytes StackMap(Bytes bytes){
 Reader in{bytes};Bytes out;const auto count=in.U2();U2(out,count);
 for(unsigned i=0;i<count;++i){const auto type=in.U1();const unsigned shift=i==0?8:0;
  if(type<=63){const auto delta=type+shift;if(delta<=63)U1(out,delta);else{U1(out,251);U2(out,delta);}}
  else if(type<=127){const auto delta=type-64+shift;if(delta<=63)U1(out,64+delta);else{U1(out,247);U2(out,delta);}Verification(in,out);}
  else if(type==247){U1(out,type);U2(out,in.U2()+shift);Verification(in,out);}
  else if(type>=248&&type<=251){U1(out,type);U2(out,in.U2()+shift);}
  else if(type>=252&&type<=254){U1(out,type);U2(out,in.U2()+shift);for(unsigned n=0;n<type-251;++n)Verification(in,out);}
  else if(type==255){U1(out,type);U2(out,in.U2()+shift);auto locals=in.U2();U2(out,locals);for(unsigned n=0;n<locals;++n)Verification(in,out);auto stack=in.U2();U2(out,stack);for(unsigned n=0;n<stack;++n)Verification(in,out);}
  else throw std::runtime_error("Reserved stack map frame");
 }
 if(in.pos!=bytes.size())throw std::runtime_error("Trailing stack map bytes");return out;
}
inline Bytes Offsets(Bytes bytes,bool locals){Reader in{bytes};Bytes out;const auto count=in.U2();U2(out,count);for(unsigned i=0;i<count;++i){U2(out,in.U2()+8);U2(out,in.U2());if(locals){U2(out,in.U2());U2(out,in.U2());U2(out,in.U2());}}if(in.pos!=bytes.size())throw std::runtime_error("Bad offset attribute");return out;}
inline Bytes Code(Bytes bytes,unsigned reference,const std::vector<std::string>& strings){
 Reader in{bytes};Bytes out;U2(out,(std::max)(in.U2(),2u));U2(out,in.U2());
 const auto size=in.U4();if(size>65527)throw std::runtime_error("Method too large");const auto original=in.Take(size);
 U4(out,size+8);U1(out,0x2a);U1(out,0x2b);U1(out,0xb8);U2(out,reference);U1(out,0x4c);U1(out,0);U1(out,0);Add(out,original);
 // Eight bytes preserve switch padding and all existing relative branches.
 const auto catches=in.U2();U2(out,catches);for(unsigned i=0;i<catches;++i){U2(out,in.U2()+8);U2(out,in.U2()+8);U2(out,in.U2()+8);U2(out,in.U2());}
 const auto attributes=in.U2();U2(out,attributes);
 for(unsigned i=0;i<attributes;++i){const auto name=in.U2();const auto length=in.U4();auto data=in.Take(length);if(name>=strings.size())throw std::runtime_error("Bad attribute name");
  if(strings[name]=="StackMapTable")data=StackMap(std::move(data));
  else if(strings[name]=="LineNumberTable")data=Offsets(std::move(data),false);
  else if(strings[name]=="LocalVariableTable"||strings[name]=="LocalVariableTypeTable")data=Offsets(std::move(data),true);
  else throw std::runtime_error("Unsupported Code attribute: "+strings[name]);
  U2(out,name);U4(out,static_cast<std::uint32_t>(data.size()));Add(out,data);
 }
 if(in.pos!=bytes.size())throw std::runtime_error("Trailing Code bytes");return out;
}
inline Bytes Instrument(const unsigned char* data,size_t length,const std::vector<std::pair<std::string,std::string>>& methods){
 if(!data||length>4*1024*1024)throw std::runtime_error("Invalid class size");Bytes bytes(data,data+length);Reader in{bytes};
 if(in.U4()!=0xcafebabe)throw std::runtime_error("Invalid class magic");in.U2();in.U2();const auto poolCount=in.U2();if(poolCount>65529)throw std::runtime_error("Constant pool full");
 std::vector<std::string> strings(poolCount);
 for(unsigned index=1;index<poolCount;++index){const auto tag=in.U1();switch(tag){
  case 1:{auto n=in.U2();auto text=in.Take(n);strings[index]=std::string(text.begin(),text.end());break;}
  case 3:case 4:case 9:case 10:case 11:case 12:case 17:case 18:in.Skip(4);break;
  case 5:case 6:in.Skip(8);if(++index>=poolCount)throw std::runtime_error("Bad wide constant");break;
  case 7:case 8:case 16:case 19:case 20:in.Skip(2);break;
  case 15:in.Skip(3);break;default:throw std::runtime_error("Unknown constant pool tag");
 }}
 const size_t poolEnd=in.pos;Bytes out(bytes.begin(),bytes.begin()+8);U2(out,poolCount+6);out.insert(out.end(),bytes.begin()+10,bytes.begin()+poolEnd);
 Utf(out,"boull/PartyTextBridge");U1(out,7);U2(out,poolCount);
 Utf(out,"decorate");Utf(out,"(Ljava/lang/Object;Ljava/lang/String;)Ljava/lang/String;");
 U1(out,12);U2(out,poolCount+2);U2(out,poolCount+3);U1(out,10);U2(out,poolCount+1);U2(out,poolCount+4);
 const unsigned reference=poolCount+5;
 U2(out,in.U2());U2(out,in.U2());U2(out,in.U2());const auto interfaces=in.U2();U2(out,interfaces);Add(out,in.Take(interfaces*2));
 std::vector<bool> patched(methods.size(),false);
 for(int group=0;group<2;++group){const auto count=in.U2();U2(out,count);
  for(unsigned i=0;i<count;++i){const auto flags=in.U2(),name=in.U2(),desc=in.U2();if(name>=strings.size()||desc>=strings.size())throw std::runtime_error("Bad member indices");U2(out,flags);U2(out,name);U2(out,desc);
   size_t selected=methods.size();if(group==1&&!(flags&(8|256|1024)))for(size_t n=0;n<methods.size();++n)if(methods[n].first==strings[name]&&methods[n].second==strings[desc])selected=n;
   const auto attributes=in.U2();U2(out,attributes);
   for(unsigned a=0;a<attributes;++a){const auto type=in.U2();const auto size=in.U4();auto value=in.Take(size);if(type>=strings.size())throw std::runtime_error("Bad member attribute");
    if(selected<methods.size()&&strings[type]=="Code"){if(patched[selected])throw std::runtime_error("Duplicate Code");value=Code(std::move(value),reference,strings);patched[selected]=true;}
    U2(out,type);U4(out,static_cast<std::uint32_t>(value.size()));Add(out,value);
   }
  }
 }
 if(!std::all_of(patched.begin(),patched.end(),[](bool b){return b;}))throw std::runtime_error("Font methods missing");Add(out,in.Take(bytes.size()-in.pos));return out;
}
}
