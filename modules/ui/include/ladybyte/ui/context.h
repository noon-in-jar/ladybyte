#pragma once
#if defined(LB_UI_WEB) || defined(LB_UI_IOS) || defined(LB_UI_APPKIT)
  #include <ladybyte/ui/detail/portable_widgets.h>
#else
#include <ladybyte/ui/overlay.h>
#include <ladybyte/ui/viewport.h>
#include <ladybyte/ui/document.h>
#include <ladybyte/ui/file_selection.h>
#include <ladybyte/ui/native_actions.h>
#include <ladybyte/css/media.h>

#include <chrono>
#include <functional>
#include <map>
#include <stdexcept>

namespace ladybyte::css {
  struct Stylesheet;
  struct Node;
  class PropertyRegistry;
}  // namespace ladybyte::css

namespace ladybyte::application { class WindowUiHost; }

namespace ladybyte::ui {
  namespace detail { struct RichCascade; struct ForcedPalette; struct ForcedPaletteAccess; }
  /// Optional main-thread source of retained tree updates.
  struct UpdateDriver {
      virtual ~UpdateDriver() = default;

    private:
      friend class Context;
      /// Apply pending changes outside synchronous event delivery.
      virtual void update() = 0;
  };

  /// Owns the root and layout engine. Input targets are borrowed.
  class LB_UI_API Context : public detail::RootOwner<Context, Element> {
      friend class detail::RootOwner<Context, Element>;
      friend class Element;
      friend class Panel;
      friend class FocusManager;
      friend class FocusScope;
      friend class ProgressBar;
      friend struct detail::ForcedPaletteAccess;

    public:
      Context() = default;
      /// Native back/close/quit requests and explicit confirmed exit.
      NativeActions nativeActions;
      /// Host-only: dismiss an overlay or navigate backward before offering exit.
      bool handleNativeBack();
      using AnimationClock = std::chrono::steady_clock;
      /// Supply nondecreasing frame times on the UI thread, before resolving styles.
      void advanceAnimations(AnimationClock::time_point);
      /// Earliest requested frame, or time_point::max() when idle.
      AnimationClock::time_point animationDeadline() const;

      /// Set nonvisual metadata before mounting the first root.
      void setHead(document::Head);
      const document::Head& head() const { return head_; }
      std::function<void(const std::optional<std::string>&)> onDocumentTitle;

      /// Insert or replace a named destination. Empty name configures the default.
      void registerDestination(std::string name, PortalDestination);
      /// Erase a named destination. The default cannot be removed.
      bool removeDestination(const std::string& name);

      /// Configured destinations, including the empty default name.
      const auto& destinations() const {
        return destinations_;
      }

      /// Optional host callbacks. Schedule must defer work on the UI thread.
      std::function<void(std::chrono::milliseconds, std::function<void()>)> schedule;
      /// Read UTF-8 from the host clipboard. Empty indicates no pasteable text.
      std::function<std::string()> readClipboard;
      /// Request a platform-owned file chooser; completion runs on the UI thread.
      std::function<void(FileSelectionOptions, FileSelectionCompletion)> chooseFiles;
      /// Return true only if the host accepted the copied text.
      std::function<bool(const std::string&)> writeClipboard;

      /// Borrow the manager for this context's lifetime.
      FocusManager& focusManager() {
        return focus_;
      }

      /// Inspect this context's keyboard focus.
      const FocusManager& focusManager() const {
        return focus_;
      }

      Context(const Context&) = delete;
      Context& operator=(const Context&) = delete;

      /// Create one in-window popup or modal panel in logical coordinates.
      Overlay& openOverlay(OverlayKind, Rect);
      /// Close after input delivery, or at the next layout/update for standalone focus callbacks.
      void closeOverlay();

      Overlay* overlay() const {
        return overlay_.get();
      }

      /// Replace or clear the owned root outside dispatch, releasing any
      /// driver unless called by the driver itself.
      /// Default inherited direction. Explicit widget direction and CSS may override it.
      void setDirection(Direction);
      Direction direction() const { return direction_; }
      /// Default content language of the logical document. Empty means unknown.
      void setLanguage(std::string);
      const std::string& language() const { return language_; }

      void setRoot(std::unique_ptr<Element>);
      Element* rootElement() const noexcept { return root_.get(); }

      /// Borrow the current update source, if any.
      UpdateDriver* driver() const {
        return driver_.get();
      }

      /// Install an update source on an empty context. It exclusively manages
      /// root children until external root replacement or context destruction.
      void setDriver(std::unique_ptr<UpdateDriver>);
      /// Process pending work. Nested calls and calls during dispatch defer work.
      void update();

      /// Logical bounds available for floating content.
      Size viewport() const {
        return size_;
      }

      /// Reactive host snapshot. The safe content uses local coordinates.
      ViewportMetrics viewportMetrics() const { return viewportState_.get(); }
      /// Subscribe to host geometry changes; retain the connection.
      core::EventDispatcher& viewportEvents() { return viewportState_.events(); }
      /// Host-only: resize the safe content and publish one viewport change.
      void setViewportMetrics(ViewportMetrics);
      /// Host-only: OS accessibility preference for CSS media queries.
      /// An absent value means the host cannot report this capability.
      void setHostReducedMotion(std::optional<bool> reduce);
      /// Host-only: primary and available pointing-device capabilities.
      /// Missing facts are unknown, not a keyboard-only or touch assumption.
      void setHostInputCapabilities(css::MediaInputCapabilities);
      // Host-only contrast and transparency preferences, not custom theme.
      void setHostAccessibilityPreferences(css::MediaAccessibilityPreferences);
      /// Host-only: output display facts, independent of the viewport and renderer pixel format.
      void setHostOutputCapabilities(css::MediaOutputCapabilities);
      /// Host-only: independently verified presentation pipeline capabilities.
      void setRendererColorCapabilities(css::MediaColorCapabilities);
      /// Host-only: verified video presentation topology and independent plane capabilities.
      void setVideoColorCapabilities(css::MediaVideoCapabilities);
      /// Applied presentation mode; absent for hosts without a reliable snapshot.
      void setHostDisplayMode(std::optional<css::MediaDisplayMode>);
      /// Actual presentation update capability, absent when unverified.
      void setHostUpdateCapability(std::optional<css::MediaUpdate>);
      /// Host overflow affordances; not the authored overflow property.
      void setHostOverflowCapabilities(css::MediaOverflowCapabilities);
      /// Actual full-output inversion, not dark mode or content-aware filters.
      void setHostInvertedColors(std::optional<bool>);
      /// Actual display medium; does not change window transparency or paint.
      void setHostEnvironmentBlending(std::optional<css::MediaEnvironmentBlending>);
      /// Discoverable host-provided Back controls, not app-authored navigation.
      void setHostNavControls(std::optional<css::MediaNavControls>);
      /// Actual document scripting capability; does not activate a scripting engine.
      void setHostScripting(std::optional<css::MediaScripting>);
      /// Actual logical segments, independently known by physical axis.
      void setHostViewportSegments(css::MediaViewportSegments);
      /// Verified character-cell/bitmap output and scan characteristics.
      void setHostDisplayCharacteristics(css::MediaDisplayCharacteristics);
      /// Verified preference for reduced-data content; nullopt clears the snapshot.
      void setHostReducedData(std::optional<bool>);

      /// Current theme for custom controls.
      const Theme& theme() const {
        return theme_;
      }

      /// Replace tree styles and invalidate layout.
      void setTheme(Theme);
      /// Retain an application-defined Theme subclass. Null restores defaults.
      void setTheme(std::shared_ptr<const Theme>);
      template <class T> requires (std::derived_from<std::remove_cvref_t<T>, Theme>
        && !std::same_as<std::remove_cvref_t<T>, Theme>)
      void setTheme(T&& theme) { setTheme(std::make_shared<std::remove_cvref_t<T>>(std::forward<T>(theme))); }
      void resetTheme() { setTheme(std::shared_ptr<const Theme>{}); }
      const std::shared_ptr<const Theme>& activeTheme() const { return activeTheme_; }
      /// Replace type and universal CSS rules atomically. Invalid CSS throws std::invalid_argument.
      void setStyleSheet(std::string_view source);
      /// Set in-memory rules with a virtual base for background images.
      void setStyleSheetFrom(std::string_view source, std::string baseUri);
      /// Apply resolved CSS with a synchronous background image lookup. A deferred
      /// var()-based image lookup may also run later during style resolution;
      /// captures for those lookups must outlive the context.
      using ImageLookup = std::function<graphics::ImageResource(const std::string&)>;
      void applyStyleSheet(const css::Stylesheet& sheet, const ImageLookup& images);
      /// Install the resource lookup before mounting URI-backed images.
      /// The capture must outlive the context. No filesystem/network fallback.
      void setImageLoader(ImageLookup loader) { imageLoader_ = std::move(loader); }
      graphics::ImageResource loadImage(const std::string& uri) const;

      /// A retained parse tree and UI-thread consumers for winning declarations.
      struct StyleSource {
          std::shared_ptr<const css::Stylesheet> sheet;

          // Legacy custom family resolver, used only if no packaged face loads.
          std::function<std::string(const std::string&, bool, bool)> font;
          struct FontFace {
            std::size_t layerOrdinal{};
            std::string family;
            bool bold{}, italic{};
          };
          // Rule occurrences are tied to the retained syntax. Only the winning
          // matching faces are loaded, in the active cross-sheet layer order.
          std::vector<FontFace> fontFaces;
          std::function<std::optional<std::string>(std::size_t)> loadFontFace;
      };

      using StyleLoader = std::function<StyleSource(const std::string&)>;
      using StyleIdentity = std::function<std::string(std::string)>;
      using ImageResolver =
        std::function<graphics::ImageResource(const css::Node&, const std::string&)>;
      /// Install before attaching resources. Captures must outlive the context.
      void setStyleLoader(StyleLoader loader, ImageResolver images, StyleIdentity identity);

      /// Attach once in context order, until detached or the context dies.
      void attachStyleSheet(std::string uri);
      /// Release the global attachment with this canonical URI.
      void detachStyleSheet(const std::string& uri);
      /// Validate the replacement list before releasing existing globals.
      void replaceStyleSheets(std::vector<std::string> uris);

      /// Inspect global attachments in registration order.
      const auto& styleSheets() const {
        return globals_;
      }

      /// Refresh live attachments atomically and invalidate layout and paint.
      void reloadStyleSheets();

      /// Register on this context's layout engine.
      void registerFont(std::shared_ptr<const std::filesystem::path> file) {
        text_.registerFont(std::move(file));
        layoutDirty_ = paintDirty_ = true;
      }

      /// Set the logical viewport size.
      void resize(Size);
      /// Measure and arrange a dirty tree.
      void layout();
      /// Run pending layout and record the tree in full host coordinates, including safe insets.
      void paint(graphics::Canvas&);
      /// Route input synchronously in safe-content-local coordinates. Recursive dispatch throws std::logic_error.
      /// @return True when a handler consumed the input.
      bool dispatchEvent(const Input&);

      /// True if measurement or arrangement is pending.
      bool needsLayout() const {
        return layoutDirty_;
      }

      /// True if a new frame is needed.
      bool needsRedraw() const {
        return paintDirty_;
      }

      /// Request repaint without changing layout.
      void invalidatePaint() {
        paintDirty_ = true;
      }

    private:
      friend class Portal;
      friend class ladybyte::application::WindowUiHost;
      void setHostDark(bool dark);
      bool preferredDark() const { return theme_.palette ? theme_.palette->dark : hostDark_; }
      bool hostDark_{};
      std::optional<bool> hostReducedMotion_;
      css::MediaInputCapabilities hostInputCapabilities_;
      css::MediaAccessibilityPreferences hostAccessibilityPreferences_;
      css::MediaOutputCapabilities hostOutputCapabilities_;
      css::MediaColorCapabilities rendererColorCapabilities_;
      css::MediaVideoCapabilities videoColorCapabilities_;
      std::optional<css::MediaDisplayMode> hostDisplayMode_;
      std::optional<css::MediaUpdate> hostUpdateCapability_;
      css::MediaOverflowCapabilities hostOverflowCapabilities_;
      std::optional<bool> hostInvertedColors_;
      std::optional<css::MediaEnvironmentBlending> hostEnvironmentBlending_;
      std::optional<css::MediaNavControls> hostNavControls_;
      std::optional<css::MediaScripting> hostScripting_;
      css::MediaViewportSegments hostViewportSegments_;
      css::MediaDisplayCharacteristics hostDisplayCharacteristics_;
      std::optional<bool> hostReducedData_;
      // Keep synthetic paint verification separate from the actual host
      // preference. Only an observed host palette can activate media mode.
      std::shared_ptr<const detail::ForcedPalette> forcedPalette_;
      std::shared_ptr<const detail::ForcedPalette> hostForcedPalette_;
      std::map<std::string, PortalDestination> destinations_{{"", {}}};
      size_t front_{};
      const PortalDestination& destination(const Portal&) const;
      bool below(const Portal&, const Portal&) const;
      void dismissChildren(Element&, DismissReason);
      bool routeInput(const Input&, bool forwarded = false);
      bool shortcut(Element*, const Input&);
      Element* cssPointerHit(Vec2);
      void setCssPointer(Element*&, Element*, std::size_t inlineOrdinal=0);
      void clearInlinePointer(Element*);
      bool pointerAffectsStyle(const Element*, const Element*) const;
      bool cssPointerWithin(const Element*, const Element*) const;
      void forget(Element*);
      void change(Element*&, Element*, Action, Action);
      void checkMutation() const;
      void layoutOverlays();
      // Borrowed from the logical tree, rebuilt during layout before input or paint.
      std::vector<Portal*> layers_;
      std::unique_ptr<Overlay> overlay_;
      bool closing_{}, presenting_{};
      Theme theme_;
      document::Head head_;
      std::vector<std::shared_ptr<detail::Sheet>> documentStyles_;
      std::shared_ptr<const Theme> activeTheme_;
      std::shared_ptr<detail::Sheet> local_;
      std::vector<std::string> globals_;
      std::vector<std::shared_ptr<detail::Sheet>> attached_;
      mutable std::shared_ptr<const css::PropertyRegistry> propertyRegistry_;
      std::map<std::string, std::weak_ptr<detail::Sheet>> sheets_;
      StyleLoader loader_;
      ImageResolver images_;
      ImageLookup imageLoader_;
      StyleIdentity identity_;
      AnimationClock::time_point frameTime_{};
      // Renewed only when an animated progress bar is actually presented.
      AnimationClock::time_point progressFrame_ = AnimationClock::time_point::max();
      std::vector<std::weak_ptr<detail::Transitions>> animations_;
      size_t revision_ = 1;
      std::shared_ptr<detail::Sheet> acquire(const std::string&);
      bool focusAffectsLayout(const Element*) const;
      void cascade(const Element&, Style&, detail::RichCascade* = nullptr, SizeReference = {}) const;
      text::TextLayoutEngine text_;
      Size size_{};
      detail::ViewportState viewportState_;
      bool layoutDirty_ = true, paintDirty_ = true, dispatching_{};
      FocusManager focus_{*this};
      Element *hover_{}, *capture_{};
      Element *cssHover_{}, *cssActive_{};
      std::size_t cssHoverInline_{},cssActiveInline_{};
      Vec2 pointerPosition_{};
      bool pointerInside_{};
      Direction direction_ = Direction::LeftToRight;
      std::string language_;
      std::unique_ptr<Element> root_;
      bool updating_{};
      std::unique_ptr<UpdateDriver> driver_;
  };
}  // namespace ladybyte::ui
#endif  // LB_UI_WEB || LB_UI_IOS || LB_UI_APPKIT
