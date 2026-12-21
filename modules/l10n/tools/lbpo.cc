// Host process only. Linking libgettextpo has GPL redistribution implications.
#include <gettext-po.h>
#include <iostream>
#include <set>
#include <string>
#include <string_view>
#include <unicode/messagepattern.h>
#include <unicode/msgfmt.h>

namespace {
  void
  error(int severity, po_message_t, const char* file, size_t line, size_t, int, const char* text) {
    std::cerr << (file ? file : "catalog") << ":" << line << ": " << text << '\n';
    if (severity >= PO_SEVERITY_ERROR) {
      std::exit(1);
    }
  }

  void pairError(int severity,
    po_message_t a,
    const char* file,
    size_t line,
    size_t col,
    int multi,
    const char* text,
    po_message_t b,
    const char* file2,
    size_t line2,
    size_t col2,
    int multi2,
    const char* text2) {
    error(0, a, file, line, col, multi, text);
    error(severity, b, file2, line2, col2, multi2, text2);
  }

  std::string hex(std::string_view text) {
    std::string out;
    for (unsigned char c : text) {
      out += "0123456789abcdef"[c >> 4];
      out += "0123456789abcdef"[c & 15];
    }
    return out;
  }

  auto arguments(const char* pattern) {
    UErrorCode status{};
    auto text = icu::UnicodeString::fromUTF8(pattern);
    icu::MessagePattern parts(text, nullptr, status);
    icu::MessageFormat format(text, icu::Locale::getRoot(), status);
    if (U_FAILURE(status)) {
      throw std::invalid_argument(u_errorName(status));
    }
    std::set<std::string> names;
    for (int i = 0; i < parts.countParts(); ++i) {
      auto& part = parts.getPart(i);
      if (part.getType() == UMSGPAT_PART_TYPE_ARG_NAME
        || part.getType() == UMSGPAT_PART_TYPE_ARG_NUMBER) {
        std::string name;
        names.insert(parts.getSubstring(part).toUTF8String(name));
      }
    }
    return names;
  }
}  // namespace

int main(int argc, char** argv) {
  if (argc != 2 && argc != 4) {
    return 2;
  }
  po_xerror_handler handler{error, pairError};
  auto file = po_file_read(argv[1], &handler);
  if (!file) {
    return 1;
  }
  auto it = po_message_iterator(file, nullptr);
  int result = 0;
  while (auto m = po_next_message(it)) {
    auto id = po_message_msgid(m);
    if (!*id || po_message_is_obsolete(m)) {
      continue;
    }
    auto context = po_message_msgctxt(m);
    if (argc == 4) {
      // xgettext temporarily encoded trd's domain as context.
      if (context && std::string_view(context) == argv[2]) {
        po_message_set_msgctxt(m, nullptr);
      } else {
        po_message_set_obsolete(m, 1);
      }
      continue;
    }
    auto plural = po_message_msgid_plural(m);
    auto value = po_message_msgstr(m);
    bool fuzzy = po_message_is_fuzzy(m);
    try {
      auto expected = arguments(id);
      if (plural && arguments(plural) != expected) {
        throw std::invalid_argument("Plural placeholders differ");
      }
      if (!fuzzy) {
        for (int i = 0;; ++i) {
          auto translation = plural ? po_message_msgstr_plural(m, i) : value;
          if (!translation) {
            break;
          }
          if (*translation && arguments(translation) != expected) {
            throw std::invalid_argument("Translation placeholders differ");
          }
          if (!plural) {
            break;
          }
        }
      }
    } catch (const std::exception& e) {
      std::cerr << argv[1] << ": " << id << ": " << e.what() << '\n';
      result = 1;
    }
    std::cout << hex(context ? context : "") << '\t' << hex(id) << '\t' << hex(value) << '\t'
              << bool(plural) << '\t' << fuzzy << '\n';
  }
  po_message_iterator_free(it);
  if (argc == 4 && !po_file_write(file, argv[3], &handler)) {
    result = 1;
  }
  po_file_free(file);
  return result;
}
