// Test-only grammar probe with a deliberately small capability fixture.
// It does not claim that the native renderer supports these declarations.
#include <ladybyte/css/supports.h>
#include <iostream>
#include <string>

int main(){
  ladybyte::css::SupportsEnvironment env{
    [](std::string_view property,std::string_view value){
      if(property=="--x")return true;
      if(property=="color")return value=="red"||value=="blue"||value=="RED"||value=="var(--missing)";
      return property=="display"&&(value=="flex"||value=="grid");
    },
    [](std::string_view selector){
      return selector==".foo"||selector=="div > span"||selector==":is(.foo,.bar)";
    }
  };
  std::string query;
  while(std::getline(std::cin,query))
    std::cout<<(ladybyte::css::matchesSupportsCondition(query,env)?"1":"0")<<'\n';
}
