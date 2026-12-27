#include <ladybyte/ui/file_input.h>
#include <ladybyte/ui/context.h>
#include <ladybyte/ui/form.h>

namespace ladybyte::ui {
  void FileInput::fileOptionsChanged() { fileSelectionChanged(); }
  void FileInput::fileSelectionChanged() {
    setText(files_.empty() ? (multiple() ? "Choose files" : "Choose file")
      : files_.size()==1 ? files_.front().metadata().name : std::to_string(files_.size())+" files selected");
  }
  void FileInput::attach(Context* context) {
    if (context != context_ && choosing()) { ++generation_; choosing_=false; }
    Button::attach(context);
  }
  void FileInput::activateButton() {
    if (choosing() || !context_ || !detail::formEnabled(*this) || !detail::formVisible(*this)) return;
    if (!context_->chooseFiles) { events.publish(FileSelectionFailed("File chooser is unavailable")); return; }
    const auto request=beginSelection();
    auto alive=lifetime();
    // The host guarantees delivery on the UI thread, not from its platform callback thread.
    context_->chooseFiles(options_, [alive, this, request](FileSelectionResult result) {
      if (alive.expired() || !validSelection(request)) return;
      if (!detail::formEnabled(*this)||!detail::formVisible(*this)) {choosing_=false;return;}
      if (applySelection(result)) events.publish(FilesChanged(files_));
      else if (!result) events.publish(FileSelectionFailed(result.error()));
      else events.publish(FileSelectionCancelled{});
    });
  }
}
