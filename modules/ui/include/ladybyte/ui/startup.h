#pragma once
#include <cmath>
#include <functional>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

namespace ladybyte::startup {
  /// Main-thread startup feedback. Unknown progress is nullopt, never a
  /// guessed completion fraction. A message may be omitted to keep the label.
  struct Update {
    std::optional<double> fraction;
    std::string message;
  };

  namespace detail {
    inline thread_local std::function<void(const Update&)> sink;
  }

  /// Install a startup presentation for one lexical scope. Destruction
  /// restores any previous sink. Use on the application's UI thread.
  class Session {
    std::function<void(const Update&)> previous_;
  public:
    explicit Session(std::function<void(const Update&)> sink)
      : previous_(std::exchange(detail::sink,std::move(sink))) {}
    Session(const Session&)=delete;
    Session& operator=(const Session&)=delete;
    ~Session() {detail::sink=std::move(previous_);}
  };

  inline void report(std::optional<double> fraction,std::string_view message={}) {
    if(fraction&&(!std::isfinite(*fraction)||*fraction<0||*fraction>1))
      throw std::invalid_argument("Startup progress must be between zero and one");
    if(message.contains('\0')||message.size()>1024)
      throw std::invalid_argument("Invalid startup status message");
    if(detail::sink)detail::sink({fraction,std::string(message)});
  }
  inline void reportProgress(double fraction,std::string_view message={}) {
    report(fraction,message);
  }
  inline void reportIndeterminate(std::string_view message={}) {
    report(std::nullopt,message);
  }
}
