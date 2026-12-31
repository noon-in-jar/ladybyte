#pragma once

#include <cstdint>

namespace ladybyte::ui::appkit_detail {
  // A native field editor can remain current during end-editing callbacks,
  // including reentrant application refresh. Block that exact pair until
  // a new editing session is confirmed or the current editor disappears.
  class FieldEditorPaintSession {
    public:
      using Identity=std::uintptr_t;
      void begin(Identity owner,Identity editor) {
        if(owner&&editor){endingOwner_=0;endingEditor_=0;}
      }
      void end(Identity owner,Identity editor) {
        if(owner&&editor){endingOwner_=owner;endingEditor_=editor;}
      }
      bool canPaint(Identity owner,Identity editor,bool confirmedOwner,bool enabled) {
        if(!editor||(confirmedOwner&&endingOwner_&&
          (endingOwner_!=owner||endingEditor_!=editor))) {
          endingOwner_=0;endingEditor_=0;
        }
        return owner&&editor&&confirmedOwner&&enabled&&
          !(owner==endingOwner_&&editor==endingEditor_);
      }
    private:
      Identity endingOwner_{},endingEditor_{};
  };

  // A stale release must not modify a different control's leased editor.
  constexpr bool ownsFieldEditorPaint(std::uintptr_t requestingOwner,std::uintptr_t leaseOwner) {
    return requestingOwner!=0&&requestingOwner==leaseOwner;
  }

  // Restore only the channels that still contain our value. AppKit may
  // already have reset a native color or changed other attributes.
  constexpr bool restoreFieldEditorPaint(bool owned,bool unchangedSinceApply) {
    return owned&&unchangedSinceApply;
  }
}
