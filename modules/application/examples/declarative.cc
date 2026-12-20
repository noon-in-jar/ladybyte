#include <ladybyte/application.h>
#include <ladybyte/ui/declarative.h>

#include <iostream>

using namespace ladybyte;
using namespace ui::declarative;

namespace {
  auto Greeting(std::string_view name) {
    return Label(std::string("Hello, ") + std::string(name) + "!").addClass("greeting");
  }

  struct Counter {
      State<int> count{0};

      auto render() {
        return Toolbar(Label().bindText(count,
                         [](int n) {
                           return "Count " + std::to_string(n);
                         }),
          Button("Increment").on<ui::Clicked>([this](const auto&) {
            count.set(count.get() + 1);
          }));
      }
  };

  struct Desktop {
      State<bool> visible{true};
      State<std::vector<int>> documents{{1, 2}};
      State<std::string> name{"Ladybyte"};
      int next = 3;

      void add() {
        auto items = documents.get();
        items.insert(items.begin(), next++);
        documents.set(std::move(items));
      }

      auto render() {
        return Panel(MenuBar(Menu("File",
                               MenuItem("New").onInvoked([this](const auto&) {
                                 add();
                               }),
                               Separator(),
                               MenuItem("Close all").onInvoked([this](const auto&) {
                                 documents.set({});
                               })),
                       Menu("View", MenuItem("Toggle toolbar").onInvoked([this](const auto&) {
                         visible.set(!visible.get());
                       }))),
          If(visible.get(),
            [this] {
              return Toolbar(Button("New").on<ui::Clicked>([this](const auto&) {
                add();
              }));
            }),
          Panel(Greeting(name.get()),
            Component<Counter>(),
            ForEach(documents.get(),
              [this](int id) {
                auto title = "Document " + std::to_string(id);
                return Button(title).key(id).on<ui::Clicked>([this, title](const auto&) {
                  name.set(title);
                });
              }))
            .key("content")
            .id("content")
            .expand());
      }
  };
}  // namespace

int main() {
  application::Application app;
  auto window = app.createWindow();
  if (!window) {
    std::cerr << window.error() << '\n';
    return 1;
  }
  auto& context = (*window)->ui();
  context.setStyleSheet(
    "#content { padding: 20px; overflow: auto } .greeting { font-weight: bold }");
  mount<Desktop>(context);
  if (auto result = app.run(); !result) {
    std::cerr << result.error() << '\n';
    return 1;
  }
}
