# DatePicker

[DatePicker](api:ui::DatePicker) chooses a civil date independent of
timezone, using the existing SDL calendar, browser date input, UIKit
UIDatePicker or AppKit NSDatePicker. All backends expose the same value
and typed event; their native picker presentation may differ.

## Imperative C++

```cpp
auto& date = panel.createElement<ui::DatePicker>(std::chrono::year{2024}/2/29);
date.setValue(std::chrono::year{2026}/12/26);
auto connection = date.events.subscribe<ui::DateChanged>(
  [](const ui::DateChanged& event) { /* use event.value */ });
```

## Declarative C++ and LBX

`DatePicker().bindValue(date).onChange(changed)` binds a
`State<std::chrono::year_month_day>`.

```cpp
inline auto AppointmentDate(State<std::chrono::year_month_day> date) {
  return <DatePicker bind:value={date}
    onChange={[date](const ladybyte::ui::DateChanged& event) {
      date.set(event.value);
    }} />;
}
```

## Behavior and constraints

Defaults to 1970-01-01. The supported years are 1–9999; invalid dates
throw `std::invalid_argument`. Programmatic setters are silent.
On SDL, arrow keys navigate days/weeks; Home/End select month endpoints,
Page Up/Down and header arrows switch months, clamping the day to a
valid value. Click or Space/Enter commits the highlighted date.
Escape, clicking the field again or loss of focus cancels the preview.
Allow 126 logical units of width and at least 144 of available popup
height. SDL-specific `isOpen()` is not exposed by platform pickers.
Web restores its committed date if the user clears the required picker.
Time-of-day and timezone selection are not part of this widget; use typed
[TextInput](TextInput.md) when editing ISO time values. Apple device behavior
requires Xcode/runtime verification.
