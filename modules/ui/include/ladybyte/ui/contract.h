#pragma once
#include <ladybyte/ui/layout_types.h>
#include <ladybyte/ui/widget_events.h>
#include <ladybyte/ui/widget_types.h>
#include <ladybyte/ui/theme_tokens.h>

/// Renderer-independent widget vocabulary and values. Native and Web
/// adapters implement these same contracts without exposing rendering handles.
/// Node attachment owns its children; references and event subscriptions are
/// valid only while the owning node is alive. Programmatic assignments do
/// not emit the committed user events in widget_events.h.
namespace ladybyte::ui {}
