#pragma once
#include <ladybyte/ui/picker_values.h>
#include <algorithm>
#include <cmath>
#import <Foundation/Foundation.h>

namespace ladybyte::ui::portable_detail {
  inline NSCalendar* civilCalendar() {
    NSCalendar* calendar = [[NSCalendar alloc] initWithCalendarIdentifier:NSCalendarIdentifierGregorian];
    calendar.timeZone = [NSTimeZone timeZoneForSecondsFromGMT:0];
    return calendar;
  }
  inline NSDate* civilDate(int number) {
    auto date = detail::dateFromNumber(number);
    NSDateComponents* parts = [[NSDateComponents alloc] init];
    parts.year = int(date.year());
    parts.month = unsigned(date.month());
    parts.day = unsigned(date.day());
    parts.hour = 12;
    return [civilCalendar() dateFromComponents:parts];
  }
  inline int civilNumber(NSDate* date) {
    auto parts = [civilCalendar() components:NSCalendarUnitYear|NSCalendarUnitMonth|NSCalendarUnitDay fromDate:date];
    return int(parts.year)*10000 + int(parts.month)*100 + int(parts.day);
  }
  inline std::uint8_t channelByte(double value) {
    return static_cast<std::uint8_t>(std::lround(std::clamp(value,0.0,1.0)*255));
  }
}
