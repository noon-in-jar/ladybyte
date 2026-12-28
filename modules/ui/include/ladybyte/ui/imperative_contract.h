#pragma once
#include <ladybyte/ui/contract.h>
#include <ladybyte/ui/detail/table_grid.h>
#include <ladybyte/core/events/event_dispatcher.h>
#include <ladybyte/core/rich_text.h>

#include <algorithm>
#include <concepts>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace ladybyte::ui::detail {
  inline std::string normalizeDataAttributeName(std::string name) {
    for(auto& c:name)if(c>='A'&&c<='Z')c+='a'-'A';
    if(name.size()<=5||name.size()>128||!name.starts_with("data-")||name.starts_with("data-lb")||
       !std::ranges::all_of(name,[](char c){return (c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='-'||c=='_'||c=='.';}))
      throw std::invalid_argument("Expected author data-* attribute (data-lb is reserved)");
    return name;
  }
  inline DataAttributes normalizeDataAttributes(DataAttributes attributes) {
    if(attributes.size()>256)throw std::invalid_argument("Too many data attributes");
    std::size_t total=0;
    for(auto& [name,value]:attributes) {
      name=normalizeDataAttributeName(std::move(name));
      if(value.size()>65536||total>65536-value.size())throw std::invalid_argument("Data attributes too large");
      total+=value.size();core::validateInlineUtf8(value);
    }
    std::ranges::sort(attributes,{},&DataAttributes::value_type::first);
    for(size_t i=1;i<attributes.size();++i)
      if(attributes[i-1].first==attributes[i].first)throw std::invalid_argument("Duplicate data attribute");
    return attributes;
  }
  // The text bridge is NUL terminated. Encode one complete snapshot as
  // ASCII name=hex-UTF8 lines; native and Web apply it in one operation.
  inline std::string encodeDataAttributes(const DataAttributes& attributes) {
    constexpr std::string_view hex="0123456789abcdef";
    std::string result;
    for(const auto& [name,value]:attributes) {
      result+=name;result+='=';
      for(unsigned char c:value) {result+=hex[c>>4];result+=hex[c&15];}
      result+='\n';
    }
    return result;
  }
  inline DataAttributes decodeDataAttributes(std::string_view wire) {
    if(wire.size()>200000)throw std::invalid_argument("Data attributes too large");
    DataAttributes result;
    auto digit=[](char c)->unsigned {
      if(c>='0'&&c<='9')return c-'0';
      if(c>='a'&&c<='f')return c-'a'+10;
      throw std::invalid_argument("Invalid data attribute encoding");
    };
    while(!wire.empty()) {
      auto eol=wire.find('\n');
      if(eol==wire.npos)throw std::invalid_argument("Incomplete data attribute");
      auto line=wire.substr(0,eol);wire.remove_prefix(eol+1);
      auto equal=line.find('=');
      if(equal==line.npos||(line.size()-equal-1)%2)throw std::invalid_argument("Invalid data attribute");
      std::string value;
      for(auto i=equal+1;i<line.size();i+=2)value+=char((digit(line[i])<<4)|digit(line[i+1]));
      result.emplace_back(std::string(line.substr(0,equal)),std::move(value));
    }
    return normalizeDataAttributes(std::move(result));
  }

  /// One portable element property contract. Renderers implement mutation and
  /// layout, while identity, values and borrowed lifetime have one owner.
  template <class E>
  class ElementModel {
    public:
      virtual ~ElementModel() = default;
      /// Typed node events; keep subscriptions alive while observing the element.
      core::EventDispatcher events;
      ElementModel(const ElementModel&) = delete;
      ElementModel& operator=(const ElementModel&) = delete;

      const std::string& id() const { return id_; }
      Type widgetType() const { return type_; }
      const DataAttributes& dataAttributes() const { return dataAttributes_; }
      virtual void setDataAttributes(DataAttributes) = 0;
      void setDataAttribute(std::string name,std::optional<std::string> value) {
        name=normalizeDataAttributeName(std::move(name));
        auto next=dataAttributes_;
        std::erase_if(next,[&](const auto& entry){return entry.first==name;});
        if(value)next.emplace_back(std::move(name),std::move(*value));
        setDataAttributes(std::move(next));
      }
      bool ownEnabled() const { return enabled_; }
      bool ownVisible() const { return visible_; }
      bool disclosureOpen() const { return disclosureOpen_; }
      /// A closed Details suppresses its body without changing authored visibility.
      bool locallyVisible() const {
        return visible_ && (!parent_ || parent_->widgetType()!=Type::Details ||
          parent_->disclosureOpen() || type_==Type::Summary);
      }
      bool effectivelyVisible() const {
        for(auto* p=static_cast<const E*>(this);p;p=p->parent())
          if(!p->locallyVisible()) return false;
        return true;
      }
      virtual void setFormName(std::string name) { formName_ = std::move(name); }
      const std::string& formName() const { return formName_; }
      virtual void setColumnSpan(int value) {
        if (!isTableCell(type_) && !isTableMetadata(type_)) throw std::invalid_argument("Span requires a table cell or column");
        validateTableSpan(value);
        columnSpan_ = value;
      }
      int columnSpan() const { return columnSpan_; }
      virtual void setHeaderScope(std::string value) {
        if (type_ != Type::Th || !validHeaderScope(value)) throw std::invalid_argument("Invalid table header scope");
        headerScope_ = std::move(value);
      }
      const std::string& headerScope() const { return headerScope_; }
      const std::string& text() const { return text_; }
      E* parent() const { return parent_; }
      std::weak_ptr<void> lifetime() {
        if (!lifetime_) lifetime_ = std::make_shared<int>();
        return lifetime_;
      }

      virtual void setId(std::string) = 0;
      virtual void setText(std::string) = 0;
      virtual void setClasses(std::vector<std::string>) = 0;
      virtual void setBox(Box) = 0;
      virtual void setCss(std::string_view) = 0;
      /// Set the presentation direction; nullopt inherits. Author CSS takes precedence.
      virtual void setDirection(std::optional<Direction>) = 0;
      std::optional<Direction> direction() const { return direction_; }
      /// Authored content language: nullopt inherits; empty explicitly marks unknown.
      virtual void setLanguage(std::optional<std::string>) = 0;
      const std::optional<std::string>& language() const { return language_; }
      virtual void setVisible(bool) = 0;
      virtual void setEnabled(bool) = 0;

    protected:
      explicit ElementModel(Type type) : type_(type) {}
      static void validateBox(const Box& box) {
        const auto [lo, hi] = box.limits;
        if (!(lo.width >= 0 && lo.height >= 0 && hi.width >= lo.width && hi.height >= lo.height))
          throw std::invalid_argument("Invalid size limits");
      }
      Type type_;
      E* parent_{};
      Box box_;
      std::optional<Direction> direction_;
      std::optional<std::string> language_;
      bool visible_ = true, enabled_ = true, disclosureOpen_ = false;
      std::string id_, text_, formName_, headerScope_;
      int columnSpan_ = 1;
      std::vector<std::string> classes_;
      DataAttributes dataAttributes_;

    private:
      std::shared_ptr<void> lifetime_;
  };

  /// A context owns its root; creation is shared and calls the renderer's
  /// checked attachment operation only after constructing the detached node.
  template <class C, class E>
  class RootOwner {
    public:
      template <std::derived_from<E> T, class... Args>
      T& createElement(Args&&... args) {
        auto& self = static_cast<C&>(*this);
        self.checkMutation();
        if (self.root_) throw std::logic_error("UI root already exists");
        auto root = std::make_unique<T>(std::forward<Args>(args)...);
        auto& result = *root;
        self.setRoot(std::move(root));
        return result;
      }
  };

  /// A panel owns direct children. Both renderers use the same factory and
  /// final-index reorder algorithm; attachment, detachment and layout differ.
  template <class P, class E>
  class ChildOwner {
    public:
      template <std::derived_from<E> T, class... Args>
      T& createElement(Args&&... args) {
        auto child = std::make_unique<T>(std::forward<Args>(args)...);
        auto& result = *child;
        static_cast<P&>(*this).add(std::move(child));
        return result;
      }

      template <std::derived_from<E> T>
      E& add(std::unique_ptr<T>&& child) {
        auto& self = static_cast<P&>(*this);
        self.checkChild(child.get());
        return self.add(std::unique_ptr<E>(std::move(child)));
      }

    protected:
      bool reorder(E& child, std::size_t index) {
        auto& self = static_cast<P&>(*this);
        if (child.parent() != &self || index >= self.children_.size())
          throw std::invalid_argument("Invalid child or index");
        auto& children = self.children_;
        auto target = children.begin() + index;
        auto current = std::ranges::find(children, &child, &std::unique_ptr<E>::get);
        if (current == children.end()) throw std::invalid_argument("Unknown child");
        if (current == target) return false;
        if (current < target) std::rotate(current, current + 1, target + 1);
        else std::rotate(target, current, current + 1);
        return true;
      }
  };

  /// Shared event source, owned by a button for its entire lifetime.
  class ButtonEvents {
    public:
      core::EventDispatcher clicked;
  };
}  // namespace ladybyte::ui::detail
