#pragma once
#include <ladybyte/css/export.h>

#include <optional>
#include <string_view>

namespace ladybyte::css {
  struct MediaSize {
    double width{}, height{};
    bool operator==(const MediaSize&) const = default;
  };

  struct MediaViewportVariants {
    std::optional<MediaSize> small,large,dynamic;
  };
  enum class MediaType { Screen, Print };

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
  };

  // Unknown features/values have three-valued logic inside a query; they
  // do not match at the outer boundary, even under a simple negation.
  enum class MediaTruth { False, True, Unknown };

  /// Evaluate the supported media query list against a supplied host
  /// environment. Invalid queries are nonmatching list members. This
  /// is an evaluator, not yet a host/cascade integration.
  LB_CSS_API bool matchesMediaQuery(std::string_view,const MediaEnvironment&);
}
