#pragma once
#include <ladybyte/ui/semantic.h>
#include <ladybyte/ui/text_input.h>
#include <ladybyte/ui/check_box.h>
#include <ladybyte/ui/combo_box.h>
#include <ladybyte/ui/button.h>
#include <ladybyte/ui/range.h>
#include <ladybyte/ui/color_picker.h>
#include <ladybyte/ui/date_picker.h>
#include <cmath>
#include <iomanip>
#include <limits>
#include <locale>
#include <sstream>
#include <functional>

namespace ladybyte::ui {
  /// One application-local form. It never navigates or submits to a server.
  class Form final : public Panel {
    public:
      Form() : Panel() { type_ = Type::Form; }
      /// Validate controls and emit a snapshot of named values.
      bool submit();
      /// Ask the owner to restore its application/reactive state.
      void reset();
  };

  /// A read-only scalar measurement (not progress towards completion).
  class Meter final : public RangeControl {
    public:
      Meter() : RangeControl(Type::Meter) { setRange(0, 1); }
#if !defined(LB_UI_WEB) && !defined(LB_UI_IOS) && !defined(LB_UI_APPKIT)
      bool interactive() const override { return false; }
      void paint(graphics::Canvas& c) const override { paintTrack(c, false); }
    protected:
      Size measureContent(Size, text::TextLayoutEngine&) override { return {140, 10}; }
#endif
  };

  namespace detail {
    inline bool formEnabled(const Element& e) {
      for (auto* p = &e; p; p = p->parent())
        if (!p->ownEnabled()) return false;
      return true;
    }
    inline bool formVisible(const Element& e) {
      return e.effectivelyVisible();
    }
    inline Form* containingForm(Element& e) {
      for (auto* p = e.parent(); p; p = p->parent())
        if (auto* form = dynamic_cast<Form*>(p)) return form;
      return nullptr;
    }
    inline bool visitFormTree(Element& node, const std::function<bool(Element&)>& visitor) {
      if (!visitor(node)) return false;
      if (auto* panel = dynamic_cast<Panel*>(&node))
        for (auto* child : panel->childElements()) if (!visitFormTree(*child, visitor)) return false;
      return true;
    }
    inline bool containsForm(Element& node) {
      return !visitFormTree(node, [](Element& e) { return e.widgetType() != Type::Form; });
    }
    inline void checkFormNesting(const Element& parent, const Element& child) {
      for (auto* p = &parent; p; p = p->parent()) {
        if (p->widgetType() == Type::Form && containsForm(const_cast<Element&>(child)))
          throw std::invalid_argument("Nested forms are not supported");
      }
    }
    inline Element* associatedElement(Label& label) {
      if (label.labelFor().empty() || !formEnabled(label) || !formVisible(label)) return nullptr;
      Element* root = &label;
      while (root->parent()) root = root->parent();
      Element* match{};
      bool duplicate{};
      visitFormTree(*root, [&](Element& candidate) {
        if (candidate.id() != label.labelFor()) return true;
        if (match) duplicate = true;
        match = &candidate;
        return true;
      });
      if (!match || duplicate || !formEnabled(*match) || !formVisible(*match)) return nullptr;
      switch (match->widgetType()) {
        case Type::TextInput: case Type::TextArea: case Type::CheckBox:
        case Type::RadioButton: case Type::Switch: case Type::Button:
        case Type::Slider: case Type::SpinBox: case Type::Select: case Type::ComboBox:
        case Type::FileInput: case Type::ColorPicker: case Type::DatePicker:
          return match;
        default: return nullptr;
      }
    }
    template<class T>
    bool formValid(T& input) {
      if constexpr (requires { input.checkValidity(); }) return input.checkValidity();
      else return true; // Older text control API, supplied validation on edit.
    }
    inline std::string numberString(double n) {
      // Floating-point to_chars on Apple libc++ requires iOS 16.3.
      // Form submission is infrequent; find a short round-trip decimal
      // with the classic locale instead of changing the deployment floor.
      std::ostringstream output;
      output.imbue(std::locale::classic());
      std::string encoded;
      for(int precision=1;precision<=std::numeric_limits<double>::max_digits10;++precision) {
        output.str(std::string{});output.clear();
        output << std::setprecision(precision) << n;
        if(!output)throw std::runtime_error("Cannot represent numeric form value");
        encoded=output.str();
        if(!std::isfinite(n))return encoded;
        std::istringstream input(encoded);
        input.imbue(std::locale::classic());
        double parsed{};
        input >> std::noskipws >> parsed;
        if(input.eof()&&!input.fail()&&parsed==n&&std::signbit(parsed)==std::signbit(n))break;
      }
      // Match the ordinary integer/fraction spelling when it is shorter
      // than scientific notation (or ties). No locale-dependent separators.
      const auto exponent=encoded.find_first_of("eE");
      if(exponent!=std::string::npos) {
        const bool negative=encoded.starts_with('-');
        auto digits=encoded.substr(negative?1:0,exponent-(negative?1:0));
        auto dot=digits.find('.');
        int decimal=int(dot==std::string::npos?digits.size():dot)+std::stoi(encoded.substr(exponent+1));
        if(dot!=std::string::npos)digits.erase(dot,1);
        std::string fixed=negative?"-":"";
        if(decimal<=0)fixed+="0."+std::string(size_t(-decimal),'0')+digits;
        else if(size_t(decimal)>=digits.size())fixed+=digits+std::string(size_t(decimal)-digits.size(),'0');
        else {digits.insert(size_t(decimal),1,'.');fixed+=digits;}
        if(fixed.size()<=encoded.size())encoded=std::move(fixed);
      }
      return encoded;
    }
    inline std::string formDateString(std::chrono::year_month_day value) {
      std::string digits = std::to_string(dateNumber(value));
      digits.insert(0, 8 - digits.size(), '0');
      digits.insert(4, 1, '-');
      digits.insert(7, 1, '-');
      return digits;
    }
    inline std::string formColorString(Color value) {
      constexpr char hex[] = "0123456789abcdef";
      std::string result{"#"};
      for (auto channel : {value.red, value.green, value.blue, value.alpha}) {
        result += hex[channel >> 4]; result += hex[channel & 15];
      }
      if (value.alpha == 255) result.resize(7);
      return result;
    }
    template<class T>
    std::optional<std::string> formChoiceValue(const T& choice) {
      if constexpr (requires { choice.choiceRows().selectable(choice.selectedIndex()); }) {
        if (!choice.choiceRows().selectable(choice.selectedIndex())) return std::nullopt;
      }
      if constexpr (requires { choice.selectedValue(); }) return choice.selectedValue();
      else return choice.items().at(choice.selectedIndex());
    }
    inline void submitContainingForm(Element& e) {
      if (auto* form = containingForm(e)) form->submit();
    }
  }

  inline void Form::reset() {
    if (!detail::formEnabled(*this)) return;
    detail::visitFormTree(*this, [](Element& e) {
      if(auto* input=dynamic_cast<TextInput*>(&e))input->setValidationInteracted(false);
      return true;
    });
    events.publish(FormReset{});
  }

  inline bool Form::submit() {
    if (!detail::formEnabled(*this)) return false;
    // Mark all eligible fields before the existing first-invalid submission
    // walk. This exposes built-in errors even after the first invalid field
    // without evaluating extra application predicates.
    detail::visitFormTree(*this, [](Element& e) {
      if(auto* input=dynamic_cast<TextInput*>(&e);input&&input->editable())
        input->setValidationInteracted(true);
      return true;
    });
    std::vector<std::pair<std::string,std::string>> fields;
    std::optional<std::string> invalid;
    detail::visitFormTree(*this, [&](Element& e) {
      if (!detail::formEnabled(e)) return true;
      const auto& name = e.formName();
      if (auto* input = dynamic_cast<TextInput*>(&e)) {
        if (!detail::formValid(*input)) {
          invalid = name.empty() ? e.id() : name;
          return false;
        }
        if (!name.empty()) fields.emplace_back(name, input->value());
      } else if (!name.empty()) {
        if (auto* toggle = dynamic_cast<Toggle*>(&e)) {
          if (toggle->checked()) fields.emplace_back(name, "on");
        } else if (auto* choice = dynamic_cast<ComboBox*>(&e)) {
          if (choice->selectedIndex() >= 0)
            if (auto value = detail::formChoiceValue(*choice)) fields.emplace_back(name,std::move(*value));
        } else if (auto* date = dynamic_cast<DatePicker*>(&e)) {
          fields.emplace_back(name, detail::formDateString(date->value()));
        } else if (auto* color = dynamic_cast<ColorPicker*>(&e)) {
          fields.emplace_back(name, detail::formColorString(color->value()));
        } else if (e.widgetType() == Type::Slider || e.widgetType() == Type::SpinBox) {
          if (auto* range = dynamic_cast<RangeControl*>(&e)) fields.emplace_back(name, detail::numberString(range->value()));
        }
      }
      return true;
    });
    if (invalid) {
      events.publish(FormInvalid{*invalid});
      return false;
    }
    events.publish(FormSubmitted{std::move(fields)});
    return true;
  }

  inline void Button::activateButton() {
    if (!detail::formEnabled(*this) || !detail::formVisible(*this)) return;
    auto alive = lifetime();
    clicked.publish(Clicked{});
    if (alive.expired()) return;
    if (auto* form = detail::containingForm(*this)) {
      if (role() == ButtonRole::Submit) form->submit();
      else if (role() == ButtonRole::Reset) form->reset();
    }
  }
}
