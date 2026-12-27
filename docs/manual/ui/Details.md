# Details and Summary

[Details](api:ui::Details) is a retained disclosure container. Its first
child must be a Summary; the remaining children form the collapsible body.
The Summary reuses Button activation (pointer, Space and Enter), while the
body uses Panel layout and stays mounted when closed. Native layout uses real
widgets and Web projects HTML `details` and `summary`.

```cpp
auto& disclosure = context.createElement<ui::Details>();
disclosure.createElement<ui::Summary>("Show answer");
disclosure.createElement<ui::TextInput>().setValue("Retained");
disclosure.setOpen(true); // silent programmatic state change
```

With LBX, bind to the same reactive state used elsewhere in the UI:

```cpp
return <Details bind:open={showAnswer}>
  <Summary>Show answer</Summary>
  <P>Answer and explanation</P>
  <TextInput bind:value={answer}/>
</Details>;
```

`isOpen()` reads state, `setOpen()` changes it silently, and a user
activation (or explicit `toggle()`) emits a single DisclosureChanged event.
Observe it with `onToggle` or subscribe to the event imperatively. Closing
suppresses the entire body from native layout, hit testing and focus without
changing each child's authored visibility. Reopening retains field values,
keys, callbacks and independently hidden children. If focus was inside a
collapsing disclosure, the implementation returns it to Summary where
supported. Summary currently accepts text, not nested interactive controls.
Native Apple assistive focus and appearance require device validation.

No browser script is needed in application code. Existing CSS supports
`details` and `summary` selectors; native `:open` styling and exclusive
named disclosure groups are follow-up capabilities.
