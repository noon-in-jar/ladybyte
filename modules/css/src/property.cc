#include <ladybyte/css/property.h>
#include <ladybyte/css/lexer.h>
#include <ladybyte/css/variables.h>

#include <algorithm>
#include <array>

namespace ladybyte::css {
  namespace {
    using K=TokenKind;
    bool space(K k) {return k==K::Whitespace;}
    bool trivia(K k) {return space(k)||k==K::Comment;}
    std::string lower(std::string name) {
      for(auto& c:name)if(c>='A'&&c<='Z')c+='a'-'A';
      return name;
    }
    bool cssWide(std::string_view name) {
      return name=="initial"||name=="inherit"||name=="unset"||name=="revert"||name=="revert-layer";
    }
    bool reservedIdent(std::string_view name) {
      const auto word=lower(std::string(name));
      return cssWide(word)||word=="default";
    }
    std::optional<std::string_view> singleToken(std::string_view text,K kind) {
      auto tokens=lex(text);
      if(!tokens)return {};
      std::optional<std::string_view> result;
      for(const auto& token:*tokens) {
        if(trivia(token.kind)||token.kind==K::End)continue;
        if(result||token.kind!=kind)return {};
        result=token.text;
      }
      return result;
    }
    std::optional<std::string> singleIdentifier(std::string_view text) {
      if(auto token=singleToken(text,K::Identifier))return identifierName(*token);
      return {};
    }
    std::optional<PropertySyntaxType> dataType(std::string_view name) {
      using T=PropertySyntaxType;
      constexpr std::pair<std::string_view,T> types[]={
        {"length",T::Length},{"number",T::Number},{"percentage",T::Percentage},
        {"length-percentage",T::LengthPercentage},{"string",T::String},{"color",T::Color},
        {"image",T::Image},{"url",T::Url},{"integer",T::Integer},{"angle",T::Angle},
        {"time",T::Time},{"resolution",T::Resolution},{"transform-function",T::TransformFunction},
        {"transform-list",T::TransformList},{"custom-ident",T::CustomIdent}
      };
      for(const auto& [word,type]:types)if(word==name)return type;
      return {};
    }
    bool validInitialTokens(std::string_view text) {
      auto tokens=lex(text);
      if(!tokens)return false;
      std::vector<K> closers;
      for(const auto& token:*tokens) {
        const auto kind=token.kind;
        if(kind==K::OpenParen)closers.push_back(K::CloseParen);
        else if(kind==K::OpenBracket)closers.push_back(K::CloseBracket);
        else if(kind==K::OpenBrace)closers.push_back(K::CloseBrace);
        else if(kind==K::CloseParen||kind==K::CloseBracket||kind==K::CloseBrace) {
          if(closers.empty()||closers.back()!=kind)return false;
          closers.pop_back();
        } else if(closers.empty()&&(kind==K::Semicolon||token.text=="!"))return false;
        if(closers.size()>128)return false;
      }
      return closers.empty();
    }
  }

  std::optional<PropertySyntax> parsePropertySyntax(std::string_view source) {
    if(source.size()>65536)return {};
    auto parsed=lex(source);
    if(!parsed||parsed->size()>4096)return {};
    const auto& tokens=*parsed;
    size_t i=0;
    auto skip=[&]{while(space(tokens[i].kind))++i;};
    auto delimiter=[&](std::string_view value) {
      return tokens[i].kind==K::Delimiter&&tokens[i].text==value;
    };
    skip();
    if(delimiter("*")) {
      ++i;skip();
      if(tokens[i].kind==K::End)return PropertySyntax{true,{}};
      return {};
    }
    PropertySyntax result;
    while(true) {
      skip();
      PropertySyntaxComponent component;
      if(delimiter("<")) {
        ++i;
        if(tokens[i].kind!=K::Identifier)return {};
        auto type=dataType(tokens[i++].text); // type names do not accept escapes or case-folding
        if(!type||!delimiter(">"))return {};
        component.type=*type;++i;
      } else {
        if(tokens[i].kind!=K::Identifier)return {};
        auto word=identifierName(tokens[i++].text);
        if(!word||reservedIdent(*word))return {};
        component.type=PropertySyntaxType::Literal;
        component.literal=std::move(*word);
      }
      // No intervening whitespace/comments are accepted before a multiplier.
      // transform-list is already a space-separated list.
      if(delimiter("+")||delimiter("#")) {
        if(component.type==PropertySyntaxType::TransformList)return {};
        component.multiplier=delimiter("+")?PropertyMultiplier::SpaceList:PropertyMultiplier::CommaList;
        ++i;
      }
      result.alternatives.push_back(std::move(component));
      skip();
      if(tokens[i].kind==K::End)return result;
      if(!delimiter("|"))return {};
      ++i;
    }
  }

  std::optional<PropertyRegistrationCandidate> parsePropertyRegistrationCandidate(const Node& node) {
    if(node.kind!=NodeKind::AtRule||!node.hasBlock)return {};
    auto keyword=identifierName(node.name);
    if(!keyword||lower(*keyword)!="property")return {};
    auto token=singleToken(node.value,K::Identifier);
    auto name=token?customPropertyName(*token):std::nullopt;
    if(!name)return {};
    std::optional<PropertySyntax> syntax;
    std::optional<bool> inherits;
    std::optional<std::string> initial;
    std::string origin=node.sourceUri;
    for(const auto& d:node.children) {
      if(d.kind!=NodeKind::Declaration||d.important)continue;
      auto descriptor=identifierName(d.name);
      if(!descriptor)continue;
      const auto word=lower(*descriptor);
      if(word=="syntax") {
        if(auto token=singleToken(d.value,K::String))if(auto decoded=stringValue(*token))
          if(auto value=parsePropertySyntax(*decoded))syntax=std::move(*value);
      } else if(word=="inherits") {
        if(auto value=singleIdentifier(d.value)) {
          const auto flag=lower(*value);
          if(flag=="true"||flag=="false")inherits=flag=="true";
        }
      } else if(word=="initial-value"&&validInitialTokens(d.value)) {
        initial=d.value;origin=d.sourceUri.empty()?node.sourceUri:d.sourceUri;
      }
    }
    if(!syntax||!inherits||(!syntax->universal&&!initial))return {};
    if(initial) {
      if(hasSubstitution(*initial))return {};
      if(auto word=singleIdentifier(*initial);word&&cssWide(lower(*word)))return {};
    }
    return PropertyRegistrationCandidate{std::move(*name),std::move(*syntax),*inherits,std::move(initial),std::move(origin)};
  }
  void PropertyRegistry::append(const Stylesheet& stylesheet,const PropertyValueComputer& compute) {
    appendRules(layers_.append(stylesheet),compute);
  }
  void PropertyRegistry::append(const Stylesheet& stylesheet,const PropertyValueComputer& compute,const MediaEnvironment& media) {
    appendRules(layers_.append(stylesheet,media),compute);
  }
  void PropertyRegistry::append(const Stylesheet& stylesheet,const PropertyValueComputer& compute,const MediaEnvironment& media,const SupportsSelection& supports) {
    appendRules(layers_.append(stylesheet,media,supports),compute);
  }
  void PropertyRegistry::appendRules(const std::vector<LayeredRule>& flattened,const PropertyValueComputer& compute) {
    for(const auto& item:flattened) {
      auto candidate=parsePropertyRegistrationCandidate(*item.rule);
      if(!candidate)continue;
      if(candidate->initialValue) {
        if(!compute||!compute(*candidate,*candidate->initialValue,true))continue;
      } else if(!candidate->syntax.universal)continue;
      auto name=candidate->name;
      if(auto old=ranks_.find(name);old!=ranks_.end()&&old->second>item.layer)continue;
      ranks_.insert_or_assign(name,item.layer);
      properties_.insert_or_assign(std::move(name),std::move(*candidate));
    }
  }

}
