#include <ladybyte/css/supports.h>
#include <ladybyte/css/ast.h>
#include <stdexcept>
#include <ladybyte/css/lexer.h>
#include <ladybyte/css/variables.h>

#include <optional>
#include <span>
#include <string>
#include <vector>

namespace ladybyte::css {
  namespace {
    using K=TokenKind;
    using Tokens=std::span<const Token>;
    using Result=std::optional<bool>;

    std::string keyword(const Token& t){
      if(t.kind!=K::Identifier)return {};
      auto name=identifierName(t.text);
      if(!name)return {};
      for(auto& c:*name)if(c>='A'&&c<='Z')c=char(c-'A'+'a');
      return *name;
    }
    bool opens(K k){return k==K::OpenParen||k==K::OpenBracket||k==K::OpenBrace;}
    bool closes(K k){return k==K::CloseParen||k==K::CloseBracket||k==K::CloseBrace;}
    K closeFor(K k){
      if(k==K::OpenParen)return K::CloseParen;
      if(k==K::OpenBracket)return K::CloseBracket;
      return K::CloseBrace;
    }
    bool bang(const Token& t){return t.kind==K::Delimiter&&t.text=="!";}
    bool functionAt(Tokens t,std::size_t p){
      return p+1<t.size()&&t[p].kind==K::Identifier&&t[p+1].kind==K::OpenParen&&
        t[p].range.end.offset==t[p+1].range.begin.offset;
    }
    // All blocks are checked once, including unrecognized operands; an
    // invalid delimiter cannot become true by negating an unknown operand.
    std::optional<std::vector<std::size_t>> blockEnds(Tokens t){
      std::vector<std::size_t> ends(t.size(),t.size()),stack;
      for(std::size_t i=0;i<t.size();++i){
        auto k=t[i].kind;
        if(opens(k)){
          if(stack.size()>=64)return {};
          stack.push_back(i);
        } else if(closes(k)){
          if(stack.empty()||closeFor(t[stack.back()].kind)!=k)return {};
          ends[stack.back()]=i;stack.pop_back();
        }
      }
      if(!stack.empty())return {};
      return ends;
    }

    struct Evaluator {
      std::string_view source;
      const SupportsEnvironment& env;
      Tokens all;
      const std::vector<std::size_t>& ends;
      std::size_t endOf(Tokens t,std::size_t i)const{
        auto offset=std::size_t(t.data()-all.data());
        return ends[offset+i]-offset;
      }
      std::string_view raw(Tokens t)const{
        if(t.empty())return {};
        auto first=t.front().range.begin.offset;
        return source.substr(first,t.back().range.end.offset-first);
      }
      bool declaration(Tokens t)const{
        if(t.size()<2||t[0].kind!=K::Identifier||t[1].kind!=K::Colon)return false;
        auto name=identifierName(t[0].text);if(!name)return false;
        auto custom=customPropertyName(t[0].text);
        if(custom)name=std::move(custom);
        else for(auto& c:*name)if(c>='A'&&c<='Z')c=char(c-'A'+'a');
        auto value=t.subspan(2);
        // Priority is permitted, but does not affect the feature test.
        if(value.size()>=2&&bang(value[value.size()-2])&&keyword(value.back())=="important")
          value=value.first(value.size()-2);
        if(value.empty()&&!custom)return false;
        for(std::size_t i=0;i<value.size();++i){
          const auto& token=value[i];
          if(token.kind==K::Semicolon||bang(token))return false;
          if(opens(token.kind))i=endOf(value,i);
        }
        // The capability predicate validates the complete specified value,
        // including functions and custom-property syntax where appropriate.
        return env.declaration&&env.declaration(*name,raw(value));
      }
      bool selector(Tokens t)const{
        if(t.empty()||!env.selector)return false;
        // selector() takes one complex selector, not a selector list.
        for(std::size_t i=0;i<t.size();++i){
          if(t[i].kind==K::Comma)return false;
          if(opens(t[i].kind))i=endOf(t,i);
        }
        return env.selector(raw(t));
      }
      Result operand(Tokens t,std::size_t& pos,unsigned depth)const{
        if(pos>=t.size()||depth>64)return {};
        if(functionAt(t,pos)){
          auto name=keyword(t[pos]);auto end=endOf(t,pos+1);
          auto inner=t.subspan(pos+2,end-pos-2);pos=end+1;
          return name=="selector"?selector(inner):false;
        }
        if(t[pos].kind!=K::OpenParen)return {};
        auto end=endOf(t,pos);auto inner=t.subspan(pos+1,end-pos-1);pos=end+1;
        if(auto nested=condition(inner,depth+1))return nested;
        // A balanced general-enclosed operand is false, even if its
        // contents fail to parse as a nested condition or declaration.
        return declaration(inner);
      }
      Result condition(Tokens t,unsigned depth)const{
        if(t.empty()||depth>64)return {};
        std::size_t pos=0;
        if(keyword(t.front())=="not"&&!functionAt(t,0)){
          ++pos;auto matched=operand(t,pos,depth);
          return matched&&pos==t.size()?Result{!*matched}:Result{};
        }
        auto matched=operand(t,pos,depth);if(!matched)return {};
        std::optional<bool> conjunction;
        while(pos<t.size()){
          auto word=keyword(t[pos]);
          if(functionAt(t,pos)||(word!="and"&&word!="or"))return {};
          bool andWord=word=="and";
          if(conjunction&&*conjunction!=andWord)return {};
          conjunction=andWord;++pos;
          auto next=operand(t,pos,depth);if(!next)return {};
          matched=andWord?(*matched&&*next):(*matched||*next);
        }
        return matched;
      }
    };
  }

  bool matchesSupportsCondition(std::string_view source,const SupportsEnvironment& env){
    if(source.size()>65536)return false;
    auto lexed=lex(source);if(!lexed||lexed->size()>4096)return false;
    std::vector<Token> tokens;
    for(const auto& token:*lexed)
      if(token.kind!=K::Whitespace&&token.kind!=K::Comment&&token.kind!=K::End)
        tokens.push_back(token);
    auto ends=blockEnds(tokens);if(!ends)return false;
    return Evaluator{source,env,tokens,*ends}.condition(tokens,0).value_or(false);
  }

  bool isSupportsRule(const Node& rule) {
    if(rule.kind!=NodeKind::AtRule)return false;
    auto name=identifierName(rule.name);
    if(!name)return false;
    for(auto& c:*name)if(c>='A'&&c<='Z')c=char(c-'A'+'a');
    return *name=="supports";
  }

  SupportsSelection compileSupportsSelection(const Stylesheet& sheet,const SupportsEnvironment& env) {
    SupportsSelection selection;
    auto visit=[&](auto&& self,const Node& node,unsigned depth)->void {
      if(depth>128)throw std::invalid_argument("CSS group nesting limit");
      if(isSupportsRule(node)&&!selection.conditions_.contains(node.value))
        selection.conditions_.emplace(node.value,matchesSupportsCondition(node.value,env));
      for(const auto& child:node.children)self(self,child,depth+1);
    };
    for(const auto& rule:sheet.rules)visit(visit,rule,0);
    return selection;
  }

}
