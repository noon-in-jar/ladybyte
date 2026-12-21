#include <ladybyte/text/editor.h>

#include <algorithm>
#include <climits>
#include <pango/pango.h>
#include <stdexcept>

namespace ladybyte::text {
  namespace {
    std::vector<std::size_t>
    stops(std::string_view value, bool words = false, bool forward = false) {
      if (value.empty()) {
        return {0};
      }
      if (value.size() >= INT_MAX || !g_utf8_validate(value.data(), value.size(), nullptr)) {
        throw std::invalid_argument("Invalid editor UTF-8");
      }
      std::vector<PangoLogAttr> attrs(g_utf8_strlen(value.data(), value.size()) + 1);
      pango_get_log_attrs(value.data(),
        static_cast<int>(value.size()),
        -1,
        pango_language_get_default(),
        attrs.data(),
        static_cast<int>(attrs.size()));
      std::vector<std::size_t> result{0};
      auto* p = value.data();
      for (std::size_t i = 1; i + 1 < attrs.size(); ++i) {
        p = g_utf8_next_char(p);
        auto a = attrs[i];
        if (a.is_cursor_position && (!words || (forward ? a.is_word_end : a.is_word_start))) {
          result.push_back(p - value.data());
        }
      }
      result.push_back(value.size());
      return result;
    }
  }  // namespace

  std::vector<std::size_t> graphemes(std::string_view value) {
    return stops(value);
  }

  void Editor::reset(std::string value) {
    auto end = graphemes(value).back();
    current_ = {std::move(value), end, end};
    undo_.clear();
    redo_.clear();
    preedit_.clear();
  }

  void Editor::compose(std::string value) {
    graphemes(value);
    preedit_ = std::move(value);
  }

  std::string_view Editor::selected() const {
    auto a = std::min(anchor(), caret());
    return std::string_view(value()).substr(a, std::max(anchor(), caret()) - a);
  }

  void Editor::select(std::size_t start, std::size_t end) {
    auto offsets = graphemes(value());
    auto snap = [&](auto offset) {
      return *std::prev(std::ranges::upper_bound(offsets, offset));
    };
    current_.anchor = snap(start);
    current_.caret = snap(end);
    preedit_.clear();
  }

  std::size_t Editor::adjacent(bool forward, bool word) const {
    auto offsets = stops(value(), word, forward);
    if (forward) {
      auto it = std::ranges::upper_bound(offsets, caret());
      return it == offsets.end() ? value().size() : *it;
    }
    auto it = std::ranges::lower_bound(offsets, caret());
    return it == offsets.begin() ? 0 : *std::prev(it);
  }

  bool Editor::replace(std::string_view insertion,
    std::size_t limit,
    const std::function<bool(std::string_view)>& validate) {
    auto start = std::min(anchor(), caret());
    auto next = value();
    next.replace(start, selected().size(), insertion);
    auto offsets = graphemes(next);
    if ((limit && offsets.size() - 1 > limit) || (validate && !validate(next))) {
      return false;
    }
    auto end = *std::ranges::lower_bound(offsets, start + insertion.size());
    preedit_.clear();
    if (next == value()) {
      current_.anchor = current_.caret = end;
      return false;
    }
    // Keep at most 100 complete edits, including the original selection.
    if (undo_.size() == 100) {
      undo_.erase(undo_.begin());
    }
    undo_.push_back(std::move(current_));
    current_ = {std::move(next), end, end};
    redo_.clear();
    return true;
  }

  bool Editor::restore(std::vector<Snapshot>& from, std::vector<Snapshot>& to) {
    if (from.empty()) {
      return false;
    }
    to.push_back(std::move(current_));
    current_ = std::move(from.back());
    from.pop_back();
    preedit_.clear();
    return true;
  }

  bool Editor::undo() {
    return restore(undo_, redo_);
  }

  bool Editor::redo() {
    return restore(redo_, undo_);
  }
}  // namespace ladybyte::text
