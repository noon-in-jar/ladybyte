#pragma once
#include <ladybyte/ui/input.h>
#include <ladybyte/ui/style.h>

#include <optional>

namespace ladybyte::ui {
  class Context;
  class Panel;

  /// Noncopyable tree node owned by a parent or context.
  class LB_UI_API Element {
      friend class Context;
      friend class Panel;

    public:
      Element()
        : Element(Type::Element) {
      }

      /// Receives routed input before the widget's default behavior.
      core::EventDispatcher events;
      /// Replace inline declarations. Unsupported CSS throws std::invalid_argument.
      void setCss(std::string_view declarations);
      /// Replace the stylesheet identifier.
      void setId(std::string);
      /// Replace the stylesheet class list.
      void setClasses(std::vector<std::string>);
      void setScrollable(bool);
      /// Scroll within the last arranged content. Returns true if the offset changed.
      bool scrollTo(Vec2);

      Vec2 scrollOffset() const {
        return scroll_;
      }

      Vec2 scrollLimit() const {
        return limit_;
      }

      void setText(std::string);

      const std::string& text() const {
        return text_;
      }

      void setFont(text::FontDescriptor);
      virtual ~Element() = default;
      Element(const Element&) = delete;
      Element& operator=(const Element&) = delete;

      /// Borrow the parent or null for a detached node or root.
      Element* parent() const {
        return parent_;
      }

      /// Return the last arranged rectangle.
      Rect bounds() const {
        return bounds_;
      }

      /// Return the last measured size.
      Size desired() const {
        return desired_;
      }

      /// Read current interaction flags.
      State state() const;

      /// Checked state supplied by binary controls.
      virtual bool checked() const {
        return false;
      }

      /// Resolve the theme with local overrides.
      Style style() const;
      /// Set layout limits and placement. Invalid limits throw std::invalid_argument.
      void setBox(Box);
      /// Override inner spacing and invalidate layout.
      void setPadding(Insets);
      /// Override fill color and invalidate painting.
      void setBackground(Color);
      /// Change layout participation. Hiding clears subtree input targets.
      void setVisible(bool);
      /// Change input eligibility. Disabling clears subtree input targets.
      void setEnabled(bool);
      /// Request measurement, arrangement and repaint.
      void invalidateLayout();
      /// Request repaint without changing layout.
      void invalidatePaint();
      /// Compute and cache desired size under the supplied constraints.
      Size measure(Constraints constraints, text::TextLayoutEngine&);
      /// Assign final bounds in logical coordinates.
      virtual void arrange(Rect bounds);
      /// Record drawing into a borrowed canvas.
      virtual void paint(graphics::Canvas&) const;

      /// Return true to stop bubbling.
      virtual bool onEvent(const Input&) {
        return false;
      }

      /// Return whether the element accepts hit testing.
      virtual bool interactive() const {
        return true;
      }

    protected:
      explicit Element(Type type)
        : type_(type) {
      }

      void paintFrame(graphics::Canvas&) const;
      virtual Size measureContent(Size max, text::TextLayoutEngine&);
      text::TextLayout layout_;
      Rect content() const;
      virtual Element* hit(Vec2);
      virtual void attach(Context*);
      Type type_;
      Context* context_{};
      Element* parent_{};
      Box box_, arrangedBox_;
      Vec2 scroll_{}, limit_{};
      Size extent_{};
      bool scrolling_{};
      Rect bounds_{};
      Size desired_{};
      bool visible_ = true, enabled_ = true;

    private:
      bool deliver(const Input&);
      std::string id_;
      std::vector<std::string> classes_;
      detail::CssStyle css_;
      std::optional<bool> scrollable_;
      std::string text_;
      std::optional<text::FontDescriptor> font_;
      std::optional<Insets> padding_;
      std::optional<Color> background_;
  };
}  // namespace ladybyte::ui
