#include <ladybyte/css/scope.h>
#include <ladybyte/css/lexer.h>
#include <ladybyte/css/variables.h>

#include <vector>

namespace ladybyte::css {
  std::optional<ScopePrelude> parseScopePrelude(std::string_view source) {
    using K=TokenKind;
    if(source.size()>65536)return {};
    auto parsed=lex(source);
    if(!parsed||parsed->size()>4096)return {};
    std::vector<Token> tokens;
    for(const auto& token:*parsed)
      if(token.kind!=K::Whitespace&&token.kind!=K::Comment&&token.kind!=K::End)
        tokens.push_back(token);
    std::size_t i=0;
    auto readList=[&]()->std::optional<std::string> {
      if(i>=tokens.size()||tokens[i++].kind!=K::OpenParen)return {};
      const auto begin=i;
      std::vector<K> pending{K::CloseParen};
      while(i<tokens.size()) {
        const auto kind=tokens[i].kind;
        if(kind==K::OpenParen)pending.push_back(K::CloseParen);
        else if(kind==K::OpenBracket)pending.push_back(K::CloseBracket);
        else if(kind==K::CloseParen||kind==K::CloseBracket) {
          if(pending.empty()||kind!=pending.back())return {};
          pending.pop_back();
          if(pending.empty()) {
            const auto end=i++;
            if(begin==end)return {};
            const auto first=tokens[begin].range.begin.offset,last=tokens[end-1].range.end.offset;
            return std::string(source.substr(first,last-first));
          }
        } else if(kind==K::OpenBrace||kind==K::CloseBrace||kind==K::Semicolon)return {};
        if(pending.size()>64)return {};
        ++i;
      }
      return {};
    };
    ScopePrelude result;
    if(i<tokens.size()&&tokens[i].kind==K::OpenParen) {
      result.start=readList();if(!result.start)return {};
    }
    if(i<tokens.size()) {
      if(tokens[i].kind!=K::Identifier)return {};
      auto keyword=identifierName(tokens[i].text);
      if(!keyword)return {};
      for(auto& c:*keyword)if(c>='A'&&c<='Z')c+='a'-'A';
      if(*keyword!="to")return {};
      const auto keywordEnd=tokens[i++].range.end.offset;
      // 'to(' is a CSS function token, not the prelude keyword.
      if(i>=tokens.size()||tokens[i].range.begin.offset==keywordEnd)return {};
      result.limit=readList();if(!result.limit)return {};
    }
    if(i!=tokens.size())return {};
    return result;
  }
  std::optional<std::string> scopeSelectorText(std::string_view text,bool relative) {
    using K=TokenKind;
    if(text.size()>65536)return {};
    auto parsed=lex(text);
    if(!parsed||parsed->size()>4096)return {};
    const auto& tokens=*parsed;
    auto trivia=[](K k){return k==K::Comment||k==K::Whitespace;};
    std::string result;std::size_t first=0;
    unsigned brackets=0,parens=0;
    for(std::size_t i=0;i<tokens.size();++i) {
      auto kind=tokens[i].kind;
      if(kind==K::OpenBracket)++brackets;
      else if(kind==K::CloseBracket){if(!brackets)return {};--brackets;}
      else if(kind==K::OpenParen)++parens;
      else if(kind==K::CloseParen){if(!parens)return {};--parens;}
      if(kind!=K::End&&(kind!=K::Comma||brackets||parens))continue;
      if(brackets||parens)return {};
      while(first<i&&trivia(tokens[first].kind))++first;
      auto end=i;while(end>first&&trivia(tokens[end-1].kind))--end;
      if(first==end)return {};
      bool explicitRoot=false,colon=false;unsigned attribute=0;
      std::string arm;
      for(auto j=first;j<end;++j) {
        const auto& t=tokens[j];
        if(t.kind==K::OpenBracket)++attribute;
        else if(t.kind==K::CloseBracket)--attribute;
        if(!attribute&&t.kind==K::Delimiter&&t.text=="&") {
          explicitRoot=true;
          if(j+1<end&&tokens[j+1].kind==K::Identifier)return {};
          arm+=":where(:scope)";
        } else {
          if(!attribute&&colon&&t.kind==K::Identifier) {
            if(auto name=identifierName(t.text)) {
              for(auto& c:*name)if(c>='A'&&c<='Z')c+='a'-'A';
              if(*name=="scope")explicitRoot=true;
            }
          }
          arm+=t.text;
        }
        if(!trivia(t.kind))colon=t.kind==K::Colon;
      }
      const auto lead=tokens[first].text;
      const bool combinator=lead==">"||lead=="+"||lead=="~"||lead=="|";
      if(!result.empty())result+=", ";
      if(relative&&(combinator||!explicitRoot))result+=":where(:scope) ";
      result+=arm;first=i+1;
      if(result.size()>65536)return {};
    }
    return result;
  }

}
