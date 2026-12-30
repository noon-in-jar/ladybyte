#include <ladybyte/css/nesting.h>
#include <ladybyte/css/lexer.h>
#include <ladybyte/css/scope.h>
#include <ladybyte/css/variables.h>

#include <algorithm>
#include <optional>
#include <string_view>

namespace ladybyte::css {
  namespace {
    using K=TokenKind;
    bool trivia(K k) {return k==K::Comment||k==K::Whitespace;}
    bool group(const Node& node) {
      if(node.kind!=NodeKind::AtRule||!node.hasBlock)return false;
      auto name=identifierName(node.name);
      if(!name)return false;
      for(auto& c:*name)if(c>='A'&&c<='Z')c+='a'-'A';
      return *name=="layer"||*name=="media"||*name=="supports"||*name=="container"||*name=="scope";
    }
    bool hasReference(std::string_view selector) {
      if(!selector.contains('&'))return false;
      auto parsed=lex(selector);
      if(!parsed)return true; // report the error in expansion
      unsigned brackets=0;
      for(const auto& token:*parsed) {
        if(token.kind==K::OpenBracket)++brackets;
        else if(token.kind==K::CloseBracket&&brackets)--brackets;
        else if(!brackets&&token.kind==K::Delimiter&&token.text=="&")return true;
      }
      return false;
    }
    bool nested(const std::vector<Node>& rules,bool scoped=false) {
      for(const auto& rule:rules) {
        if(scoped&&rule.kind==NodeKind::Declaration)return true;
        if(rule.kind==NodeKind::StyleRule) {
          if(hasReference(rule.name)||std::ranges::any_of(rule.children,[](const auto& node){
            return node.kind!=NodeKind::Declaration;
          }))return true;
        } else if(group(rule)&&nested(rule.children,scoped||rule.name=="scope"))return true;
      }
      return false;
    }

    struct Expansion {
      std::size_t remaining=8*1024*1024;
      std::size_t count{};
      static constexpr std::size_t maxSelector=65536;
      static constexpr unsigned maxDepth=16;
      [[noreturn]] static void reject(const Node& rule,std::string message) {
        throw Diagnostic{rule.range,std::move(message)};
      }
      void charge(const Node& rule,std::size_t bytes) {
        if(bytes>remaining)reject(rule,"CSS nesting expansion limit exceeded");
        remaining-=bytes;
      }
      void add(const Node& rule,std::vector<Node>& output,Node node) {
        if(++count>100000)reject(rule,"CSS nesting rule limit exceeded");
        output.push_back(std::move(node));
      }

      std::string selector(const Node& rule,std::optional<std::string_view> parent,bool scoped=false) {
        auto parsed=lex(rule.name);
        if(!parsed)reject(rule,parsed.error().message);
        const auto& tokens=*parsed;
        // Outside a nested style rule, & has the match set of :scope
        // but zero specificity. In a nested rule it takes the largest
        // specificity of the parent selector list.
        const std::string reference=parent?":is("+std::string(*parent)+")":":where(:scope)";
        std::string result;
        std::size_t first=0;
        unsigned parens=0,brackets=0;
        auto append=[&](std::string& to,std::string_view text) {
          if(text.size()>maxSelector-to.size())reject(rule,"Expanded selector exceeds 65536 bytes");
          charge(rule,text.size());
          to+=text;
        };
        for(std::size_t i=0;i<tokens.size();++i) {
          const auto kind=tokens[i].kind;
          if(kind==K::OpenParen)++parens;
          else if(kind==K::CloseParen) {if(!parens)reject(rule,"Unbalanced nested selector");--parens;}
          else if(kind==K::OpenBracket)++brackets;
          else if(kind==K::CloseBracket) {if(!brackets)reject(rule,"Unbalanced nested selector");--brackets;}
          if(kind!=K::End&&(kind!=K::Comma||parens||brackets))continue;
          if(parens||brackets)reject(rule,"Unbalanced nested selector");
          while(first<i&&trivia(tokens[first].kind))++first;
          auto end=i;
          while(end>first&&trivia(tokens[end-1].kind))--end;
          if(first==end)reject(rule,"Empty nested selector");
          unsigned insideAttribute=0;
          bool explicitReference=false;
          std::string arm;
          for(auto j=first;j<end;++j) {
            const auto& token=tokens[j];
            if(token.kind==K::OpenBracket)++insideAttribute;
            else if(token.kind==K::CloseBracket)--insideAttribute;
            if(!insideAttribute&&token.kind==K::Delimiter&&token.text=="&") {
              // No Sass suffix concatenation. A type selector must precede
              // the nesting selector rather than be appended to it.
              if(j+1<end&&tokens[j+1].kind==K::Identifier)
                reject(rule,"A type selector cannot follow &; CSS nesting is not Sass concatenation");
              explicitReference=true;
              append(arm,reference);
            } else append(arm,token.text);
          }
          const auto head=tokens[first].text;
          const bool relative=head==">"||head=="+"||head=="~"||head=="|";
          if(relative&&!parent&&!scoped)reject(rule,"Relative selector requires a parent rule");
          if(!result.empty())append(result,", ");
          // A leading combinator implies & even if another & appears later.
          if(parent&&(relative||!explicitReference)) {
            append(result,reference);append(result," ");
          } else if(scoped&&relative&&!parent) {
            // A relative parent selector must be absolute before it
            // becomes the argument to :is() for further nesting.
            append(result,":where(:scope) ");
          }
          append(result,arm);
          first=i+1;
        }
        return result;
      }

      void body(const Node& owner,const std::vector<Node>& children,std::string_view parent,
          std::vector<Node>& output,unsigned depth) {
        if(depth>maxDepth)reject(owner,"CSS nesting exceeds 16 levels");
        std::vector<Node> declarations;
        auto flush=[&] {
          if(declarations.empty())return;
          Node rule{NodeKind::StyleRule,owner.range,std::string(parent),{},false,true,
            std::move(declarations),owner.sourceUri};
          charge(owner,parent.size());
          add(owner,output,std::move(rule));
          declarations.clear();
        };
        for(const auto& child:children) {
          if(child.kind==NodeKind::Declaration) {
            declarations.push_back(child);
            continue;
          }
          flush();
          if(child.kind==NodeKind::StyleRule)style(child,parent,output,depth+1);
          else if(group(child)) {
            if(child.name=="scope") { scopeBlock(child,parent,output,depth+1);continue; }
            // Nested grouping rules carry the nearest style selector.
            // Direct declarations retain pseudo-elements and per-arm
            // specificity, unlike an authored & child selector.
            Node rule=child;
            rule.children.clear();
            body(child,child.children,parent,rule.children,depth+1);
            add(child,output,std::move(rule));
          } else reject(child,"Unsupported at-rule nested in a style rule");
        }
        flush();
      }
      void style(const Node& rule,std::optional<std::string_view> parent,
          std::vector<Node>& output,unsigned depth,bool scoped=false) {
        if(depth>maxDepth)reject(rule,"CSS nesting exceeds 16 levels");
        auto name=selector(rule,parent,scoped);
        // Keep an empty leading selector when the original rule contains
        // only nested rules. The backend still validates the parent itself.
        if(rule.children.empty()||rule.children.front().kind!=NodeKind::Declaration) {
          Node empty{NodeKind::StyleRule,rule.range,name,{},false,true,{},rule.sourceUri};
          add(rule,output,std::move(empty));
        }
        body(rule,rule.children,name,output,depth);
      }
      void scopeBlock(const Node& rule,std::optional<std::string_view> parent,
          std::vector<Node>& output,unsigned depth) {
        auto prelude=parseScopePrelude(rule.value);
        if(!prelude)reject(rule,"Invalid @scope prelude");
        Node copy=rule;copy.children.clear();
        // A scope nested inside a style rule has its root selector
        // relative to that style rule, not its scoped style children.
        if(parent) {
          if(prelude->start) {
            Node root=rule;root.name=*prelude->start;
            prelude->start=selector(root,parent);
          } else prelude->start=std::string(*parent);
          copy.value="("+*prelude->start+")";
          if(prelude->limit)copy.value+=" to ("+*prelude->limit+")";
        }
        sheet(rule.children,copy.children,depth+1,true);
        add(rule,output,std::move(copy));
      }

      void sheet(const std::vector<Node>& input,std::vector<Node>& output,unsigned depth=0,bool scoped=false) {
        if(depth>128)throw Diagnostic{{},"Stylesheet nesting exceeds 128 levels"};
        std::vector<Node> declarations;
        auto flush=[&] {
          if(declarations.empty())return;
          Node root{NodeKind::StyleRule,declarations.front().range,":where(:scope)",{},false,true,std::move(declarations),{}};
          add(root,output,std::move(root));declarations.clear();
        };
        for(const auto& rule:input) {
          if(scoped&&rule.kind==NodeKind::Declaration){declarations.push_back(rule);continue;}
          flush();
          if(rule.kind==NodeKind::StyleRule)style(rule,std::nullopt,output,0,scoped);
          else if(group(rule)) {
            if(rule.name=="scope") {scopeBlock(rule,std::nullopt,output,depth+1);continue;}
            Node copy=rule;
            copy.children.clear();
            sheet(rule.children,copy.children,depth+1,scoped);
            add(rule,output,std::move(copy));
          } else add(rule,output,rule);
        }
        flush();
      }
    };
  }

  bool hasNesting(const Stylesheet& sheet) {return nested(sheet.rules);}

  std::expected<Stylesheet,Diagnostic> expandNesting(const Stylesheet& sheet) {
    try {
      if(!hasNesting(sheet))return sheet;
      Expansion expansion;
      Stylesheet result{sheet.range,{}};
      expansion.sheet(sheet.rules,result.rules);
      return result;
    } catch(const Diagnostic& diagnostic) {return std::unexpected(diagnostic);}
  }
}
