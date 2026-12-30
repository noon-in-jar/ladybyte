#pragma once
#include <ladybyte/css/detail/color_operand.h>

namespace ladybyte::css::detail {
  namespace light_dark_detail {
    using K=TokenKind;
    inline bool starts(const std::vector<Token>& tokens,std::size_t i) {
      return i+1<tokens.size()&&tokens[i].kind==K::Identifier&&
        colorKeyword(tokens[i].text)=="light-dark"&&tokens[i+1].kind==K::OpenParen&&
        tokens[i].range.end.offset==tokens[i+1].range.begin.offset;
    }

    inline std::optional<std::size_t> closing(const std::vector<Token>& tokens,std::size_t open,std::size_t end) {
      unsigned depth=0;
      for(auto i=open;i<end;++i) {
        if(tokens[i].kind==K::OpenParen)++depth;
        else if(tokens[i].kind==K::CloseParen) {
          if(!depth)return {};
          if(--depth==0)return i;
        }
      }
      return {};
    }

    inline std::string_view span(std::string_view source,const std::vector<Token>& tokens,
                                 std::size_t start,std::size_t end) {
      if(start>=end)return {};
      const auto begin=tokens[start].range.begin.offset;
      return source.substr(begin,tokens[end-1].range.end.offset-begin);
    }

    inline std::optional<std::string_view> select(std::string_view source,const std::vector<Token>& tokens,
         std::size_t start,std::size_t end,bool dark,const LengthContext& refs,unsigned depth) {
      if(start>=end||depth>32)return {};
      if(!starts(tokens,start)) {
        const auto leaf=span(source,tokens,start,end);
        if(parseColorOperand(leaf,refs))
          return leaf;
        return {};
      }
      auto close=closing(tokens,start+1,end);
      if(!close||*close+1!=end)return {};
      unsigned nested=0;std::optional<std::size_t> comma;
      for(auto i=start+2;i<*close;++i) {
        if(tokens[i].kind==K::OpenParen)++nested;
        else if(tokens[i].kind==K::CloseParen) {
          if(!nested)return {};
          --nested;
        } else if(tokens[i].kind==K::Comma&&nested==0) {
          if(comma)return {};
          comma=i;
        }
      }
      if(!comma||*comma==start+2||*comma+1==*close)return {};
      // Both arguments must be valid colors. Keep the chosen source token
      // span so currentColor/system colors stay symbolic until the existing
      // color cascade resolves them.
      auto light=select(source,tokens,start+2,*comma,dark,refs,depth+1);
      auto darkColor=select(source,tokens,*comma+1,*close,dark,refs,depth+1);
      if(!light||!darkColor)return {};
      return dark?darkColor:light;
    }
  }

  inline bool hasLightDark(std::string_view source) {
    auto lexed=lex(source);
    if(!lexed)return false;
    for(std::size_t i=0;i<lexed->size();++i)
      if(light_dark_detail::starts(*lexed,i))return true;
    return false;
  }

  // Resolve only whole, top-level light-dark() components of a
  // color-valued declaration (including border/outline shorthands).
  // Image forms and relative/mixing expressions are intentionally separate.
  inline std::optional<std::string> resolveLightDarkColors(std::string_view source,bool dark,
                                                          const LengthContext& refs={}) {
    using namespace light_dark_detail;
    if(source.size()>65536)return {};
    auto lexed=lex(source);
    if(!lexed||lexed->size()>4096)return {};
    std::vector<Token> tokens;
    for(const auto& token:*lexed)
      if(token.kind!=K::Whitespace&&token.kind!=K::Comment&&token.kind!=K::End)
        tokens.push_back(token);
    std::string output;
    std::size_t cursor=0;
    for(std::size_t i=0;i<tokens.size();++i) {
      if(starts(tokens,i)) {
        auto close=closing(tokens,i+1,tokens.size());
        if(!close)return {};
        auto selected=select(source,tokens,i,*close+1,dark,refs,0);
        if(!selected)return {};
        const auto begin=tokens[i].range.begin.offset;
        const auto end=tokens[*close].range.end.offset;
        output.append(source.substr(cursor,begin-cursor));
        output+=' ';output.append(*selected);output+=' ';
        cursor=end;i=*close;
      } else if(tokens[i].kind==K::OpenParen) {
        auto close=closing(tokens,i,tokens.size());
        if(!close)return {};
        i=*close;
      }
    }
    output.append(source.substr(cursor));
    const auto first=output.find_first_not_of(" \t\r\n\f");
    if(first==std::string::npos)return {};
    return output.substr(first,output.find_last_not_of(" \t\r\n\f")-first+1);
  }

  // Single color consumers can select the scheme and retain an actual
  // typed operand, rather than having to reimplement keyword handling.
  inline std::optional<ColorOperand> resolveLightDarkOperand(std::string_view source,bool dark,
                                                              const LengthContext& refs={}) {
    if(!hasLightDark(source))return parseColorOperand(source,refs);
    const auto selected=resolveLightDarkColors(source,dark,refs);
    return selected?parseColorOperand(*selected,refs):std::nullopt;
  }
}
