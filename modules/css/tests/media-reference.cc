// Test-only bridge for media-reference.mjs; not installed as an SDK tool.
#include <ladybyte/css/media.h>
#include <iostream>
#include <string>

int main(int argc,char** argv){
  if(argc!=7&&argc!=12)return 2;
  ladybyte::css::MediaEnvironment env{{std::stod(argv[1]),std::stod(argv[2])}};
  env.resolutionDppx=std::stod(argv[3]);
  env.preferredDark=std::string_view(argv[4])=="dark";
  env.reducedMotion=std::string_view(argv[5])=="reduce";
  env.initialFontSize=std::stod(argv[6]);
  if(argc==12){
    using P=ladybyte::css::MediaPointer;
    auto primary=std::string_view(argv[7]);
    if(primary=="none")env.input.primaryPointer=P::None;
    else if(primary=="coarse")env.input.primaryPointer=P::Coarse;
    else if(primary=="fine")env.input.primaryPointer=P::Fine;
    else if(primary!="unknown")return 2;
    auto flag=[](std::string_view value)->std::optional<bool>{
      if(value=="1")return true;
      if(value=="0")return false;
      return {};
    };
    env.input.primaryHover=flag(argv[8]);
    env.input.anyCoarse=flag(argv[9]);
    env.input.anyFine=flag(argv[10]);
    env.input.anyHover=flag(argv[11]);
  }
  std::string query;
  while(std::getline(std::cin,query))
    std::cout<<(ladybyte::css::matchesMediaQuery(query,env)?"1":"0")<<'\n';
}
