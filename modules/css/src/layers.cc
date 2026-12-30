#include <ladybyte/css/media.h>
#include <ladybyte/css/supports.h>
#include <ladybyte/css/scope.h>
#include <ladybyte/css/layers.h>
#include <ladybyte/css/lexer.h>
#include <ladybyte/css/variables.h>

#include <algorithm>
#include <limits>
#include <stdexcept>

namespace ladybyte::css {
  namespace {
    constexpr auto implicit=std::numeric_limits<std::uint32_t>::max();
    using Name=std::vector<std::string>;
    std::string lower(std::string word) {
      for(auto& c:word)if(c>='A'&&c<='Z')c+='a'-'A';
      return word;
    }
    bool reserved(const std::string& name) {
      const auto word=lower(name);
      return word=="initial"||word=="inherit"||word=="unset"||word=="revert"||word=="revert-layer";
    }
    // Dots cannot be separated from their names by whitespace. Comments
    // are not whitespace tokens; an escape's optional terminator belongs
    // to the identifier token, not to the inter-token grammar.
    std::vector<Name> names(std::string_view prelude) {
      auto parsed=lex(prelude);
      if(!parsed)throw std::invalid_argument("Invalid @layer name");
      const auto& tokens=*parsed;
      std::size_t i=0;
      auto skipComments=[&]{while(tokens[i].kind==TokenKind::Comment)++i;};
      auto skipTrivia=[&]{while(tokens[i].kind==TokenKind::Whitespace||tokens[i].kind==TokenKind::Comment)++i;};
      std::vector<Name> out;
      skipTrivia();
      if(tokens[i].kind==TokenKind::End)return out;
      while(true) {
        Name name;
        for(;;) {
          if(tokens[i].kind!=TokenKind::Identifier)throw std::invalid_argument("Expected @layer identifier");
          auto decoded=identifierName(tokens[i++].text);
          if(!decoded||reserved(*decoded))throw std::invalid_argument("Reserved or invalid @layer identifier");
          name.push_back(std::move(*decoded));
          if(name.size()>128)throw std::invalid_argument("Layer nesting limit");
          skipComments();
          if(tokens[i].kind!=TokenKind::Delimiter||tokens[i].text!=".")break;
          ++i;skipComments(); // whitespace here is invalid
        }
        out.push_back(std::move(name));
        skipTrivia();
        if(tokens[i].kind==TokenKind::End)break;
        if(tokens[i].kind!=TokenKind::Comma)throw std::invalid_argument("Expected comma between @layer names");
        ++i;skipTrivia();
      }
      return out;
    }
    bool layerRule(const Node& node) {
      if(node.kind!=NodeKind::AtRule)return false;
      auto name=identifierName(node.name);
      return name&&lower(*name)=="layer";
    }
  }

  bool layerRollbackKeyword(std::string_view value) {
    auto left=value.find_first_not_of(" \t\n\r\f");
    if(left==value.npos)return false;
    value=value.substr(left,value.find_last_not_of(" \t\n\r\f")-left+1);
    if(value.size()==12) {
      constexpr std::string_view keyword="revert-layer";
      bool match=true;
      for(std::size_t i=0;i<keyword.size();++i) {
        auto c=value[i];if(c>='A'&&c<='Z')c+='a'-'A';
        if(c!=keyword[i]){match=false;break;}
      }
      if(match)return true;
    }
    if(!value.contains('\\')&&!value.contains("/*"))return false;
    auto tokens=lex(value);
    if(!tokens)return false;
    const Token* word{};
    for(const auto& token:*tokens) {
      using K=TokenKind;
      if(token.kind==K::Whitespace||token.kind==K::Comment||token.kind==K::End)continue;
      if(word||token.kind!=K::Identifier)return false;
      word=&token;
    }
    if(!word)return false;
    auto decoded=identifierName(word->text);
    if(!decoded)return false;
    for(auto& c:*decoded)if(c>='A'&&c<='Z')c+='a'-'A';
    return *decoded=="revert-layer";
  }

  LayerRank LayerRegistry::unlayered(){return {implicit};}

  std::vector<LayeredRule> LayerRegistry::append(const Stylesheet& sheet) {
    return appendImpl(sheet,false,nullptr,nullptr);
  }
  std::vector<LayeredRule> LayerRegistry::appendAllMedia(const Stylesheet& sheet) {
    return appendImpl(sheet,true,nullptr,nullptr);
  }
  std::vector<LayeredRule> LayerRegistry::append(const Stylesheet& sheet,const MediaEnvironment& media) {
    return appendImpl(sheet,true,&media,nullptr);
  }
  std::vector<LayeredRule> LayerRegistry::appendAllMedia(const Stylesheet& sheet,const SupportsSelection& supports) {
    return appendImpl(sheet,true,nullptr,&supports);
  }
  std::vector<LayeredRule> LayerRegistry::append(const Stylesheet& sheet,const MediaEnvironment& media,const SupportsSelection& supports) {
    return appendImpl(sheet,true,&media,&supports);
  }
  std::vector<LayeredRule> LayerRegistry::appendImpl(const Stylesheet& sheet,bool traverseMedia,const MediaEnvironment* media,const SupportsSelection* supports) {
    // Invalid layer grammar must not partially establish ordering.
    auto next=roots_;
    std::vector<LayeredRule> out;
    std::size_t ordinal=0;
    // A permanently unsupported group contributes no layers or candidates.
    // Count its potential leaves without validating grammar which is not
    // supported on this backend, so later metadata retains its ordinal.
    auto skip=[&](auto&& self,const std::vector<Node>& rules,unsigned depth)->void {
      if(depth>128)throw std::invalid_argument("CSS group nesting limit");
      for(const auto& rule:rules) {
        if(rule.kind==NodeKind::AtRule) {
          auto name=identifierName(rule.name);if(name)*name=lower(*name);
          if(isSupportsRule(rule)||(name&&(*name=="layer"||*name=="scope"||*name=="media"))) {
            if(rule.hasBlock)self(self,rule.children,depth+1);
            continue;
          }
        }
        ++ordinal;
      }
    };

    auto visit=[&](auto&& self,const std::vector<Node>& rules,
        std::vector<Layer>& siblings,const LayerRank& prefix,const std::vector<const Node*>& scopes,bool active,unsigned depth)->void {
      if(depth>128)throw std::invalid_argument("CSS group nesting limit");
      auto enter=[&](const Name& name) {
        auto* children=&siblings;auto path=prefix;
        auto add=[&](std::optional<std::string> segment) {
          auto found=children->end();
          if(segment)found=std::ranges::find_if(*children,[&](const Layer& child){return child.name==segment;});
          std::size_t index=static_cast<std::size_t>(found-children->begin());
          if(found==children->end()) {
            if(children->size()>=implicit)throw std::invalid_argument("Layer count exceeds limit");
            children->push_back({std::move(segment),{}});
          }
          path.push_back(static_cast<std::uint32_t>(index));
          if(path.size()>128)throw std::invalid_argument("Layer nesting limit");
          children=&(*children)[index].children;
        };
        if(name.empty())add(std::nullopt);
        else for(const auto& part:name)add(part);
        return std::pair{children,std::move(path)};
      };
      for(const auto& rule:rules) {
        if(rule.kind==NodeKind::Declaration)throw std::invalid_argument("Layer block requires style or at-rules");
        if(supports&&isSupportsRule(rule)) {
          if(rule.hasBlock&&supports->matches(rule.value))
            self(self,rule.children,siblings,prefix,scopes,active,depth+1);
          else if(rule.hasBlock)skip(skip,rule.children,depth+1);
          continue;
        }

        if(traverseMedia&&rule.kind==NodeKind::AtRule) {
          auto name=identifierName(rule.name);
          if(name&&lower(*name)=="media") {
            if(!rule.hasBlock)throw std::invalid_argument("@media requires a block");
            const bool enabled=active&&(!media||matchesMediaQuery(rule.value,*media));
            self(self,rule.children,siblings,prefix,scopes,enabled,depth+1);
            continue;
          }
        }
        if(rule.kind==NodeKind::AtRule&&rule.name=="scope") {
          if(!rule.hasBlock||!parseScopePrelude(rule.value))throw std::invalid_argument("Invalid @scope prelude");
          auto nested=scopes;nested.push_back(&rule);
          if(nested.size()>128)throw std::invalid_argument("CSS scope nesting limit");
          self(self,rule.children,siblings,prefix,nested,active,depth+1);
          continue;
        }
        if(!layerRule(rule)) {
          auto rank=prefix;rank.push_back(implicit);
          if(active)out.push_back({&rule,std::move(rank),scopes,ordinal});
          ++ordinal;
          continue;
        }
        auto declared=names(rule.value);
        if(rule.hasBlock) {
          if(declared.size()>1)throw std::invalid_argument("@layer block requires one name or no name");
          if(active){
            auto [children,path]=enter(declared.empty()?Name{}:declared.front());
            self(self,rule.children,*children,path,scopes,true,depth+1);
          } else self(self,rule.children,siblings,prefix,scopes,false,depth+1);
        } else {
          if(declared.empty())throw std::invalid_argument("@layer statement requires names");
          if(active)for(const auto& name:declared)(void)enter(name);
        }
      }
    };
    visit(visit,sheet.rules,next,{},{},true,0);
    roots_=std::move(next);
    return out;
  }

  std::strong_ordering compareAuthorLayerPriority(bool aImportant,bool aInline,const LayerRank& a,
    bool bImportant,bool bInline,const LayerRank& b) {
    if(auto order=aImportant<=>bImportant;order!=0)return order;
    if(auto order=aInline<=>bInline;order!=0)return order;
    return aInline?std::strong_ordering::equal:aImportant?b<=>a:a<=>b;
  }

  std::strong_ordering compareAuthorPriority(const AuthorPriority& a,const AuthorPriority& b) {
    if(auto order=compareAuthorLayerPriority(a.important,a.inlineStyle,a.layer,b.important,b.inlineStyle,b.layer);order!=0)return order;
    if(auto order=a.specificity<=>b.specificity;order!=0)return order;
    if(auto order=b.scopeDistance<=>a.scopeDistance;order!=0)return order;
    return a.sourceOrder<=>b.sourceOrder;
  }
}
