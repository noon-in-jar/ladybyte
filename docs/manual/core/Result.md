# Result

Alias of C++23 std::expected. Operations return either a value or an error. Void success carries no payload.

## Example

```cpp
core::Result<int, int> value = 42;
core::Result<void, int> status = std::unexpected(7);
if (value && !status) { auto difference = *value - status.error(); }
```

## Behavior and constraints

Only dereference success and only call error on failure. Pointer payloads preserve the ownership contract of the producer, for example [Application](../application/Application.md).

[API Reference · core::Result](api:core::Result)
