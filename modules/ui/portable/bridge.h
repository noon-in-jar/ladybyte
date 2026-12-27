#pragma once
#include <ladybyte/ui/contract.h>
#include <ladybyte/ui/file_selection.h>
#include <ladybyte/ui/viewport.h>
#include <ladybyte/ui/input.h>
#include <ladybyte/graphics/canvas.h>
#include <functional>

namespace ladybyte::ui { class Element; class Panel; class Slider; class Context; }

namespace ladybyte::ui::portable_detail {
  // Both imperative and declarative backend adapters use this one bridge and
  // handle allocator. Backend handles are never reused during a module's lifetime.
  void apply(int id, const char* operation, const std::string& data = {}, double number = 0);
  int createWidget(Type);
  void removeWidget(int) noexcept;
  // Only the platform adapter implements native projection and input queries.
  bool interactive(int id);
  bool hasDeclarativeRoot();
  bool ownsDeclarativeRoot(Context*);
  void applyDocumentHead(Context*);
  void clearDeclarativeContext(Context*) noexcept;
  void updateContext(Context*);
  bool ownsDeclarativeRoot(Context*);
  // Every adapter accepts renderer-neutral tokens, not a catalog of themes.
  bool systemDark();
  void applyTheme(std::optional<ThemeTokens>);
  inline void projectTheme(const ThemeDefinition* theme) {
    auto tokens = theme ? theme->tokens(systemDark()) : std::nullopt;
    if (tokens) validateThemeTokens(*tokens);
    applyTheme(std::move(tokens));
  }
  void clear();
  bool publishViewport(ViewportMetrics);
#ifdef LB_UI_WEB
  void initializeViewport();
#endif
  void handleEvent(int id, int event, double value);
  Size canvasMeasure(int id, Size available);
  graphics::DisplayList canvasRecord(int id, Size size, Vec2 origin);
  void canvasInput(int id, const Input&, Vec2 origin);
  bool captureCanvasPointer(int id);
  bool hasImperativeRoot();
  void clearImperativeRoot();
  void dispatchWidgetEvent(int id, int event, double value);
  int mountDeclarativeWidget(Element&);
  void placeDeclarativeWidget(Element&, Panel*, std::size_t);
  void observeSlider(Slider&, std::function<void(int, const ValueChanged&)>);
  bool hasImage(const std::string&);
  bool selectOpen(int id);
  FileSelectionResult takeFiles(int id);
  std::string readText(int);
  std::size_t countGraphemes(std::string_view);
}
