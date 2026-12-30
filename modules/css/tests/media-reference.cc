// Test-only bridge for media-reference.mjs; not installed as an SDK tool.
#include <ladybyte/css/media.h>
#include <iostream>
#include <string>

int main(int argc,char** argv){
  if(argc!=7)return 2;
  ladybyte::css::MediaEnvironment env{{std::stod(argv[1]),std::stod(argv[2])}};
  env.resolutionDppx=std::stod(argv[3]);
  env.preferredDark=std::string_view(argv[4])=="dark";
  env.reducedMotion=std::string_view(argv[5])=="reduce";
  env.initialFontSize=std::stod(argv[6]);
  std::string query;
  while(std::getline(std::cin,query))
    std::cout<<(ladybyte::css::matchesMediaQuery(query,env)?"1":"0")<<'\n';
}
