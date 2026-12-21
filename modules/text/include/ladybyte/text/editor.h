#pragma once
#include <ladybyte/text/export.h>

#include <functional>
#include <string>
#include <vector>

namespace ladybyte::text {
  /// Extended grapheme boundaries including zero and end. Rejects invalid UTF-8 and NUL.
  LB_TEXT_API std::vector<std::size_t> graphemes(std::string_view);

  /// Logical edit buffer. Positions are UTF-8 byte offsets.
  class LB_TEXT_API Editor {
    public:
      /// Committed text, excluding preedit.
      const std::string& value() const {
        return current_.value;
      }

      /// Active selection endpoint.
      std::size_t caret() const {
        return current_.caret;
      }

      /// Fixed selection endpoint.
      std::size_t anchor() const {
        return current_.anchor;
      }

      /// Borrow selected bytes until mutation.
      std::string_view selected() const;
      /// Reset selection to end and discard history.
      void reset(std::string value);
      /// Snap both endpoints backwards to grapheme boundaries.
      void select(std::size_t anchor, std::size_t caret);
      /// Next or previous logical grapheme or word endpoint.
      std::size_t adjacent(bool forward, bool word = false) const;
      /// Replace selection after validating the complete candidate. Zero means unlimited.
      bool replace(std::string_view insertion,
        std::size_t limit = 0,
        const std::function<bool(std::string_view)>& validate = {});
      /// Restore previous text and selection.
      bool undo();
      /// Reapply an undone edit.
      bool redo();
      /// Set uncommitted IME text. Empty cancels composition.
      void compose(std::string value);

      /// Borrow current composition until mutation.
      const std::string& preedit() const {
        return preedit_;
      }

    private:
      struct Snapshot {
          std::string value;
          std::size_t anchor{}, caret{};
      };

      Snapshot current_;
      std::vector<Snapshot> undo_, redo_;
      std::string preedit_;
      bool restore(std::vector<Snapshot>& from, std::vector<Snapshot>& to);
  };
}  // namespace ladybyte::text
