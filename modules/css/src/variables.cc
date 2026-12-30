#include <ladybyte/css/variables.h>
#include <ladybyte/css/lexer.h>

#include <algorithm>
#include <charconv>
#include <functional>
#include <set>

namespace ladybyte::css {
  namespace {
    using K = TokenKind;
    constexpr size_t maxDepth = 128, maxValue = 1024 * 1024, maxExpansion = 8 * 1024 * 1024;
    bool trivia(K k) { return k == K::Whitespace || k == K::Comment; }
    bool space(char c) { return std::string_view(" \t\r\n\f").contains(c); }
    std::string_view trim(std::string_view value) {
      while (!value.empty() && space(value.front())) value.remove_prefix(1);
      while (!value.empty() && space(value.back())) value.remove_suffix(1);
      return value;
    }
    std::string decode(std::string_view word) {
      std::string result;
      while (!word.empty()) {
        char c = word.front(); word.remove_prefix(1);
        if (c != '\\' || word.empty()) { result += c; continue; }
        unsigned scalar{};
        auto [end, ec] = std::from_chars(word.data(), word.data() + std::min<size_t>(6, word.size()), scalar, 16);
        if (ec != std::errc{}) { result += word.front(); word.remove_prefix(1); continue; }
        word.remove_prefix(end - word.data());
        if (word.starts_with("\r\n")) word.remove_prefix(2);
        else if (!word.empty() && space(word.front())) word.remove_prefix(1);
        if (!scalar || scalar > 0x10ffff || (scalar >= 0xd800 && scalar <= 0xdfff)) scalar = 0xfffd;
        if (scalar < 128) result += char(scalar);
        else {
          int count = scalar < 2048 ? 1 : scalar < 65536 ? 2 : 3;
          result += char((count == 1 ? 0xc0 : count == 2 ? 0xe0 : 0xf0) | (scalar >> (6 * count)));
          while (count) result += char(0x80 | ((scalar >> (6 * --count)) & 63));
        }
      }
      return result;
    }
    bool keyword(std::string_view word, std::string_view expected) {
      return std::ranges::equal(word, expected, [](char a, char b) {
        return (a >= 'A' && a <= 'Z' ? a + 'a' - 'A' : a) == b;
      });
    }
    std::string decodedKeyword(std::string_view value) {
      auto tokens=lex(value);
      if(!tokens)return {};
      std::optional<std::string> word;
      for(const auto& token:*tokens) {
        if(trivia(token.kind)||token.kind==K::End)continue;
        if(word||token.kind!=K::Identifier)return {};
        word=identifierName(token.text);if(!word)return {};
      }
      return word.value_or(std::string{});
    }
    bool namedFunction(const std::vector<Token>& ts, size_t i, std::string_view name) {
      return ts[i].kind == K::Identifier && i + 1 < ts.size() && ts[i+1].kind == K::OpenParen
        && keyword(decode(ts[i].text), name);
    }
    bool function(const std::vector<Token>& ts,size_t i) {
      return namedFunction(ts,i,"var")||namedFunction(ts,i,"env");
    }
    struct Call { std::string name; size_t end; std::optional<size_t> fallback; };
    std::optional<Call> call(const std::vector<Token>& ts, size_t i, size_t last) {
      size_t arg = i + 2;
      while (arg < last && trivia(ts[arg].kind)) ++arg;
      if (arg == last || ts[arg].kind != K::Identifier) return {};
      const bool env=namedFunction(ts,i,"env");
      auto name = env?identifierName(ts[arg].text):customPropertyName(ts[arg].text);
      if (!name) return {};
      size_t next = arg + 1;
      while (next < last && trivia(ts[next].kind)) ++next;

      // Indexed environment names are accepted syntactically; no native
      // host currently supplies indexed values. Missing entries use fallback.
      if(env) while(next<last && ts[next].kind==K::Number) {
        auto word=ts[next].text;
        if(word.starts_with("+")) word.remove_prefix(1);
        unsigned index{};
        auto [end,ec]=std::from_chars(word.data(),word.data()+word.size(),index);
        if(ec!=std::errc{}||end!=word.data()+word.size())return {};
        *name+=" "+std::to_string(index);
        ++next;
        while(next<last&&trivia(ts[next].kind))++next;
      }
      if (next == last) return {};
      if (ts[next].kind == K::CloseParen) return Call{std::move(*name),next,{}};
      if (ts[next].kind != K::Comma) return {};
      std::vector<K> closers{K::CloseParen};
      for (size_t j = next + 1; j < last; ++j) {
        if (closers.size() > maxDepth) return {};
        switch (ts[j].kind) {
          case K::OpenParen: closers.push_back(K::CloseParen); break;
          case K::OpenBracket: closers.push_back(K::CloseBracket); break;
          case K::OpenBrace: closers.push_back(K::CloseBrace); break;
          case K::CloseParen: case K::CloseBracket: case K::CloseBrace:
            if (closers.back() != ts[j].kind) return {};
            closers.pop_back();
            if (closers.empty()) return Call{std::move(*name),j,next+1};
            break;
          default: break;
        }
      }
      return {};
    }
    using Lookup = std::function<std::optional<std::string>(const std::string&)>;
    std::optional<std::string> replace(const std::vector<Token>& ts, size_t begin, size_t end,
        const Lookup& lookup, const EnvironmentValues& environment, size_t depth, size_t& budget) {
      if (depth >= maxDepth) return {};
      std::string output;
      auto append = [&](std::string_view value) {
        if (value.size() > maxValue - output.size() || value.size() > budget) return false;
        budget -= value.size(); output += value; return true;
      };
      for (size_t i = begin; i < end; ++i) {
        if (function(ts,i)) {
          auto parsed = call(ts,i,end);
          if (!parsed) return {};
          std::optional<std::string> value;
          if(namedFunction(ts,i,"env")) {
            if(auto found=environment.find(parsed->name);found!=environment.end())value=found->second;
          } else value=lookup(parsed->name);
          if (!value && parsed->fallback)
            value = replace(ts,*parsed->fallback,parsed->end,lookup,environment,depth+1,budget);
          if (!value) return {};
          // Substitution replaces tokens, not substrings. Separate replacement
          // boundaries so var(--n)px cannot manufacture a dimension token.
          if ((!output.empty() && !space(output.back()) && !append(" "))
              || !append(*value) || (parsed->end + 1 < end && !append(" "))) return {};
          i = parsed->end;
        } else if (!append(ts[i].kind == K::Comment ? std::string_view(" ") : ts[i].text)) return {};
      }
      return std::string(trim(output));
    }
    std::optional<std::string> substitute(std::string_view value, const Lookup& lookup, const EnvironmentValues& environment, size_t& budget) {
      if (value.size() > maxValue) return {};
      auto ts = lex(value);
      if (!ts) return {};
      for (size_t i=0; i+1<ts->size(); ++i)
        if (function(*ts,i) && !call(*ts,i,ts->size()-1)) return {};
      return replace(*ts,0,ts->size()-1,lookup,environment,0,budget);
    }
  }

  std::optional<std::string> identifierName(std::string_view value) {
    auto ts=lex(value);
    if(!ts || ts->size()!=2 || ts->front().kind!=K::Identifier) return {};
    return decode(value);
  }
  std::optional<std::string> stringValue(std::string_view value) {
    auto ts=lex(value);
    if(!ts||ts->size()!=2||ts->front().kind!=K::String||value.size()<2)return {};
    value.remove_prefix(1);value.remove_suffix(1);
    // String continuations consume the newline instead of producing a
    // character. Preserve all remaining escapes for the common decoder.
    std::string normalized;
    for(size_t i=0;i<value.size();++i) {
      if(value[i]=='\\'&&i+1<value.size()) {
        const auto next=value[i+1];
        if(next=='\r'||next=='\n'||next=='\f') {
          ++i;if(next=='\r'&&i+1<value.size()&&value[i+1]=='\n')++i;
          continue;
        }
        normalized+=value[i++];normalized+=value[i];
      } else normalized+=value[i];
    }
    return decode(normalized);
  }
  std::optional<std::string> customPropertyName(std::string_view value) {
    if (!value.starts_with("--") && !value.contains('\\')) return {};
    auto name=identifierName(value);
    if(!name || !name->starts_with("--") || name->size()==2) return {};
    return name;
  }
  bool hasVar(std::string_view value) {
    if (!value.contains('(')) return false;
    auto ts = lex(value);
    if (!ts) return false;
    for (size_t i=0; i+1<ts->size(); ++i) if (namedFunction(*ts,i,"var")) return true;
    return false;
  }
  bool hasSubstitution(std::string_view value) {
    if (!value.contains('(')) return false;
    auto ts=lex(value);
    if(!ts)return false;
    for(size_t i=0;i+1<ts->size();++i)if(function(*ts,i))return true;
    return false;
  }
  bool validVarSyntax(std::string_view value) {
    return validSubstitutionSyntax(value);
  }
  bool validSubstitutionSyntax(std::string_view value) {
    auto ts = lex(value);
    if (!ts) return false;
    for (size_t i=0; i+1<ts->size(); ++i)
      if (function(*ts,i) && !call(*ts,i,ts->size()-1)) return false;
    return true;
  }
  std::optional<std::string> substituteVars(std::string_view value, const CustomProperties& properties) {
    return substituteFunctions(value,properties);
  }
  std::optional<std::string> substituteFunctions(std::string_view value, const CustomProperties& properties,
      const EnvironmentValues& environment) {
    size_t budget = maxExpansion;
    return substitute(value,[&](const std::string& name) -> std::optional<std::string> {
      auto found = properties.find(name);
      return found == properties.end() ? std::nullopt : found->second;
    },environment,budget);
  }
  bool CustomPropertyCascade::add(const Node& d) {
    if (d.kind != NodeKind::Declaration) return false;
    auto name = customPropertyName(d.name);
    if (!name) return false;
    auto found = entries_.find(*name);
    if (found == entries_.end() || d.important || !found->second.important)
      entries_.insert_or_assign(std::move(*name),Entry{d.value,d.important});
    return true;
  }
  CustomProperties CustomPropertyCascade::compute(const CustomProperties& inherited) const {
    return compute(inherited,{});
  }
  CustomProperties CustomPropertyCascade::compute(const CustomProperties& inherited, const EnvironmentValues& environment) const {
    return compute(inherited,environment,{},{});
  }
  CustomProperties CustomPropertyCascade::compute(const CustomProperties& inherited,const EnvironmentValues& environment,
      const RegisteredProperties& registered,const PropertyValueComputer& computeValue) const {
    CustomProperties result = inherited;
    auto initial=[&](const PropertyRegistrationCandidate& property)->std::optional<std::string> {
      if(!property.initialValue)return {};
      return computeValue?computeValue(property,*property.initialValue,true):std::nullopt;
    };
    auto inherit=[&](const std::string& name,const PropertyRegistrationCandidate* property)->std::optional<std::string> {
      auto found=inherited.find(name);
      return found!=inherited.end()?found->second:property?initial(*property):std::nullopt;
    };
    auto defaultValue=[&](const std::string& name,const PropertyRegistrationCandidate* property)->std::optional<std::string> {
      return !property||property->inherits?inherit(name,property):initial(*property);
    };
    // Default a registered property even when no matching declaration exists.
    // The inherited map is made of already-computed token streams.
    for(const auto& [name,property]:registered)result.insert_or_assign(name,defaultValue(name,&property));
    std::map<std::string,std::vector<std::string>,std::less<>> edges;
    // Include references in unused fallbacks in the dependency graph.
    for (const auto& [name,entry] : entries_) {
      auto& deps = edges[name];
      if (entry.value.size() > maxValue) continue;
      auto ts = lex(entry.value);
      if (!ts) continue;
      for (size_t i=0; i+1<ts->size(); ++i) if (namedFunction(*ts,i,"var")) {
        auto parsed=call(*ts,i,ts->size()-1);
        if (parsed && entries_.contains(parsed->name)) deps.push_back(std::move(parsed->name));
      }
    }
    std::set<std::string,std::less<>> invalid, visited;
    std::vector<std::string> path;
    std::function<void(const std::string&)> visit = [&](const std::string& name) {
      auto active = std::ranges::find(path,name);
      if (active != path.end()) { invalid.insert(active,path.end()); return; }
      if (visited.contains(name)) return;
      if (path.size() >= maxDepth) { invalid.insert(path.begin(),path.end()); invalid.insert(name); return; }
      path.push_back(name);
      for (const auto& dep : edges.at(name)) visit(dep);
      path.pop_back(); visited.insert(name);
    };
    for (const auto& [name,entry] : entries_) visit(name);
    std::set<std::string,std::less<>> computed;
    size_t budget = maxExpansion, depth = 0;
    std::function<std::optional<std::string>(const std::string&)> evaluate = [&](const std::string& name) -> std::optional<std::string> {
      auto local = entries_.find(name);
      if (local == entries_.end() || computed.contains(name)) {
        auto found=result.find(name); return found==result.end()?std::nullopt:found->second;
      }
      computed.insert(name);
      auto& value = result[name];
      auto word=decodedKeyword(local->second.value);
      auto found=registered.find(name);
      const auto* property=found==registered.end()?nullptr:&found->second;
      if(depth>=maxDepth||invalid.contains(name))value=property?defaultValue(name,property):std::nullopt;
      else if(keyword(word,"initial"))value=property?initial(*property):std::nullopt;
      else if(keyword(word,"inherit"))value=inherit(name,property);
      else if(keyword(word,"unset")||keyword(word,"revert")||keyword(word,"revert-layer"))value=defaultValue(name,property);
      else {
        value.reset();
        ++depth;
        value=substitute(local->second.value,evaluate,environment,budget);
        --depth;
        bool explicitDefault=false;
        if(value) {
          const auto substituted=decodedKeyword(*value);
          if(keyword(substituted,"initial")){explicitDefault=true;value=property?initial(*property):std::nullopt;}
          else if(keyword(substituted,"inherit")){explicitDefault=true;value=inherit(name,property);}
          else if(keyword(substituted,"unset")||keyword(substituted,"revert")||keyword(substituted,"revert-layer")) {
            explicitDefault=true;value=defaultValue(name,property);
          }
          else if(property)value=computeValue?computeValue(*property,*value,false):std::nullopt;
        }
        if(property&&!value&&!explicitDefault)value=defaultValue(name,property);
      }
      return value;
    };
    for (const auto& [name,entry] : entries_) (void)evaluate(name);
    return result;
  }
}
