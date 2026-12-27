#pragma once
#include <ladybyte/ui/file_selection.h>
#if defined(LB_UI_WEB) || defined(LB_UI_IOS) || defined(LB_UI_APPKIT)
#include <ladybyte/ui/detail/portable_widgets.h>
#else
#include <ladybyte/ui/button.h>
namespace ladybyte::ui {
  class LB_UI_API FileInput final : public Button, public detail::FileSelectionModel {
    public:
      using ChangeEvent = FilesChanged;
      FileInput() : Button("Choose file") { type_=Type::FileInput; }
      void activateButton() override;
    protected:
      void attach(Context*) override;
    private:
      void fileOptionsChanged() override;
      void fileSelectionChanged() override;
  };
}
#endif
