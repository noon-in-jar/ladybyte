#pragma once
#include <ladybyte/css/export.h>

#include <cstdint>
#include <cstddef>
#include <map>
#include <string>
#include <variant>
#include <vector>
#include <optional>
#include <string_view>

namespace ladybyte::css {
  struct MediaSize {
    double width{}, height{};
    bool operator==(const MediaSize&) const = default;
  };

  // Actual logical viewport segment counts per physical axis. A fold/hinge
  // may split a viewport; size, orientation and safe areas alone do not
  // establish that topology. Missing or zero counts are unverified.
  struct MediaViewportSegments {
    std::optional<std::uint32_t> horizontal,vertical;
    bool operator==(const MediaViewportSegments&) const = default;
  };
  struct MediaViewportVariants {
    std::optional<MediaSize> small,large,dynamic;
  };
  enum class MediaType { Screen, Print };
  // Character-cell versus bitmap output is unrelated to CSS Grid layout.
  // Scan describes a verified output scanning process, not refresh speed.
  // NotApplicable is an explicitly established absence of a scanning
  // process (no CSS keyword); nullopt remains unverified.
  enum class MediaScan { NotApplicable, Interlace, Progressive };
  struct MediaDisplayCharacteristics {
    std::optional<bool> grid;
    std::optional<MediaScan> scan;
    bool operator==(const MediaDisplayCharacteristics&) const = default;
  };

  // Applied host presentation, never inferred from viewport geometry or
  // the requested manifest configuration. The last three are extensions
  // from Manifest Incubations, not additional native window APIs.
  enum class MediaDisplayMode {
    Fullscreen, Standalone, MinimalUi, Browser, PictureInPicture,
    WindowControlsOverlay, Tabbed, Unframed
  };

  // Ability of the presentation to update already-rendered content,
  // independent of refresh-rate numbers, motion preferences or geometry.
  enum class MediaUpdate { None, Slow, Fast };

  // UA/output overflow affordances of the initial containing block.
  // Independent of authored overflow properties and current content size.
  enum class MediaEnvironmentBlending { Opaque, Additive, Subtractive };
  // Discoverable UA-provided navigation controls, independent of history.
  enum class MediaNavControls { None, Back };
  // Scripting of the current document, not compiled application logic.
  enum class MediaScripting { None, InitialOnly, Enabled };
  enum class MediaOverflowBlock { None, Scroll, Paged };
  enum class MediaOverflowInline { None, Scroll };
  struct MediaOverflowCapabilities {
    std::optional<MediaOverflowBlock> block;
    std::optional<MediaOverflowInline> inlineAxis;
    bool operator==(const MediaOverflowCapabilities&) const = default;
  };

  enum class MediaPointer { None, Coarse, Fine };
  // Each fact may be unknown independently. In particular, detecting a
  // mouse does not establish that it is the primary pointing device.
  // Both anyCoarse and anyFine can be true; false means confirmed absent.
  struct MediaInputCapabilities {
    std::optional<MediaPointer> primaryPointer;
    std::optional<bool> primaryHover;
    std::optional<bool> anyCoarse,anyFine,anyHover;
    bool operator==(const MediaInputCapabilities&) const = default;
  };

  // These are host accessibility preferences, independent of the app
  // theme and actual forced-color rendering. Unknown is not no-preference.
  enum class MediaContrast { NoPreference, More, Less, Custom };
  struct MediaAccessibilityPreferences {
    std::optional<MediaContrast> contrast;
    std::optional<bool> reducedTransparency;
    bool operator==(const MediaAccessibilityPreferences&) const = default;
  };

  // This is a renderer fact, not an operating-system preference. Only an
  // actually enforced user palette may activate it. While active, contrast
  // comes from the chosen palette; an unclassified palette is custom.
  struct MediaForcedColors {
    bool active{};
    std::optional<MediaContrast> paletteContrast;
    bool operator==(const MediaForcedColors&) const = default;
  };

  // Component color-gamut and dynamic-range support. Higher supported
  // gamuts imply the lower gamuts; high range implies standard range.
  // Each claim is evidence, not a guessed default. Renderer and output
  // are independent, and only their intersection can match a query.
  struct MediaColorCapabilities {
    std::optional<bool> srgb,p3,rec2020,standardRange,highRange;
    bool operator==(const MediaColorCapabilities&) const = default;
  };

  // Explicit video presentation topology. A host without verified video
  // playback leaves this unknown; shared means playback really uses the
  // same presentation capabilities as graphics, not merely no second API.
  enum class MediaVideoPlane { Unknown, Shared, Independent };
  struct MediaVideoCapabilities {
    MediaVideoPlane plane{};
    MediaColorCapabilities renderer,output;
    bool operator==(const MediaVideoCapabilities&) const = default;
  };

  // Actual output-device facts, independent of CSS color precision and
  // application surface format. Zero is a reported absence, not unknown.
  struct MediaOutputCapabilities {
    std::optional<std::uint32_t> colorBits,monochromeBits,colorIndexEntries;
    MediaColorCapabilities visual;
    // Verified active output scan ordering, independent of renderer type.
    std::optional<MediaScan> scan;
    bool operator==(const MediaOutputCapabilities&) const = default;
  };

  // Media queries use host viewport metrics and the initial (not authored
  // document/root) font size. Unknown host capabilities remain absent.
  struct MediaEnvironment {
    MediaSize viewport;
    double initialFontSize=16;
    MediaType type=MediaType::Screen;
    // No snapshot means a fixed viewport. Within a distinct-variant
    // snapshot an absent size is unknown, not a guessed fixed size.
    std::optional<MediaViewportVariants> viewportVariants;
    std::optional<double> initialLineHeight,resolutionDppx;
    std::optional<bool> preferredDark,reducedMotion;
    MediaInputCapabilities input;
    MediaAccessibilityPreferences accessibility;
    MediaForcedColors forcedColors;
    MediaOutputCapabilities output;
    MediaColorCapabilities rendererColor;
    MediaVideoCapabilities video;
    std::optional<MediaDisplayMode> displayMode;
    std::optional<MediaUpdate> update;
    MediaOverflowCapabilities overflow;
    // True only for full, non-content-aware output color inversion.
    std::optional<bool> invertedColors;
    // Physical display medium, not alpha, material or authored blending.
    std::optional<MediaEnvironmentBlending> environmentBlending;
    std::optional<MediaNavControls> navControls;
    std::optional<MediaScripting> scripting;
    MediaViewportSegments segments;
    MediaDisplayCharacteristics displayCharacteristics;
    // User/host preference for data-saving content. Unknown is not no-preference.
    std::optional<bool> reducedData;
  };

  // Unknown features/values have three-valued logic inside a query; they
  // do not match at the outer boundary, even under a simple negation.
  enum class MediaTruth { False, True, Unknown };

  struct Stylesheet;
  struct CustomMediaDefinition {
    // CSS extension names are decoded and case-sensitive, unlike built-in
    // media feature names. The query string owns its original source.
    std::string name;
    std::variant<bool,std::string> query;
  };
  /// Parse an @custom-media prelude (without the at-keyword or semicolon).
  LB_CSS_API std::optional<CustomMediaDefinition> parseCustomMediaDefinition(std::string_view);
  // A missing name is undefined (including a cycle), not known false.
  using CustomMediaValues=std::map<std::string,bool,std::less<>>;

  /// Collect unconditional top-level definitions in source order before
  /// evaluating media conditions. Later valid declarations replace earlier
  /// ones, including declarations after a reference. No script API.
  class LB_CSS_API CustomMediaRegistry {
    public:
      bool declare(std::string_view prelude);
      std::size_t appendTopLevel(const Stylesheet&);
      std::size_t size()const noexcept{return definitions_.size();}
      CustomMediaValues resolve(const MediaEnvironment&)const;
    private:
      struct Entry {
        CustomMediaDefinition definition;
        std::vector<std::string> references;
        std::size_t bytes{};
      };
      std::map<std::string,Entry,std::less<>> definitions_;
      std::size_t bytes_{};
  };

  /// Evaluate the supported media query list against a supplied host
  /// environment. Invalid queries are nonmatching list members.
  LB_CSS_API bool matchesMediaQuery(std::string_view,const MediaEnvironment&);
  /// Reuse resolved definitions for all queries in one host snapshot.
  LB_CSS_API bool matchesMediaQuery(std::string_view,const MediaEnvironment&,const CustomMediaValues&);
}
