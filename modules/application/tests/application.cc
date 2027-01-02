#include <ladybyte/application.h>
#include <ladybyte/ui/declarative.h>
#include <ladybyte/ui/navigation.h>
#include <ladybyte/ui/menu/menu_bar.h>
#include <ladybyte/application/splash.h>

#include "../src/host_media.h"
#include "../src/host_forced_palette.h"
#include "../src/host_forced_palette_sampler.h"
#include "../src/host_output.h"
#include "../src/host_display_mode.h"
#include "../../ui/portable/apple_media_accessibility.h"
#if defined(__linux__) && !defined(__ANDROID__)
#include "../src/host_media_portal.h"
#include "../src/host_media_x11.h"
#include "../src/host_output_x11.h"
// Optional ABI assertions when the desktop's generated XCB headers are
// already installed. No build dependency is introduced.
#if __has_include(<xcb/xinput.h>)
#include <xcb/xinput.h>
static_assert(sizeof(xcb_input_xi_query_device_cookie_t)==sizeof(ladybyte::application::detail::x11::Cookie));
static_assert(sizeof(xcb_input_xi_list_properties_cookie_t)==sizeof(ladybyte::application::detail::x11::Cookie));
static_assert(sizeof(xcb_intern_atom_cookie_t)==sizeof(ladybyte::application::detail::x11::Cookie));
static_assert(offsetof(xcb_intern_atom_reply_t,atom)==8);
static_assert(sizeof(xcb_input_xi_query_device_reply_t)==32 && offsetof(xcb_input_xi_query_device_reply_t,num_infos)==8);
static_assert(sizeof(xcb_input_xi_list_properties_reply_t)==32 && offsetof(xcb_input_xi_list_properties_reply_t,num_properties)==8);
static_assert(sizeof(xcb_input_xi_device_info_t)==12);
static_assert(offsetof(xcb_input_xi_device_info_t,deviceid)==0 && offsetof(xcb_input_xi_device_info_t,type)==2);
static_assert(offsetof(xcb_input_xi_device_info_t,attachment)==4 && offsetof(xcb_input_xi_device_info_t,num_classes)==6);
static_assert(offsetof(xcb_input_xi_device_info_t,name_len)==8 && offsetof(xcb_input_xi_device_info_t,enabled)==10);
static_assert(offsetof(xcb_input_device_class_t,len)==2 && offsetof(xcb_input_device_class_t,sourceid)==4);
static_assert(sizeof(xcb_input_valuator_class_t)==44 && offsetof(xcb_input_valuator_class_t,label)==8 && offsetof(xcb_input_valuator_class_t,mode)==40);
static_assert(sizeof(xcb_input_touch_class_t)==8 && offsetof(xcb_input_touch_class_t,mode)==6);
static_assert(sizeof(xcb_input_button_class_t)==8 && offsetof(xcb_input_button_class_t,num_buttons)==6);
static_assert(XCB_INPUT_DEVICE_TYPE_SLAVE_POINTER==3);
static_assert(XCB_INPUT_DEVICE_CLASS_TYPE_BUTTON==1 && XCB_INPUT_DEVICE_CLASS_TYPE_VALUATOR==2 && XCB_INPUT_DEVICE_CLASS_TYPE_TOUCH==8);
static_assert(XCB_INPUT_VALUATOR_MODE_RELATIVE==0 && XCB_INPUT_TOUCH_MODE_DIRECT==1);
#endif
#endif

#include <SDL3/SDL.h>

#include <catch2/catch_test_macros.hpp>
#include <cstdlib>
#include <stdexcept>
#include <thread>
using namespace ladybyte;

TEST_CASE("Host repaints on demand and routes window events") {
  REQUIRE(SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "dummy", SDL_HINT_OVERRIDE));
  application::Application app;
  auto created = app.createWindow();
  REQUIRE(created.has_value());
  auto& host = **created;
  auto button = std::make_unique<ui::Button>("Hello");
  auto* target = button.get();
  int clicks = 0;
  auto connection = target->clicked.subscribe<ui::Clicked>([&](auto&) {
    ++clicks;
    target->setText("سلام");
  });
  host.ui().setRoot(std::move(button));
  REQUIRE(host.renderIfNeeded().value());
  CHECK_FALSE(host.renderIfNeeded().value());
  auto id = static_cast<SDL_WindowID>(host.id().value);
  auto* window = SDL_GetWindowFromID(id);
  REQUIRE(SDL_SetWindowSize(window, 400, 250));
  SDL_Event event{};
  event.window.windowID = id;
  event.type = SDL_EVENT_WINDOW_RESIZED;
  REQUIRE(SDL_PushEvent(&event));
  event = {};
  event.button.windowID = id;
  event.button.button = SDL_BUTTON_LEFT;
  event.button.x = 20;
  event.button.y = 20;
  event.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
  REQUIRE(SDL_PushEvent(&event));
  event.type = SDL_EVENT_MOUSE_BUTTON_UP;
  REQUIRE(SDL_PushEvent(&event));
  event = {};
  event.type = SDL_EVENT_QUIT;
  REQUIRE(SDL_PushEvent(&event));
  REQUIRE(app.run().has_value());
  CHECK(clicks == 1);
  CHECK(host.ui().needsLayout());
  CHECK(host.renderIfNeeded().value());
  CHECK(target->bounds().width == 400);
  CHECK(host.ui().viewportMetrics().size == (ui::Size{400, 250}));
  CHECK(host.ui().viewportMetrics().safeArea == ui::Insets{});
  CHECK_FALSE(host.renderIfNeeded().value());
}

TEST_CASE("Shared native media sampling refreshes all windows without redundant OS reads") {
  using application::detail::ReducedMotionSampler;
  using namespace std::chrono_literals;
  ReducedMotionSampler sampler;
  ReducedMotionSampler::Clock::time_point now{};
  std::optional<bool> preference;
  int reads=0;
  auto reader=[&]{++reads;return preference;};
  ui::Context first,second;
  first.resize({800,600});second.resize({800,600});
  auto& a=first.createElement<ui::Panel>();a.setId("motion");
  auto& b=second.createElement<ui::Panel>();b.setId("motion");
  const auto css=R"CSS(
    #motion{width:13px}
    @media (prefers-reduced-motion:no-preference){#motion{width:27px}}
    @media (prefers-reduced-motion:reduce){#motion{width:39px}}
  )CSS";
  first.setStyleSheet(css);second.setStyleSheet(css);
  auto sync=[&](ui::Context& context,ReducedMotionSampler::Clock::time_point at){
    sampler.refresh(context,at,reader);
    context.layout();
  };
  sync(first,now);sync(second,now);
  CHECK(reads==1);CHECK(a.style().width==13.f);CHECK(b.style().width==13.f);
  preference=false;
  sync(first,now+999ms);sync(second,now+999ms);
  CHECK(reads==1);CHECK(a.style().width==13.f);
  sync(first,now+1s);CHECK(reads==2);CHECK(a.style().width==27.f);
  sync(second,now+1s);CHECK(reads==2);CHECK(b.style().width==27.f);
  sampler.refresh(first,now+1s+1ms,reader);CHECK_FALSE(first.needsLayout());
  preference=true;
  sync(first,now+2s);CHECK(reads==3);CHECK(a.style().width==39.f);
  // A hidden window returning to presentation receives the cached latest
  // preference even though it skipped the earlier host sample.
  CHECK(b.style().width==27.f);
  sync(second,now+2s+100ms);CHECK(reads==3);CHECK(b.style().width==39.f);
  preference.reset();
  sync(first,now+3s);sync(second,now+3s);
  CHECK(reads==4);CHECK(a.style().width==13.f);CHECK(b.style().width==13.f);
  sampler.reset();preference=false;
  sync(first,now+3s+1ms);CHECK(reads==5);CHECK(a.style().width==27.f);
}

TEST_CASE("Input capability classification preserves mixed and incomplete device facts") {
  using namespace application::detail;
  using P = css::MediaPointer;
  using Policy = PrimaryInputPolicy;
  const auto desktop = Policy::CursorFirst;
  const auto mobile = Policy::TouchFirst;

  CHECK(inputCapabilities({}, desktop) == css::MediaInputCapabilities{});
  auto mouse = inputCapabilities({.cursor=true}, desktop);
  CHECK(mouse.primaryPointer == P::Fine);
  CHECK(mouse.primaryHover == true);
  CHECK(mouse.anyFine == true);
  CHECK(mouse.anyHover == true);
  CHECK_FALSE(mouse.anyCoarse.has_value());
  auto touch = inputCapabilities({.cursor=false,.directTouch=true}, desktop);
  CHECK(touch.primaryPointer == P::Coarse);
  CHECK(touch.primaryHover == false);
  CHECK(touch.anyCoarse == true);
  CHECK_FALSE(touch.anyFine.has_value());
  CHECK_FALSE(touch.anyHover.has_value());
  auto partial = inputCapabilities({.directTouch=true}, desktop);
  CHECK(partial.anyCoarse == true);
  CHECK_FALSE(partial.primaryPointer.has_value());
  CHECK_FALSE(partial.primaryHover.has_value());
  auto mixed = inputCapabilities({.cursor=true,.directTouch=true}, desktop);
  CHECK(mixed.primaryPointer == P::Fine);
  CHECK(mixed.anyFine == true); CHECK(mixed.anyCoarse == true);
  CHECK(mixed.anyHover == true);
  mixed = inputCapabilities({.cursor=true,.directTouch=true}, mobile);
  CHECK(mixed.primaryPointer == P::Coarse);
  CHECK(mixed.primaryHover == false);
  CHECK(mixed.anyFine == true); CHECK(mixed.anyCoarse == true);
  CHECK(mixed.anyHover == true);
  auto empty = inputCapabilities({false,false,false,false,false}, desktop);
  CHECK(empty.primaryPointer == P::None);
  CHECK(empty.primaryHover == false);
  CHECK(empty.anyCoarse == false); CHECK(empty.anyFine == false); CHECK(empty.anyHover == false);
  CHECK(inputCapabilities({.cursor=false,.directTouch=false},desktop) == css::MediaInputCapabilities{});

  CHECK(realMouseId(42));
  CHECK_FALSE(realMouseId(0));
  CHECK_FALSE(realMouseId(SDL_TOUCH_MOUSEID));
  CHECK_FALSE(realMouseId(SDL_PEN_MOUSEID));
  CHECK(directTouchId(42,SDL_TOUCH_DEVICE_DIRECT));
  CHECK_FALSE(directTouchId(SDL_MOUSE_TOUCHID,SDL_TOUCH_DEVICE_DIRECT));
  CHECK_FALSE(directTouchId(SDL_PEN_TOUCHID,SDL_TOUCH_DEVICE_DIRECT));
  CHECK_FALSE(directTouchId(42,SDL_TOUCH_DEVICE_INDIRECT_ABSOLUTE));
  CHECK_FALSE(directTouchId(42,SDL_TOUCH_DEVICE_INDIRECT_RELATIVE));
}

TEST_CASE("Android source classification handles real enabled devices and independent capabilities") {
  using application::detail::AndroidDeviceFacts;
  using P=css::MediaPointer;
  using D=AndroidDeviceFacts;
  D phone;
  phone.observe(D::touchscreen,false,true);
  auto caps=phone.capabilities();
  CHECK(caps.primaryPointer==P::Coarse);CHECK(caps.primaryHover==false);
  CHECK(caps.anyCoarse==true);CHECK(caps.anyFine==false);CHECK(caps.anyHover==false);
  // Mouse emulation from disabled or virtual devices does not change it.
  phone.observe(D::mouse,true,true);phone.observe(D::mouse,false,false);
  CHECK(phone.capabilities()==caps);
  // Combined touchpad and mouse source, not a second direct screen.
  phone.observe(D::mouse|D::touchpad,false,true);
  caps=phone.capabilities();
  CHECK(caps.primaryPointer==P::Coarse);CHECK(caps.primaryHover==false);
  CHECK(caps.anyFine==true);CHECK(caps.anyHover==true);CHECK(caps.anyCoarse==true);
  D desktop;
  desktop.observe(D::mouse|D::touchpad,false,true);
  caps=desktop.capabilities();
  CHECK(caps.primaryPointer==P::Fine);CHECK(caps.primaryHover==true);
  CHECK(caps.anyCoarse==false);CHECK(caps.anyFine==true);
  D tablet;
  tablet.observe(D::touchscreen|D::stylus,false,true);
  caps=tablet.capabilities();
  CHECK(caps.primaryPointer==P::Coarse);
  CHECK(caps.anyCoarse==true);CHECK_FALSE(caps.anyFine.has_value());CHECK_FALSE(caps.anyHover.has_value());
  D drawingTablet;
  drawingTablet.observe(D::mouse|D::stylus,false,true);
  caps=drawingTablet.capabilities();
  CHECK_FALSE(caps.primaryPointer.has_value());
  CHECK_FALSE(caps.anyFine.has_value());CHECK_FALSE(caps.anyHover.has_value());
  D bluetooth;
  bluetooth.observe(D::bluetoothStylus,false,true);
  CHECK_FALSE(bluetooth.capabilities().anyFine.has_value());
  D keyboard;
  keyboard.observe(0x00000101,false,true);
  keyboard.observe(0x01000010|0x00000401,false,true);
  CHECK(keyboard.capabilities().primaryPointer==P::None);
  // A class bit alone is not a mouse or screen. Future source types
  // and a hotplug race in enumeration cannot prove an absent capability.
  D unknown;
  unknown.observe(D::pointerClass,false,true);
  CHECK_FALSE(unknown.capabilities().primaryPointer.has_value());
  CHECK_FALSE(unknown.capabilities().anyCoarse.has_value());
  D partial;
  partial.observe(D::mouse,false,true);partial.partial=true;
  caps=partial.capabilities();
  CHECK(caps.anyFine==true);CHECK(caps.anyHover==true);
  CHECK_FALSE(caps.anyCoarse.has_value());CHECK_FALSE(caps.primaryPointer.has_value());
  partial.observe(D::touchscreen,false,true);
  CHECK(partial.capabilities().primaryPointer==P::Coarse);
  D future;
  future.observe(D::touchscreen|0x10000000,false,true);
  CHECK_FALSE(future.capabilities().anyFine.has_value());
}

TEST_CASE("Windows input policy uses Raw Input and digitizer evidence rather than a mouse port") {
  using application::detail::WindowsDeviceFacts;
  using P=css::MediaPointer;
  using D=WindowsDeviceFacts;
  CHECK(D{}.capabilities()==css::MediaInputCapabilities{});
  auto mouse=D{.rawMouse=true,.touch=false,.pen=false}.capabilities();
  CHECK(mouse.primaryPointer==P::Fine);CHECK(mouse.primaryHover==true);
  CHECK(mouse.anyCoarse==false);CHECK(mouse.anyFine==true);CHECK(mouse.anyHover==true);
  auto slate=D{.rawMouse=false,.touch=true,.pen=false}.capabilities();
  CHECK(slate.primaryPointer==P::Coarse);CHECK(slate.primaryHover==false);
  CHECK(slate.anyCoarse==true);
  CHECK_FALSE(slate.anyFine.has_value()); // virtual port may expose a cursor
  CHECK_FALSE(slate.anyHover.has_value());
  auto mixed=D{.rawMouse=true,.touch=true,.pen=false}.capabilities();
  CHECK(mixed.primaryPointer==P::Fine);CHECK(mixed.anyCoarse==true);CHECK(mixed.anyFine==true);
  auto pad=D{.rawMouse=false,.touch=true,.pen=false,.precisionTouchpad=true}.capabilities();
  CHECK(pad.primaryPointer==P::Fine);CHECK(pad.anyCoarse==true);CHECK(pad.anyFine==true);
  auto pen=D{.rawMouse=false,.touch=false,.pen=true,.mouseMetricAbsent=true}.capabilities();
  CHECK_FALSE(pen.primaryPointer.has_value());CHECK_FALSE(pen.anyFine.has_value());
  CHECK_FALSE(pen.anyHover.has_value());
  auto remote=D{.rawMouse=false,.touch=true,.pen=false,.mouseMetricAbsent=true,.remoteSession=true}.capabilities();
  CHECK_FALSE(remote.primaryPointer.has_value());CHECK(remote.anyCoarse==true);
  CHECK_FALSE(remote.anyFine.has_value());
  auto remoteEmpty=D{.rawMouse=false,.touch=false,.pen=false,.mouseMetricAbsent=true,.remoteSession=true}.capabilities();
  CHECK(remoteEmpty==css::MediaInputCapabilities{});
  auto none=D{.rawMouse=false,.touch=false,.pen=false,.mouseMetricAbsent=true}.capabilities();
  CHECK(none.primaryPointer==P::None);CHECK(none.anyFine==false);CHECK(none.anyHover==false);
  auto failed=D{.touch=true,.pen=false}.capabilities();
  CHECK(failed.anyCoarse==true);CHECK_FALSE(failed.primaryPointer.has_value());
}

TEST_CASE("Native accessibility providers preserve independent and unknown host preferences") {
  using namespace application::detail;
  using C=css::MediaContrast;
  CHECK_FALSE(increasedContrast({}).has_value());
  CHECK(increasedContrast(false)==C::NoPreference);
  CHECK(increasedContrast(true)==C::More);
  CHECK(androidContrast(-1.f)==C::Less);
  CHECK(androidContrast(-0.2f)==C::Less);
  CHECK(androidContrast(-0.f)==C::NoPreference);
  CHECK(androidContrast(0.f)==C::NoPreference);
  CHECK(androidContrast(0.25f)==C::More);
  CHECK(androidContrast(1.f)==C::More);
  CHECK_FALSE(androidContrast(1.01f).has_value());
  CHECK_FALSE(androidContrast(-1.01f).has_value());
  CHECK_FALSE(androidContrast(std::numeric_limits<float>::quiet_NaN()).has_value());
  CHECK_FALSE(androidContrast(std::numeric_limits<float>::infinity()).has_value());
  CHECK_FALSE(androidContrast(-std::numeric_limits<float>::infinity()).has_value());
  auto unknown=windowsAccessibilityPreferences({},{});
  CHECK_FALSE(unknown.contrast.has_value());
  CHECK_FALSE(unknown.reducedTransparency.has_value());
  auto high=windowsAccessibilityPreferences(true,{});
  CHECK(high.contrast==C::More);
  CHECK_FALSE(high.reducedTransparency.has_value());
  auto effects=windowsAccessibilityPreferences({},true);
  CHECK_FALSE(effects.contrast.has_value());
  CHECK(effects.reducedTransparency==false);
  auto reduced=windowsAccessibilityPreferences(false,false);
  CHECK(reduced.contrast==C::NoPreference);
  CHECK(reduced.reducedTransparency==true);
  auto both=windowsAccessibilityPreferences(true,false);
  CHECK(both.contrast==C::More);
  CHECK(both.reducedTransparency==true);

  ui::Context context;
  context.resize({800,600});
  auto& panel=context.createElement<ui::Panel>();panel.setId("a11y");
  context.setStyleSheet(R"CSS(
    #a11y { width:13px }
    @media (prefers-contrast:less) { #a11y { width:23px } }
    @media (prefers-contrast:more) { #a11y { width:37px } }
    @media (prefers-contrast:no-preference) { #a11y { width:49px } }
    @media (prefers-contrast:custom) { #a11y { width:61px } }
    @media (prefers-reduced-transparency:reduce) { #a11y { padding:8px } }
  )CSS");
  context.setHostAccessibilityPreferences(both);context.layout();
  CHECK(panel.style().width==37.f);CHECK(panel.style().padding.left==8.f);
  css::MediaAccessibilityPreferences android;
  android.contrast=androidContrast(-0.5f);
  context.setHostAccessibilityPreferences(android);context.layout();
  CHECK(panel.style().width==23.f);CHECK(panel.style().padding.left==0.f);
  android.contrast=androidContrast(0.f);
  context.setHostAccessibilityPreferences(android);context.layout();
  CHECK(panel.style().width==49.f);
  context.setHostAccessibilityPreferences(unknown);context.layout();
  CHECK(panel.style().width==13.f);
}

TEST_CASE("Shared accessibility preference sampling refreshes all windows and preserves unknown facts") {
  using application::detail::AccessibilityPreferenceSampler;
  using ui::portable_detail::appleAccessibilityPreferences;
  using namespace std::chrono_literals;
  AccessibilityPreferenceSampler sampler;
  AccessibilityPreferenceSampler::Clock::time_point now{};
  std::optional<bool> contrast,transparency;
  int reads=0;
  auto reader=[&]{++reads;return appleAccessibilityPreferences(contrast,transparency);};
  ui::Context first,second;
  first.resize({800,600});second.resize({800,600});
  auto& a=first.createElement<ui::Panel>();a.setId("a11y");
  auto& b=second.createElement<ui::Panel>();b.setId("a11y");
  const auto sheet=R"CSS(
    #a11y{width:13px}
    @media (prefers-contrast:no-preference){#a11y{width:27px}}
    @media (prefers-contrast:more){#a11y{width:39px}}
    @media (prefers-reduced-transparency:reduce){#a11y{padding:8px}}
    @media (prefers-reduced-transparency:no-preference){#a11y{padding:3px}}
  )CSS";
  first.setStyleSheet(sheet);second.setStyleSheet(sheet);
  auto sync=[&](ui::Context& context,AccessibilityPreferenceSampler::Clock::time_point at){
    sampler.refresh(context,at,reader);context.layout();
  };
  sync(first,now);sync(second,now);
  CHECK(reads==1);CHECK(a.style().width==13.f);CHECK(b.style().width==13.f);
  contrast=false;transparency=false;
  sync(first,now+999ms);CHECK(reads==1);CHECK(a.style().width==13.f);
  sync(first,now+1s);sync(second,now+1s);CHECK(reads==2);
  CHECK(a.style().width==27.f);CHECK(b.style().width==27.f);CHECK(a.style().padding.left==3.f);
  sampler.refresh(first,now+1s+1ms,reader);CHECK_FALSE(first.needsLayout());
  contrast=true;
  sync(first,now+2s);CHECK(reads==3);CHECK(a.style().width==39.f);
  CHECK(b.style().width==27.f);
  sync(second,now+2s+100ms);CHECK(reads==3);CHECK(b.style().width==39.f);
  transparency=true;
  sync(first,now+3s);sync(second,now+3s);CHECK(reads==4);
  CHECK(a.style().padding.left==8.f);CHECK(b.style().padding.left==8.f);
  contrast.reset();
  sync(first,now+4s);sync(second,now+4s);CHECK(reads==5);
  CHECK(a.style().width==13.f);CHECK(b.style().width==13.f);CHECK(a.style().padding.left==8.f);
  transparency.reset();
  sync(first,now+5s);sync(second,now+5s);CHECK(reads==6);
  CHECK(a.style().padding.left==0.f);CHECK(b.style().padding.left==0.f);
  sampler.reset();contrast=true;
  sync(first,now+5s+1ms);CHECK(reads==7);CHECK(a.style().width==39.f);
}

TEST_CASE("Shared input capability sampling changes CSS at a fixed viewport across windows") {
  using namespace application::detail;
  using namespace std::chrono_literals;
  InputCapabilitySampler sampler;
  InputCapabilitySampler::Clock::time_point now{};
  PointerFacts facts;
  int reads=0;
  auto reader=[&]{++reads;return inputCapabilities(facts,PrimaryInputPolicy::CursorFirst);};
  ui::Context first,second;
  first.resize({800,600});second.resize({800,600});
  auto& a=first.createElement<ui::Panel>();a.setId("input");
  auto& b=second.createElement<ui::Panel>();b.setId("input");
  const auto sheet=R"CSS(
    #input{width:13px}
    @media (pointer:fine){#input{width:27px}}
    @media (pointer:coarse){#input{width:39px}}
    @media (any-pointer:fine) and (any-pointer:coarse){#input{width:51px}}
  )CSS";
  first.setStyleSheet(sheet);second.setStyleSheet(sheet);
  auto sync=[&](ui::Context& context,InputCapabilitySampler::Clock::time_point at){
    sampler.refresh(context,at,reader);context.layout();
  };
  sync(first,now);sync(second,now);
  CHECK(reads==1);CHECK(a.style().width==13.f);CHECK(b.style().width==13.f);
  facts.cursor=true;
  sync(first,now+999ms);CHECK(reads==1);CHECK(a.style().width==13.f);
  sync(first,now+1s);sync(second,now+1s);CHECK(reads==2);
  CHECK(a.style().width==27.f);CHECK(b.style().width==27.f);
  sampler.refresh(first,now+1s+1ms,reader);CHECK_FALSE(first.needsLayout());
  facts.directTouch=true;
  sync(first,now+2s);CHECK(reads==3);CHECK(a.style().width==51.f);
  CHECK(b.style().width==27.f);
  sync(second,now+2s+100ms);CHECK(reads==3);CHECK(b.style().width==51.f);
  facts.cursor=false;
  sync(first,now+3s);sync(second,now+3s);CHECK(reads==4);
  CHECK(a.style().width==39.f);CHECK(b.style().width==39.f);
  facts={};
  sync(first,now+4s);sync(second,now+4s);CHECK(reads==5);
  CHECK(a.style().width==13.f);CHECK(b.style().width==13.f);
  sampler.reset();facts.cursor=true;
  sync(first,now+4s+1ms);CHECK(reads==6);CHECK(a.style().width==27.f);
}

TEST_CASE("SDL dummy driver never invents a fine or coarse input device") {
  REQUIRE(SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER,"dummy",SDL_HINT_OVERRIDE));
  application::Application app;
  auto window=app.createWindow();REQUIRE(window);
  auto& host=**window;auto& context=host.ui();
  auto& panel=host.createElement<ui::Panel>();panel.setId("input");
  context.setStyleSheet(R"CSS(
    #input{width:13px}
    @media (pointer:fine){#input{width:27px}}
    @media (pointer:coarse){#input{width:39px}}
    @media (pointer:none){#input{width:51px}}
  )CSS");
  context.setHostInputCapabilities({.primaryPointer=css::MediaPointer::Fine});
  CHECK(panel.style().width==27.f);
  REQUIRE(host.renderIfNeeded().has_value());
  CHECK(panel.style().width==13.f);
}

#if defined(__linux__) && !defined(__ANDROID__)
TEST_CASE("XInput2 cursor evidence rejects master, direct touch, disabled and unbacked synthetic devices") {
  using namespace application::detail::x11;
  using Packet=std::vector<std::byte>;
  auto put=[]<class T>(Packet& bytes,std::size_t offset,T value){
    REQUIRE(offset+sizeof(T)<=bytes.size());
    std::memcpy(bytes.data()+offset,&value,sizeof(T));
  };
  constexpr Atom relX=71,relY=72,node=101;
  auto device=[&](Device id,std::uint16_t type,bool enabled,bool direct,
                  bool relative,bool buttons,Device classSource=0){
    Packet bytes(16);
    const auto source=classSource?classSource:id;
    put(bytes,0,id);put(bytes,2,type);put(bytes,4,Device{2});
    put(bytes,6,std::uint16_t{static_cast<std::uint16_t>(3+(direct?1:0))});
    put(bytes,8,std::uint16_t{3});put(bytes,10,static_cast<std::uint8_t>(enabled?1:0));
    // 12-byte device header + 3-byte name + alignment padding.
    auto button=bytes.size();bytes.resize(button+(buttons?16:8));
    put(bytes,button,std::uint16_t{1});put(bytes,button+2,static_cast<std::uint16_t>(buttons?4:2));
    put(bytes,button+4,source);put(bytes,button+6,static_cast<std::uint16_t>(buttons?1:0));
    for(auto axis:{relX,relY}){
      auto v=bytes.size();bytes.resize(v+44);
      put(bytes,v,std::uint16_t{2});put(bytes,v+2,std::uint16_t{11});
      put(bytes,v+4,source);put(bytes,v+8,axis);
      put(bytes,v+40,static_cast<std::uint8_t>(relative?0:1));
    }
    if(direct){
      const auto t=bytes.size();bytes.resize(t+8);
      put(bytes,t,std::uint16_t{8});put(bytes,t+2,std::uint16_t{2});
      put(bytes,t+4,source);put(bytes,t+6,std::uint8_t{1});
    }
    return bytes;
  };
  auto packet=[&](std::initializer_list<Packet> devices){
    Packet bytes(32);
    put(bytes,0,std::uint8_t{1});
    put(bytes,8,static_cast<std::uint16_t>(devices.size()));
    for(const auto& d:devices)bytes.insert(bytes.end(),d.begin(),d.end());
    put(bytes,4,static_cast<std::uint32_t>((bytes.size()-32)/4));
    return bytes;
  };
  auto sample=packet({
    device(3,1,true,false,true,true), // master pointer
    device(4,3,true,false,true,true), // physically backed candidate
    device(5,3,true,true,true,true),  // touchscreen emulating pointer
    device(6,3,false,false,true,true),
    device(7,3,true,false,false,true), // absolute tablet, no relative cursor
    device(8,3,true,false,true,false),
    device(9,5,true,false,true,true), // floating slave
    device(10,3,true,false,true,true,4), // another source's classes
    device(11,3,true,false,true,true) // XTEST-shaped slave; no Device Node
  });
  CHECK(cursorCandidates(sample,{relX,relY})==std::vector<Device>{4,11});
  CHECK(cursorCandidates(sample,{0,relY}).empty());
  CHECK(cursorCandidates(sample,{relX,relX}).empty());
  auto invalid=sample;invalid.pop_back();
  CHECK(cursorCandidates(invalid,{relX,relY}).empty());
  invalid=sample;put(invalid,32+16+2,std::uint16_t{0}); // zero class length
  CHECK(cursorCandidates(invalid,{relX,relY}).empty());
  auto props=[&](std::initializer_list<Atom> atoms){
    Packet bytes(32+4*atoms.size());
    put(bytes,0,std::uint8_t{1});
    put(bytes,4,static_cast<std::uint32_t>(atoms.size()));
    put(bytes,8,static_cast<std::uint16_t>(atoms.size()));
    std::size_t offset=32;
    for(auto atom:atoms){put(bytes,offset,atom);offset+=4;}
    return bytes;
  };
  CHECK(hasProperty(props({33,node,42}),node));
  CHECK_FALSE(hasProperty(props({33,42}),node)); // synthetic device
  CHECK_FALSE(hasProperty(props({}),node));
  CHECK_FALSE(hasProperty(props({node}),0));
  auto malformed=props({node});put(malformed,8,std::uint16_t{9});
  CHECK_FALSE(hasProperty(malformed,node));
  CHECK(localDisplay(":0.0"));CHECK(localDisplay("unix:1"));
  CHECK(localDisplay("unix/:1.0"));
  CHECK_FALSE(localDisplay("localhost:10.0"));
  CHECK_FALSE(localDisplay("remote.example:0"));
  CHECK_FALSE(localDisplay(""));
}

TEST_CASE("X11 RandR scan evidence validates wire geometry, modes, connectors and stable active output") {
  using namespace application::detail::x11;
  using namespace application::detail::x11::scan;
  using S=css::MediaScan;
  using Packet=std::vector<std::byte>;
  const auto put=[]<class T>(Packet& p,std::size_t at,T value){std::memcpy(p.data()+at,&value,sizeof value);};
  const auto packet=[&](std::size_t bytes){Packet p(bytes);put(p,0,std::uint8_t{1});put(p,4,std::uint32_t((bytes-32)/4));return p;};
  auto geometry=packet(32);put(geometry,8,Id{1});put(geometry,16,std::uint16_t{640});put(geometry,18,std::uint16_t{480});
  auto translated=packet(32);put(translated,1,std::uint8_t{1});put(translated,12,std::int16_t{30});put(translated,14,std::int16_t{40});
  auto attrs=packet(44);put(attrs,12,std::uint16_t{1});put(attrs,26,std::uint8_t{2});
  auto w=scan::window(geometry,translated,attrs);REQUIRE(w);CHECK((w->bounds==Rect{30,40,640,480}));CHECK(w->root==1);
  auto bad=attrs;put(bad,26,std::uint8_t{1});CHECK_FALSE(scan::window(geometry,translated,bad));
  bad=translated;put(bad,1,std::uint8_t{0});CHECK_FALSE(scan::window(geometry,bad,attrs));
  bad=geometry;put(bad,8,Id{0});CHECK_FALSE(scan::window(bad,translated,attrs));
  bad=geometry;put(bad,16,std::uint16_t{0});CHECK_FALSE(scan::window(bad,translated,attrs));
  auto resource=packet(32+8+8+64+8);put(resource,8,Stamp{22});put(resource,12,Stamp{23});
  put(resource,16,std::uint16_t{2});put(resource,18,std::uint16_t{2});put(resource,20,std::uint16_t{2});put(resource,22,std::uint16_t{8});
  put(resource,32,Id{11});put(resource,36,Id{12});put(resource,40,Id{21});put(resource,44,Id{22});
  for(int i=0;i<2;++i){const std::size_t at=48+32*i;
    put(resource,at,Id(31+i));put(resource,at+4,std::uint16_t{1920});put(resource,at+6,std::uint16_t{1080});
    put(resource,at+8,std::uint32_t{148500000});
    const std::array<std::uint16_t,7> timing{2000,2050,2200,0,1084,1089,1125};
    for(std::size_t j=0;j<timing.size();++j)put(resource,at+12+2*j,timing[j]);
    put(resource,at+26,std::uint16_t{4});put(resource,at+28,std::uint32_t(i?0x10:0));
  }
  auto r=resources(resource);REQUIRE(r);CHECK(r->config==23);CHECK(r->modes.size()==2);CHECK(r->modes[0].validTiming());CHECK(r->modes[1].flags==0x10);
  bad=resource;put(bad,36,Id{11});CHECK_FALSE(resources(bad));
  bad=resource;put(bad,80,Id{31});CHECK_FALSE(resources(bad));
  bad=resource;put(bad,74,std::uint16_t{3});CHECK_FALSE(resources(bad));
  bad=resource;bad.pop_back();CHECK_FALSE(resources(bad));
  auto crtcPacket=[&](Id mode,Id id,std::int16_t x){auto p=packet(40);put(p,8,Stamp{22});put(p,12,x);
    put(p,16,std::uint16_t{1920});put(p,18,std::uint16_t{1080});put(p,20,mode);put(p,24,std::uint16_t{1});
    put(p,28,std::uint16_t{1});put(p,30,std::uint16_t{1});put(p,32,id);put(p,36,id);return p;};
  auto c1=crtcPacket(31,21,0),c2=crtcPacket(32,22,1920);
  auto first=crtc(c1,11),second=crtc(c2,12);REQUIRE(first);REQUIRE(second);
  std::vector<Crtc> cs{*first,*second};const Rect screen{0,0,1920,1080};
  auto chosen=candidate(*r,cs,screen,*w);REQUIRE(chosen);CHECK(chosen->crtc==11);CHECK(chosen->mode.flags==0);
  auto spanning=*w;spanning.bounds.x=1800;CHECK_FALSE(candidate(*r,cs,screen,spanning));
  CHECK_FALSE(candidate(*r,cs,{1,0,1920,1080},*w));
  auto changed=cs;changed[1].bounds.x=100;CHECK_FALSE(candidate(*r,changed,screen,*w));
  changed=cs;changed[0].outputs.push_back(22);CHECK_FALSE(candidate(*r,changed,screen,*w));
  changed=cs;changed[1].outputs={21};CHECK_FALSE(candidate(*r,changed,screen,*w));
  changed=cs;changed[0].mode=99;CHECK_FALSE(candidate(*r,changed,screen,*w));
  changed=cs;changed[0].rotation=3;CHECK_FALSE(candidate(*r,changed,screen,*w));
  changed=cs;changed[0].rotation=2;CHECK_FALSE(candidate(*r,changed,screen,*w));
  auto invalid=*r;invalid.modes[0].clock=0;CHECK_FALSE(candidate(invalid,cs,screen,*w));
  bad=c1;put(bad,1,std::uint8_t{1});CHECK_FALSE(crtc(bad,11));
  bad=c1;put(bad,28,std::uint16_t{3});CHECK_FALSE(crtc(bad,11));
  auto transform=packet(96);for(std::size_t i:{0u,4u,8u}){put(transform,8+4*i,std::int32_t{65536});put(transform,48+4*i,std::int32_t{65536});}
  CHECK(fixedTransform(transform));bad=transform;put(bad,48,std::int32_t{32768});CHECK_FALSE(fixedTransform(bad));
  bad=transform;put(bad,8,std::int32_t{32768});CHECK_FALSE(fixedTransform(bad));
  bad=transform;put(bad,94,std::uint16_t{1});CHECK_FALSE(fixedTransform(bad));
  auto pan=packet(36);put(pan,8,Stamp{23});CHECK(fixedPanning(pan,screen)==Stamp{23});
  put(pan,16,std::uint16_t{1920});put(pan,18,std::uint16_t{1080});CHECK(fixedPanning(pan,screen)==Stamp{23});
  put(pan,16,std::uint16_t{2000});CHECK_FALSE(fixedPanning(pan,screen));
  bad=pan;put(bad,1,std::uint8_t{1});CHECK_FALSE(fixedPanning(bad,screen));
  auto op=packet(36+4+4+4);put(op,8,Stamp{22});put(op,12,Id{11});
  put(op,26,std::uint16_t{1});put(op,28,std::uint16_t{1});put(op,30,std::uint16_t{1});put(op,34,std::uint16_t{3});
  put(op,36,Id{11});put(op,40,Id{31});auto o=output(op,21);REQUIRE(o);CHECK(o->crtc==11);CHECK(o->modes==std::vector<Id>{31});
  bad=op;put(bad,24,std::uint8_t{1});CHECK_FALSE(output(bad,21));
  bad=op;put(bad,36,Id{12});CHECK_FALSE(output(bad,21));
  bad=op;put(bad,34,std::uint16_t{9});CHECK_FALSE(output(bad,21));
  auto ed=packet(160);put(ed,1,std::uint8_t{8});put(ed,8,Id{19});put(ed,16,Id{128});
  for(std::size_t i=1;i<7;++i)ed[32+i]=std::byte{255};ed.back()=std::byte{6};
  auto evidence=edid(ed);REQUIRE(evidence);CHECK(evidence->size()==128);
  bad=ed;bad[50]=std::byte{1};CHECK_FALSE(edid(bad));
  bad=ed;put(bad,12,Id{128});CHECK_FALSE(edid(bad));
  bad=ed;put(bad,1,std::uint8_t{16});CHECK_FALSE(edid(bad));
  bad=ed;bad[158]=std::byte{1};CHECK_FALSE(edid(bad));
  Snapshot a{*w,screen,*r,cs,*chosen,*o,*evidence,{23,23}};
  CHECK(stableScan(a,a)==S::Progressive);auto b=a;b.selected.mode.flags=0x10;CHECK_FALSE(stableScan(b,b));
  b.resources.modes[0].flags=0x10;CHECK(stableScan(b,b)==S::Interlace);
  CHECK_FALSE(stableScan(a,b));CHECK_FALSE(stableScan(a,{}));
  b=a;b.resources.config++;CHECK_FALSE(stableScan(a,b));b=a;b.window.bounds.x++;CHECK_FALSE(stableScan(a,b));
  b=a;b.output.time++;CHECK_FALSE(stableScan(a,b));b=a;b.edid[10]=std::byte{1};CHECK_FALSE(stableScan(a,b));
  b=a;b.output.crtc=12;CHECK_FALSE(stableScan(b,b));b=a;b.output.modes={32};CHECK_FALSE(stableScan(b,b));
  b=a;b.edid.clear();CHECK_FALSE(stableScan(b,b));b=a;b.panning.pop_back();CHECK_FALSE(stableScan(b,b));
}

TEST_CASE("Optional RandR runtime resolves checked request symbols without probing absent screens") {
  application::detail::x11::scan::ScanApi api;
  if(!api.available())SKIP("Optional X11/RandR runtime missing");
  CHECK(api.available());CHECK_FALSE(api.snapshot(nullptr,1,{0,0,640,480}));
  CHECK_FALSE(application::detail::x11::scan::current(nullptr,1));
}

TEST_CASE("Optional XInput2 runtime resolves real checked XCB request symbols") {
  application::detail::x11::Api api;
  if(!api.available()) SKIP("Optional X11/XCB input runtime missing");
  CHECK(api.available());
  // Native display negotiation cannot be tested with dummy video, and an
  // absent display must not cause a network request or invent a cursor.
  CHECK_FALSE(api.cursor(nullptr));
}

TEST_CASE("Linux portal contrast and reduced-motion decoding uses the documented real GVariant types") {
  using application::detail::portal::Gio;
  using application::detail::portal::Variant;
  std::unique_ptr<Gio> api;
  try {api=std::make_unique<Gio>();}
  catch(const std::runtime_error&) {SKIP("Optional system GIO runtime unavailable");}
  auto decode=[&](Variant* reply,bool legacy=false){
    std::unique_ptr<Variant,decltype(api->unrefVariant)> guard(reply,api->unrefVariant);
    return api->decode(reply,legacy);
  };
  CHECK(decode(api->makeVariant("(v)",api->makeVariant("u",0u)))==std::optional<bool>{false});
  CHECK(decode(api->makeVariant("(v)",api->makeVariant("u",1u)))==std::optional<bool>{true});
  CHECK(decode(api->makeVariant("(v)",api->makeVariant("u",77u)))==std::optional<bool>{false});
  CHECK(decode(api->makeVariant("(v)",api->makeVariant("v",api->makeVariant("u",1u))),true)==std::optional<bool>{true});
  CHECK_FALSE(decode(api->makeVariant("(v)",api->makeVariant("v",api->makeVariant("u",1u)))).has_value());
  CHECK_FALSE(decode(api->makeVariant("(v)",api->makeVariant("s","1"))).has_value());
  CHECK_FALSE(decode(api->makeVariant("(u)",1u)).has_value());
  CHECK_FALSE(api->decode(nullptr,false).has_value());
  using C=css::MediaContrast;
  using application::detail::increasedContrast;
  CHECK(increasedContrast(decode(api->makeVariant("(v)",api->makeVariant("u",1u))))==C::More);
  CHECK(increasedContrast(decode(api->makeVariant("(v)",api->makeVariant("u",0u))))==C::NoPreference);
  CHECK(increasedContrast(decode(api->makeVariant("(v)",api->makeVariant("u",77u))))==C::NoPreference);
  CHECK(increasedContrast(decode(api->makeVariant("(v)",api->makeVariant("v",api->makeVariant("u",1u))),true))==C::More);
  CHECK_FALSE(increasedContrast(decode(api->makeVariant("(v)",api->makeVariant("s","1")))).has_value());
}

TEST_CASE("SDL headless host keeps unavailable accessibility preferences unknown") {
  const auto* address=std::getenv("DBUS_SESSION_BUS_ADDRESS");
  if(address&&*address)SKIP("This check requires a headless process without a session bus");
  REQUIRE(SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER,"dummy",SDL_HINT_OVERRIDE));
  application::Application app;
  auto window=app.createWindow();REQUIRE(window);
  auto& host=**window;auto& context=host.ui();
  auto& panel=host.createElement<ui::Panel>();panel.setId("motion");
  context.setStyleSheet(R"CSS(
    #motion{width:13px}
    @media (prefers-reduced-motion:no-preference){#motion{width:27px}}
    @media (prefers-reduced-motion:reduce){#motion{width:39px}}
    @media (prefers-contrast:more){#motion{padding:9px}}
    @media (prefers-contrast:no-preference){#motion{padding:3px}}
    @media (prefers-reduced-transparency:reduce){#motion{height:45px}}
    @media (prefers-reduced-transparency:no-preference){#motion{height:25px}}
  )CSS");
  context.setHostReducedMotion(true);CHECK(panel.style().width==39.f);
  context.setHostAccessibilityPreferences({css::MediaContrast::More,true});
  CHECK(panel.style().padding.left==9.f);CHECK(panel.style().height==45.f);
  REQUIRE(host.renderIfNeeded().has_value());
  CHECK(panel.style().width==13.f);
  CHECK(panel.style().padding.left==0.f);
  CHECK(panel.style().height!=25.f);CHECK(panel.style().height!=45.f);
}
#endif

TEST_CASE("Idle loop wakes for a scheduled callback and closes the last window") {
  REQUIRE(SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "dummy", SDL_HINT_OVERRIDE));
  application::Application app;
  auto created = app.createWindow();
  REQUIRE(created.has_value());
  bool fired = false;
  app.scheduleAfter(std::chrono::milliseconds(25), [&] {
    fired = true;
    SDL_Event event{};
    event.window.windowID = static_cast<SDL_WindowID>((*created)->id().value);
    event.type = SDL_EVENT_WINDOW_CLOSE_REQUESTED;
    REQUIRE(SDL_PushEvent(&event));
  });
  REQUIRE(app.run().has_value());
  CHECK(fired);
}

TEST_CASE("Window host forwards menu modifiers without lock keys") {
  REQUIRE(SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "dummy", SDL_HINT_OVERRIDE));
  application::Application app;
  auto created = app.createWindow();
  REQUIRE(created.has_value());
  auto& root = (*created)->createElement<ui::Panel>();
  auto& bar = root.createElement<ui::MenuBar>();
  auto& item = bar.addMenu("File").addItem("Open");
  item.setShortcut(ui::Shortcut{'o', {.ctrl = true, .shift = true}});
  int count = 0;
  auto connection = item.invoked.subscribe<ui::MenuInvoked>([&](auto&) {
    ++count;
  });
  REQUIRE(bar.parent() == &root);
  SDL_Event event{};
  event.type = SDL_EVENT_KEY_DOWN;
  event.key.windowID = static_cast<SDL_WindowID>((*created)->id().value);
  event.key.key = SDLK_O;
  event.key.mod = SDL_KMOD_RCTRL | SDL_KMOD_LSHIFT | SDL_KMOD_CAPS;
  REQUIRE(SDL_PushEvent(&event));
  event.type = SDL_EVENT_QUIT;
  REQUIRE(SDL_PushEvent(&event));
  REQUIRE(app.run().has_value());
  CHECK(count == 1);
}

TEST_CASE("Native child creation reports unsupported drivers and rejects foreign parents") {
  REQUIRE(SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "dummy", SDL_HINT_OVERRIDE));
  application::Application app;
  auto parent = app.createWindow();
  REQUIRE(parent);
  application::Application other;
  CHECK_FALSE(other.createChildWindow(**parent, ui::OverlayKind::Popup));
  auto modal = app.createChildWindow(**parent, ui::OverlayKind::Modal);
  if (modal) {
    auto* window = SDL_GetWindowFromID(static_cast<SDL_WindowID>((*modal)->id().value));
    REQUIRE(window);
    CHECK((SDL_GetWindowFlags(window) & SDL_WINDOW_MODAL) != 0);
  } else {
    CHECK_FALSE(modal.error().empty());
  }
  auto popup = app.createChildWindow(**parent, ui::OverlayKind::Popup);
  if (popup) {
    auto* window = SDL_GetWindowFromID(static_cast<SDL_WindowID>((*popup)->id().value));
    REQUIRE(window);
    CHECK((SDL_GetWindowFlags(window) & SDL_WINDOW_POPUP_MENU) != 0);
  } else {
    CHECK_FALSE(popup.error().empty());
  }
  (*parent)->requestClose();
  REQUIRE(app.run());
}

TEST_CASE("Native popup and modal rendering on a desktop driver", "[.desktop]") {
  application::Application app;
  auto parent = app.createWindow();
  REQUIRE(parent);
  for (auto kind : {ui::OverlayKind::Modal, ui::OverlayKind::Popup}) {
    auto child = app.createChildWindow(**parent, kind, {.width = 120, .height = 80});
    if (!child) {
      FAIL(child.error());
    }
    auto* native = SDL_GetWindowFromID(static_cast<SDL_WindowID>((*child)->id().value));
    REQUIRE(native);
    REQUIRE(SDL_GetWindowParent(native)
      == SDL_GetWindowFromID(static_cast<SDL_WindowID>((*parent)->id().value)));
    CHECK((SDL_GetWindowFlags(native)
            & (kind == ui::OverlayKind::Modal ? SDL_WINDOW_MODAL : SDL_WINDOW_POPUP_MENU))
      != 0);
    (*child)->createElement<ui::Label>("Child");
    CHECK((*child)->renderIfNeeded().has_value());
    (*child)->requestClose();
  }
  (*parent)->requestClose();
  REQUIRE(app.run());
}

TEST_CASE("Host forwards fractional wheel input to the element under the pointer") {
  REQUIRE(SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "dummy", SDL_HINT_OVERRIDE));
  application::Application app;
  auto window = app.createWindow({.width = 200, .height = 100});
  REQUIRE(window);
  auto& root = (*window)->createElement<ui::Panel>();
  root.setScrollable(true);
  root.createElement<ui::Label>("Tall").setCss("height: 500px");
  SDL_Event event{};
  event.type = SDL_EVENT_MOUSE_WHEEL;
  event.wheel.windowID = static_cast<SDL_WindowID>((*window)->id().value);
  event.wheel.mouse_x = 20;
  event.wheel.mouse_y = 20;
  event.wheel.y = -0.5f;
  REQUIRE(SDL_PushEvent(&event));
  event.type = SDL_EVENT_QUIT;
  REQUIRE(SDL_PushEvent(&event));
  REQUIRE(app.run());
  CHECK(root.scrollOffset().y == 18);
}

TEST_CASE("A clean window processes reactive work before the redraw check") {
  using namespace ui::declarative;
  REQUIRE(SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "dummy", SDL_HINT_OVERRIDE));
  application::Application app;
  auto created = app.createWindow();
  REQUIRE(created);
  auto& host = **created;
  State<int> value(1);
  ElementRef<ui::Label> label;
  setContent(host.ui(), Label().ref(label).bindText(value, [](int n) {
    return std::to_string(n);
  }));
  REQUIRE(host.renderIfNeeded().value());
  CHECK_FALSE(host.renderIfNeeded().value());
  value.set(2);
  CHECK(host.renderIfNeeded().value());
  CHECK(label.get()->text() == "2");
}

TEST_CASE("Desktop host starts text input for an editable focus and routes SDL commits") {
  REQUIRE(SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "dummy", SDL_HINT_OVERRIDE));
  application::Application app;
  auto created = app.createWindow();
  REQUIRE(created);
  auto& host = **created;
  auto& input = host.createElement<ui::TextInput>();
  REQUIRE(input.requestFocus());
  REQUIRE(host.renderIfNeeded().value());
  auto id = static_cast<SDL_WindowID>(host.id().value);
  auto* window = SDL_GetWindowFromID(id);
  REQUIRE(window);
  CHECK(SDL_TextInputActive(window));
  SDL_Event event{};
  event.type = SDL_EVENT_TEXT_INPUT;
  event.text.windowID = id;
  event.text.text = "سلام";
  REQUIRE(SDL_PushEvent(&event));
  event = {};
  event.type = SDL_EVENT_QUIT;
  REQUIRE(SDL_PushEvent(&event));
  REQUIRE(app.run());
  CHECK(input.value() == "سلام");
  input.setReadOnly(true);
  REQUIRE(host.renderIfNeeded().value());
  CHECK_FALSE(SDL_TextInputActive(window));
}

TEST_CASE("Window host shares text with the platform clipboard") {
  REQUIRE(SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "dummy", SDL_HINT_OVERRIDE));
  application::Application app;
  auto window = app.createWindow();
  REQUIRE(window);
  auto& context = (*window)->ui();
  REQUIRE(context.writeClipboard("from UI"));
  CHECK(platform::clipboard::readText().value() == "from UI");
  REQUIRE(platform::clipboard::writeText("from platform"));
  CHECK(context.readClipboard() == "from platform");
  REQUIRE(platform::clipboard::writeData("application/x-ladybyte", {1}));
  CHECK(context.readClipboard().empty());
}

TEST_CASE("Gamepad navigation maps button presses and repeats held axes after a delay") {
  application::GamepadNavigation pad;
  auto now = application::GamepadNavigation::Clock::time_point{};
  ui::Context context;
  context.resize({200, 200});
  auto& group = context.createElement<ui::FocusScope>();
  group.setContain(true);
  auto& a = group.createElement<ui::Button>("a");
  auto& b = group.createElement<ui::Button>("b");
  context.focusManager().setDirectionalNavigation(true);
  REQUIRE(a.requestFocus());
  platform::GamepadAxisMotionEvent axis;
  axis.axis = SDL_GAMEPAD_AXIS_LEFTY;
  axis.value = 300;
  CHECK_FALSE(pad.input(context, axis, now));
  axis.value = 30000;
  CHECK(pad.input(context, axis, now));
  CHECK(b.isFocused());
  CHECK_FALSE(pad.tick(context, now));
  CHECK(pad.tick(context, now + pad.delay));
  CHECK(a.isFocused());
  axis.value = 0;
  pad.input(context, axis, now);
  CHECK_FALSE(pad.tick(context, now + pad.delay * 2));
  platform::GamepadButtonDownEvent press;
  press.button = SDL_GAMEPAD_BUTTON_DPAD_DOWN;
  CHECK(pad.input(context, press, now));
  CHECK(b.isFocused());
  int clicks = 0;
  auto listener = b.clicked.subscribe<ui::Clicked>([&](auto&) { ++clicks; });
  press.button = SDL_GAMEPAD_BUTTON_SOUTH;
  CHECK(pad.input(context, press, now));
  CHECK(clicks == 1);
}

TEST_CASE("Application lifecycle preserves hosts until explicit shutdown") {
  using namespace application;
  REQUIRE(SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "dummy", SDL_HINT_OVERRIDE));
  Application app;
  std::string order;
  SDL_WindowID id{};
  auto pending = std::make_shared<int>();
  auto initialized = app.lifecycle.subscribe<Initialized>([&](auto&) {
    CHECK(app.isInitialized());
    CHECK_FALSE(app.shutdown());
    order += 'I';
  });
  auto startup = app.lifecycle.subscribe<Startup>([&](auto&) {
    order += 'S';
    CHECK_FALSE(app.run());
    auto host = app.createWindow();
    REQUIRE(host);
    id = static_cast<SDL_WindowID>((*host)->id().value);
  });
  auto quit = app.lifecycle.subscribe<QuitRequested>([&](auto&) {
    order += 'Q';
    CHECK(app.quitRequested());
    app.requestQuit();
  });
  auto shutdown = app.lifecycle.subscribe<Shutdown>([&](auto&) {
    order += 'D';
    CHECK_FALSE(app.isInitialized());
    CHECK_FALSE(SDL_GetWindowFromID(id));
    CHECK(pending.use_count() == 1);
    CHECK_FALSE(app.createWindow());
  });

  REQUIRE(app.initialize());
  REQUIRE(app.initialize());
  app.scheduleAfter({}, [&] {
    CHECK_FALSE(app.shutdown());
    app.requestQuit();
    app.requestQuit();
  });
  app.scheduleAfter({}, [pending] { FAIL("Timer ran after quit"); });
  REQUIRE(app.run());
  CHECK(order == "ISQ");
  CHECK_FALSE(app.quitRequested());
  CHECK(SDL_GetWindowFromID(id));
  REQUIRE(app.shutdown());
  REQUIRE(app.shutdown());
  CHECK(order == "ISQD");
  REQUIRE(app.initialize());
  CHECK(order == "ISQDI");
}

TEST_CASE("Quit before startup is consumed once and SDL quit uses the same event") {
  using namespace application;
  REQUIRE(SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "dummy", SDL_HINT_OVERRIDE));
  Application app;
  REQUIRE(app.run());
  CHECK_FALSE(app.isInitialized());
  int starts = 0, quits = 0;
  auto startup = app.lifecycle.subscribe<Startup>([&](auto&) { ++starts; });
  auto quit = app.lifecycle.subscribe<QuitRequested>([&](auto&) { ++quits; });
  app.requestQuit();
  REQUIRE(app.createWindow());
  REQUIRE(app.run());
  CHECK(starts == 0);
  SDL_Event event{};
  event.type = SDL_EVENT_QUIT;
  REQUIRE(SDL_PushEvent(&event));
  REQUIRE(app.run());
  CHECK(starts == 1);
  CHECK(quits == 2);
}

TEST_CASE("Application recovers from initialization and callback failures") {
  using namespace application;
  Application app;
  int count = 0;
  auto initialized = app.lifecycle.subscribe<Initialized>([&](auto&) { ++count; });
  REQUIRE(SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "missing-driver", SDL_HINT_OVERRIDE));
  auto result = app.initialize();
  REQUIRE_FALSE(result);
  CHECK_FALSE(result.error().empty());
  CHECK_FALSE(app.isInitialized());
  CHECK(count == 0);
  REQUIRE(SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "dummy", SDL_HINT_OVERRIDE));
  REQUIRE(app.initialize());
  CHECK(count == 1);
  auto startup = app.lifecycle.subscribe<Startup>([&](auto&) {
    app.requestQuit();
    throw std::runtime_error("startup failed");
  });
  CHECK_THROWS_AS(app.run(), std::runtime_error);
  CHECK_FALSE(app.quitRequested());
  REQUIRE(app.shutdown());
}

TEST_CASE("Application destruction cancels timers and releases windows silently") {
  REQUIRE(SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "dummy", SDL_HINT_OVERRIDE));
  auto pending = std::make_shared<int>();
  SDL_WindowID id{};
  core::EventConnection connection;
  {
    application::Application app;
    connection = app.lifecycle.subscribe<application::Shutdown>([](auto&) {
      FAIL("Destruction must not invoke application callbacks");
    });
    auto host = app.createWindow();
    REQUIRE(host);
    id = static_cast<SDL_WindowID>((*host)->id().value);
    app.scheduleAfter({}, [pending] { FAIL("Unexpected timer"); });
  }
  CHECK(pending.use_count() == 1);
  CHECK_FALSE(SDL_GetWindowFromID(id));
}

TEST_CASE("Application tracks focused hosts and snapshots across deferred closure") {
  REQUIRE(SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "dummy", SDL_HINT_OVERRIDE));
  application::Application app;
  CHECK(app.windowIds().empty());
  CHECK_FALSE(app.requestClose({}));
  CHECK_FALSE(app.activeWindow());
  auto first = app.createWindow();
  auto second = app.createWindow();
  REQUIRE(first);
  REQUIRE(second);
  auto a = (*first)->id();
  auto b = (*second)->id();
  auto snapshot = app.windowIds();
  CHECK(snapshot == std::vector<platform::WindowId>{a, b});
  const auto& view = app;
  CHECK(view.getWindow(a) == *first);
  auto push = [](platform::WindowId id, SDL_EventType type) {
    SDL_Event event{};
    event.type = type;
    event.window.windowID = static_cast<SDL_WindowID>(id.value);
    REQUIRE(SDL_PushEvent(&event));
  };
  push(a, SDL_EVENT_WINDOW_FOCUS_GAINED);
  push(b, SDL_EVENT_WINDOW_FOCUS_GAINED);
  push(a, SDL_EVENT_WINDOW_FOCUS_LOST);
  app.scheduleAfter({}, [&] {
    CHECK(view.activeWindow() == *second);
    REQUIRE(app.requestClose(b));
    CHECK(app.windowCount() == 2);
    app.scheduleAfter({}, [&] {
      app.requestQuit();
    });
  });
  REQUIRE(app.run());
  CHECK_FALSE(app.getWindow(b));
  CHECK_FALSE(app.requestClose(b));
  CHECK_FALSE(app.activeWindow());
  CHECK(snapshot.size() == 2);
  CHECK(app.windowCount() == 1);
  push(a, SDL_EVENT_WINDOW_FOCUS_GAINED);
  push(a, SDL_EVENT_WINDOW_HIDDEN);
  app.scheduleAfter({}, [&] {
    CHECK_FALSE(app.activeWindow());
    app.requestClose(a);
  });
  REQUIRE(app.run());
  CHECK(app.windowIds().empty());
}

TEST_CASE("An unsaved document can veto a close and retry after saving") {
  REQUIRE(SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "dummy", SDL_HINT_OVERRIDE));
  application::Application app;
  auto parent = app.createWindow();
  REQUIRE(parent);
  auto id = (*parent)->id();
  auto document = id;
  SECTION("native last window request") {
    SDL_Event event{};
    event.type = SDL_EVENT_WINDOW_CLOSE_REQUESTED;
    event.window.windowID = static_cast<SDL_WindowID>(id.value);
    REQUIRE(SDL_PushEvent(&event));
  }
  SECTION("duplicate host and application requests") {
    (*parent)->requestClose();
    REQUIRE(app.requestClose(id));
  }
  SECTION("parent with unsaved child") {
    auto child = app.createWindow({.parent = id});
    REQUIRE(child);
    document = (*child)->id();
    REQUIRE(app.requestClose(id));
  }
  int attempts = 0;
  auto guard = app.lifecycle.subscribe<application::WindowClosing>([&](const auto& event) {
    if (event.windowId == document && ++attempts == 1) {
      event.cancel();
      app.scheduleAfter({}, [&] {
        CHECK(attempts == 1);
        CHECK(app.getWindow(document));
        REQUIRE(app.requestClose(id));
      });
    }
  });
  app.scheduleAfter(std::chrono::seconds(1), [&] {
    app.requestQuit();
  });
  REQUIRE(app.run());
  CHECK(attempts == 2);
  CHECK(app.windowCount() == 0);
}

TEST_CASE("Close listeners can open windows and exceptions preserve the requested host") {
  REQUIRE(SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "dummy", SDL_HINT_OVERRIDE));
  application::Application app;
  auto first = app.createWindow();
  REQUIRE(first);
  auto id = (*first)->id();
  auto guard = app.lifecycle.subscribe<application::WindowClosing>([&](const auto&) {
    REQUIRE(app.createWindow());
    throw std::runtime_error("save failed");
  });
  REQUIRE(app.requestClose(id));
  CHECK_THROWS_AS(app.run(), std::runtime_error);
  CHECK(app.getWindow(id) == *first);
  CHECK(app.windowCount() == 2);
  guard.disconnect();
  for (auto live : app.windowIds()) {
    REQUIRE(app.requestClose(live));
  }
  REQUIRE(app.run());
  CHECK(app.windowIds().empty());
}

TEST_CASE("Event loop rejects invalid work and resumes pending tasks across runs") {
  using namespace std::chrono_literals;
  REQUIRE(SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "dummy", SDL_HINT_OVERRIDE));
  application::Application app;
  auto& loop = app.eventLoop();
  CHECK_FALSE(loop.post({}));
  CHECK_FALSE(loop.scheduleEvery(0ms, [] {}));
  CHECK_FALSE(loop.scheduleEvery(-1ms, [] {}));
  CHECK_FALSE(loop.cancel(0));
  auto far = loop.scheduleAfter(application::EventLoop::Duration::max(), [] { FAIL("Overflow"); });
  CHECK(loop.cancel(far));
  CHECK_FALSE(loop.cancel(far));
  auto skipped = loop.post([] { FAIL("Cancelled"); });
  REQUIRE(loop.cancel(skipped));
  std::string order;
  loop.scheduleAfter(-1ms, [&] {
    order += 'A';
    throw std::runtime_error("task");
  });
  loop.post([&] {
    order += 'B';
    app.requestQuit();
  });
  REQUIRE(app.createWindow());
  REQUIRE_THROWS_AS(app.run(), std::runtime_error);
  CHECK(order == "A");
  REQUIRE(app.run());
  CHECK(order == "AB");
  REQUIRE(app.shutdown());
  CHECK_FALSE(loop.post([] {}));
  REQUIRE(app.createWindow());
  REQUIRE(loop.post([&] { app.requestQuit(); }));
  REQUIRE(app.run());
}

TEST_CASE("Repeating tasks cancel themselves and preserve mutable state") {
  using namespace std::chrono_literals;
  REQUIRE(SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "dummy", SDL_HINT_OVERRIDE));
  application::Application app;
  REQUIRE(app.createWindow());
  auto& loop = app.eventLoop();
  int calls = 0;
  application::EventLoop::TaskId id{};
  auto start = std::chrono::steady_clock::now();
  id = loop.scheduleEvery(5ms, [&, count = 0]() mutable {
    calls = ++count;
    if (calls == 3) {
      CHECK(loop.cancel(id));
      loop.scheduleAfter(15ms, [&] { app.requestQuit(); });
    }
  });
  loop.scheduleAfter(2s, [] { FAIL("Repeat stalled"); });
  REQUIRE(app.run());
  CHECK(std::chrono::steady_clock::now() - start >= 30ms);
  CHECK(calls == 3);
  CHECK_FALSE(loop.cancel(id));
}

TEST_CASE("Worker submissions wake SDL and run on the UI thread") {
  using namespace std::chrono_literals;
  REQUIRE(SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "dummy", SDL_HINT_OVERRIDE));
  application::Application app;
  REQUIRE(app.createWindow());
  auto& loop = app.eventLoop();
  auto uiThread = std::this_thread::get_id();
  int calls = 0;
  auto skipped = loop.scheduleAfter(1s, [] { FAIL("Worker cancellation failed"); });
  loop.scheduleAfter(2s, [] { FAIL("Lost submission"); });
  std::vector<std::jthread> workers;
  for (int i = 0; i < 4; ++i) {
    workers.emplace_back([&, i] {
      std::this_thread::sleep_for(30ms);
      if (!i) {
        loop.cancel(skipped);
      }
      for (int j = 0; j < 50; ++j) {
        loop.post([&] {
          CHECK(std::this_thread::get_id() == uiThread);
          if (++calls == 200) {
            app.requestQuit();
          }
        });
      }
    });
  }
  REQUIRE(app.run());
  CHECK(calls == 200);
  CHECK_FALSE(loop.cancel(skipped));
}

TEST_CASE("Window and element guards expire before deferred work runs") {
  using namespace std::chrono_literals;
  REQUIRE(SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "dummy", SDL_HINT_OVERRIDE));
  application::Application app;
  auto first = app.createWindow();
  REQUIRE(first);
  REQUIRE(app.createWindow());
  auto& loop = app.eventLoop();
  auto element = std::make_unique<ui::Panel>();
  auto owner = element->lifetime();
  REQUIRE(loop.post([] { FAIL("Destroyed element"); }, owner));
  element.reset();
  CHECK_FALSE(loop.post([] {}, owner));
  auto guard = (*first)->lifetime();
  loop.post([&] {
    (*first)->requestClose();
    (*first)->ui().schedule({}, [] { FAIL("Destroyed host"); });
    loop.post([] { FAIL("Expired window"); }, guard);
    loop.post([&] { app.requestQuit(); });
  });
  REQUIRE(app.run());
  CHECK(guard.expired());
}

TEST_CASE("Shutdown discards concurrent work and rejects submissions until reinitialization") {
  application::Application app;
  REQUIRE(SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "dummy", SDL_HINT_OVERRIDE));
  REQUIRE(app.initialize());
  auto& loop = app.eventLoop();
  auto token = std::make_shared<int>();
  auto connection = app.lifecycle.subscribe<application::Shutdown>([&](auto&) {
    CHECK_FALSE(loop.post([] {}));
  });
  std::jthread worker([&] {
    for (int i = 0; i < 500; ++i) {
      loop.post([token] { FAIL("Stale callback"); });
    }
  });
  REQUIRE(app.shutdown());
  worker.join();
  CHECK(token.use_count() == 1);
  REQUIRE(app.createWindow());
  loop.post([&] { app.requestQuit(); });
  REQUIRE(app.run());
}

TEST_CASE("Host consumes transition frame requests and goes idle after completion") {
  using namespace std::chrono_literals;
  REQUIRE(SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "dummy", SDL_HINT_OVERRIDE));
  application::Application app;
  auto created = app.createWindow();
  REQUIRE(created);
  auto& host = **created;
  auto& tree = host.ui();
  using Time = ui::Context::AnimationClock::time_point;
  // Advance beyond real host timestamps to control presentation without waiting.
  auto start = ui::Context::AnimationClock::now() + 24h;
  tree.advanceAnimations(start);
  auto& panel = tree.createElement<ui::Panel>();
  tree.setStyleSheet("panel{transition-duration:1s;transition-timing-function:linear}");
  panel.setBackground({0, 0, 0});
  REQUIRE(host.renderIfNeeded().value());
  panel.setBackground({200, 0, 0});
  REQUIRE(host.renderIfNeeded().value());
  CHECK_FALSE(host.renderIfNeeded().value());
  CHECK(tree.animationDeadline() == start + 16ms);
  tree.advanceAnimations(start + 500ms);
  CHECK(host.renderIfNeeded().value());
  CHECK(panel.style().background.red == 100);
  tree.advanceAnimations(start + 1s);
  CHECK(host.renderIfNeeded().value());
  CHECK(panel.style().background.red == 200);
  CHECK(tree.animationDeadline() == Time::max());
  CHECK_FALSE(host.renderIfNeeded().value());
}


TEST_CASE("Safe content viewport preserves logical overlay and input coordinates") {
  ui::Context context;
  auto& button = context.createElement<ui::Button>("Safe");
  int changes = 0, clicks = 0;
  auto sizes = context.viewportEvents().subscribe<ui::ViewportChanged>(
    [&](const auto& event) { ++changes; CHECK(event.value == context.viewportMetrics()); });
  auto click = button.clicked.subscribe<ui::Clicked>([&](const auto&) { ++clicks; });
  auto metrics = ui::detail::viewportFromSafeRect({360, 800}, {1080, 2400}, 90, 84, 930, 2256);
  context.setViewportMetrics(metrics);
  context.layout();
  CHECK(context.viewport() == (ui::Size{310, 752}));
  CHECK(button.bounds().width == 310);
  CHECK(button.bounds().height == 752);
  graphics::DisplayList list;
  graphics::Canvas canvas(list);
  context.paint(canvas);
  bool translated = false, clipped = false;
  for (const auto& command : list.commands()) {
    if (const auto* transform = std::get_if<graphics::Translate>(&command)) {
      translated |= transform->offset.x == 30 && transform->offset.y == 28;
    }
    if (const auto* clip = std::get_if<graphics::ClipRect>(&command)) {
      clipped |= clip->rect.width == 310 && clip->rect.height == 752;
    }
  }
  CHECK(translated);
  CHECK(clipped);
  CHECK(changes == 1);
  context.setViewportMetrics(metrics);
  CHECK(changes == 1);
  CHECK_FALSE(context.needsLayout());
  context.dispatchEvent(ui::Input{ui::Action::Move, {10, 10}});
  context.dispatchEvent(ui::Input{ui::Action::Down, {10, 10}});
  context.dispatchEvent(ui::Input{ui::Action::Up, {10, 10}});
  CHECK(clicks == 1);
  metrics.safeArea.bottom += 20;
  context.setViewportMetrics(metrics);
  CHECK(changes == 2);
  CHECK(context.needsLayout());
  context.layout();
  CHECK(button.bounds().height == 732);
}


TEST_CASE("Panel direction changes retain children and update layout") {
  ui::Context context;
  context.resize({640, 480});
  auto& panel = context.createElement<ui::Panel>();
  auto& first = panel.createElement<ui::Button>("First");
  auto& second = panel.createElement<ui::Button>("Second");
  context.layout();
  CHECK(second.bounds().y > first.bounds().y);
  const auto life = second.lifetime().lock();
  panel.setOrientation(ui::Orientation::Horizontal);
  context.layout();
  CHECK(second.bounds().x > first.bounds().x);
  CHECK(second.lifetime().lock() == life);
  CHECK(second.parent() == &panel);
}

TEST_CASE("Startup progress is optional, validated and scoped to the presentation") {
  std::vector<startup::Update> updates;
  {
    startup::Session session([&](const startup::Update& value){updates.push_back(value);});
    startup::reportIndeterminate("Loading");
    startup::reportProgress(0,"Zero");
    startup::reportProgress(.42,"Assets");
    CHECK_THROWS(startup::reportProgress(1.1));
    CHECK_THROWS(startup::reportProgress(-.1));
    CHECK_THROWS(startup::reportProgress(std::numeric_limits<double>::quiet_NaN()));
  }
  startup::reportProgress(1);
  REQUIRE(updates.size()==3);
  CHECK_FALSE(updates[0].fraction);
  CHECK(updates[1].fraction==std::optional(0.0));
  CHECK(updates[2].fraction==std::optional(.42));
  CHECK(updates[2].message=="Assets");
}

TEST_CASE("SDL startup view presents real progress before handing off its window") {
  REQUIRE(SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER,"dummy",SDL_HINT_OVERRIDE));
  application::Application app;
  auto window=app.createWindow({.width=480,.height=300});
  REQUIRE(window);
  auto& host=**window;
  application::SdlSplashScreen splash(host,{{20,30,40},{255,255,255},{},true});
  auto* panel=dynamic_cast<ui::Panel*>(host.ui().rootElement());REQUIRE(panel);
  const auto children=panel->childElements();
  auto found=std::ranges::find_if(children,[](ui::Element* item){return dynamic_cast<ui::ProgressBar*>(item)!=nullptr;});
  REQUIRE(found!=children.end());
  auto* bar=static_cast<ui::ProgressBar*>(*found);
  CHECK(bar->indeterminate());
  startup::reportProgress(0,"Starting");
  CHECK_FALSE(bar->indeterminate());CHECK(bar->value()==0);
  startup::reportProgress(.65,"Assets");
  CHECK(bar->value()==.65);
  startup::reportIndeterminate("Unknown");
  CHECK(bar->indeterminate());
  splash.finish();
  CHECK(host.ui().rootElement()==nullptr);
  auto& label=host.createElement<ui::Label>("Ready");
  startup::reportProgress(1);
  CHECK(host.ui().rootElement()==&label);
  REQUIRE(host.renderIfNeeded().has_value());
}

TEST_CASE("Startup controller selects SDL only when native presentation is unavailable") {
  REQUIRE(SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER,"dummy",SDL_HINT_OVERRIDE));
  application::Application app;
  application::SplashScreen screen(app,{{20,30,40},{255,255,255},{},true});
  CHECK_FALSE(screen.native());
  CHECK(app.windowCount()==1);
  startup::reportProgress(.5,"Loading");
  auto& host=screen.prepareWindow();
  CHECK(host.ui().rootElement()==nullptr);
  CHECK(app.windowCount()==1);
  auto& label=host.createElement<ui::Label>("Ready");
  REQUIRE(host.renderIfNeeded().has_value());
  screen.finish();
  CHECK(host.ui().rootElement()==&label);
}


TEST_CASE("Native Back at the root publishes once and closes the last window") {
  REQUIRE(SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "dummy", SDL_HINT_OVERRIDE));
  application::Application app;
  auto window = app.createWindow();
  REQUIRE(window);
  auto& host = **window;
  host.createElement<ui::Label>("Home");
  int requests = 0;
  auto listener = host.ui().nativeActions.events.subscribe<ui::NativeActionRequested>(
    [&](const auto& event) { CHECK(event.action == ui::NativeAction::Back); ++requests; });
  host.requestBack();
  host.requestBack(); // Coalesce duplicate notifications in the same pass.
  REQUIRE(app.run());
  CHECK(requests == 1);
  CHECK(app.windowCount() == 0);
}

TEST_CASE("Native Back gives overlays and nested navigation precedence over exit") {
  namespace d = ui::declarative;
  auto controller = std::make_shared<ui::NavigationController>();
  auto factory = [](const ui::NavigationEntry& entry) { return d::Label(entry.destination); };
  controller->add("home", {factory});
  controller->add("details", {factory});
  REQUIRE(controller->push("home"));
  REQUIRE(controller->push("details"));
  ui::Context context;
  context.resize({320,480});
  auto& root = context.createElement<ui::Panel>();
  auto& region = root.createElement<ui::NavigationRegion>();
  region.setController(controller);
  region.createElement<ui::Label>("Details");
  auto& modal = root.createElement<ui::Dialog>();
  modal.createElement<ui::Label>("Confirmation");
  modal.setModal(true);
  modal.setOpen(true);
  CHECK(context.handleNativeBack());
  CHECK_FALSE(modal.isOpen());
  CHECK(controller->current()->destination == "details");

  controller->guard = [](auto, auto&) { return ui::NavigationDecision{"unsaved"}; };
  CHECK(context.handleNativeBack()); // A failed navigation is still handled.
  CHECK(controller->current()->destination == "details");
  controller->guard = {};
  CHECK(context.handleNativeBack());
  CHECK(controller->current()->destination == "home");
  CHECK_FALSE(context.handleNativeBack());
}

TEST_CASE("Cancelled native action can show a modal and explicitly exit later") {
  using namespace std::chrono_literals;
  namespace d = ui::declarative;
  REQUIRE(SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "dummy", SDL_HINT_OVERRIDE));
  application::Application app;
  auto window = app.createWindow();
  REQUIRE(window);
  auto& host = **window;
  auto& context = host.ui();
  d::State<bool> confirm{false};
  d::ElementRef<ui::Dialog> dialog;
  d::setContent(context, d::Panel(d::Label("Home"),
    d::Dialog(d::Label("Exit the app?"),
      d::Button("Stay").onClick([confirm](const auto&) { confirm.set(false); }),
      d::Button("Exit").onClick([&](const auto&) { context.nativeActions.exit(); }))
      .ref(dialog).modal(true).bindOpen(confirm)));
  int requests = 0;
  auto listener = context.nativeActions.events.subscribe<ui::NativeActionRequested>(
    [&](const auto& event) {
      CHECK(event.action == ui::NativeAction::Back);
      ++requests;
      event.cancel();
      confirm.set(true);
    });
  REQUIRE(context.nativeActions.canExit());
  host.requestBack();
  app.scheduleAfter(0ms, [&] {
    CHECK(requests == 1);
    CHECK(confirm.get());
    context.update();
    REQUIRE(dialog.get());
    CHECK(dialog.get()->isOpen());
    host.requestBack(); // Back dismisses the modal, not the application.
    app.scheduleAfter(10ms, [&] {
      CHECK(requests == 1);
      CHECK_FALSE(confirm.get());
      CHECK_FALSE(dialog.get()->isOpen());
      host.requestBack();
      app.scheduleAfter(10ms, [&] {
        CHECK(requests == 2);
        CHECK(confirm.get());
        REQUIRE(context.nativeActions.exit());
      });
    });
  });
  app.scheduleAfter(1s, [&] { FAIL("Native action did not resolve"); });
  REQUIRE(app.run());
  CHECK(requests == 2); // Explicit exit never re-enters the veto.
  CHECK(app.windowCount() == 1); // Graceful app quit leaves teardown to the owner.
}

TEST_CASE("Native desktop close and quit honor the same cancellation contract") {
  using namespace std::chrono_literals;
  REQUIRE(SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "dummy", SDL_HINT_OVERRIDE));
  application::Application app;
  auto window = app.createWindow();
  REQUIRE(window);
  auto id = (*window)->id();
  auto& context = (*window)->ui();
  auto action = ui::NativeAction::Close;
  SECTION("window close") {}
  SECTION("application quit") { action = ui::NativeAction::Quit; }
  auto send = [&] {
    SDL_Event event{};
    if (action == ui::NativeAction::Close) {
      event.type = SDL_EVENT_WINDOW_CLOSE_REQUESTED;
      event.window.windowID = static_cast<SDL_WindowID>(id.value);
    } else event.type = SDL_EVENT_QUIT;
    REQUIRE(SDL_PushEvent(&event));
  };
  int requests = 0;
  auto listener = context.nativeActions.events.subscribe<ui::NativeActionRequested>(
    [&](const auto& event) {
      CHECK(event.action == action);
      if (++requests == 1) event.cancel();
    });
  send();
  app.scheduleAfter(0ms, [&] {
    CHECK(requests == 1);
    REQUIRE(app.getWindow(id));
    send();
  });
  app.scheduleAfter(1s, [&] { FAIL("Native action did not resolve"); });
  REQUIRE(app.run());
  CHECK(requests == 2);
  CHECK(app.windowCount() == (action == ui::NativeAction::Close ? 0 : 1));
}

TEST_CASE("Native action dispatch is reentrancy-safe and unsupported hosts cannot exit") {
  ui::Context context;
  auto& actions = context.nativeActions;
  CHECK_FALSE(actions.canExit());
  CHECK_FALSE(actions.exit());
  int calls = 0;
  auto listener = actions.events.subscribe<ui::NativeActionRequested>([&](const auto& event) {
    ++calls;
    CHECK_FALSE(actions.dispatch(event.action));
    event.cancel();
  });
  CHECK_FALSE(actions.dispatch(ui::NativeAction::Back));
  CHECK(calls == 1);
  listener.disconnect();
  CHECK(actions.dispatch(ui::NativeAction::Back));
}

TEST_CASE("Windows contrast theme snapshot uses only observed opaque system colors") {
  using namespace application::detail;
  using Role=css::detail::SystemColor;
  using Native=WindowsContrastColor;
  using Color=ui::Color;
  using Contrast=css::MediaContrast;
  WindowsContrastColors colors{Color{0,0,0},Color{255,255,255},Color{16,32,48},
    Color{240,224,208},Color{136,144,152},Color{37,81,123},Color{250,245,240},Color{48,220,180}};
  const auto at=[&](Native k){return colors[static_cast<std::size_t>(k)];};
  const auto palette=windowsForcedPalette(colors);
  REQUIRE(palette);
  CHECK(palette->complete());
  CHECK(palette->canvasDark()==true);
  CHECK(palette->contrast==Contrast::More);
  CHECK(palette->get(Role::Canvas)==at(Native::Window));
  CHECK(palette->get(Role::CanvasText)==at(Native::WindowText));
  CHECK(palette->get(Role::Field)==at(Native::Window));
  CHECK(palette->get(Role::FieldText)==at(Native::WindowText));
  CHECK(palette->get(Role::ButtonFace)==at(Native::ButtonFace));
  CHECK(palette->get(Role::ButtonText)==at(Native::ButtonText));
  CHECK(palette->get(Role::ButtonBorder)==at(Native::ButtonText));
  CHECK(palette->get(Role::GrayText)==at(Native::GrayText));
  for(auto role:{Role::Highlight,Role::SelectedItem,Role::AccentColor,Role::Mark})
    CHECK(palette->get(role)==at(Native::Highlight));
  for(auto role:{Role::HighlightText,Role::SelectedItemText,Role::AccentColorText,Role::MarkText})
    CHECK(palette->get(role)==at(Native::HighlightText));
  for(auto role:{Role::LinkText,Role::VisitedText,Role::ActiveText})
    CHECK(palette->get(role)==at(Native::Hotlight));
  for(std::size_t i=0;i<colors.size();++i) {
    auto incomplete=colors;incomplete[i].reset();
    CHECK_FALSE(windowsForcedPalette(incomplete));
    incomplete=colors;incomplete[i]->alpha=254;
    CHECK_FALSE(windowsForcedPalette(incomplete));
  }
  std::swap(colors[0],colors[1]);
  CHECK(windowsForcedPalette(colors)->canvasDark()==false);
  CHECK(windowsForcedPalette(colors)->contrast==Contrast::More);
  colors[0]=Color{0,0,0};colors[1]=Color{32,32,32};
  CHECK(windowsForcedPalette(colors)->contrast==Contrast::Less);
  colors[1]=Color{112,112,112};
  CHECK(windowsForcedPalette(colors)->contrast==Contrast::Custom);
}

TEST_CASE("Windows contrast sampling never publishes a torn or missing palette") {
  using namespace application::detail;
  using Color=ui::Color;
  WindowsContrastColors colors{Color{255,255,255},Color{0,0,0},Color{31,31,31},
    Color{255,255,255},Color{100,100,100},Color{0,0,255},Color{255,255,255},Color{0,0,128}};
  std::array<std::optional<bool>,3> mode{true,true,true};
  int modes=0,reads=0;
  bool changeColors=false;
  auto sample=[&] {
    modes=reads=0;
    return sampleWindowsForcedPalette([&]{return mode.at(modes++);},[&]{
      auto out=colors;
      if(++reads==2&&changeColors)out[0]=Color{0,0,0};
      return out;
    });
  };
  auto observed=sample();
  CHECK(observed.requested==true);REQUIRE(observed.palette);
  CHECK(observed.palette==windowsForcedPalette(colors));
  CHECK(modes==3);CHECK(reads==2);
  CHECK(sample()==observed);
  changeColors=true;
  auto torn=sample();
  CHECK(torn.requested==true);CHECK_FALSE(torn.palette);
  changeColors=false;
  for(std::size_t i=0;i<mode.size();++i) {
    mode={true,true,true};mode[i]=false;
    auto off=sample();
    CHECK(off.requested==false);CHECK_FALSE(off.palette);
    CHECK(reads==int(i));
    mode={true,true,true};mode[i].reset();
    auto unknown=sample();
    CHECK_FALSE(unknown.requested);CHECK_FALSE(unknown.palette);
    CHECK(reads==int(i));
  }
  mode={true,true,true};colors[2].reset();
  const auto incomplete=sample();
  CHECK(incomplete.requested==true);CHECK_FALSE(incomplete.palette);
}

TEST_CASE("Shared host forced palette sampling updates live SDL media and paint in every window") {
  using namespace application::detail;
  using Access=ui::detail::ForcedPaletteAccess;
  using Color=ui::Color;
  using Contrast=css::MediaContrast;
  using namespace std::chrono_literals;
  ForcedPaletteSampler sampler;
  ForcedPaletteSampler::Clock::time_point now{};
  WindowsContrastColors colors{Color{0,0,0},Color{255,255,255},Color{16,32,48},
    Color{240,224,208},Color{136,144,152},Color{37,81,123},Color{250,245,240},Color{48,220,180}};
  HostForcedPalette observed;
  int reads=0;
  auto reader=[&]{++reads;return observed;};
  ui::Context first,second;
  first.resize({800,600});second.resize({800,600});
  auto& a=first.createElement<ui::Panel>();a.setId("forced");
  auto& b=second.createElement<ui::Panel>();b.setId("forced");
  const auto sheet=R"CSS(
    #forced{width:var(--measure);height:40px;color:red;background:blue;padding:3px}
    @media (forced-colors:none){@property --measure{syntax:"<length>";inherits:false;initial-value:11px}}
    @media (forced-colors:active){@property --measure{syntax:"<length>";inherits:false;initial-value:37px}}
    @media (prefers-contrast:more){#forced{padding:9px}}
    @media (prefers-contrast:less){#forced{padding:13px}}
    @media (prefers-contrast:custom){#forced{padding:17px}}
    @media (prefers-color-scheme:dark){#forced{height:61px}}
  )CSS";
  first.setStyleSheet(sheet);second.setStyleSheet(sheet);
  first.setHostAccessibilityPreferences({Contrast::Less,false});
  second.setHostAccessibilityPreferences({Contrast::Less,false});
  auto refresh=[&](ui::Context& context,ForcedPaletteSampler::Clock::time_point at){
    sampler.refresh(context,at,reader);context.layout();
    graphics::DisplayList paints;graphics::Canvas canvas(paints);context.paint(canvas);
  };
  auto check=[&](ui::Context& context,ui::Panel& panel,bool active,float width,float height,float padding,Color ink,Color fill) {
    CHECK(Access::media(&context).forcedColors.active==active);
    CHECK(panel.style().width==width);CHECK(panel.style().height==height);
    CHECK(panel.style().padding.left==padding);
    CHECK(panel.style().foreground==ink);CHECK(panel.style().background==fill);
  };
  auto normal=[&](ui::Context& context,ui::Panel& panel){check(context,panel,false,11,40,13,{255,0,0},{0,0,255});};
  refresh(first,now);refresh(second,now);
  CHECK(reads==1);normal(first,a);normal(second,b);
  observed={true,windowsForcedPalette(colors)};
  refresh(first,now+999ms);CHECK(reads==1);normal(first,a);
  refresh(first,now+1s);refresh(second,now+1s);
  CHECK(reads==2);CHECK(Access::activeHost(&first)==Access::activeHost(&second));
  check(first,a,true,37,61,9,{255,255,255},{0,0,0});
  check(second,b,true,37,61,9,{255,255,255},{0,0,0});
  sampler.refresh(first,now+2s,reader);CHECK(reads==3);
  CHECK_FALSE(first.needsLayout());CHECK_FALSE(first.needsRedraw());
  // Palette replacement without resizing, including light Canvas and less contrast.
  colors[0]=Color{255,255,255};colors[1]=Color{240,240,240};
  observed.palette=windowsForcedPalette(colors);
  refresh(first,now+3s);refresh(second,now+3s);
  CHECK(reads==4);
  check(first,a,true,37,40,13,{240,240,240},{255,255,255});
  check(second,b,true,37,40,13,{240,240,240},{255,255,255});
  // Host data alone or an incorrect complete palette with mode off must
  // never turn a forced-colors media query on.
  observed.requested=false;
  refresh(first,now+4s);refresh(second,now+4s);normal(first,a);normal(second,b);
  observed.requested=true;
  refresh(first,now+5s);CHECK(Access::activeHost(&first));
  observed.requested.reset();
  refresh(first,now+6s);normal(first,a);
  observed.requested=true;observed.palette=ui::detail::ForcedPalette{};
  refresh(first,now+7s);normal(first,a);

  // The renderer injection used by existing paint tests is independent.
  auto injected=std::make_shared<const ui::detail::ForcedPalette>(*windowsForcedPalette(colors));
  REQUIRE(Access::setForTesting(first,injected));
  refresh(first,now+8s);CHECK_FALSE(Access::media(&first).forcedColors.active);
  CHECK(a.style().width==11.f);CHECK(a.style().foreground==Color{240,240,240});
  observed.palette=windowsForcedPalette(colors);
  refresh(first,now+9s);CHECK_FALSE(Access::media(&first).forcedColors.active);
  CHECK(Access::palette(&first)==injected.get());CHECK_FALSE(first.needsLayout());
  REQUIRE(Access::setForTesting(first,{}));CHECK(first.needsLayout());
  CHECK(Access::media(&first).forcedColors.active);
  first.layout();CHECK(a.style().width==37.f);
  sampler.reset();observed={};
  refresh(first,now+9s+1ms);normal(first,a);
}

TEST_CASE("Windows output facts distinguish indexed palette and actual color wire precision") {
  using application::detail::WindowsOutputFacts;
  using Output=css::MediaOutputCapabilities;
  CHECK(WindowsOutputFacts{}.capabilities()==Output{});
  CHECK((WindowsOutputFacts{.paletteBased=false}.capabilities()==Output{.colorIndexEntries=0}));
  CHECK((WindowsOutputFacts{.paletteBased=true}.capabilities()==Output{}));
  CHECK((WindowsOutputFacts{.paletteBased=true,.paletteEntries=0}.capabilities()==Output{}));
  CHECK((WindowsOutputFacts{.paletteBased=true,.paletteEntries=256}.capabilities()==Output{.colorIndexEntries=256}));
  CHECK((WindowsOutputFacts{.paletteEntries=256}.capabilities()==Output{}));
  CHECK((WindowsOutputFacts{.colorWireBits=0,.paletteBased=false}.capabilities()==Output{.colorIndexEntries=0}));
  CHECK((WindowsOutputFacts{.colorWireBits=8}.capabilities()==Output{.monochromeBits=0}));
  CHECK((WindowsOutputFacts{.colorWireBits=8,.paletteBased=false}.capabilities()==Output{8,0,0}));
  CHECK((WindowsOutputFacts{.colorWireBits=10,.paletteBased=false}.capabilities()==Output{10,0,0}));
  CHECK((WindowsOutputFacts{.colorWireBits=12,.paletteBased=false,.paletteEntries=256}.capabilities()==Output{12,0,0}));
  CHECK((WindowsOutputFacts{.colorWireBits=8,.paletteBased=true,.paletteEntries=256}.capabilities()==
    Output{.monochromeBits=0,.colorIndexEntries=256}));
  // An indexed output's wire depth is not the lookup table precision.
  CHECK_FALSE(WindowsOutputFacts{.colorWireBits=10,.paletteBased=true}.capabilities().colorBits);
}

TEST_CASE("Native visual output evidence does not invent display gamut or HDR") {
  using namespace application::detail;
  using Output=css::MediaOutputCapabilities;
  using B=LinuxDisplayBackend;
  const auto screen=SDL_Rect{-1920,0,1920,1080};
  CHECK(windowIntersectsDisplay({-40,20,80,40},screen));
  CHECK_FALSE(windowIntersectsDisplay({0,20,80,40},screen));
  CHECK_FALSE(windowIntersectsDisplay({-2000,20,40,40},screen));
  CHECK_FALSE(windowIntersectsDisplay({-100,20,0,40},screen));
  CHECK_FALSE(windowIntersectsDisplay({-100,20,40,40},{-1920,0,0,1080}));
  CHECK(windowIntersectsDisplay({2147483640,0,40,20},{2147483645,0,4,20}));
  CHECK(linuxVisualOutputIdentity(B::X11,true,true,8,true,true,0)==8);
  CHECK(linuxVisualOutputIdentity(B::X11,true,true,8,true,false,8)==0);
  CHECK(linuxVisualOutputIdentity(B::X11,false,true,8,true,true,8)==0);
  CHECK(linuxVisualOutputIdentity(B::X11,true,false,8,true,true,8)==0);
  CHECK(linuxVisualOutputIdentity(B::X11,true,true,0,true,true,0)==0);
  CHECK(linuxVisualOutputIdentity(B::X11,true,true,8,false,true,8)==0);
  CHECK(linuxVisualOutputIdentity(B::Unknown,true,true,8,true,true,8)==0);
  CHECK(linuxVisualOutputIdentity(B::Wayland,true,true,8,true,true,0)==0);
  CHECK(linuxVisualOutputIdentity(B::Wayland,true,true,8,true,false,8)==8);
  CHECK(linuxVisualOutputIdentity(B::Wayland,true,true,8,true,true,9)==0);
  CHECK(linuxVisualOutputIdentity(B::Wayland,true,true,8,false,false,8)==0);
  CHECK(linuxVisualOutputIdentity(B::Wayland,false,true,8,true,false,8)==0);
  CHECK(withVisualOutput({},false)==Output{});
  CHECK((withVisualOutput({},true)==Output{.visual={.standardRange=true}}));
  auto windows=withVisualOutput(WindowsOutputFacts{.colorWireBits=10,.paletteBased=false}.capabilities(),true);
  CHECK((windows==Output{10,0,0,{.standardRange=true}}));
  CHECK_FALSE(windows.visual.srgb.has_value());CHECK_FALSE(windows.visual.p3.has_value());
  CHECK_FALSE(windows.visual.rec2020.has_value());CHECK_FALSE(windows.visual.highRange.has_value());
  // Display-change evidence is per-window, survives routine refresh,
  // and a different reported display cannot reuse that event.
  WindowOutputSampler a,b;
  a.observeDisplayChange(8);CHECK(a.observedDisplay()==8);CHECK(b.observedDisplay()==0);
  a.reset();CHECK(a.observedDisplay()==8);
  a.observeDisplayChange(9);CHECK(a.observedDisplay()==9);
  a.observeDisplayChange(0);CHECK(a.observedDisplay()==0);
}

TEST_CASE("Window output sampling refreshes on monitor changes without sharing other windows' facts") {
  using namespace application::detail;
  using Output=css::MediaOutputCapabilities;
  using namespace std::chrono_literals;
  WindowOutputSampler a,b;
  WindowOutputSampler::Clock::time_point now{};
  ui::Context first,second;
  first.resize({800,600});second.resize({800,600});
  auto& x=first.createElement<ui::Panel>();x.setId("out");
  auto& y=second.createElement<ui::Panel>();y.setId("out");
  const auto sheet=R"CSS(
    #out{width:13px;height:40px}
    @media (color >= 8){#out{width:40px}}
    @media (color >= 10){#out{width:60px}}
    @media (monochrome > 0){#out{width:27px}}
    @media (color-index:0){#out{padding:3px}}
    @media (color-index >= 256){#out{padding:9px}}
    @media not (color){#out{margin-top:5px}}
  )CSS";
  first.setStyleSheet(sheet);second.setStyleSheet(sheet);
  Output firstMonitor{8,0,0},secondMonitor{10,0,0};
  int reads=0;
  auto reader=[&](OutputIdentity key) {
    ++reads;
    return key==11?firstMonitor:key==22?secondMonitor:Output{};
  };
  auto refresh=[&](auto& sampler,ui::Context& context,auto at,OutputIdentity key) {
    sampler.refresh(context,at,key,reader);context.layout();
    graphics::DisplayList paints;graphics::Canvas canvas(paints);context.paint(canvas);
  };
  refresh(a,first,now,11);refresh(b,second,now,22);
  CHECK(reads==2);CHECK(x.style().width==40.f);CHECK(y.style().width==60.f);
  CHECK(x.style().padding.left==3.f);CHECK(y.style().padding.left==3.f);
  refresh(a,first,now+10ms,11);CHECK(reads==2);
  CHECK_FALSE(first.needsLayout());CHECK_FALSE(first.needsRedraw());
  // Moving to the second screen must sample immediately even inside
  // the one-second cadence; the other context is not mutated.
  secondMonitor={.colorBits=0,.monochromeBits=4,.colorIndexEntries=0};
  refresh(a,first,now+100ms,22);CHECK(reads==3);
  CHECK(x.style().width==27.f);CHECK(y.style().width==60.f);
  CHECK((x.style().margin&&x.style().margin->top==5.f));
  refresh(b,second,now+150ms,22);CHECK(reads==3);CHECK(y.style().width==60.f);
  refresh(b,second,now+1s,22);CHECK(reads==4);CHECK(y.style().width==27.f);
  refresh(a,first,now+1s,0);CHECK(reads==4);
  CHECK(x.style().width==13.f);CHECK(x.style().padding.left==0.f);
  CHECK(y.style().width==27.f);
  // A reused monitor identity after removal is sampled afresh.
  firstMonitor={.colorBits=2,.colorIndexEntries=256};
  refresh(a,first,now+1s+1ms,11);CHECK(reads==5);
  CHECK(x.style().width==13.f);CHECK(x.style().padding.left==9.f);
  // Force re-sampling after a platform display notification.
  firstMonitor={10,0,0};a.reset();
  refresh(a,first,now+1s+2ms,11);CHECK(reads==6);
  CHECK(x.style().width==60.f);CHECK(y.style().width==27.f);
  firstMonitor={};
  refresh(a,first,now+2s+2ms,11);CHECK(reads==7);
  CHECK(x.style().width==13.f);CHECK(x.style().padding.left==0.f);
  a.refresh(first,now+3s+2ms,11,reader);CHECK(reads==8);
  CHECK_FALSE(first.needsLayout());CHECK_FALSE(first.needsRedraw());
}


TEST_CASE("Unsupported SDL output cannot acquire depth from a dummy display format") {
  REQUIRE(SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER,"dummy",SDL_HINT_OVERRIDE));
  application::Application app;
  auto result=app.createWindow();REQUIRE(result);
  auto& host=**result;auto& context=host.ui();
  auto* native=SDL_GetWindowFromID(static_cast<SDL_WindowID>(host.id().value));
  REQUIRE(native);
  REQUIRE(std::string_view(SDL_GetCurrentVideoDriver())=="dummy");
  auto* mode=SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(native));
  REQUIRE(mode);CHECK(mode->format!=SDL_PIXELFORMAT_UNKNOWN);
  // The dummy display has a perfectly valid pixel format but no real
  // output-device facts. Neither zero nor positive queries may match.
  auto& panel=host.createElement<ui::Panel>();panel.setId("out");
  context.setStyleSheet(R"CSS(
    #out{width:13px;height:40px}
    @media (color){#out{width:39px}}
    @media (color:0){#out{width:27px}}
    @media not (color){#out{margin-top:5px}}
    @media (monochrome){#out{height:61px}}
    @media (monochrome:0){#out{height:71px}}
    @media not (monochrome){#out{margin-bottom:7px}}
    @media (color-index > 0){#out{padding:9px}}
    @media (color-index:0){#out{padding:3px}}
    @media not (color-index){#out{padding:5px}}
    @media (min-width:0px){#out{border-width:1px}}
  )CSS");
  context.setHostOutputCapabilities({8,0,0});context.layout();
  CHECK(panel.style().width==39.f);CHECK(panel.style().height==71.f);
  CHECK(panel.style().padding.left==5.f);
  REQUIRE(host.renderIfNeeded().has_value());
  CHECK(panel.style().width==13.f);CHECK(panel.style().height==40.f);
  CHECK(panel.style().padding.left==0.f);
  CHECK((!panel.style().margin||panel.style().margin->top==0.f));
  CHECK((!panel.style().margin||panel.style().margin->bottom==0.f));
  // Clearing unknown is idempotent, including an explicitly unavailable window.
  application::detail::WindowOutputSampler sampler;
  context.layout();graphics::DisplayList list;graphics::Canvas canvas(list);context.paint(canvas);
  application::detail::refreshWindowOutput(sampler,context,nullptr);
  CHECK_FALSE(context.needsLayout());CHECK_FALSE(context.needsRedraw());
}

TEST_CASE("SDL authored CSS renderer independently limits gamut and dynamic range") {
  REQUIRE(SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER,"dummy",SDL_HINT_OVERRIDE));
  application::Application app;
  auto result=app.createWindow();REQUIRE(result);
  auto& host=**result;auto& context=host.ui();
  auto& panel=host.createElement<ui::Panel>();panel.setId("visual");
  const auto sheet=R"CSS(
    #visual{width:13px;height:17px}
    @media (color-gamut:srgb){#visual{width:27px}}
    @media (color-gamut:p3){#visual{width:39px}}
    @media (color-gamut:rec2020){#visual{width:51px}}
    @media (dynamic-range:standard){#visual{height:31px}}
    @media (dynamic-range:high){#visual{height:99px}}
    @media not (color-gamut:p3){#visual{padding:3px}}
    @media not (dynamic-range:high){#visual{margin:5px}}
    @media not (color-gamut){#visual{padding:9px}}
    @media not (dynamic-range){#visual{height:77px}}
    @media (video-dynamic-range:standard){#visual{height:88px}}
    @media not (video-dynamic-range:high){#visual{padding:12px}}
    @media (video-color-gamut:srgb){#visual{width:95px}}
    @media not (video-color-gamut:p3){#visual{padding:15px}}
  )CSS";
  // A standalone layout Context has no presentation pipeline.
  ui::Context standalone;standalone.resize({800,600});
  auto& bare=standalone.createElement<ui::Panel>();bare.setId("visual");
  standalone.setStyleSheet(sheet);standalone.layout();
  CHECK(bare.style().width==13.f);CHECK(bare.style().height==17.f);
  CHECK(bare.style().padding.left==0.f);CHECK((!bare.style().margin||bare.style().margin->left==0.f));
  // A real SDL/Cairo host has a known renderer, but dummy supplies no
  // visual output. Renderer-only exclusions are known false.
  context.setStyleSheet(sheet);context.layout();
  CHECK(panel.style().width==13.f);CHECK(panel.style().height==17.f);
  CHECK(panel.style().padding.left==3.f);
  REQUIRE(panel.style().margin);CHECK(panel.style().margin->left==5.f);
  // Even an HDR Rec.2020-capable display cannot widen the authored
  // byte-sRGB Cairo/SDL presentation pipeline.
  context.setHostOutputCapabilities(application::detail::withVisualOutput({},true));context.layout();
  CHECK(panel.style().width==13.f);CHECK(panel.style().height==31.f);
  context.setHostOutputCapabilities({.visual={.rec2020=true,.highRange=true}});context.layout();
  CHECK(panel.style().width==27.f);CHECK(panel.style().height==31.f);
  CHECK(panel.style().padding.left==3.f);
  CHECK(panel.style().margin->left==5.f);
  REQUIRE(host.renderIfNeeded().has_value());
  CHECK(panel.style().width==13.f);CHECK(panel.style().height==17.f);
  CHECK(panel.style().padding.left==3.f);CHECK(panel.style().margin->left==5.f);
}

TEST_CASE("SDL display mode requires an applied desktop fullscreen state or native application shell") {
  using namespace application::detail;
  using D=css::MediaDisplayMode;using H=DisplayModeHost;
  for(auto driver:{"windows","cocoa","x11","wayland"}) {
    CAPTURE(driver);
    CHECK(displayModeHost(driver)==H::Desktop);
  }
  for(auto driver:{"android","uikit"})CHECK(displayModeHost(driver)==H::Mobile);
  for(auto driver:{"","dummy","offscreen","kmsdrm","emscripten","unknown"})
    CHECK(displayModeHost(driver)==H::Unknown);
  CHECK(classifyDisplayMode(H::Desktop,true,0)==D::Standalone);
  CHECK(classifyDisplayMode(H::Desktop,true,SDL_WINDOW_MAXIMIZED)==D::Standalone);
  CHECK(classifyDisplayMode(H::Desktop,true,SDL_WINDOW_BORDERLESS|SDL_WINDOW_ALWAYS_ON_TOP)==D::Standalone);
  CHECK(classifyDisplayMode(H::Desktop,true,SDL_WINDOW_FULLSCREEN)==D::Fullscreen);
  CHECK(classifyDisplayMode(H::Desktop,true,SDL_WINDOW_FULLSCREEN|SDL_WINDOW_BORDERLESS)==D::Fullscreen);
  for(auto flag:{SDL_WINDOW_HIDDEN,SDL_WINDOW_MINIMIZED,SDL_WINDOW_EXTERNAL,SDL_WINDOW_TOOLTIP,SDL_WINDOW_POPUP_MENU}) {
    CAPTURE(flag);
    CHECK_FALSE(classifyDisplayMode(H::Desktop,true,flag));
    CHECK_FALSE(classifyDisplayMode(H::Desktop,true,flag|SDL_WINDOW_FULLSCREEN));
    CHECK_FALSE(classifyDisplayMode(H::Mobile,true,flag));
  }
  CHECK_FALSE(classifyDisplayMode(H::Unknown,true,SDL_WINDOW_FULLSCREEN));
  CHECK_FALSE(classifyDisplayMode(H::Desktop,false,SDL_WINDOW_FULLSCREEN));
  CHECK_FALSE(classifyDisplayMode(H::Mobile,false,0));
  CHECK_FALSE(classifyDisplayMode(H::Mobile,true,0));
  CHECK_FALSE(classifyDisplayMode(H::Mobile,true,SDL_WINDOW_MAXIMIZED));
  CHECK_FALSE(classifyDisplayMode(H::Mobile,true,SDL_WINDOW_FULLSCREEN));
  CHECK_FALSE(classifyDisplayMode(H::Mobile,true,SDL_WINDOW_BORDERLESS));
}

TEST_CASE("SDL dummy presentation never matches a mode even after fullscreen request") {
  using D=css::MediaDisplayMode;
  REQUIRE(SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER,"dummy",SDL_HINT_OVERRIDE));
  application::Application app;
  auto result=app.createWindow();REQUIRE(result);
  auto& host=**result;auto& context=host.ui();
  auto* native=SDL_GetWindowFromID(static_cast<SDL_WindowID>(host.id().value));REQUIRE(native);
  REQUIRE(std::string_view(SDL_GetCurrentVideoDriver())=="dummy");
  auto& p=host.createElement<ui::Panel>();p.setId("mode");
  context.setStyleSheet(R"CSS(
    #mode{width:13px;height:17px}
    @media (display-mode){#mode{height:31px}}
    @media (display-mode:standalone){#mode{width:27px}}
    @media (display-mode:fullscreen){#mode{width:39px}}
    @media not (display-mode:fullscreen){#mode{padding:9px}}
    @media not (display-mode){#mode{padding:3px}}
  )CSS");
  context.layout();CHECK(p.style().width==13.f);CHECK(p.style().height==17.f);
  context.setHostDisplayMode(D::Fullscreen);context.layout();CHECK(p.style().width==39.f);
  REQUIRE(host.renderIfNeeded().has_value());
  CHECK(p.style().width==13.f);CHECK(p.style().height==17.f);CHECK(p.style().padding.left==0.f);
  REQUIRE(SDL_HideWindow(native));
  REQUIRE(SDL_SetWindowFullscreen(native,true));
  CHECK((SDL_GetWindowFlags(native)&SDL_WINDOW_FULLSCREEN)!=0);
  CHECK_FALSE(application::detail::windowDisplayMode(native));
  REQUIRE(SDL_SetWindowFullscreen(native,false));
  REQUIRE(SDL_ShowWindow(native));
  REQUIRE(host.renderIfNeeded().has_value());
  CHECK(p.style().width==13.f);CHECK(p.style().padding.left==0.f);
  context.layout();graphics::DisplayList list;graphics::Canvas canvas(list);context.paint(canvas);
  application::detail::refreshWindowDisplayMode(context,nullptr);
  CHECK_FALSE(context.needsLayout());CHECK_FALSE(context.needsRedraw());
}

TEST_CASE("Android presentation accepts only a coherent live Activity snapshot") {
  using application::detail::classifyAndroidPresentation;
  using D=css::MediaDisplayMode;
  constexpr std::uint64_t standalone=5,pip=10,unknown=12,restored=17;
  CHECK(classifyAndroidPresentation(true,0,standalone,standalone)==D::Standalone);
  CHECK(classifyAndroidPresentation(true,SDL_WINDOW_MAXIMIZED,standalone,standalone)==D::Standalone);
  CHECK_FALSE(classifyAndroidPresentation(false,0,standalone,standalone));
  CHECK_FALSE(classifyAndroidPresentation(true,0,unknown,unknown));
  CHECK_FALSE(classifyAndroidPresentation(true,0,standalone,restored));
  CHECK_FALSE(classifyAndroidPresentation(true,0,standalone,unknown));
  CHECK_FALSE(classifyAndroidPresentation(true,0,unknown,restored));
  CHECK_FALSE(classifyAndroidPresentation(true,0,7,7)); // reserved mode
  CHECK_FALSE(classifyAndroidPresentation(true,SDL_WINDOW_FULLSCREEN,standalone,standalone));
  CHECK_FALSE(classifyAndroidPresentation(true,SDL_WINDOW_BORDERLESS,standalone,standalone));
  CHECK(classifyAndroidPresentation(true,0,pip,pip)==D::PictureInPicture);
  CHECK(classifyAndroidPresentation(true,SDL_WINDOW_FULLSCREEN,pip,pip)==D::PictureInPicture);
  CHECK_FALSE(classifyAndroidPresentation(true,0,pip,standalone));
  for(auto flag:{SDL_WINDOW_HIDDEN,SDL_WINDOW_MINIMIZED,SDL_WINDOW_EXTERNAL,
                 SDL_WINDOW_TOOLTIP,SDL_WINDOW_POPUP_MENU}) {
    CAPTURE(flag);
    CHECK_FALSE(classifyAndroidPresentation(true,flag,standalone,standalone));
    CHECK_FALSE(classifyAndroidPresentation(true,flag,pip,pip));
  }
}

TEST_CASE("SDL host does not infer update speed from a mutable window surface") {
  using U=css::MediaUpdate;
  REQUIRE(SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER,"dummy",SDL_HINT_OVERRIDE));
  application::Application app;
  auto result=app.createWindow();REQUIRE(result);
  auto& host=**result;auto& context=host.ui();
  auto* native=SDL_GetWindowFromID(static_cast<SDL_WindowID>(host.id().value));REQUIRE(native);
  REQUIRE(std::string_view(SDL_GetCurrentVideoDriver())=="dummy");
  auto* mode=SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(native));REQUIRE(mode);
  CHECK(mode->w>0);CHECK(mode->h>0);
  // SDL dummy has a real software surface and a synthetic display mode.
  // Its nominal rate may be unspecified; neither that nor successful
  // drawing is evidence of physical static/slow/fast presentation.
  auto& p=host.createElement<ui::Panel>();p.setId("update-probe");
  context.setStyleSheet(R"CSS(
    #update-probe{width:13px;height:17px}
    @media (update:slow){#update-probe{width:27px}}
    @media (update:fast){#update-probe{width:39px}}
    @media (update:none){#update-probe{height:91px}}
    @media (update){#update-probe{padding:9px}}
    @media not (update){#update-probe{padding:3px}}
    @media not (update:fast){#update-probe{margin:5px}}
  )CSS");
  auto unknown=[&] {
    CHECK(p.style().width==13.f);CHECK(p.style().height==17.f);
    CHECK(p.style().padding.left==0.f);
    CHECK((!p.style().margin||p.style().margin->left==0.f));
  };
  CAPTURE(mode->refresh_rate);
  context.layout();unknown();
  auto firstFrame=host.renderIfNeeded();REQUIRE(firstFrame);CHECK(*firstFrame);unknown();
  context.setHostReducedMotion(true);context.layout();unknown();
  REQUIRE(SDL_SetWindowSize(native,400,250));
  context.invalidatePaint();
  auto resizedFrame=host.renderIfNeeded();REQUIRE(resizedFrame);CHECK(*resizedFrame);unknown();
  // Verified host facts may be supplied independently via the Context;
  // automatic SDL sampling must not replace them with guessed values.
  context.setHostUpdateCapability(U::Slow);context.layout();
  CHECK(p.style().width==27.f);CHECK(p.style().padding.left==9.f);
  REQUIRE(host.renderIfNeeded().has_value());CHECK(p.style().width==27.f);
  context.setHostUpdateCapability(U::None);context.layout();
  CHECK(p.style().height==91.f);CHECK(p.style().padding.left==3.f);
  REQUIRE(host.renderIfNeeded().has_value());CHECK(p.style().height==91.f);
  context.setHostUpdateCapability({});context.layout();unknown();
  REQUIRE(host.renderIfNeeded().has_value());unknown();
}

TEST_CASE("SDL root scroll affordance queries are independent of authored overflow") {
  REQUIRE(SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER,"dummy",SDL_HINT_OVERRIDE));
  application::Application app;auto result=app.createWindow();REQUIRE(result);
  auto& host=**result;auto& context=host.ui();
  auto* native=SDL_GetWindowFromID(static_cast<SDL_WindowID>(host.id().value));REQUIRE(native);
  REQUIRE(SDL_SetWindowSize(native,300,200));
  auto& root=host.createElement<ui::Panel>();root.setId("root");
  auto& child=root.createElement<ui::Element>();child.setId("overflow-content");
  context.setStyleSheet(R"CSS(
    #overflow-content{width:1000px;height:1000px}
    @media (overflow-block:scroll) and (overflow-inline:scroll){
      #overflow-content{padding:9px}
    }
    @media (overflow-block:paged){#overflow-content{padding:20px}}
    @media (overflow-inline:none){#overflow-content{margin:8px}}
  )CSS");
  // Root opt-in remains entirely an author choice. The renderer's
  // capability is stable even while actual scroll ranges are zero.
  root.setCss("overflow:hidden");
  context.layout();CHECK(child.style().padding.left==9.f);
  CHECK(root.scrollLimit()==(math::Vec2{0,0}));
  root.setCss("overflow:auto");context.layout();
  CHECK(child.style().padding.left==9.f);
  CHECK(root.scrollLimit().x>0);CHECK(root.scrollLimit().y>0);
  CHECK(root.scrollTo({50,60}));context.layout();
  CHECK(root.scrollOffset()==(math::Vec2{50,60}));
  root.setCss("overflow:auto;scrollbar-width:none");context.layout();
  CHECK(child.style().padding.left==9.f);CHECK(root.scrollLimit().x>0);CHECK(root.scrollLimit().y>0);
  CHECK(root.scrollOffset()==(math::Vec2{50,60}));
  child.setCss("width:10px;height:10px");context.layout();
  CHECK(root.scrollLimit()==(math::Vec2{0,0}));CHECK(child.style().padding.left==9.f);
  REQUIRE(host.renderIfNeeded().has_value());CHECK(child.style().padding.left==9.f);
  REQUIRE(SDL_SetWindowSize(native,400,250));context.invalidatePaint();
  REQUIRE(host.renderIfNeeded().has_value());CHECK(child.style().padding.left==9.f);
}

TEST_CASE("Android full inversion requires a coherent live primary presentation snapshot") {
  using application::detail::classifyAndroidInversion;
  constexpr std::uint64_t off=5,on=10,unknown=12,restored=18;
  CHECK(classifyAndroidInversion(true,0,off,off)==false);
  CHECK(classifyAndroidInversion(true,0,on,on)==true);
  CHECK_FALSE(classifyAndroidInversion(true,0,unknown,unknown));
  CHECK_FALSE(classifyAndroidInversion(true,0,on,restored));
  CHECK_FALSE(classifyAndroidInversion(true,0,off,on));
  CHECK_FALSE(classifyAndroidInversion(true,0,7,7));
  CHECK_FALSE(classifyAndroidInversion(false,0,on,on));
  CHECK(classifyAndroidInversion(true,SDL_WINDOW_FULLSCREEN,on,on)==true);
  for(auto flag:{SDL_WINDOW_HIDDEN,SDL_WINDOW_MINIMIZED,SDL_WINDOW_EXTERNAL,
                 SDL_WINDOW_TOOLTIP,SDL_WINDOW_POPUP_MENU}) {
    CHECK_FALSE(classifyAndroidInversion(true,flag,on,on));
    CHECK_FALSE(classifyAndroidInversion(true,flag,off,off));
  }
}

TEST_CASE("SDL software window does not infer actual output inversion from authored colors") {
  REQUIRE(SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER,"dummy",SDL_HINT_OVERRIDE));
  application::Application app;
  auto result=app.createWindow();REQUIRE(result);
  auto& host=**result;auto& context=host.ui();
  auto* native=SDL_GetWindowFromID(static_cast<SDL_WindowID>(host.id().value));REQUIRE(native);
  auto& p=host.createElement<ui::Panel>();p.setId("inv");
  context.setStyleSheet(R"CSS(
    :root{color-scheme:dark}
    #inv{width:13px;height:17px}
    @media (inverted-colors){#inv{width:27px}}
    @media not (inverted-colors){#inv{height:31px}}
  )CSS");
  context.layout();
  CHECK(p.style().width==13.f);CHECK(p.style().height==17.f);
  CHECK_FALSE(application::detail::windowInvertedColors(native));
  context.setHostInvertedColors(true);context.layout();CHECK(p.style().width==27.f);
  REQUIRE(host.renderIfNeeded().has_value());
  CHECK(p.style().width==13.f);CHECK(p.style().height==17.f);
  context.setHostInvertedColors(false);context.layout();CHECK(p.style().height==31.f);
  REQUIRE(host.renderIfNeeded().has_value());
  CHECK(p.style().height==17.f);
}

TEST_CASE("SDL software presentation does not establish a physical environment blending mode") {
  using B=css::MediaEnvironmentBlending;
  REQUIRE(SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER,"dummy",SDL_HINT_OVERRIDE));
  application::Application app;auto result=app.createWindow();REQUIRE(result);
  auto& host=**result;auto& context=host.ui();
  auto* native=SDL_GetWindowFromID(static_cast<SDL_WindowID>(host.id().value));REQUIRE(native);
  REQUIRE(std::string_view(SDL_GetCurrentVideoDriver())=="dummy");
  auto* mode=SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(native));REQUIRE(mode);
  CHECK(mode->w>0);CHECK(mode->h>0);
  auto& p=host.createElement<ui::Panel>();p.setId("medium");
  context.setStyleSheet(R"CSS(
    #medium{width:13px;height:17px;background-color:transparent}
    @media (environment-blending:opaque){#medium{width:21px}}
    @media (environment-blending:additive){#medium{width:27px}}
    @media (environment-blending:subtractive){#medium{width:39px}}
    @media (environment-blending){#medium{height:29px}}
    @media not (environment-blending){#medium{padding:9px}}
    @media not (environment-blending:opaque){#medium{margin:5px}}
  )CSS");
  const auto unknown=[&] {
    CHECK(p.style().width==13.f);CHECK(p.style().height==17.f);
    CHECK(p.style().padding.left==0.f);
    CHECK((!p.style().margin||p.style().margin->left==0.f));
  };
  context.layout();unknown();
  auto first=host.renderIfNeeded();REQUIRE(first);CHECK(*first);unknown();
  p.setCss("background-color:#112233");context.layout();unknown();
  context.setHostReducedMotion(true);context.layout();unknown();
  REQUIRE(SDL_SetWindowSize(native,400,250));context.invalidatePaint();
  auto resized=host.renderIfNeeded();REQUIRE(resized);CHECK(*resized);unknown();
  for(auto [value,width]:std::initializer_list<std::pair<B,float>>{
      {B::Opaque,21.f},{B::Additive,27.f},{B::Subtractive,39.f}}) {
    context.setHostEnvironmentBlending(value);context.layout();
    CHECK(p.style().width==width);CHECK(p.style().height==29.f);
    REQUIRE(host.renderIfNeeded().has_value());
    CHECK(p.style().width==width);CHECK(p.style().height==29.f);
  }
  context.setHostEnvironmentBlending({});context.layout();unknown();
  REQUIRE(host.renderIfNeeded().has_value());unknown();
}

TEST_CASE("SDL authored navigation is not evidence of discoverable host Back controls") {
  using N=css::MediaNavControls;
  namespace d=ui::declarative;
  REQUIRE(SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER,"dummy",SDL_HINT_OVERRIDE));
  application::Application app;auto result=app.createWindow();REQUIRE(result);
  auto& host=**result;auto& context=host.ui();
  auto* native=SDL_GetWindowFromID(static_cast<SDL_WindowID>(host.id().value));REQUIRE(native);
  REQUIRE(std::string_view(SDL_GetCurrentVideoDriver())=="dummy");
  auto controller=std::make_shared<ui::NavigationController>();
  auto factory=[](const ui::NavigationEntry& entry){return d::Label(entry.destination);};
  controller->add("home",{factory});controller->add("details",{factory});
  REQUIRE(controller->push("home"));REQUIRE(controller->push("details"));
  auto& root=host.createElement<ui::Panel>();root.setId("nav-shell");
  auto& back=root.createElement<ui::Button>("Back");back.setId("authored-back");
  auto& region=root.createElement<ui::NavigationRegion>();region.setController(controller);
  region.createElement<ui::Label>("Details");
  context.setStyleSheet(R"CSS(
    #nav-shell{width:13px;height:17px}
    @media (nav-controls:none){#nav-shell{width:21px}}
    @media (nav-controls:back){#nav-shell{width:27px}}
    @media (nav-controls){#nav-shell{height:29px}}
    @media not (nav-controls){#nav-shell{height:19px}}
  )CSS");
  const auto unknown=[&] {
    CHECK(root.style().width==13.f);CHECK(root.style().height==17.f);
  };
  context.layout();unknown();REQUIRE(host.renderIfNeeded().has_value());unknown();
  CHECK(context.handleNativeBack());CHECK(controller->current()->destination=="home");
  context.layout();unknown();
  CHECK_FALSE(context.handleNativeBack());
  context.setHostNavControls(N::Back);context.layout();
  CHECK(root.style().width==27.f);CHECK(root.style().height==29.f);
  REQUIRE(host.renderIfNeeded().has_value());
  CHECK(root.style().width==27.f);CHECK(root.style().height==29.f);
  REQUIRE(SDL_SetWindowSize(native,400,250));context.invalidatePaint();
  REQUIRE(host.renderIfNeeded().has_value());
  CHECK(root.style().width==27.f);CHECK(root.style().height==29.f);
  REQUIRE(controller->push("details"));context.layout();
  CHECK(context.handleNativeBack());context.layout();CHECK(root.style().width==27.f);
  context.setHostNavControls(N::None);context.layout();
  CHECK(root.style().width==21.f);CHECK(root.style().height==19.f);
  REQUIRE(host.renderIfNeeded().has_value());CHECK(root.style().width==21.f);
  context.setHostNavControls({});context.layout();unknown();
}

TEST_CASE("Owned SDL document has no document scripting but retains compiled C++ interactivity") {
  using S=css::MediaScripting;
  namespace d=ui::declarative;
  REQUIRE(SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER,"dummy",SDL_HINT_OVERRIDE));
  application::Application app;auto result=app.createWindow();REQUIRE(result);
  auto& host=**result;auto& context=host.ui();
  auto* native=SDL_GetWindowFromID(static_cast<SDL_WindowID>(host.id().value));REQUIRE(native);
  d::State<int> count{0};
  d::ElementRef<ui::Button> button;
  d::setContent(context,d::Button().id("compiled").ref(button)
    .bindText(count,[](int n){return std::to_string(n);})
    .onClick([count](const auto&){count.set(count.get()+1);}));
  context.setStyleSheet(R"CSS(
    @property --size{syntax:"<length>";inherits:false;initial-value:113px}
    #compiled{width:var(--size);height:47px}
    @media (scripting:none){@property --size{syntax:"<length>";inherits:false;initial-value:121px}}
    @media (scripting:initial-only){@property --size{syntax:"<length>";inherits:false;initial-value:127px}}
    @media (scripting:enabled){@property --size{syntax:"<length>";inherits:false;initial-value:139px}}
    @media (scripting){#compiled{height:59px}}
    @media not (scripting){#compiled{height:49px}}
  )CSS");
  context.layout();REQUIRE(button.get());
  auto check=[&](float width,float height){
    CHECK(button.get()->style().width==width);CHECK(button.get()->style().height==height);
  };
  check(121.f,49.f);REQUIRE(host.renderIfNeeded().has_value());
  context.dispatchEvent(ui::Input(ui::Action::Down,{5,5}));
  context.dispatchEvent(ui::Input(ui::Action::Up,{5,5}));
  context.update();CHECK(count.get()==1);CHECK(button.get()->text()=="1");
  check(121.f,49.f);REQUIRE(host.renderIfNeeded().has_value());
  REQUIRE(SDL_SetWindowSize(native,400,250));context.invalidatePaint();
  REQUIRE(host.renderIfNeeded().has_value());check(121.f,49.f);
  context.setHostScripting(S::Enabled);context.layout();check(139.f,59.f);
  REQUIRE(host.renderIfNeeded().has_value());check(139.f,59.f);
  context.setHostScripting(S::InitialOnly);context.layout();check(127.f,59.f);
  REQUIRE(SDL_SetWindowSize(native,600,400));context.invalidatePaint();
  REQUIRE(host.renderIfNeeded().has_value());check(127.f,59.f);
  context.setHostScripting({});context.layout();check(113.f,47.f);
  REQUIRE(host.renderIfNeeded().has_value());check(113.f,47.f);
}

TEST_CASE("SDL window geometry and safe area do not establish viewport separation") {
  REQUIRE(SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER,"dummy",SDL_HINT_OVERRIDE));
  application::Application app;auto result=app.createWindow();REQUIRE(result);
  auto& host=**result;auto& context=host.ui();
  const auto id=static_cast<SDL_WindowID>(host.id().value);
  auto* native=SDL_GetWindowFromID(id);REQUIRE(native);
  REQUIRE(std::string_view(SDL_GetCurrentVideoDriver())=="dummy");
  auto& root=host.createElement<ui::Panel>();root.setId("segment-shell");
  root.createElement<ui::Panel>().setId("authored-left");
  root.createElement<ui::Panel>().setId("authored-right");
  context.setStyleSheet(R"CSS(
    #segment-shell{width:113px;height:117px}
    @media (horizontal-viewport-segments:1){#segment-shell{width:121px}}
    @media (horizontal-viewport-segments >= 2){#segment-shell{width:139px}}
    @media not (horizontal-viewport-segments){#segment-shell{width:199px}}
    @media (vertical-viewport-segments:1){#segment-shell{height:119px}}
    @media (vertical-viewport-segments >= 2){#segment-shell{height:129px}}
    @media not (vertical-viewport-segments){#segment-shell{height:199px}}
  )CSS");
  auto check=[&](float w,float h){context.layout();CHECK(root.style().width==w);CHECK(root.style().height==h);};
  check(113,117);REQUIRE(host.renderIfNeeded().has_value());check(113,117);
  // A supplied safe area models edge occlusion, not an interior hinge.
  auto metrics=context.viewportMetrics();metrics.safeArea={20,30,10,15};
  context.setViewportMetrics(metrics);check(113,117);
  REQUIRE(host.renderIfNeeded().has_value());check(113,117);
  CHECK(context.viewportMetrics().safeArea==(ui::Insets{20,30,10,15}));
  context.setHostViewportSegments({1,1});check(121,119);
  context.setHostViewportSegments({2,1});check(139,119);
  REQUIRE(host.renderIfNeeded().has_value());check(139,119);
  // Process an actual SDL resize through the application's event route.
  REQUIRE(SDL_SetWindowSize(native,400,650));
  SDL_Event event{};event.window.windowID=id;event.type=SDL_EVENT_WINDOW_RESIZED;
  REQUIRE(SDL_PushEvent(&event));
  event={};event.type=SDL_EVENT_QUIT;REQUIRE(SDL_PushEvent(&event));
  REQUIRE(app.run().has_value());
  CHECK(context.viewportMetrics().size==(ui::Size{400,650}));
  check(139,119);REQUIRE(host.renderIfNeeded().has_value());check(139,119);
  context.setHostViewportSegments({1,2});check(121,129);
  REQUIRE(host.renderIfNeeded().has_value());check(121,129);
  context.setHostViewportSegments({{},2});check(113,129);
  context.setHostViewportSegments({});check(113,117);
  REQUIRE(host.renderIfNeeded().has_value());check(113,117);
}

TEST_CASE("Owned SDL bitmap display reports grid zero without guessing scan mode") {
  using S=css::MediaScan;
  REQUIRE(SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER,"dummy",SDL_HINT_OVERRIDE));
  application::Application app;auto result=app.createWindow();REQUIRE(result);
  auto& host=**result;auto& context=host.ui();
  const auto id=static_cast<SDL_WindowID>(host.id().value);
  auto* native=SDL_GetWindowFromID(id);REQUIRE(native);
  REQUIRE(std::string_view(SDL_GetCurrentVideoDriver())=="dummy");
  auto& root=host.createElement<ui::Panel>();root.setId("bitmap");
  auto& text=root.createElement<ui::Label>("Bitmap text");text.setCss("font-size:19px");
  context.setStyleSheet(R"CSS(
    @property --size{syntax:"<length>";inherits:false;initial-value:113px}
    #bitmap{width:var(--size);height:117px}
    @media (grid:0){@property --size{syntax:"<length>";inherits:false;initial-value:121px}}
    @media (grid){@property --size{syntax:"<length>";inherits:false;initial-value:139px}}
    @media (scan:progressive){#bitmap{height:119px}}
    @media (scan:interlace){#bitmap{height:129px}}
    @media not (scan){#bitmap{height:143px}}
  )CSS");
  auto check=[&](float w,float h){context.layout();CHECK(root.style().width==w);CHECK(root.style().height==h);};
  check(121,117);REQUIRE(host.renderIfNeeded().has_value());check(121,117);
  text.setCss("font-size:37px");check(121,117);
  REQUIRE(host.renderIfNeeded().has_value());check(121,117);
  context.setHostDisplayCharacteristics({true,S::Interlace});check(139,129);
  REQUIRE(host.renderIfNeeded().has_value());check(139,129);
  REQUIRE(SDL_SetWindowSize(native,400,650));
  SDL_Event event{};event.window.windowID=id;event.type=SDL_EVENT_WINDOW_RESIZED;REQUIRE(SDL_PushEvent(&event));
  event={};event.type=SDL_EVENT_QUIT;REQUIRE(SDL_PushEvent(&event));
  REQUIRE(app.run().has_value());
  CHECK(context.viewportMetrics().size==(ui::Size{400,650}));
  check(139,129);REQUIRE(host.renderIfNeeded().has_value());check(139,129);
  context.setHostDisplayCharacteristics({false,S::Progressive});check(121,119);
  context.setHostDisplayCharacteristics({false,S::NotApplicable});check(121,143);
  REQUIRE(host.renderIfNeeded().has_value());check(121,143);
  context.setHostDisplayCharacteristics({{},S::Interlace});check(113,129);
  context.setHostDisplayCharacteristics({});check(113,117);
  REQUIRE(host.renderIfNeeded().has_value());check(113,117);
}

TEST_CASE("Windows active scan paths require stable and unanimous output evidence") {
  using namespace application::detail;
  using S=css::MediaScan;
  using Paths=std::vector<WindowsScanPath>;
  CHECK(windowsScanOrdering(1)==S::Progressive);
  CHECK(windowsScanOrdering(2)==S::Interlace);CHECK(windowsScanOrdering(3)==S::Interlace);
  for(auto invalid:{0u,4u,0xffffffffu})CHECK_FALSE(windowsScanOrdering(invalid));
  WindowsScanPath first{.sourceAdapter=1,.targetAdapter=2,.sourceId=3,.targetId=4,
    .active=true,.available=true,.physical=true,.pathOrdering=1,.targetOrdering=1};
  CHECK_FALSE(windowsScanConsensus(Paths{}));
  CHECK(windowsScanConsensus(Paths{first})==S::Progressive);
  auto other=first;other.targetId=5;
  CHECK(windowsScanConsensus(Paths{first,other})==S::Progressive);
  CHECK_FALSE(windowsScanConsensus(Paths{first,first}));
  other.sourceId=9;CHECK_FALSE(windowsScanConsensus(Paths{first,other}));
  other=first;other.targetId=5;other.pathOrdering=2;other.targetOrdering=2;
  CHECK_FALSE(windowsScanConsensus(Paths{first,other}));
  first.pathOrdering=3;first.targetOrdering=3;
  CHECK(windowsScanConsensus(Paths{first,other})==S::Interlace);
  other.pathOrdering=1;CHECK_FALSE(windowsScanConsensus(Paths{first,other}));
  other.pathOrdering=0;CHECK(windowsScanConsensus(Paths{first,other})==S::Interlace);
  other.targetOrdering=0;CHECK_FALSE(windowsScanConsensus(Paths{first,other}));
  other.targetOrdering.reset();CHECK_FALSE(windowsScanConsensus(Paths{first,other}));
  other.pathOrdering=2;CHECK(windowsScanConsensus(Paths{first,other})==S::Interlace);
  other.available=false;CHECK_FALSE(windowsScanConsensus(Paths{first,other}));
  other.available=true;other.active=false;CHECK_FALSE(windowsScanConsensus(Paths{first,other}));
  other.active=true;other.physical=false;CHECK_FALSE(windowsScanConsensus(Paths{first,other}));
  other.physical=true;other.pathOrdering=4;CHECK_FALSE(windowsScanConsensus(Paths{first,other}));
  other.pathOrdering=2;
  std::optional<Paths> sample=Paths{first,other};
  CHECK(stableWindowsScan(sample,sample)==S::Interlace);
  CHECK_FALSE(stableWindowsScan(sample,{}));
  auto changed=*sample;changed[1].signature[8]=99;
  CHECK_FALSE(stableWindowsScan(sample,changed)); // same monitor/mode kind, different timing
  changed=*sample;changed[1].targetAdapter=9;CHECK_FALSE(stableWindowsScan(sample,changed));
  changed=*sample;changed.pop_back();CHECK_FALSE(stableWindowsScan(sample,changed));
  changed=*sample;changed[0].available=false;CHECK_FALSE(stableWindowsScan(changed,changed));
}

TEST_CASE("Sampled output scan changes recascade while explicit embedding overrides survive") {
  using namespace application::detail;using S=css::MediaScan;
  using Output=css::MediaOutputCapabilities;using namespace std::chrono_literals;
  WindowOutputSampler sampler;WindowOutputSampler::Clock::time_point now{};
  ui::Context c;c.resize({800,600});
  auto& p=c.createElement<ui::Panel>();p.setId("scan-sample");
  c.setStyleSheet(R"CSS(
    @property --size{syntax:"<length>";inherits:false;initial-value:13px}
    #scan-sample{width:var(--size);height:17px}
    @media (scan:progressive){@property --size{syntax:"<length>";inherits:false;initial-value:21px}}
    @media (scan:interlace){@property --size{syntax:"<length>";inherits:false;initial-value:39px}
      Panel#scan-sample::before{content:"";width:12px;height:7px;background-color:green}}
    @media (grid:0){#scan-sample{height:19px}}
    @media not (scan){#scan-sample{height:29px}}
  )CSS");
  c.setHostDisplayCharacteristics({false,{}});
  Output first{.scan=S::Progressive},second{.scan=S::Interlace};
  int reads=0;
  auto reader=[&](OutputIdentity key){++reads;return key==11?first:second;};
  auto verify=[&](float w,float h,bool before){c.layout();CHECK(p.style().width==w);CHECK(p.style().height==h);CHECK(p.style().generatedText[0].present==before);};
  verify(13,19,false);
  sampler.refresh(c,now,11,reader);verify(21,19,false);
  sampler.refresh(c,now+100ms,11,reader);CHECK(reads==1);verify(21,19,false);
  sampler.refresh(c,now+200ms,22,reader);CHECK(reads==2);verify(39,19,true);
  c.setHostDisplayCharacteristics({false,S::NotApplicable});verify(13,29,false);
  second.scan=S::Progressive;
  sampler.refresh(c,now+2s,22,reader);CHECK(reads==3);verify(13,29,false);
  c.setHostDisplayCharacteristics({false,{}});verify(21,19,false);
  sampler.refresh(c,now+2s,0,reader);CHECK(reads==3);verify(13,19,false);
  sampler.refresh(c,now+2s,22,reader);CHECK(reads==4);verify(21,19,false);
  second.scan.reset();sampler.reset();
  sampler.refresh(c,now+2s,22,reader);CHECK(reads==5);verify(13,19,false);
  CHECK(c.viewportMetrics().size==(ui::Size{800,600}));
}

TEST_CASE("Display mode events invalidate stale sampled scan facts before the next window render") {
  using S=css::MediaScan;
  REQUIRE(SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER,"dummy",SDL_HINT_OVERRIDE));
  application::Application app;auto result=app.createWindow();REQUIRE(result);
  auto& host=**result;auto& context=host.ui();
  auto* native=SDL_GetWindowFromID(static_cast<SDL_WindowID>(host.id().value));REQUIRE(native);
  auto& p=host.createElement<ui::Panel>();p.setId("scan-event");
  context.setStyleSheet(R"CSS(
    #scan-event{width:13px;height:17px}
    @media (scan:progressive){#scan-event{width:21px}}
    @media (grid:0){#scan-event{height:19px}}
  )CSS");
  context.setHostOutputCapabilities({.scan=S::Progressive});context.layout();
  CHECK(p.style().width==21.f);CHECK(p.style().height==19.f);
  // The software display cannot verify any scan order. A real platform
  // display notification triggers refresh without relying on a resize.
  SDL_Event event{};event.type=SDL_EVENT_DISPLAY_CURRENT_MODE_CHANGED;
  event.display.displayID=SDL_GetDisplayForWindow(native);REQUIRE(event.display.displayID);
  REQUIRE(SDL_PushEvent(&event));
  event={};event.type=SDL_EVENT_QUIT;REQUIRE(SDL_PushEvent(&event));
  REQUIRE(app.run().has_value());
  context.layout();CHECK(p.style().width==13.f);CHECK(p.style().height==19.f);
}

TEST_CASE("Android Data Saver excludes ambiguous UID restrictions and changing observations") {
  using application::detail::androidReducedDataPreference;
  constexpr std::uint64_t disabled=5,whitelisted=6,enabled=7,replaced=10;
  CHECK(androidReducedDataPreference(disabled,disabled)==false);
  CHECK(androidReducedDataPreference(whitelisted,whitelisted)==true);
  CHECK_FALSE(androidReducedDataPreference(enabled,enabled));
  CHECK_FALSE(androidReducedDataPreference(0,0));
  CHECK_FALSE(androidReducedDataPreference(whitelisted,replaced));
  CHECK_FALSE(androidReducedDataPreference(disabled,whitelisted));
  CHECK_FALSE(androidReducedDataPreference(whitelisted,0));
  CHECK_FALSE(androidReducedDataPreference(0,disabled));
}

TEST_CASE("Reduced-data host sampling expires stale facts and updates the fixed viewport") {
  using application::detail::ReducedDataSampler;
  using namespace ui;
  Context c;c.resize({800,600});
  auto& p=c.createElement<Panel>();p.setId("data-sampler");
  c.setStyleSheet(R"CSS(
    #data-sampler{width:13px;height:17px}
    @media (prefers-reduced-data:reduce){#data-sampler{width:31px}}
    @media (prefers-reduced-data:no-preference){#data-sampler{height:23px}}
  )CSS");
  ReducedDataSampler sampler;auto now=ReducedDataSampler::Clock::now();
  std::optional<bool> data;int reads=0;
  auto reader=[&]{++reads;return data;};
  auto verify=[&](float w,float h){c.layout();CHECK(p.style().width==w);CHECK(p.style().height==h);};
  sampler.refresh(c,now,reader);verify(13,17);
  data=true;sampler.refresh(c,now+std::chrono::milliseconds(999),reader);verify(13,17);CHECK(reads==1);
  sampler.refresh(c,now+std::chrono::seconds(1),reader);verify(31,17);CHECK(reads==2);
  data=false;sampler.refresh(c,now+std::chrono::seconds(2),reader);verify(13,23);
  data.reset();sampler.refresh(c,now+std::chrono::seconds(3),reader);verify(13,17);
  data=true;sampler.reset();sampler.refresh(c,now+std::chrono::seconds(3),reader);verify(31,17);
}

#if !defined(__APPLE__) && !defined(__ANDROID__)
TEST_CASE("Desktop reduced-data stays unknown absent a verified host preference") {
  REQUIRE(SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER,"dummy",SDL_HINT_OVERRIDE));
  application::Application app;auto result=app.createWindow();REQUIRE(result);
  auto& host=**result;auto& context=host.ui();
  auto* native=SDL_GetWindowFromID(static_cast<SDL_WindowID>(host.id().value));REQUIRE(native);
  auto& p=host.createElement<ui::Panel>();p.setId("desktop-data");
  context.setStyleSheet(R"CSS(
    @property --size{syntax:"<length>";inherits:false;initial-value:13px}
    #desktop-data{width:var(--size);height:17px}
    @media (prefers-reduced-data:reduce){@property --size{syntax:"<length>";inherits:false;initial-value:31px}
      Panel#desktop-data::before{content:"";width:12px;height:7px;background-color:green}}
    @media not (prefers-reduced-data){#desktop-data{height:23px}}
    @media (prefers-reduced-data:no-preference){#desktop-data{height:29px}}
  )CSS");
  auto verify=[&](float w,float h,bool generated){
    REQUIRE(host.renderIfNeeded().has_value());
    context.layout();CHECK(p.style().width==w);CHECK(p.style().height==h);
    CHECK(p.style().generatedText[0].present==generated);
  };
  verify(13,17,false);
  context.setHostReducedData(true);verify(31,17,true);
  REQUIRE(SDL_SetWindowSize(native,430,310));context.invalidatePaint();verify(31,17,true);
  context.setHostReducedData(false);verify(13,29,false);
  REQUIRE(SDL_SetWindowSize(native,510,340));context.invalidatePaint();verify(13,29,false);
  context.setHostReducedData({});verify(13,17,false);
}
#endif
