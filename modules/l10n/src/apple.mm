#include "native.h"
#import <Foundation/Foundation.h>

namespace ladybyte::l10n::detail {
Catalog nativeCatalog(std::string domain, Locale locale, std::filesystem::path root) {
  @autoreleasepool {
    NSString *folder = root.empty() ? [NSBundle mainBundle].resourcePath
                                    : [NSString stringWithUTF8String:root.c_str()];
    NSString *tag = [NSString stringWithUTF8String:locale.tag().c_str()];
    NSBundle *bundle = [NSBundle
        bundleWithPath:[folder
                           stringByAppendingPathComponent:[tag stringByAppendingString:@".lproj"]]];
    if (!bundle)
      throw std::runtime_error("Missing .lproj");
    NSString *table = [NSString stringWithUTF8String:domain.c_str()];
    return [bundle, table](const Request &r) -> std::optional<std::string> {
      @autoreleasepool {
        if (!r.plural.empty())
          return {};
        NSString *name = [NSString stringWithUTF8String:key(r).c_str()];
        NSString *missing = [[NSUUID UUID] UUIDString];
        NSString *value = [bundle localizedStringForKey:name value:missing table:table];
        if (!value || [value isEqualToString:missing])
          return {};
        return std::string(value.UTF8String);
      }
    };
  }
}
} // namespace ladybyte::l10n::detail
