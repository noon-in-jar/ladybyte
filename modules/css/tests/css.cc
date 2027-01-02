#include <ladybyte/css/scope.h>
#include <ladybyte/css.h>
#include <ladybyte/css/detail/length.h>
#include <ladybyte/css/detail/property_value.h>
#include <ladybyte/css/detail/property_evaluation.h>
#include <ladybyte/css/detail/math.h>
#include <ladybyte/css/detail/color.h>
#include <ladybyte/css/detail/color_function.h>
#include <ladybyte/css/detail/color_space_conversion.h>
#include <ladybyte/css/detail/color_interpolation.h>
#include <ladybyte/css/detail/color_expression.h>
#include <ladybyte/css/detail/light_dark.h>
#include <ladybyte/css/detail/system_color.h>
#include <catch2/catch_approx.hpp>

#include <catch2/catch_test_macros.hpp>
using namespace ladybyte::css;

TEST_CASE("CSS system color roles are lexical semantic values with standard aliases") {
  using namespace ladybyte::css::detail;
  using C=SystemColor;
  constexpr std::pair<std::string_view,C> cases[]={
    {"AccentColor",C::AccentColor},{"AccentColorText",C::AccentColorText},{"ActiveText",C::ActiveText},
    {"ButtonBorder",C::ButtonBorder},{"ButtonFace",C::ButtonFace},{"ButtonText",C::ButtonText},
    {"Canvas",C::Canvas},{"CanvasText",C::CanvasText},{"Field",C::Field},{"FieldText",C::FieldText},
    {"GrayText",C::GrayText},{"Highlight",C::Highlight},{"HighlightText",C::HighlightText},
    {"LinkText",C::LinkText},{"Mark",C::Mark},{"MarkText",C::MarkText},
    {"SelectedItem",C::SelectedItem},{"SelectedItemText",C::SelectedItemText},{"VisitedText",C::VisitedText},
    {"ActiveBorder",C::ButtonBorder},{"ActiveCaption",C::Canvas},{"AppWorkspace",C::Canvas},
    {"Background",C::Canvas},{"ButtonHighlight",C::ButtonFace},{"ButtonShadow",C::ButtonFace},
    {"CaptionText",C::CanvasText},{"InactiveBorder",C::ButtonBorder},{"InactiveCaption",C::Canvas},
    {"InactiveCaptionText",C::GrayText},{"InfoBackground",C::Canvas},{"InfoText",C::CanvasText},
    {"Menu",C::Canvas},{"MenuText",C::CanvasText},{"Scrollbar",C::Canvas},
    {"ThreeDDarkShadow",C::ButtonBorder},{"ThreeDFace",C::ButtonFace},{"ThreeDHighlight",C::ButtonBorder},
    {"ThreeDLightShadow",C::ButtonBorder},{"ThreeDShadow",C::ButtonBorder},
    {"Window",C::Canvas},{"WindowFrame",C::ButtonBorder},{"WindowText",C::CanvasText}
  };
  CHECK(std::size(cases)==42);
  for(auto [name,role]:cases) {
    CHECK(systemColor(name)==role);
    CHECK(!parseSrgbLiteral(name));
    std::string upper(name);for(auto& c:upper)if(c>='a'&&c<='z')c+='A'-'a';
    CHECK(systemColor(upper)==role);
  }
  CHECK(systemColor(R"(C\61 nvasText)")==C::CanvasText);
  CHECK(!systemColor("currentColor"));CHECK(!systemColor("canvas/**/text"));
  CHECK(!systemColor("Canvas Text"));CHECK(!systemColor("red"));
}

TEST_CASE("CSS named palette and hexadecimal literals use exact lexical sRGB") {
  using namespace ladybyte::css::detail;
  CHECK(std::size(namedSrgbColors)==148);
  for(const auto& item:namedSrgbColors) {
    auto parsed=parseSrgbLiteral(item.name);REQUIRE(parsed);
    CHECK(*parsed==srgb24(item.rgb));
    auto upper=std::string(item.name);for(char& c:upper)if(c>='a'&&c<='z')c-='a'-'A';
    CHECK(parseSrgbLiteral(upper)==parsed);
  }
  CHECK(parseSrgbLiteral("AliceBlue")==(SrgbColor{240,248,255,255}));
  CHECK(parseSrgbLiteral("REBECCAPURPLE")==(SrgbColor{102,51,153,255}));
  CHECK(parseSrgbLiteral(R"(r\65 beccapurple)")==(SrgbColor{102,51,153,255}));
  CHECK(parseSrgbLiteral("darkgrey")==parseSrgbLiteral("darkgray"));
  CHECK(parseSrgbLiteral("grey")==parseSrgbLiteral("gray"));
  CHECK(parseSrgbLiteral("aqua")==parseSrgbLiteral("cyan"));
  CHECK(parseSrgbLiteral("fuchsia")==parseSrgbLiteral("magenta"));
  CHECK(parseSrgbLiteral("green")==(SrgbColor{0,128,0,255}));
  CHECK(parseSrgbLiteral("lime")==(SrgbColor{0,255,0,255}));
  CHECK(parseSrgbLiteral("TrAnSpArEnT")==(SrgbColor{0,0,0,0}));
  CHECK(parseSrgbLiteral("/*a*/ #AbC /*b*/")==(SrgbColor{170,187,204,255}));
  CHECK(parseSrgbLiteral("#AbCd")==(SrgbColor{170,187,204,221}));
  CHECK(parseSrgbLiteral("#123456")==(SrgbColor{18,52,86,255}));
  CHECK(parseSrgbLiteral("#01020304")==(SrgbColor{1,2,3,4}));
  CHECK(parseSrgbLiteral(R"(#\66 00)")==(SrgbColor{255,0,0,255}));
  CHECK(parseSrgbLiteral(R"(#\31 234)")==(SrgbColor{17,34,51,68}));
  CHECK(colorKeyword(R"(CURRENT\63 olor)")=="currentcolor");
  for(auto invalid:{"", "reddish", "red blue", "re/**/d", R"("red")", "#12", "#12345", "#1234567",
      "#123456789", "#g00", "#f/**/00", "#f00 #000", "currentColor", "CanvasText", "rgb(0,0,0)"})
    CHECK_FALSE(parseSrgbLiteral(invalid));
}

TEST_CASE("RGB and HSL absolute functional colors preserve grammar, precision and missing channels") {
  using namespace ladybyte::css::detail;
  struct Example {std::string_view text;SrgbColor color;};
  constexpr Example cases[]={
    {"rgb(255, 0, 25.5)",{255,0,26,255}},{"rgba(255, 0, 0)",{255,0,0,255}},
    {"rgb(0, 128, 255, .5)",{0,128,255,128}},{"rgb(50% 64 10% / 25%)",{128,64,26,64}},
    {"rgba(100%, 20%, 0%, 40%)",{255,51,0,102}},{"rgb(10%20%30%)",{26,51,77,255}},
    {"rgb(10/**/20/**/30)",{10,20,30,255}},{"rgb(-12 300 50% / 150%)",{0,255,128,255}},
    {"rgb(none 50% none / none)",{0,128,0,0}},{"rgb(none none none)",{0,0,0,255}},
    {R"(r\67 b(12 34 56/50%))",{12,34,56,128}},
    {"hsl(120, 100%, 50%)",{0,255,0,255}},{"hsla(120, 100%, 50%, 25%)",{0,255,0,64}},
    {"hsl(120 30 50)",{89,166,89,255}},{"hsl(90 50% 50% / .5)",{128,191,64,128}},
    {"hsl(-120deg 100 50)",{0,0,255,255}},{"hsl(.5turn 100% 50%)",{0,255,255,255}},
    {"hsl(200grad 100% 50%)",{0,255,255,255}},{"hsl(3.141592653589793rad 100% 50%)",{0,255,255,255}},
    {"hsl(1080 100% 50%)",{255,0,0,255}},{"hsl(none 100 50 / none)",{255,0,0,0}},
    {"hsl(30 -50 60%)",{153,153,153,255}},{"hsl(120 none 50%)",{128,128,128,255}},
    {"hsl(120 100 none)",{0,0,0,255}},
    {"rgb(calc(25 * 4) min(90, 200) clamp(0, 280, 255) / calc(1 / 4))",{100,90,255,64}},
    {"rgb(calc(10% * 3) calc(100% - 50%) calc(20% / 2) / calc(40% + 10%))",{77,128,26,128}},
    {"rgb(calc(infinity) calc(-infinity * 1%) calc(NaN) / calc(1 / 0))",{255,0,0,255}},
    {"rgb(calc(infinity * 1%) calc(0 / 0) 0 / calc(-infinity * 1%))",{255,0,0,0}},
    {"rgb(calc(50% / 25% * 20) mod(65%, 20%) round(44%, 10%))",{40,13,102,255}},
    {"hsl(calc(1turn + 120deg) calc(5 * 20%) 50 / calc(30% * 2))",{0,255,0,153}},
    {"hsl(calc(infinity * 1deg) 100% 50%)",{255,0,0,255}},
    {"hsl(calc(-infinity) 100 50 / calc(NaN))",{255,0,0,0}}
  };
  for(auto example:cases) {
    INFO(example.text);CHECK(parseSrgbColor(example.text)==example.color);
  }
  for(auto invalid:{"rgb()","rgb(1 2)","rgb(1 2 3 4)","rgb(1,2 3)","rgb(1 2,3)","rgb(1%,2,3%)",
      "rgb(1,2,3 / .5)","rgb(1,2,3,)","rgb(1,,2,3)","rgb(1 2 3 /)","rgb(1 2 3 / / 1)",
      "rgb(1,2,none)","rgb(1,2,3,none)","rgb(0deg 0 0)","rgb(red 0 0)","rgb(1px 2 3)",
      "rgb(1px 2px 3px)","rgb (1 2 3)","rgb/**/(1 2 3)","rgb(1 2 3) red",
      "rgb(1 2 3","rgb(1 2 3))","rgb(calc(10% + 5) 0 0)","rgb(calc(10% + 5px) 0 0)",
      "rgb(calc(1px) 0 0)","rgb(calc(1deg) 0 0)","rgb(calc(10) 0 0 / 1deg)",
      "hsl(120, 50, 50)","hsl(120% 50% 50%)","hsl(0 10deg 50%)","hsl(0, 50%, none)",
      "hsl(0 50% 50% / .5 / .5)","hsl(calc(1px) 50% 50%)","rgb(from red r g b)"}) {
    INFO(invalid);CHECK(!parseSrgbColor(invalid));
  }
  auto typed=parseColorFunction("hsl(none 135% 60% / none)");
  REQUIRE(typed);CHECK(typed->space==FunctionalColorSpace::Hsl);
  CHECK(!typed->channels[0]);CHECK(typed->channels[1]==1.35);CHECK(!typed->alpha);
  CHECK(parseColorFunction("rgb(127.25 0 0)")->channels[0]==127.25/255.);
  LengthContext context;context.em=24;context.viewportWidth=400;context.viewportHeight=300;
  CHECK(parseSrgbColor("rgb(calc(100 + 1em / 1px) calc(10vw / 1px) 0)",context)==(SrgbColor{124,40,0,255}));
  CHECK(!parseSrgbColor("rgb(calc(100 + 1em / 1px) 0 0)"));
  CHECK(!parseSrgbColor("rgb(calc((10% + 10px) / 1px) 0 0)",context));
}

TEST_CASE("HWB absolute functions preserve channels and convert achromatic colors before quantization") {
  using namespace ladybyte::css::detail;
  struct Example {std::string_view text;SrgbColor color;};
  constexpr Example examples[]={
    {"hwb(150 20% 10%)",{51,230,140,255}},
    {"hwb(320 30% 40%)",{153,77,128,255}},
    {"hwb(45 40% 80%)",{85,85,85,255}},
    {"hwb(0 200% 100%)",{170,170,170,255}},
    {"hwb(0 50% 150%)",{64,64,64,255}},
    {"hwb(.5turn 0 0 / 25%)",{0,255,255,64}},
    {"hwb(-120deg 10% 20 / .5)",{26,26,204,128}},
    {"hwb(none none none / none)",{255,0,0,0}},
    {"hwb(120 none 50%)",{0,128,0,255}},
    {"hwb(calc(60deg + 30deg) calc(10% * 2) 10 / calc(50% + 10%))",{140,230,51,153}},
    {"hwb(calc(infinity) 20% 10%)",{230,51,51,255}},
    {"hwb(0 1e308 1e308)",{128,128,128,255}},
    {"hwb(0 calc(infinity) calc(infinity))",{128,128,128,255}},
    {"hwb(0 25% 25% / calc(NaN))",{191,64,64,0}},
  };
  for(auto example:examples) {INFO(example.text);CHECK(parseSrgbColor(example.text)==example.color);}
  for(auto invalid:{"hwba(0 0 0)", "hwb(0,0%,0%)", "hwb(0 0% 0%, .5)",
                    "hwb(0% 0 0)", "hwb(0 1deg 0)", "hwb(0 2px 0)",
                    "hwb(0 0 0 / 1deg)", "hwb(0 0)", "hwb(0 0 0 1)",
                    "hwb(0 0 0 /)", "hwb (0 0 0)", "hwb(from red h w b)",
                    "hwb(0 calc(10% + 5) 0)"}) {
    INFO(invalid);CHECK_FALSE(parseColorFunction(invalid));
  }
  auto typed=parseColorFunction("hwb(none -20% 135% / none)");
  REQUIRE(typed);CHECK(typed->space==FunctionalColorSpace::Hwb);
  CHECK_FALSE(typed->channels[0]);CHECK(typed->channels[1]==-.2);
  CHECK(typed->channels[2]==1.35);CHECK_FALSE(typed->alpha);
  auto out=parseColorFunction("hwb(0 -10% 10%)");REQUIRE(out);
  const auto rgb=floatingSrgb(*out);
  CHECK(rgb[0]==Catch::Approx(.9));CHECK(rgb[1]==Catch::Approx(-.1));
  CHECK(rgb[2]==Catch::Approx(-.1));
  LengthContext context;context.em=20;context.viewportWidth=400;context.viewportHeight=300;
  CHECK(parseSrgbColor("hwb(calc(1em / 1px * 6) calc(10vw / 1px) 20)",context)==(SrgbColor{102,204,102,255}));
}

TEST_CASE("Lab LCH and OKLab OKLCh use native coordinates, D50 adaptation and floating sRGB") {
  using namespace ladybyte::css::detail;
  using Space=FunctionalColorSpace;
  // CSS Color 4 §10.9 reference color #7654CD, its two Cartesian
  // representations, and independently calculated polar equivalents.
  for(auto notation:{"lab(44.35772% 36.0479 -58.9859)",
        "lch(44.35772 69.1287747 301.4302453)",
        "oklab(54.43237% .0681665 -.1656703)",
        "oklch(.5443237 .1791460857 -67.6348536deg)"}) {
    INFO(notation);
    auto color=parseColorFunction(notation);REQUIRE(color);
    auto rgb=floatingSrgb(*color);
    CHECK(rgb[0]==Catch::Approx(118./255.).margin(0.000002));
    CHECK(rgb[1]==Catch::Approx(84./255.).margin(0.000002));
    CHECK(rgb[2]==Catch::Approx(205./255.).margin(0.000002));
    CHECK(projectSrgb(*color)==(SrgbColor{118,84,205,255}));
  }
  CHECK(parseSrgbColor("lab(50 0 0)")==SrgbColor{119,119,119,255});
  CHECK(parseSrgbColor("oklab(50% 0 0)")==SrgbColor{99,99,99,255});
  auto nearBlack=parseColorFunction("lab(1e-20 0 0)");REQUIRE(nearBlack);
  auto nearBlackRgb=floatingSrgb(*nearBlack);
  CHECK(std::all_of(nearBlackRgb.begin(),nearBlackRgb.end(),[](double x){return x>0.&&x<1e-18;}));
  CHECK(parseSrgbColor("lab(-1 100 -100 / 50%)")==SrgbColor{0,0,0,128});
  CHECK(parseSrgbColor("lch(300 200 70 / .5)")==SrgbColor{255,255,255,128});
  CHECK(parseSrgbColor("oklab(1.5 .2 -.4)")==SrgbColor{255,255,255,255});
  CHECK(parseSrgbColor("oklch(-.5 .4 200 / 20%)")==SrgbColor{0,0,0,51});
  CHECK(parseSrgbColor("lab(none none none / none)")==SrgbColor{0,0,0,0});
  CHECK(parseSrgbColor("oklch(50% -150% 1turn)")==parseSrgbColor("oklab(.5 0 0)"));
  CHECK(parseSrgbColor("lch(40 -20 40)")==parseSrgbColor("lab(40 0 0)"));
  CHECK(parseSrgbColor("lch(50 25 .25turn)")==parseSrgbColor("lab(50 0 25)"));
  CHECK(parseSrgbColor("oklch(.6 .1 200grad)")==parseSrgbColor("oklab(.6 -.1 0)"));
  auto l=parseColorFunction("LAB(50% 140% -150% / none)");REQUIRE(l);
  CHECK(l->space==Space::Lab);CHECK(l->channels[0]==50.);
  CHECK(*l->channels[1]==Catch::Approx(175.));CHECK(*l->channels[2]==Catch::Approx(-187.5));
  CHECK_FALSE(l->alpha);
  auto o=parseColorFunction("oklab(50% 70% -80% / 25%)");REQUIRE(o);
  CHECK(o->space==Space::Oklab);CHECK(o->channels[0]==.5);
  CHECK(*o->channels[1]==Catch::Approx(.28));CHECK(*o->channels[2]==Catch::Approx(-.32));
  CHECK(o->alpha==.25);
  auto c=parseColorFunction("lch(none 180% -340deg)");REQUIRE(c);
  CHECK(c->space==Space::Lch);CHECK_FALSE(c->channels[0]);CHECK(c->channels[1]==270.);
  CHECK(*c->channels[2]==Catch::Approx(20.));
  auto p=parseColorFunction("oklch(.5 125% none)");REQUIRE(p);
  CHECK(p->space==Space::Oklch);CHECK(p->channels[1]==.5);CHECK_FALSE(p->channels[2]);
  auto mixed=parseColorFunction("oklch(calc(25% * 2) calc(10% + 15%) calc(1turn + 90deg) / calc(1 / 4))");
  REQUIRE(mixed);CHECK(mixed->channels[0]==.5);CHECK(*mixed->channels[1]==Catch::Approx(.1));
  CHECK(*mixed->channels[2]==Catch::Approx(90.));CHECK(mixed->alpha==.25);
  // Wide colors must remain wide until paint; the current byte projection
  // maps them only at the actual-value paint boundary.
  auto wide=parseColorFunction("oklch(.65 .4 40)");REQUIRE(wide);
  auto rgb=floatingSrgb(*wide);CHECK(rgb[0]>1.);CHECK(rgb[1]<0.);
  auto cieWide=parseColorFunction("lab(50 160 -160)");REQUIRE(cieWide);
  auto raw=floatingSrgb(*cieWide);
  CHECK(std::any_of(raw.begin(),raw.end(),[](double x){return x<0.||x>1.;}));
  for(auto extreme:{"lab(50 1e308 -1e308)","oklab(.5 calc(infinity) calc(-infinity))",
        "oklch(.7 calc(infinity) 90)","lch(50 1e308 270)"}) {
    INFO(extreme);auto parsed=parseColorFunction(extreme);REQUIRE(parsed);
    auto floating=floatingSrgb(*parsed);
    CHECK(std::all_of(floating.begin(),floating.end(),[](double x){return std::isfinite(x);}));
  }
  CHECK(parseColorFunction("lab(calc(infinity) 0 0)")->channels[0]==100.);
  CHECK(parseColorFunction("oklch(.5 calc(-infinity) 0)")->channels[1]==0.);
  CHECK(parseColorFunction("oklab(calc(NaN) 0 0)")->channels[0]==0.);
  LengthContext context;context.em=20;context.viewportWidth=400;context.viewportHeight=300;
  CHECK(parseSrgbColor("lab(calc(30 + 1em / 1px) 0 0)",context)==SrgbColor{119,119,119,255});
  CHECK(parseSrgbColor("oklab(calc(10vw / 100px + .1) 0 0)",context)==SrgbColor{99,99,99,255});
  for(auto invalid:{"lab(50,0,0)","lch(50 25% 60%)","oklab(.5 1deg 0)","oklch(.5 .1 0px)",
        "lab(50% 0 0 / 3deg)","lab(50 0)","lch(50 0 0 1)","oklch(.5 .1 0 /)",
        "oklab(.5 calc(10% + 2) 0)","lab(from red l a b)","lch(50 50 0) red",
        "oklab (.5 0 0)","lab(50px 0 0)","lcha(50 0 0)"}) {
    INFO(invalid);CHECK_FALSE(parseColorFunction(invalid));
  }
}

TEST_CASE("Explicit color() preserves RGB and XYZ coordinates and converts predefined color spaces") {
  using namespace ladybyte::css::detail;
  using Space=FunctionalColorSpace;
  constexpr std::pair<std::string_view,Space> spaces[]{
    {"srgb",Space::Srgb},{"srgb-linear",Space::SrgbLinear},
    {"display-p3",Space::DisplayP3},{"display-p3-linear",Space::DisplayP3Linear},
    {"a98-rgb",Space::A98Rgb},{"prophoto-rgb",Space::ProPhotoRgb},
    {"rec2020",Space::Rec2020},{"xyz",Space::XyzD65},
    {"xyz-d50",Space::XyzD50},{"xyz-d65",Space::XyzD65}
  };
  for(auto [name,space]:spaces) {
    auto prefix="color("+std::string(name)+" ";
    auto typed=parseColorFunction(prefix+"120% -25% none / 30%)");REQUIRE(typed);
    CHECK(typed->space==space);CHECK(typed->explicitColor);CHECK_FALSE(typed->legacy);
    CHECK(typed->channels[0]==1.2);CHECK(typed->channels[1]==-.25);
    CHECK_FALSE(typed->channels[2]);CHECK(typed->alpha==.3);
    CHECK(parseSrgbColor(prefix+"0 0 0)")==SrgbColor{0,0,0,255});
    CHECK(parseSrgbColor(prefix+"none none none / none)")==SrgbColor{0,0,0,0});
    auto math=parseColorFunction(prefix+"calc(125% * 2) calc(-.5) calc(NaN) / calc(1 / 4))");
    REQUIRE(math);CHECK(math->channels[0]==2.5);CHECK(math->channels[1]==-.5);
    CHECK(math->channels[2]==0.);CHECK(math->alpha==.25);
    for(auto invalid:{"0 0","0,0,0","0 0 0 0","0deg 0 0","0 0 0 / 1deg","0 0 0 /",
                       "0 0 0 / .5 extra","calc(10% + 1) 0 0","0 1px 0"}) {
      INFO(prefix+invalid+")");CHECK_FALSE(parseColorFunction(prefix+invalid+")"));
    }
  }
  CHECK_FALSE(parseColorFunction("rgb(255 0 0)")->explicitColor);
  CHECK(parseSrgbColor(R"(CoLoR(s\72 gb 100% 0 50% / 25%))")==SrgbColor{255,0,128,64});
  CHECK(parseSrgbColor("color(SRGB 1.25 -10% .25)")==SrgbColor{255,118,115,255});
  auto raw=parseColorFunction("color(srgb 1.25 -.1 none)");REQUIRE(raw);
  CHECK(floatingSrgb(*raw)==std::array<double,3>{1.25,-.1,0.});
  // CSS Color 4 §10.9 reference #7654CD, D50 and D65 XYZ.
  CHECK(parseSrgbColor("color(xyz-d50 .2004941 .140872 .4470838)")==SrgbColor{118,84,205,255});
  CHECK(parseSrgbColor("color(xyz .216595 .1459994 .594365)")==SrgbColor{118,84,205,255});
  CHECK(parseSrgbColor("color(xyz-d65 .216595 .1459994 .594365)")==SrgbColor{118,84,205,255});
  CHECK(parseSrgbColor("color(xyz-d50 .9642957 1 .8251046)")==SrgbColor{255,255,255,255});
  CHECK(parseSrgbColor("color(xyz-d65 .9504559 1 1.089058)")==SrgbColor{255,255,255,255});
  for(auto name:{"srgb","srgb-linear","display-p3","display-p3-linear","a98-rgb","prophoto-rgb","rec2020"})
    CHECK(parseSrgbColor("color("+std::string(name)+" 1 1 1)")==SrgbColor{255,255,255,255});
  // W3C measured leaf in §1.3: equivalent RGB spaces despite different
  // primaries and white points. Published coordinates are rounded;
  // compare with a tolerance that accounts for their decimal precision.
  for(auto notation:{"color(display-p3 .43313 .50108 .37950)",
        "color(a98-rgb .44091 .49971 .37408)",
        "color(prophoto-rgb .36589 .41717 .31333)",
        "color(rec2020 .47428 .52316 .41425)"}) {
    INFO(notation);auto typed=parseColorFunction(notation);REQUIRE(typed);
    auto rgb=floatingSrgb(*typed);
    CHECK(rgb[0]==Catch::Approx(.41587).margin(.00012));
    CHECK(rgb[1]==Catch::Approx(.503670).margin(.00012));
    CHECK(rgb[2]==Catch::Approx(.36664).margin(.00012));
  }
  // Neutral ramp distinguishes each nonlinear transfer function.
  CHECK(parseSrgbColor("color(srgb-linear .5 .5 .5)")==SrgbColor{188,188,188,255});
  CHECK(parseSrgbColor("color(a98-rgb .5 .5 .5)")==SrgbColor{129,129,129,255});
  CHECK(parseSrgbColor("color(rec2020 .5 .5 .5)")==SrgbColor{120,120,120,255});
  CHECK(parseSrgbColor("color(prophoto-rgb .02 .02 .02)")==SrgbColor{4,4,4,255});
  using namespace color_conversion;
  CHECK(decodeSrgb(-.02)==Catch::Approx(-.02/12.92));
  CHECK(decodeProPhoto(-.02)==Catch::Approx(-.02/16.));
  CHECK(decodeProPhoto(-.5)==Catch::Approx(-std::pow(.5,1.8)));
  CHECK(decodeA98(-.5)==Catch::Approx(-std::pow(.5,563./256.)));
  CHECK(decodeRec2020(-.5)==Catch::Approx(-std::pow(.5,2.4)));
  auto p3=parseColorFunction("color(display-p3 .6 .2 .3)");REQUIRE(p3);
  auto p3Linear=parseColorFunction("color(display-p3-linear .31854677812509186 .033104766570885055 .07323895587840543)");
  REQUIRE(p3Linear);auto a=floatingSrgb(*p3),b=floatingSrgb(*p3Linear);
  for(size_t n=0;n<3;++n)CHECK(a[n]==Catch::Approx(b[n]).margin(1e-10));
  auto yellow=parseColorFunction("color(display-p3 1 1 0)");REQUIRE(yellow);
  CHECK(floatingSrgb(*yellow)[2]==Catch::Approx(-.3463).margin(.0001));
  auto negative=parseColorFunction("color(srgb-linear -.02 1.2 .0)");REQUIRE(negative);
  auto wide=floatingSrgb(*negative);CHECK(wide[0]<0.);CHECK(wide[1]>1.);
  for(auto text:{"color(xyz-d65 1e308 -1e308 1e308)","color(rec2020 calc(infinity) calc(-infinity) 0)",
      "color(display-p3 1e308 -1e308 0)","color(prophoto-rgb calc(infinity) 0 0)"}) {
    INFO(text);auto typed=parseColorFunction(text);REQUIRE(typed);
    auto rgb=floatingSrgb(*typed);
    CHECK(std::all_of(rgb.begin(),rgb.end(),[](double x){return std::isfinite(x);}));
  }
  LengthContext context;context.em=20;context.viewportWidth=400;context.viewportHeight=300;
  CHECK(parseSrgbColor("color(srgb calc(1em / 100px) calc(10vw / 100px) 25%)",context)==SrgbColor{51,102,64,255});
  for(auto invalid:{"color(1 1 1)","color()","color(srgb)","color(displayp3 1 0 0)",
      "color(--custom 1 0 0)","color(srgb 0 0 0) red","color (srgb 0 0 0)",
      "color(from red srgb r g b)","color(lab 50 0 0)","color(srgb(0 0 0))","srgb(0 0 0)"})
    CHECK_FALSE(parseColorFunction(invalid));
}

TEST_CASE("Native sRGB gamut mapping uses OKLCh local MINDE rather than channel clipping") {
  using namespace ladybyte::css::detail;
  using namespace color_conversion;
  // Reference MINDE results published beside the WPT canvas sRGB gamut
  // mapping cases (CSS Color 4 §14.2). Compare to within one 8-bit step.
  struct Reference {std::string_view text;SrgbColor expected;};
  constexpr Reference references[]{
    {"oklch(90% .35 0)",{255,200,220,255}},
    {"oklch(80% .35 30)",{255,154,136,255}},
    {"oklch(80% .35 300)",{204,167,255,255}},
    {"oklch(90% .3 240)",{175,230,255,255}},
    {"oklch(40% .35 210)",{0,84,98,255}},
    {"oklch(60% .35 60)",{195,98,0,255}}
  };
  auto near=[](SrgbColor a,SrgbColor b) {
    return std::abs(int(a.red)-int(b.red))<=1&&std::abs(int(a.green)-int(b.green))<=1&&
      std::abs(int(a.blue)-int(b.blue))<=1&&a.alpha==b.alpha;
  };
  for(auto example:references) {
    INFO(example.text);auto typed=parseColorFunction(example.text);REQUIRE(typed);
    const auto rgb=floatingSrgb(*typed);CHECK_FALSE(inSrgbGamut(rgb));
    const auto mapped=gamutMapSrgb(rgb);CHECK(inSrgbGamut(mapped));
    CHECK(mapped!=clipSrgb(rgb));
    const auto original=encodedSrgbToOklab(rgb),actual=encodedSrgbToOklab(mapped);
    CHECK(std::abs(original[0]-actual[0])<.021);
    CHECK(std::hypot(actual[1],actual[2])<std::hypot(original[1],original[2]));
    CHECK(near(projectSrgb(*typed),example.expected));
  }
  // Existing sRGB content must have bit-exact unmodified channels.
  for(int r=0;r<=10;++r)for(int g=0;g<=10;++g)for(int b=0;b<=10;++b) {
    Triple rgb{r/10.,g/10.,b/10.};CHECK(gamutMapSrgb(rgb)==rgb);
  }
  CHECK(gamutMapSrgb({1.005,.5,.5})==Triple{1.,.5,.5});
  CHECK(parseSrgbColor("rgb(300 -20 10)")==SrgbColor{255,0,10,255});
  CHECK(parseSrgbColor("rgb(200 100 50)")==SrgbColor{200,100,50,255});
  CHECK(parseSrgbColor("#7654cd")==SrgbColor{118,84,205,255});
  CHECK(parseSrgbColor("oklch(80% .35 30 / 40%)")==SrgbColor{255,154,136,102});
  CHECK(parseSrgbColor("oklch(100% .4 100)")==SrgbColor{255,255,255,255});
  CHECK(parseSrgbColor("oklch(0% .4 100 / 20%)")==SrgbColor{0,0,0,51});
  CHECK(parseSrgbColor("oklch(.9999999999990905 .4 105.5)")==SrgbColor{255,255,255,255});
  // Extended HSL and HWB must reach the mapping boundary, not pre-clamp
  // lightness, whiteness or saturation.
  const auto hsl=parseColorFunction("hsl(0 100% 120%)");REQUIRE(hsl);
  const auto ext=floatingSrgb(*hsl);
  CHECK(ext[0]==Catch::Approx(1.));CHECK(ext[1]==Catch::Approx(1.4));CHECK(ext[2]==Catch::Approx(1.4));
  for(auto notation:{"hsl(120 150% 50%)","hwb(150 -20% 5%)",
          "color(display-p3 1 0 0)","color(display-p3 1 1 0)",
          "color(rec2020 .54 .9 0)","color(prophoto-rgb .2 1 .1)",
          "lab(60 130 -95)"}) {
    INFO(notation);auto typed=parseColorFunction(notation);REQUIRE(typed);
    const auto raw=floatingSrgb(*typed);CHECK_FALSE(inSrgbGamut(raw));
    const auto mapped=gamutMapSrgb(raw);CHECK(inSrgbGamut(mapped));
    auto authored=encodedSrgbToOklab(raw),paint=encodedSrgbToOklab(mapped);
    // Small out-of-gamut excursions can legitimately use the local
    // clip, but only if it is within one perceptual JND.
    if(authored[0]>0.&&authored[0]<1.) {
      CHECK(std::abs(authored[0]-paint[0])<.021);
      if(mapped==clipSrgb(raw))CHECK(deltaEOk(authored,paint)<.02);
    }
  }
  // Extreme input must stay bounded and finite irrespective of conversion
  // overflow, even when its chroma is many orders above the sRGB cube.
  for(auto notation:{"color(srgb calc(infinity) 0 0)","oklch(.5 1e308 90)",
          "oklab(.5 1e308 -1e308)","hsl(120 calc(infinity) -10)",
          "hwb(0 calc(-infinity) calc(infinity))"}) {
    INFO(notation);auto parsed=parseColorFunction(notation);REQUIRE(parsed);
    auto mapped=gamutMapSrgb(floatingSrgb(*parsed));CHECK(inSrgbGamut(mapped));
    CHECK(projectSrgb(*parsed).alpha==255);
  }
  // Matrix round trip: retain near-zero and negative components as well
  // as nominal sRGB values.
  const Triple rgb{.21,-.04,.83};
  auto roundtrip=oklabToEncodedSrgb(encodedSrgbToOklab(rgb));
  for(size_t n=0;n<3;++n)CHECK(roundtrip[n]==Catch::Approx(rgb[n]).margin(1e-9));
}

TEST_CASE("Deferred color-mix trees resolve exact currentColor and freeze system roles at origin") {
  using namespace ladybyte::css::detail;using Space=FunctionalColorSpace;
  auto tree=parseColorExpressionTree("color-mix(in srgb,CanvasText,currentColor)");
  REQUIRE(tree);CHECK_FALSE(evaluateColorExpression(*tree,{}));
  ColorLookup origin{srgbColorValue(255,0,0),[](SystemColor){return std::optional(srgbColorValue(0,0,255));}};
  auto first=evaluateColorExpression(*tree,origin);REQUIRE(first);
  CHECK(projectSrgb(*first)==SrgbColor{128,0,128,255});
  CHECK(freezeSystemOperands(*tree,origin));
  ColorLookup child{srgbColorValue(0,255,0),[](SystemColor){return std::optional(srgbColorValue(255,255,255));}};
  auto inherited=evaluateColorExpression(*tree,child);REQUIRE(inherited);
  CHECK(projectSrgb(*inherited)==SrgbColor{0,128,128,255});
  CHECK_FALSE(freezeSystemOperands(*tree,child));
  auto nested=parseColorExpressionTree("light-dark(blue,color-mix(in srgb,currentColor,red))",{},true);
  REQUIRE(nested);auto selected=evaluateColorExpression(*nested,child);
  REQUIRE(selected);CHECK(projectSrgb(*selected)==SrgbColor{128,128,0,255});
  auto copied=*tree;CHECK(copied==*tree);
}

TEST_CASE("Absolute color-mix expressions parse nested colors weights and interpolation methods") {
  using namespace ladybyte::css::detail;using Space=FunctionalColorSpace;
  auto mix=[](std::string_view text,bool dark=false) {
    auto parsed=parseColorExpression(text,{},dark);REQUIRE(parsed);
    REQUIRE(std::holds_alternative<FunctionalColor>(*parsed));return std::get<FunctionalColor>(*parsed);
  };
  auto srgb=mix("color-mix(in srgb, red, blue)");
  CHECK(srgb.space==Space::Srgb);CHECK(projectSrgb(srgb)==SrgbColor{128,0,128,255});
  CHECK(mix("COLOR-MIX(in sRGB, 25% red, blue 75%)").channels[0]==.25);
  CHECK(mix(R"(color-mix(in s\72 gb, red calc(10% + 15%), blue))").channels[2]==.75);
  auto defaultSpace=mix("color-mix(red, blue)");CHECK(defaultSpace.space==Space::Oklab);
  CHECK(defaultSpace==mix("color-mix(in oklab, red, blue)"));
  auto nested=mix("color-mix(in srgb, color-mix(in srgb,red,blue),lime)");
  CHECK(nested.channels[0]==.25);CHECK(nested.channels[1]==.5);CHECK(nested.channels[2]==.25);
  const auto variadic=mix("color-mix(in srgb, red 50%,lime,blue)");
  CHECK(std::abs(*variadic.channels[0]-.5)<1e-10);CHECK(std::abs(*variadic.channels[1]-.25)<1e-10);CHECK(std::abs(*variadic.channels[2]-.25)<1e-10);
  CHECK(mix("color-mix(in srgb, red 30%, blue 30%)").alpha==.6);
  CHECK(mix("color-mix(in srgb, red 0%, blue 0%)").alpha==0.);
  CHECK(mix("color-mix(in srgb, red calc(-10%), blue 0%)").alpha==0.);
  CHECK(mix("color-mix(in srgb, red calc(120%), blue)").channels[0]==1.);

  CHECK(mix("color-mix(in srgb, red 50%)").alpha==.5);
  auto polar=mix("color-mix(in oklch longer hue,oklch(.6 .24 350),oklch(.8 .15 10))");
  CHECK(polar.channels[2]==180.);
  auto dark=mix("color-mix(in srgb,light-dark(red,blue),lime)",true);
  CHECK(dark.channels[0]==0.);CHECK(dark.channels[1]==.5);CHECK(dark.channels[2]==.5);
  auto light=mix("light-dark(color-mix(in srgb,red,lime), color-mix(in srgb,blue,lime))");
  CHECK(light.channels[0]==.5);CHECK(light.channels[1]==.5);CHECK(light.channels[2]==0.);
  auto selected=parseColorExpression("light-dark(color-mix(in srgb,red,lime),currentColor)",{},true);
  REQUIRE(selected);CHECK(std::holds_alternative<CurrentColorOperand>(*selected));
  for(auto invalid:{"color-mix()","color-mix(in srgb)","color-mix(in unknown,red,blue)",
      "color-mix(in srgb shorter hue,red,blue)","color-mix(in oklch unknown hue,red,blue)",
      "color-mix(in srgb,red 120%,blue)","color-mix(in srgb,red -1%,blue)",
      "color-mix(in srgb,red 50% 20%,blue)","color-mix(in srgb,red,,blue)",
      "color-mix(in srgb,red,blue,)","color-mix(in srgb,red,blue) extra",
      "color-mix(in srgb,red,12px)","light-dark(red,color-mix(in srgb,red,12px))",
      "color-mix(in srgb,currentColor,blue)","color-mix(in srgb,CanvasText,blue)"}) {
    INFO(invalid);CHECK_FALSE(parseColorExpression(invalid));
  }
}

TEST_CASE("CSS interpolation preserves missing components hue and premultiplied alpha") {
  using namespace ladybyte::css::detail;
  using Space=FunctionalColorSpace;
  auto color=[](std::string_view text){auto value=parseAbsoluteColor(text);REQUIRE(value);return *value;};
  auto near=[](double a,double b,double tolerance=1e-8){return std::abs(a-b)<=tolerance;};
  auto red=color("red"),blue=color("blue"),lime=color("lime");
  auto mixed=interpolateColor(red,blue,Space::Srgb,.5);
  CHECK(mixed.channels[0]==.5);CHECK(mixed.channels[1]==0.);CHECK(mixed.channels[2]==.5);
  CHECK(projectSrgb(mixed)==SrgbColor{128,0,128,255});
  auto linear=interpolateColor(red,blue,Space::SrgbLinear,.5);
  CHECK(near(*linear.channels[0],.5));CHECK(near(*linear.channels[2],.5));
  CHECK(projectSrgb(linear)==SrgbColor{188,0,188,255});
  auto transparent=interpolateColor(red,color("transparent"),Space::Srgb,.5);
  CHECK(transparent.channels[0]==1.);CHECK(transparent.channels[1]==0.);CHECK(transparent.alpha==.5);
  auto missing=interpolateColor(color("rgb(none 127.25 0 / none)"),color("rgb(255 0 none / .5)"),Space::Srgb,.5);
  CHECK(missing.channels[0]==1.);CHECK(near(*missing.channels[1],63.625/255.));
  CHECK(missing.channels[2]==0.);CHECK(missing.alpha==.5);
  auto bothMissing=interpolateColor(color("rgb(none 0 none / none)"),color("rgb(none 255 none / none)"),Space::Srgb,.5);
  CHECK_FALSE(bothMissing.channels[0]);CHECK(bothMissing.channels[1]==.5);CHECK_FALSE(bothMissing.channels[2]);CHECK_FALSE(bothMissing.alpha);
  auto analogous=interpolationColor(color("lab(50 none none / .5)"),Space::Lch);
  CHECK(near(*analogous.channels[0],50.));CHECK_FALSE(analogous.channels[1]);CHECK_FALSE(analogous.channels[2]);CHECK(analogous.alpha==.5);
  auto allMissing=interpolationColor(color("rgb(none none none / .422)"),Space::Oklab);
  for(auto channel:allMissing.channels)CHECK_FALSE(channel);CHECK(allMissing.alpha==.422);
  auto missingHue=interpolationColor(color("lch(50 .02 none)"),Space::Oklch);
  CHECK_FALSE(missingHue.channels[2]);
  auto rgbMissing=interpolationColor(color("color(display-p3 .7 .5 none)"),Space::Oklch);
  CHECK(rgbMissing.channels[0]);CHECK(rgbMissing.channels[1]);CHECK(rgbMissing.channels[2]);
  auto neutral=interpolationColor(color("#777"),Space::Oklch);
  CHECK(neutral.channels[1]==0.);CHECK_FALSE(neutral.channels[2]);
  auto greenWhite=interpolateColor(color("white"),color("green"),Space::Hsl,.5);
  CHECK(near(*greenWhite.channels[0],120.));
  auto manualPowerless=interpolateColor(color("hsl(180 0% 50%)"),color("hsl(0 100% 50%)"),Space::Hsl,.5);
  CHECK(manualPowerless.channels[0]==90.);
  const auto left=color("oklch(.6 .24 350)"),right=color("oklch(.8 .15 10)");
  CHECK(near(*interpolateColor(left,right,Space::Oklch,.5,HueInterpolation::Shorter).channels[2],0.));
  CHECK(near(*interpolateColor(left,right,Space::Oklch,.5,HueInterpolation::Longer).channels[2],180.));
  CHECK(near(*interpolateColor(left,right,Space::Oklch,.5,HueInterpolation::Increasing).channels[2],0.));
  CHECK(near(*interpolateColor(left,right,Space::Oklch,.5,HueInterpolation::Decreasing).channels[2],180.));
  CHECK(near(*interpolateColor(left,left,Space::Oklch,.5,HueInterpolation::Longer).channels[2],170.));
  auto polar=interpolateColor(color("oklch(.6 .24 30)"),color("oklch(.8 .15 90)"),Space::Oklch,.5);
  CHECK(near(*polar.channels[0],.7));CHECK(near(*polar.channels[1],.195));CHECK(near(*polar.channels[2],60.));
  auto reference=interpolateColor(color("purple"),color("plum"),Space::Lch,.5);
  CHECK(near(*reference.channels[0],51.51,.03));CHECK(near(*reference.channels[1],52.21,.03));
  CHECK(near(*reference.channels[2],325.8,.08));
  const std::array<ColorMixItem,2> weighted{{{color("rgb(255 0 0 / .7)"),.2},{color("rgb(0 255 0 / .2)"),.6}}};
  auto weightedMix=mixColorValues(weighted,Space::Srgb);REQUIRE(weightedMix);
  CHECK(near(*weightedMix->channels[0],.175/.325));CHECK(near(*weightedMix->channels[1],.15/.325));
  CHECK(near(*weightedMix->alpha,.26));
  const std::array<ColorMixItem,3> variadic{{{red,.5},{lime,{}},{blue,{}}}};
  auto three=mixColorValues(variadic,Space::Srgb);REQUIRE(three);
  CHECK(near(*three->channels[0],.5));CHECK(near(*three->channels[1],.25));CHECK(near(*three->channels[2],.25));CHECK(three->alpha==1.);
  const std::array<ColorMixItem,2> excess{{{red,.8},{blue,.8}}};
  auto normalized=mixColorValues(excess,Space::Srgb);REQUIRE(normalized);CHECK(normalized->channels==mixed.channels);CHECK(normalized->alpha==1.);
  const std::array<ColorMixItem,2> zeros{{{red,0.},{blue,0.}}};
  auto zero=mixColorValues(zeros,Space::Srgb);REQUIRE(zero);CHECK(zero->alpha==0.);
  const std::array<ColorMixItem,1> single{{{red,.5}}};
  auto one=mixColorValues(single,Space::Srgb);REQUIRE(one);CHECK(one->channels==red.channels);CHECK(one->alpha==.5);
  const std::array<ColorMixItem,2> invalid{{{red,-.1},{blue,.5}}};
  CHECK_FALSE(mixColorValues(invalid,Space::Srgb));CHECK_FALSE(mixColorValues({},Space::Srgb));
  // Conversion and interpolation retain the out-of-gamut channels until
  // the existing perceptual sRGB paint boundary.
  auto wide=interpolateColor(color("color(display-p3 1.2 -.1 .7)"),color("color(display-p3 1.1 .2 .3)"),Space::DisplayP3,.5);
  CHECK(near(*wide.channels[0],1.15));CHECK(near(*wide.channels[1],.05));
}

TEST_CASE("Bidirectional CSS color space conversion preserves precision without gamut clipping") {
  using namespace ladybyte::css::detail;
  using Space=FunctionalColorSpace;
  constexpr Space spaces[]={Space::Srgb,Space::SrgbLinear,Space::DisplayP3,Space::DisplayP3Linear,
    Space::A98Rgb,Space::ProPhotoRgb,Space::Rec2020,Space::XyzD50,Space::XyzD65,
    Space::Lab,Space::Lch,Space::Oklab,Space::Oklch,Space::Hsl,Space::Hwb};
  auto near=[](double a,double b,double tolerance=2e-6){return std::abs(a-b)<=tolerance;};
  for(auto sample:{"color(srgb .1473 .5412 .7894 / .422)","color(srgb 1.2 -.1 .7 / .422)",
                   "color(display-p3 1.03 -.1 .5 / .422)"}) {
    auto source=parseAbsoluteColor(sample);REQUIRE(source);
    const auto expected=floatingSrgb(*source);
    for(auto first:spaces) {
      auto a=convertColorSpace(*source,first);CHECK(a.space==first);CHECK(a.alpha==source->alpha);
      CHECK(convertColorSpace(a,first)==a);
      const auto roundtrip=floatingSrgb(a);
      for(std::size_t channel=0;channel<3;++channel) {
        INFO(sample);INFO(int(first));INFO(channel);CHECK(near(roundtrip[channel],expected[channel]));
      }
      for(auto second:spaces) {
        auto b=convertColorSpace(a,second);CHECK(b.alpha==source->alpha);
        const auto back=floatingSrgb(b);
        for(std::size_t channel=0;channel<3;++channel) {
          INFO(sample);INFO(int(first));INFO(int(second));INFO(channel);
          CHECK(near(back[channel],expected[channel]));
        }
      }
    }
  }
  auto red=parseAbsoluteColor("red");REQUIRE(red);
  const auto xyz=convertColorSpace(*red,Space::XyzD65);
  CHECK(near(*xyz.channels[0],.4123907992659595,1e-12));
  CHECK(near(*xyz.channels[1],.2126390058715104,1e-12));
  CHECK(near(*xyz.channels[2],.01933081871559185,1e-12));
  const auto lab=convertColorSpace(*red,Space::Lab);
  CHECK(near(*lab.channels[0],54.290542,2e-5));CHECK(near(*lab.channels[1],80.80492,2e-5));
  CHECK(near(*lab.channels[2],69.890965,2e-5));
  const auto ok=convertColorSpace(*red,Space::Oklab);
  CHECK(near(*ok.channels[0],.62795536,1e-7));CHECK(near(*ok.channels[1],.22486306,1e-7));
  CHECK(near(*ok.channels[2],.12584630,1e-7));
  const auto hsl=convertColorSpace(*red,Space::Hsl);
  CHECK(hsl.channels[0]==0.);CHECK(hsl.channels[1]==1.);CHECK(hsl.channels[2]==.5);
  auto gray=convertColorSpace(*parseAbsoluteColor("#777"),Space::Hwb);
  CHECK_FALSE(gray.channels[0]);CHECK(near(*gray.channels[1],119./255.));
  CHECK(near(*gray.channels[2],136./255.));
  auto missing=parseAbsoluteColor("color(display-p3 1.125 none .3167 / none)");REQUIRE(missing);
  CHECK(convertColorSpace(*missing,Space::DisplayP3)==*missing);
  const auto extended=convertColorSpace(*missing,Space::Srgb);CHECK_FALSE(extended.alpha);
  CHECK(*extended.channels[0]>1.);CHECK(*extended.channels[1]<0.);
  const auto tiny=parseAbsoluteColor("lab(0.0000000001 0 0)");REQUIRE(tiny);
  const auto restored=convertColorSpace(convertColorSpace(*tiny,Space::XyzD50),Space::Lab);
  CHECK(near(*restored.channels[0],1e-10,1e-17));
}

TEST_CASE("Typed CSS color operands preserve contextual references until exact resolution") {
  using namespace ladybyte::css::detail;
  using Space=FunctionalColorSpace;
  auto literal=parseColorOperand("color(display-p3 1.125 none .3167 / .422)");
  REQUIRE(literal);const auto* exact=std::get_if<FunctionalColor>(&*literal);
  REQUIRE(exact);CHECK(exact->space==Space::DisplayP3);CHECK(exact->channels[0]==1.125);
  CHECK_FALSE(exact->channels[1]);CHECK(exact->channels[2]==.3167);CHECK(exact->alpha==.422);
  auto current=parseColorOperand(R"(CURRENT\63 olor)");
  REQUIRE(current);CHECK(std::holds_alternative<CurrentColorOperand>(*current));
  auto system=parseColorOperand(R"(C\61 nvasText)");
  REQUIRE(system);CHECK(std::get<SystemColor>(*system)==SystemColor::CanvasText);
  CHECK(parseColorOperand("WindowText")==system);
  CHECK_FALSE(resolveColorOperand(*current,{}));CHECK_FALSE(resolveColorOperand(*system,{}));
  CHECK(resolveColorOperand(*literal,{})==*exact);
  ColorLookup lookup{*exact,[](SystemColor role)->std::optional<FunctionalColor>{
    if(role!=SystemColor::CanvasText)return {};
    return FunctionalColor{Space::Srgb,{127.25/255.,0.,.3167},.422};
  }};
  CHECK(resolveColorOperand(*current,lookup)==*exact);
  auto native=resolveColorOperand(*system,lookup);REQUIRE(native);CHECK(native->channels[0]==127.25/255.);
  CHECK(native->alpha==.422);CHECK(native->channels[2]==.3167);
  CHECK_FALSE(resolveColorOperand(ColorOperand{SystemColor::Canvas},lookup));
  auto dark=resolveLightDarkOperand("light-dark(red, light-dark(Canvas, currentColor))",true);
  REQUIRE(dark);CHECK(std::holds_alternative<CurrentColorOperand>(*dark));CHECK(resolveColorOperand(*dark,lookup)==*exact);
  auto light=resolveLightDarkOperand("light-dark(color(display-p3 1.125 none .3167 / .422), CanvasText)",false);
  REQUIRE(light);CHECK(std::get<FunctionalColor>(*light)==*exact);
  auto role=resolveLightDarkOperand("light-dark(red,CanvasText)",true);
  REQUIRE(role);CHECK(resolveColorOperand(*role,lookup)==native);
  CHECK_FALSE(resolveLightDarkOperand("light-dark(red,12px)",false));
  CHECK_FALSE(parseColorOperand("currentColor red"));CHECK_FALSE(parseColorOperand("Canvas Text"));
  CHECK_FALSE(parseColorOperand("inherit"));CHECK_FALSE(parseColorOperand("rgb(1 2px 3)"));
  auto hex=parseColorOperand("#1234");REQUIRE(hex);CHECK(std::get<FunctionalColor>(*hex)==srgbColorValue(17,34,51,68));
  CHECK(resolveLightDarkOperand("hsl(60 50% 50%)",true)==parseColorOperand("hsl(60 50% 50%)"));
}

TEST_CASE("light-dark validates both color branches and selects lexical color values") {
  using namespace ladybyte::css::detail;
  CHECK(resolveLightDarkColors("light-dark(white, black)",false)=="white");
  CHECK(resolveLightDarkColors("light-dark(white, black)",true)=="black");
  CHECK(resolveLightDarkColors("light-dark(rgb(1,2,3), light-dark(currentColor,CanvasText))",true)=="CanvasText");
  CHECK(resolveLightDarkColors("light-dark(light-dark(red,blue),orange)",false)=="red");
  CHECK(resolveLightDarkColors("light-dark(currentColor,CanvasText)",false)=="currentColor");
  CHECK(resolveLightDarkColors("LIGHT-DARK(/*a*/ red /*b*/, #1234)",true)=="#1234");
  CHECK(resolveLightDarkColors(std::string("l")+char(92)+"69 ght-dark(blue, red)",true)=="red");
  auto shorthand=resolveLightDarkColors("1px solid light-dark(rgb(1,2,3), oklch(.5 .1 30))",true);
  REQUIRE(shorthand);CHECK(shorthand->find("oklch(.5 .1 30)")!=std::string::npos);
  CHECK(shorthand->find("rgb(")==std::string::npos);
  CHECK(hasLightDark("outline light-dark(red,blue)"));
  CHECK_FALSE(hasLightDark(R"css(url("light-dark(red,blue)"))css"));
  CHECK_FALSE(hasLightDark("light-dark (red,blue)"));
  for(auto invalid:{"light-dark(red)","light-dark(red,blue,green)","light-dark(,red)",
                    "light-dark(red,)","light-dark(red,garbage)","light-dark(garbage,red)",
                    "light-dark(red,none)","light-dark(red,inherit)","light-dark(red,1px)",
                    "light-dark(red,light-dark(blue,1px))",R"css(light-dark(red,url("a.png")))css",
                    "light-dark(red, rgb(1,2))","light-dark(red, rgb(1,2,3)"}) {
    INFO(invalid);CHECK_FALSE(resolveLightDarkColors(invalid,false));CHECK_FALSE(resolveLightDarkColors(invalid,true));
  }
  LengthContext ctx;ctx.em=20;
  CHECK(resolveLightDarkColors("light-dark(red,rgb(calc(1em / 1px) 0 0))",true,ctx)=="rgb(calc(1em / 1px) 0 0)");
}

TEST_CASE("Lexer preserves spelling, units, escapes and CRLF byte positions") {
  auto tokens = lex("/*a*/\r\n.é #123 -1.5e+2px 50% \\31 foo");
  REQUIRE(tokens);
  REQUIRE(tokens->size() == 13);
  CHECK((*tokens)[2].range.begin == SourceLocation{7, 2, 1});
  CHECK((*tokens)[3].kind == TokenKind::Identifier);
  CHECK((*tokens)[4].range.begin.column == 4);
  CHECK((*tokens)[5].kind == TokenKind::Hash);
  CHECK((*tokens)[7].kind == TokenKind::Dimension);
  CHECK((*tokens)[9].kind == TokenKind::Percentage);
  CHECK((*tokens)[11].text == "\\31 foo");
  CHECK(tokens->back().kind == TokenKind::End);
}

TEST_CASE("CSS tree owns ordered rules and balanced declarations") {
  auto tree = parse(std::string(R"css(@import "base.css";
 @media (width > 20em) {
  .a, [data-x=";"] {
    --palette: { one: red; two: blue };
    background: url(data:image/png;base64,abc);
    color: var(--color, rgb(1,2,3)) ! /*x*/ IMPORTANT;
    &:hover { content: "a;}"; }
  }
 })css"));
  REQUIRE(tree);
  REQUIRE(tree->rules.size() == 2);
  CHECK_FALSE(tree->rules.front().hasBlock);
  auto& media = tree->rules.back();
  CHECK(media.kind == NodeKind::AtRule);
  CHECK(media.name == "media");
  CHECK(media.value == "(width > 20em)");
  REQUIRE(media.children.size() == 1);
  auto& rule = media.children.front();
  CHECK(rule.name == R"(.a, [data-x=";"])");
  REQUIRE(rule.children.size() == 4);
  CHECK(rule.children[0].value == "{ one: red; two: blue }");
  CHECK(rule.children[1].value == "url(data:image/png;base64,abc)");
  CHECK(rule.children[2].important);
  CHECK(rule.children[2].value == "var(--color, rgb(1,2,3))");
  CHECK(rule.children[3].name == "&:hover");
  CHECK(rule.children[3].range.begin.line == 7);
}

TEST_CASE("CSS diagnoses malformed structure and limits recursion") {
  REQUIRE(parse(""));
  for (auto input : {"/*", "a{color:'x}", "a{color: f(]}", "a{color}", "a{", "}", "{}", "x:1;"}) {
    CHECK_FALSE(parse(input));
  }
  auto bad = parse("a {\r\n  broken; }");
  REQUIRE_FALSE(bad);
  CHECK(bad.error().range.begin == SourceLocation{7, 2, 3});
  std::string deep;
  for (int i = 0; i < 129; ++i) {
    deep += "a{";
  }
  CHECK_FALSE(parse(deep + std::string(129, '}')));
}

TEST_CASE("SCSS expands variables and nested selectors into CSS in source order") {
  auto tree = parseScss(R"scss($ink: red; // global
.a, .b {
 color: $ink;
 &:hover { $ink: blue; color: $ink; }
 :is(i, b) { content: "$ink &"; }
 color: $ink;
})scss");
  REQUIRE(tree);
  REQUIRE(tree->rules.size() == 4);
  CHECK(tree->rules[0].name == ".a, .b");
  CHECK(tree->rules[1].name == ".a:hover, .b:hover");
  CHECK(tree->rules[1].children.at(0).value == "blue");
  CHECK(tree->rules[1].range.begin.line == 4);
  CHECK(tree->rules[2].name == ".a :is(i, b), .b :is(i, b)");
  CHECK(tree->rules[2].children.at(0).value == "\"$ink &\"");
  CHECK(tree->rules[3].children.at(0).value == "red");
}

TEST_CASE("SCSS reports unsupported constructs and missing variables") {
  for (auto input : {"a{x:$missing}",
         "$a: ;",
         "$",
         "$a:",
         "$a:$",
         "@mixin x {}",
         "&:hover{x:y}",
         "a{#{$x}:0}",
         "a{@media print{x:y}}"}) {
    CHECK_FALSE(parseScss(input));
  }
}

TEST_CASE("SCSS keeps CSS punctuation and variable references inside quoted strings literal") {
  auto tree = parseScss(R"css($size: 4px; $gap: var(--gap, $size);
 @media print { a[href$=".pdf"] { gap: $gap; content: "// $size"; } })css");
  REQUIRE(tree);
  auto& rule = tree->rules.at(0).children.at(0);
  CHECK(rule.name == R"(a[href$=".pdf"])");
  CHECK(rule.children.at(0).value == "var(--gap, 4px)");
  CHECK(rule.children.at(1).value == "\"// $size\"");
  CHECK_FALSE(parseScss("$x: f(; a{x:$x}"));
  CHECK_FALSE(parseScss(".a,.b { & + & {color:red} }"));
}

TEST_CASE("Resource URL values and import placement") {
  for (auto value : {"url(editor://icons/a.png)",
         "url('editor://icons/a.png')",
         "url( \"editor://icons/a.png\" )"}) {
    auto tree = parse(std::string("button{background-image:") + value + ";}");
    REQUIRE(tree);
    auto& d = tree->rules.front().children.front();
    CHECK(parseUrl(d, d.value) == "editor://icons/a.png");
  }
  CHECK_FALSE(parse("label{} @import 'late.css';"));
  CHECK_FALSE(parse("label{@import 'nested.css';}"));
}

TEST_CASE("CSS escapes decode before virtual path validation") {
  Node node{};
  CHECK(parseUrl(node, R"(url(app://images/\61 .png))") == "app://images/a.png");
  CHECK(parseUrl(node, R"(url('app://images/a\ b.png'))") == "app://images/a b.png");
  auto media=parse("@import url(theme.css) screen;");REQUIRE(media);
  CHECK(parseImport(media->rules.front())->media==std::optional<std::string>{"screen"});
}

TEST_CASE("Timing functions consume owned CSS declaration values") {
  auto timing = [](std::string value) {
    auto sheet = ladybyte::css::parse("a{transition-timing-function:" + value + "}");
    REQUIRE(sheet);
    return ladybyte::css::parseTimingFunction(sheet->rules.front().children.front());
  };
  for (auto name : {"linear",
         "ease",
         "ease-in",
         "ease-out",
         "ease-in-out",
         "step-start",
         "step-end",
         "steps(1)",
         "steps(2,end)",
         "steps(2,jump-end)",
         "steps(2,jump-none)",
         "steps(2,jump-both)"}) {
    CHECK(timing(name));
  }
  CHECK(timing("steps(+2, START)").value()(0) == .5);
  CHECK(timing("steps(2, jump-start)").value()(0) == .5);
  CHECK(timing("cubic-bezier(0, -2, 1, 3)").value()(.9) > 1);
  for (auto bad : {"linear()",
         "ease extra",
         "steps (2)",
         "steps(1.0)",
         "steps(1,jump-none)",
         "steps(0)",
         "steps(1,other)",
         "steps(2,)",
         "steps(2 end)",
         "cubic-bezier(0,0,1)",
         "cubic-bezier(0,0,2,1)",
         "cubic-bezier(0px,0,1,1)"}) {
    auto result = timing(bad);
    REQUIRE_FALSE(result);
    CHECK_FALSE(result.error().message.empty());
    CHECK(result.error().range.begin.offset == 2);
  }
}

TEST_CASE("Custom properties compute before inheritance and follow declaration priority") {
  auto parsed = parse(R"(* {
    --Tone: blue; --tone: red !important; --tone: green;
    --pair: var(--tone) var(--Tone); --empty: ; --alias: var(--Tone);
    --escaped\2d name: 2px;
  })");
  REQUIRE(parsed);
  CustomPropertyCascade root;
  for (auto& d : parsed->rules[0].children) CHECK(root.add(d));
  auto values = root.compute();
  CHECK(substituteVars("VAR(--tone)", values) == "red");
  CHECK(substituteVars("var(--Tone)", values) == "blue");
  CHECK(substituteVars("var(--empty, fallback)", values) == "");
  CHECK(substituteVars("var(--escaped-name)", values) == "2px");
  CHECK(substituteVars("var(--missing, var(--Tone))", values) == "blue");
  CHECK(substituteVars("var(--missing, 1, 2)", values) == "1, 2");
  CHECK(substituteVars("var(--missing,)", values) == "");
  CHECK(substituteVars("var(--missing)", values) == std::nullopt);
  CHECK(substituteVars("'var(--tone)'", values) == "'var(--tone)'");
  CHECK_FALSE(hasVar("'var(--tone)' /* var(--tone) */"));
  CHECK(hasVar("calc(VaR(--tone) + 2px)"));
  CHECK(substituteVars("var(--missing, 1)px", values) != "1px");
  auto child = parse("* {--Tone: white; --tone: inherit; --unset: initial; --escaped-name: unset}");
  REQUIRE(child);
  CustomPropertyCascade local;
  for (auto& d : child->rules[0].children) CHECK(local.add(d));
  auto inherited = local.compute(values);
  CHECK(substituteVars("var(--Tone)", inherited) == "white");
  CHECK(substituteVars("var(--alias)", inherited) == "blue"); // Not re-evaluated in the child.
  CHECK(substituteVars("var(--tone)", inherited) == "red");
  CHECK(substituteVars("var(--unset, black)", inherited) == "black");
  CHECK(substituteVars("var(--escaped-name)", inherited) == "2px");
}

TEST_CASE("Custom property dependency cycles include unused fallback references") {
  auto parsed = parse(R"(* {
    --valid: 4px; --self: var(--valid, var(--self));
    --a: var(--b, blue); --b: var(--a, green);
    --dependent: var(--a, red); --invalid: var(--absent);
  })");
  REQUIRE(parsed);
  CustomPropertyCascade cascade;
  for (auto& d : parsed->rules[0].children) CHECK(cascade.add(d));
  auto values = cascade.compute();
  for (auto name : {"--self","--a","--b","--invalid"}) CHECK_FALSE(values.at(name));
  CHECK(values.at("--dependent") == "red");
  CHECK(substituteVars("var(--self, var(--valid, 1px))", values) == "4px");
  CHECK_FALSE(substituteVars("var(not-custom, red)", values));
  CHECK_FALSE(validVarSyntax("var(--valid,var(not-custom))"));
  CHECK_FALSE(substituteVars("var(--valid,var(not-custom))",values));
}

TEST_CASE("CSS environments resolve with custom properties and never manufacture tokens") {
  const EnvironmentValues environment{{"safe-area-inset-top","23.5px"},{"safe-area-inset-left","0px"}};
  auto parsed=parse(R"css(* {
    --edge: env(safe-area-inset-top, 2px);
    --missing: env(safe-area-max-inset-top);
    --nested: env(unknown, var(--edge));
    --cycle: env(safe-area-inset-top,var(--cycle));
    --fallback: var(--missing, env(safe-area-inset-left, 9px));
  })css");
  REQUIRE(parsed);
  CustomPropertyCascade cascade;
  for(const auto& declaration:parsed->rules.front().children)CHECK(cascade.add(declaration));
  const auto properties=cascade.compute({},environment);
  CHECK(properties.at("--edge")=="23.5px");
  CHECK(properties.at("--nested")=="23.5px");
  CHECK(properties.at("--fallback")=="0px");
  CHECK_FALSE(properties.at("--missing"));
  CHECK_FALSE(properties.at("--cycle"));
  CHECK(cascade.compute().at("--edge")=="2px");
  CHECK(hasSubstitution("ENV(safe-area-inset-top)"));
  CHECK_FALSE(hasVar("env(safe-area-inset-top)"));
  CHECK_FALSE(hasSubstitution("'env(foo)' /* env(foo) */"));
  CHECK(substituteFunctions("'env(foo)' /* env(foo) */",properties,environment)=="'env(foo)'");
  CHECK(substituteFunctions("env(safe-area-inset-left, 8px)",properties,environment)=="0px");
  CHECK(substituteFunctions("env(SAFE-AREA-INSET-LEFT, 8px)",properties,environment)=="8px");
  CHECK(substituteFunctions("env(PATH, var(--edge))",properties,environment)=="23.5px");
  CHECK(substituteFunctions("env(viewport-segment-width 0 1, 8px)",properties,environment)=="8px");
  CHECK(substituteFunctions("env(unknown,)",properties,environment)=="");
  CHECK_FALSE(substituteFunctions("env(PATH)",properties,environment));
  CHECK_FALSE(validSubstitutionSyntax("env(123, 2px)"));
  CHECK_FALSE(validSubstitutionSyntax("env(viewport-segment-width -1 0, 2px)"));
  CHECK_FALSE(validSubstitutionSyntax("env(unknown, var(invalid))"));
  CHECK(substituteFunctions("env(unknown,1)px",properties,environment)!="1px");
  CustomPropertyCascade child;
  CHECK(child.compute(properties,{}).at("--edge")=="23.5px");
}

TEST_CASE("Cascade layer registry orders reopened nested named and anonymous layers across sheets") {
  LayerRegistry registry;
  auto first=parse(R"css(
    @layer reset, theme;
    @layer theme { .theme { color: red } @layer nested { .nested { color: blue } } }
    @layer reset.base { .base { color: green } }
    @layer reset { .reset { color: black } }
    @layer { .anonymous-one { color: red } @layer shared { .one-child { color: red } } }
    @layer { .anonymous-two { color: blue } @layer shared { .two-child { color: blue } } }
    .plain { color: white }
  )css");
  REQUIRE(first);
  auto rows=registry.append(*first);
  REQUIRE(rows.size()==9);
  CHECK(rows[2].layer < rows[3].layer); // nested reset.base before reset's own rules
  CHECK(rows[3].layer < rows[1].layer); // reset before theme even when declared later
  CHECK(rows[1].layer < rows[0].layer); // nested before implicit direct layer
  CHECK(rows[5].layer < rows[4].layer);
  CHECK(rows[4].layer < rows[7].layer);
  CHECK(rows[7].layer < rows[6].layer);
  CHECK(rows[6].layer < rows[8].layer);
  CHECK(rows[8].layer==LayerRegistry::unlayered());
  auto second=parse("@layer theme.nested {.later {color:red}} @layer { .extra {color:blue} } @layer Theme {.different {color:red}}");
  REQUIRE(second);
  auto later=registry.append(*second);
  REQUIRE(later.size()==3);
  CHECK(later[0].layer==rows[1].layer);
  CHECK(rows[6].layer < later[1].layer);
  CHECK(later[1].layer < later[2].layer);
  CHECK(later[2].layer!=rows[0].layer); // names are case-sensitive

  AuthorPriority reset{.layer=rows[3].layer,.specificity={1,0,0},.sourceOrder=99};
  AuthorPriority theme{.layer=rows[0].layer,.specificity={0,0,1}};
  CHECK(compareAuthorPriority(reset,theme)<0);
  reset.important=theme.important=true;
  CHECK(compareAuthorPriority(reset,theme)>0);
  AuthorPriority plain{.important=true,.layer=rows[8].layer,.specificity={10,0,0}};
  CHECK(compareAuthorPriority(plain,theme)<0);
  AuthorPriority inlined{.important=true,.inlineStyle=true};
  CHECK(compareAuthorPriority(theme,inlined)<0);
  inlined.important=false;
  CHECK(compareAuthorPriority(inlined,theme)<0);
}

TEST_CASE("Layer grammar validation is transactional and preserves unsupported rule context") {
  LayerRegistry registry;
  auto initial=parse("@layer stable {.a{color:red}}");REQUIRE(initial);
  auto before=registry.append(*initial);
  for(auto source:{"@layer new; @layer inherit {.a{color:red}}","@layer a,b {.a{color:red}}",
      "@layer ;","@layer invalid .name {.a{color:red}}","@layer a,;","@layer a..b {.a{color:red}}",
      "@layer a {color:red}"}) {
    auto invalid=parse(source);REQUIRE(invalid);
    CHECK_THROWS(registry.append(*invalid));
  }
  auto valid=parse("@layer next {.n{color:red}} @layer new {.m{color:red}} @layer stable {@media (width > 20px) {.x{color:blue}}}");
  REQUIRE(valid);
  auto after=registry.append(*valid);REQUIRE(after.size()==3);
  CHECK(before[0].layer < after[0].layer);
  CHECK(after[0].layer < after[1].layer); // failed statement did not register new
  CHECK(after[2].layer==before[0].layer);
  CHECK(after[2].rule->kind==NodeKind::AtRule);
  CHECK(after[2].rule->name=="media");
}

TEST_CASE("Layer names decode escapes and anonymous children reopen only inside their own block") {
  LayerRegistry registry;
  auto source=parse(R"css(@layer theme {.a{color:red}} @layer th\65 me {.b{color:blue}}
    @layer { @layer shared {.c{color:red}} @layer shared {.d{color:blue}} }
    @layer { @layer shared {.e{color:red}} })css");
  REQUIRE(source);
  auto rows=registry.append(*source);
  REQUIRE(rows.size()==5);
  CHECK(rows[0].layer==rows[1].layer);
  CHECK(rows[2].layer==rows[3].layer);
  CHECK(rows[3].layer<rows[4].layer);
}

TEST_CASE("Layer rollback keyword accepts a single case-insensitive escaped identifier") {
  CHECK(layerRollbackKeyword("revert-layer"));
  CHECK(layerRollbackKeyword(" REVERT-LAYER "));
  CHECK(layerRollbackKeyword(R"css(r\65 vert-layer/*comment*/)css"));
  CHECK_FALSE(layerRollbackKeyword("'revert-layer'"));
  CHECK_FALSE(layerRollbackKeyword("revert-layer red"));
  CHECK_FALSE(layerRollbackKeyword("var(--x,revert-layer)"));
}

TEST_CASE("Layered import syntax obeys the import list and validates layer names") {
  auto sheet=parse(R"css(@layer reset,theme;
    @IMPORT "reset.css" layer(reset);
    @import URL(theme.css) LaYeR(theme.nested);
    @import "anonymous.css" layer;
    @import "plain.css";
    @layer theme {Label{color:red}})css");
  REQUIRE(sheet);
  REQUIRE(sheet->rules.size()==6);
  auto named=parseImport(sheet->rules[1]);REQUIRE(named);
  CHECK(named->uri=="reset.css");
  CHECK(named->layer==std::optional<std::string>{"reset"});
  auto nested=parseImport(sheet->rules[2]);REQUIRE(nested);
  CHECK(nested->layer==std::optional<std::string>{"theme.nested"});
  auto anon=parseImport(sheet->rules[3]);REQUIRE(anon);
  CHECK(anon->layer==std::optional<std::string>{""});
  auto plain=parseImport(sheet->rules[4]);REQUIRE(plain);
  CHECK_FALSE(plain->layer);
  auto escaped=parse(R"css(@import "x.css" l\61 yer(th\65 me.inner);)css");
  REQUIRE(escaped);
  CHECK(parseImport(escaped->rules.front())->layer==std::optional<std::string>{R"(th\65 me.inner)"});
  for(auto source:{"@import 'x' layer();","@import 'x' layer(a,b);","@import 'x' layer(a .b);",
    "@import 'x' layer(inherit);","@import 'x' layer(2);",
    "@import 'x' layer supports();","@import 'x' screen and (foo:url(evil));",
    "@layer base{} @import 'x' layer(base);","@import 'x'; @layer a; @import 'y';",
    "@layer a { @import 'x' layer; }"}) {
    INFO(source);CHECK_FALSE(parse(source));
  }
}

TEST_CASE("Expanded layered imports preserve nested order and anonymous identity") {
  auto main=parse("@layer base,theme;@import 'child' layer(theme);@import 'child' layer;@import 'child' layer;@import 'child' layer(theme);");
  auto child=parse("@layer nested {.nested{color:red}} .plain{color:blue}");
  REQUIRE(main);REQUIRE(child);
  child->rules.back().children.front().sourceUri="app://child";
  Stylesheet expanded;
  expanded.rules.push_back(main->rules.front());
  for(size_t i=1;i<main->rules.size();++i) {
    auto spec=parseImport(main->rules[i]);REQUIRE(spec);
    appendImportedRules(expanded,main->rules[i],*spec,*child);
  }
  LayerRegistry registry;auto rules=registry.append(expanded);
  REQUIRE(rules.size()==8);
  CHECK(rules[0].layer<rules[1].layer);
  CHECK(rules[1].layer<rules[2].layer);
  CHECK(rules[3].layer<rules[4].layer);
  CHECK(rules[0].layer==rules[6].layer);
  CHECK(rules[1].layer==rules[7].layer);
  CHECK(rules[7].rule->children.front().sourceUri=="app://child");
}

TEST_CASE("Standard nesting lowers selector lists without Sass concatenation") {
  auto input=parse(R"css(Panel.group,#unused {
    color:red;
    > Button, &.active {color:blue}
    & {padding:8px}
    + Label + & {margin:3px}
    :not(&) {color:green}
    color:black;
    @layer theme { background-color:white; & > Label {color:blue} }
  }
  & {padding:1px}
  Label[data-name="a&b"] {color:red})css");
  REQUIRE(input);CHECK(hasNesting(*input));
  input->rules[0].children[0].sourceUri="app://styles/nested.css";
  auto expanded=expandNesting(*input);REQUIRE(expanded);
  REQUIRE(expanded->rules.size()==9);
  CHECK(expanded->rules[0].name=="Panel.group, #unused");
  CHECK(expanded->rules[0].children.front().sourceUri=="app://styles/nested.css");
  CHECK(expanded->rules[1].name==":is(Panel.group, #unused) > Button, :is(Panel.group, #unused).active");
  CHECK(expanded->rules[2].name==":is(Panel.group, #unused)");
  CHECK(expanded->rules[3].name==":is(Panel.group, #unused) + Label + :is(Panel.group, #unused)");
  CHECK(expanded->rules[4].name==":not(:is(Panel.group, #unused))");
  CHECK(expanded->rules[5].name=="Panel.group, #unused");
  CHECK(expanded->rules[5].children.front().value=="black");
  REQUIRE(expanded->rules[6].name=="layer");
  REQUIRE(expanded->rules[6].children.size()==2);
  CHECK(expanded->rules[6].children[0].name=="Panel.group, #unused");
  CHECK(expanded->rules[6].children[1].name==":is(Panel.group, #unused) > Label");
  CHECK(expanded->rules[7].name==":where(:scope)");
  CHECK(expanded->rules[8].name=="Label[data-name=\"a&b\"]");
  CHECK_FALSE(hasNesting(*expanded));
  CHECK(input->rules[0].children[1].name=="> Button, &.active");
}

TEST_CASE("CSS nesting retains pseudo-element declaration runs and bounds expansion") {
  auto input=parse("Label,Label::before {color:red; &{color:green} color:blue}");
  REQUIRE(input);auto result=expandNesting(*input);REQUIRE(result);
  REQUIRE(result->rules.size()==3);
  CHECK(result->rules[0].name=="Label, Label::before");
  CHECK(result->rules[1].name==":is(Label, Label::before)");
  CHECK(result->rules[2].name==result->rules[0].name);
  for(auto invalid:{"Panel {&Suffix{color:red}}","Panel {@font-face{font-family:a;src:url(a.ttf)}}",
    "Panel {@layer reset,theme;}","Panel {Button, {color:red}}"}) {
    auto parsed=parse(invalid);REQUIRE(parsed);CHECK_FALSE(expandNesting(*parsed));
  }
  std::string source="Panel{";
  for(int i=0;i<17;++i)source+="&&{";
  source+="color:red";source.append(18,'}');
  auto deep=parse(source);REQUIRE(deep);CHECK_FALSE(expandNesting(*deep));
}

TEST_CASE("Typed CSS lengths keep font and percentage references until resolution") {
  using namespace ladybyte::css::detail;
  LengthContext context{20,16,240};
  for (auto [input,expected] : {std::pair{"1.5em",30.f}, {"2rem",32.f},
                               {"50%",120.f}, {"0%",0.f}, {"-0.5em",-10.f}}) {
    auto v=parseLength(input);
    REQUIRE(v);
    CHECK_FALSE(resolveLength(*v));
    REQUIRE(resolveLength(*v,context));
    CHECK(*resolveLength(*v,context)==Catch::Approx(expected));
  }
  CHECK(resolveLength(*parseLength("50%"),LengthContext{.percentage=0})==0);
  CHECK_FALSE(resolveLength(*parseLength("1em"),LengthContext{.em=-1}));
  CHECK_FALSE(resolveLength(*parseLength("1e39px")));
}

TEST_CASE("Line-height units retain independently resolved local and root lengths") {
  using namespace ladybyte::css::detail;
  LengthContext context;context.lineHeight=24;context.rootLineHeight=18;
  CHECK(resolveLength(*parseLength("2lh"),context)==48);
  CHECK(resolveLength(*parseLength("3rlh"),context)==54);
  context.lineHeight=0;CHECK(resolveLength(*parseLength("5lh"),context)==0);
  context.rootLineHeight.reset();CHECK_FALSE(resolveLength(*parseLength("1rlh"),context));
  CHECK_FALSE(resolveLength(*parseLength("1lh")));
}

TEST_CASE("Font metric CSS length units preserve local and root measurements") {
  using namespace ladybyte::css::detail;
  LengthContext context;context.fontMetrics={8,12,10,20};context.rootFontMetrics={5,7,6,12};
  for(auto [source,value]:std::initializer_list<std::pair<std::string_view,float>>{
    {"2ex",16},{"2cap",24},{"2ch",20},{"2ic",40},{"2rex",10},{"2rcap",14},{"2rch",12},{"2ric",24}}) {
    auto parsed=parseLength(source);REQUIRE(parsed);CHECK(resolveLength(*parsed,context)==value);
    CHECK_FALSE(resolveLength(*parsed));
  }
  CHECK(resolveLength(*parseLength("2CH"),context)==20);
  context.fontMetrics.ch=0;
  CHECK(resolveLength(*parseLength("5ch"),context)==0);
  context.fontMetrics.ch.reset();
  CHECK_FALSE(resolveLength(*parseLength("5ch"),context));
  CHECK(resolveLength(*parseLength("2rch"),context)==12);
}

TEST_CASE("Viewport CSS units need the correct independent logical references") {
  using namespace ladybyte::css::detail;
  LengthContext context{.viewportWidth=800,.viewportHeight=600};
  for(auto [input,expected]:{std::pair{"10vw",80.f},{"10vh",60.f},{"10vi",80.f},
      {"10vb",60.f},{"10vmin",60.f},{"10VMAX",80.f}}) {
    auto parsed=parseLength(input);REQUIRE(parsed);
    CHECK_FALSE(resolveLength(*parsed));
    CHECK(resolveLength(*parsed,context)==expected);
  }
  CHECK(resolveLength(*parseLength("25vw"),LengthContext{.viewportWidth=0})==0);
  CHECK_FALSE(resolveLength(*parseLength("1vh"),LengthContext{.viewportWidth=800}));
  CHECK_FALSE(resolveLength(*parseLength("1vmin"),LengthContext{.viewportWidth=800}));
  CHECK_FALSE(resolveLength(*parseLength("1vmax"),LengthContext{.viewportWidth=-1,.viewportHeight=600}));
}

TEST_CASE("Small large and dynamic viewport length families select distinct references") {
  using namespace ladybyte::css::detail;
  LengthContext context{.viewportWidth=800,.viewportHeight=700,
    .smallViewportWidth=700,.smallViewportHeight=500,
    .dynamicViewportWidth=750,.dynamicViewportHeight=600};
  for(auto [input,expected]:{
      std::pair{"10svw",70.f},{"10svh",50.f},{"10svi",70.f},{"10svb",50.f},{"10svmin",50.f},{"10svmax",70.f},
      {"10lvw",80.f},{"10lvh",70.f},{"10lvi",80.f},{"10lvb",70.f},{"10lvmin",70.f},{"10lvmax",80.f},
      {"10dvw",75.f},{"10dvh",60.f},{"10dvi",75.f},{"10dvb",60.f},{"10dvmin",60.f},{"10DVMAX",75.f}}) {
    auto parsed=parseLength(input);REQUIRE(parsed);
    CHECK_FALSE(resolveLength(*parsed));
    CHECK(resolveLength(*parsed,context)==expected);
  }
  CHECK(resolveLength(*parseLength("10vh"),context)==resolveLength(*parseLength("10lvh"),context));
  CHECK(resolveLength(*parseLength("20svw"),LengthContext{.smallViewportWidth=0})==0);
  CHECK_FALSE(resolveLength(*parseLength("10svh"),LengthContext{.viewportHeight=600}));
  CHECK_FALSE(resolveLength(*parseLength("10dvmin"),LengthContext{.dynamicViewportWidth=600}));
}

TEST_CASE("Absolute CSS units convert to reference pixels with strict token grammar") {
  using namespace ladybyte::css::detail;
  for (auto [input,expected] : {std::pair{"1in",96.f}, {"2.54cm",96.f},
                               {"25.4mm",96.f}, {"101.6Q",96.f}, {"72pt",96.f},
                               {"6pc",96.f}, {"96PX",96.f}, {"+.5px",.5f},
                               {"1e2px",100.f}, {"0.0",0.f}, {"-2px",-2.f}}) {
    auto v=parseLength(input);
    REQUIRE(v);
    REQUIRE(resolveLength(*v));
    CHECK(*resolveLength(*v)==Catch::Approx(expected));
  }
  for(auto input : {"", "px", "1", "1 px", "1/*x*/px", "1e+px", "2px 3px",
                   "1px;", "nanpx", "1qvw", "calc(2px)", "1e999px"})
    CHECK_FALSE(parseLength(input));
}

TEST_CASE("Typed CSS math uses token grammar and real contextual dimensions") {
  using namespace ladybyte::css::detail;
  LengthContext c{.em=20,.rem=16,.percentage=100,.viewportWidth=800,.viewportHeight=600,.lineHeight=30,.rootLineHeight=24};
  CHECK(evaluatedLength("calc(2 * (20px + 1em))",c)==80);
  CHECK(evaluatedLength("calc(40px / 2 + 1rem * 3)",c)==68);
  CHECK(evaluatedLength("min(2lh, 10vw, 100px)",c)==60);
  CHECK(evaluatedLength("max(1rlh, 2em)",c)==40);
  CHECK(evaluatedLength("clamp(100px, 50vw, 300px)",c)==300);
  CHECK(evaluatedLength("clamp(100px, 50px, 20px)",c)==100);
  CHECK(evaluatedLength("calc(50% + 10px)",c)==60);
  CHECK(evaluatedLength("calc(100% - 1em)",c)==80);
  CHECK_FALSE(evaluatedLength("calc(100% - 1em)",LengthContext{.em=20}));
  auto percent=evaluateMath("min(80%, calc(50% * 2))");REQUIRE(percent);
  CHECK(percent->kind==MathKind::Percentage);CHECK(percent->value==80);
  auto factor=evaluateMath("calc(1.5 * 2)");REQUIRE(factor);
  CHECK(factor->kind==MathKind::Number);CHECK(factor->value==3);
  CHECK_FALSE(evaluatedLength("calc(0)",c));
  CHECK(evaluatedLength("calc(-10px + 1px)",c)==-9);
  for(auto invalid:{"calc(10px+2px)","calc(10px +2px)","calc(10px+ 2px)","calc(1px / 0)",
    "calc(1px * 2px)","calc(2 + 1px)","calc(1px + 0)",
    "calc(2px, 3px)","clamp(1px, 2px)","min()","max(1px,)","calc((1px)",
    "calc (1px)","calc(1px + 1qu)","calc(1px) 2px","calc(1e308 * 1e308)","calc(1px +/**/2px)"})
    CHECK_FALSE(evaluateMath(invalid,c));
  std::string deep="calc(";for(int i=0;i<70;++i)deep+="(";deep+="1px";
  for(int i=0;i<71;++i)deep+=")";CHECK_FALSE(evaluateMath(deep,c));
}

TEST_CASE("Mixed CSS math retains exact nonlinear layout expressions") {
  using namespace ladybyte::css::detail;
  LengthContext c{.em=20,.rem=16,.viewportWidth=500,.viewportHeight=400};
  auto v=evaluateMath("clamp(50px, calc(50% + 1em), 200px)",c,true);
  REQUIRE(v);REQUIRE(!v->expression.instructions.empty());
  CHECK(v->expression.resolve(40)==50);
  CHECK(v->expression.resolve(200)==120);
  CHECK(v->expression.resolve(800)==200);
  CHECK_FALSE(v->expression.resolve(-1));
  CHECK(v->expression==evaluateMath("clamp(50px, calc(50% + 1em), 200px)",c,true)->expression);
  auto combined=evaluateMath("calc(2 * min(50% + 10px, 100px) - 5px)",c,true);
  REQUIRE(combined);CHECK(combined->expression.resolve(80)==95);
  CHECK(combined->expression.resolve(400)==195);
  auto different=evaluateMath("clamp(50%, 50%, 120px)",c,true);
  REQUIRE(different);CHECK(different->expression.resolve(400)==200);
  CHECK_FALSE(evaluateMath("calc((50% + 10px) * 2px)",c,true));
  auto zeroDivisor=evaluateMath("calc((50% + 10px) / 0)",c,true);
  REQUIRE(zeroDivisor);CHECK_FALSE(zeroDivisor->expression.resolve(100));
  CHECK_FALSE(evaluateMath("calc(50% + 2lh)",c,true)); // unknown nonpercentage reference
  CHECK_FALSE(evaluatedLength("calc(50% + 2px)",c));
}

TEST_CASE("CSS finite stepped and sign math functions preserve types and retained references") {
  using namespace ladybyte::css::detail;
  LengthContext c{.em=20,.percentage=100,.viewportWidth=800,.viewportHeight=600};
  auto numberValue=[&](std::string_view input) {
    auto result=evaluateMath(input,c);REQUIRE(result);CHECK(result->kind==MathKind::Number);return result->value;
  };
  CHECK(evaluatedLength("abs(-20px)",c)==20);
  CHECK(evaluatedLength("hypot(3em,80px)",c)==100);
  CHECK(evaluatedLength("hypot(3px,4px,12px)",c)==13);
  CHECK(evaluatedLength("hypot(-8px)",c)==8);
  CHECK(numberValue("sign(-2em)")==-1);
  CHECK(numberValue("sign(0px)")==0);
  CHECK_FALSE(std::signbit(numberValue("sign(-0)")));
  CHECK(numberValue("round(2.5)")==3);
  CHECK(numberValue("round(-2.5)")==-2);
  CHECK(numberValue("round(up, -2.2)")==-2);
  CHECK(numberValue("round(down, -2.2)")==-3);
  CHECK(numberValue("round(to-zero, -2.9)")==-2);
  CHECK(numberValue("round(2.5,-1)")==3);
  CHECK(numberValue("mod(-7,4)")==1);
  CHECK(numberValue("mod(7,-4)")==-1);
  CHECK(numberValue("rem(-7,4)")==-3);
  CHECK(numberValue("rem(7,-4)")==3);
  CHECK(evaluatedLength("round(52px, 10px)",c)==50);
  CHECK(evaluatedLength("round(up, 52px, 10px)",c)==60);
  auto percentMod=evaluatedLength("mod(53%, 10%)",c);REQUIRE(percentMod);CHECK(*percentMod==Catch::Approx(3));
  CHECK(evaluatedLength("calc(1em * (2 + sign(-3px)))",c)==20);
  for(auto invalid:{"abs()","abs(1px,2px)","sign(1px,2px)","hypot()","hypot(1,2px)",
    "round(1px)","round(wrong,2px,1px)","round(2px,1)",
    "mod(1)","rem(1,2,3)","round(2px,1px,3px)"}) CHECK_FALSE(evaluateMath(invalid,c));
  LengthContext unresolved{.em=20};
  auto retained=[&](std::string_view input) {
    auto v=evaluateMath(input,unresolved,true);REQUIRE(v);CHECK(v->kind==MathKind::Length);
    REQUIRE(!v->expression.instructions.empty());return v->expression;
  };
  auto r=retained("round(up, calc(50% + 1em), 10px)");
  CHECK(r.resolve(101)==80);CHECK(r.resolve(160)==100);
  r=retained("abs(calc(50% - 40px))");CHECK(r.resolve(40)==20);CHECK(r.resolve(120)==20);
  r=retained("hypot(50%, 30px)");CHECK(r.resolve(80)==50);
  r=retained("calc(20px * (1 + sign(50% - 20px)))");CHECK(r.resolve(20)==0);CHECK(r.resolve(60)==40);
  r=retained("calc(20px / sign(50% - 20px))");CHECK(r.resolve(20)==-20);CHECK(r.resolve(60)==20);CHECK_FALSE(r.resolve(40));
  r=retained("calc(50% * sign(50%))");CHECK(r.resolve(80)==40);CHECK(r.resolve(0)==0);
  r=retained("round(55%, 10%)");CHECK(r.resolve(100)==60);CHECK(r.resolve(0)==0);
  r=retained("mod(75%, 10%)");CHECK(r.resolve(100)==5);CHECK(r.resolve(0)==0);
  r=retained("rem(calc(50% - 5px), 10px)");CHECK(r.resolve(0)==-5);CHECK(r.resolve(40)==5);
  auto pureScalar=evaluateMath("sign(50% - 30px)",unresolved,true);
  REQUIRE(pureScalar);CHECK(pureScalar->kind==MathKind::Number);CHECK(pureScalar->expression.resolve(40)==-1);
}

TEST_CASE("CSS finite calculation constants and exponentials preserve scalar types") {
  using namespace ladybyte::css::detail;
  LengthContext c{.em=20,.percentage=100};
  auto scalar=[&](std::string_view input) {
    auto result=evaluateMath(input,c);REQUIRE(result);CHECK(result->kind==MathKind::Number);
    REQUIRE(result->expression.instructions.empty());return result->value;
  };
  CHECK(scalar("calc(PI)")==Catch::Approx(std::numbers::pi_v<double>));
  CHECK(scalar("calc(E)")==Catch::Approx(std::numbers::e_v<double>));
  CHECK(scalar(R"(calc(\70 i))")==Catch::Approx(std::numbers::pi_v<double>));
  CHECK(scalar("pow(2, 3)")==8);
  CHECK(scalar("pow(-2, 3)")==-8);
  CHECK(scalar("pow(0,0)")==1);
  CHECK(scalar("sqrt(16)")==4);
  CHECK_FALSE(std::signbit(scalar("sqrt(-0)")));
  CHECK(scalar("log(e)")==Catch::Approx(1));
  CHECK(scalar("log(8,2)")==Catch::Approx(3));
  CHECK(scalar("log(0.25,0.5)")==Catch::Approx(2));
  CHECK(scalar("exp(0)")==1);
  CHECK(scalar("exp(-1000)")==0);
  CHECK(scalar("exp(log(5))")==Catch::Approx(5));
  CHECK(evaluatedLength("calc(1em * pow(2,3))",c)==160);
  CHECK(evaluatedLength("calc(10px * sqrt(25))",c)==50);
  auto percent=evaluatedLength("calc(10% * log(8,2))",c);REQUIRE(percent);CHECK(*percent==Catch::Approx(30));
  CHECK_FALSE(evaluatedLength("pow(2,3)",c));
  for(auto invalid:{"pi","e","calc(pi())","calc(e())","calc(pi px)","pow()","pow(2)",
    "pow(2,3,4)","pow(1px,2)","pow(2,5%)","sqrt(1px)","sqrt(1,2)",
    "log(0)","log(8,2,3)",
    "log(8px)","exp(1%)","exp(1,2)","exp(1000)","pow(0,-1)",
    "pow(1e300,2)"})CHECK_FALSE(evaluateMath(invalid,c));
  auto retained=[](std::string_view input) {
    auto v=evaluateMath(input,{},true);REQUIRE(v);CHECK(v->kind==MathKind::Length);
    REQUIRE(!v->expression.instructions.empty());return v->expression;
  };
  auto r=retained("calc(20px * pow(2,sign(50% - 100px)))");
  CHECK(r.resolve(100)==10);CHECK(r.resolve(200)==20);CHECK(r.resolve(300)==40);
  r=retained("calc(10px * sqrt(1 + sign(50% - 100px)))");
  CHECK(r.resolve(100)==0);CHECK(r.resolve(200)==10);auto root=r.resolve(300);REQUIRE(root);CHECK(*root==Catch::Approx(std::sqrt(2.0)*10));
  r=retained("calc(10px * log(1 + sign(50% - 100px),2))");
  CHECK_FALSE(r.resolve(100));CHECK(r.resolve(200)==0);CHECK(r.resolve(300)==10);
  r=retained("calc(10% * exp(sign(50% - 100px)))");
  auto low=r.resolve(100),high=r.resolve(300);REQUIRE(low);REQUIRE(high);
  CHECK(*low==Catch::Approx(10/std::numbers::e_v<double>));
  CHECK(*high==Catch::Approx(30*std::numbers::e_v<double>));
  CHECK_FALSE(evaluateMath("sqrt(50% - 2px)",{},true));
}

TEST_CASE("CSS finite trigonometry preserves typed angles and deferred arguments") {
  using namespace ladybyte::css::detail;
  constexpr double pi=std::numbers::pi_v<double>;
  LengthContext c{.em=20,.percentage=100};
  auto value=[&](std::string_view input,MathKind type) {
    auto result=evaluateMath(input,c);REQUIRE(result);CHECK(result->kind==type);
    REQUIRE(result->expression.instructions.empty());return result->value;
  };
  auto scalar=[&](std::string_view input){return value(input,MathKind::Number);};
  auto angle=[&](std::string_view input){return value(input,MathKind::Angle);};
  for(auto input:{"sin(90deg)","sin(100grad)","sin(0.25turn)","sin(pi / 2)",
    "sin(1.5707963267948966rad)","SIN(9e1DEG)",R"(sin(90\64 eg))"})CHECK(scalar(input)==Catch::Approx(1));
  CHECK(scalar("cos(180deg)")==Catch::Approx(-1));
  CHECK(scalar("tan(45deg)")==Catch::Approx(1));
  CHECK_FALSE(std::signbit(scalar("sin(-0deg)")));
  CHECK_FALSE(std::signbit(scalar("tan(-0)")));
  CHECK(angle("asin(1)")==Catch::Approx(pi/2));
  CHECK(angle("acos(-1)")==Catch::Approx(pi));
  CHECK(angle("atan(-1)")==Catch::Approx(-pi/4));
  CHECK_FALSE(std::signbit(angle("atan(-0)")));
  CHECK(angle("atan2(1,-1)")==Catch::Approx(3*pi/4));
  CHECK(angle("atan2(-1,1)")==Catch::Approx(-pi/4));
  CHECK(angle("atan2(-0,-1)")==Catch::Approx(pi));
  CHECK(angle("atan2(-1 * 0,-1)")==Catch::Approx(-pi));
  CHECK(angle("atan2(0,-1)")==Catch::Approx(pi));
  CHECK(angle("atan2(1em,20px)")==Catch::Approx(pi/4));
  CHECK(angle("atan2(20%,20px)")==Catch::Approx(pi/4));
  CHECK(angle("atan2(50grad,45deg)")==Catch::Approx(pi/4));
  CHECK(angle("atan2(20%,20%)")==Catch::Approx(pi/4));
  CHECK(angle("calc(90deg + .25turn)")==Catch::Approx(pi));
  CHECK(angle("calc(2 * 50grad / 2)")==Catch::Approx(pi/4));
  CHECK(angle("max(45deg,.25turn)")==Catch::Approx(pi/2));
  CHECK(angle("abs(-90deg)")==Catch::Approx(pi/2));
  CHECK(angle("round(46deg,45deg)")==Catch::Approx(pi/4));
  CHECK(angle("mod(105deg,90deg)")==Catch::Approx(pi/12));
  CHECK(scalar("sin(acos(0))")==Catch::Approx(1));
  CHECK(scalar("sin(atan2(1,1))")==Catch::Approx(std::sqrt(.5)));
  CHECK(evaluatedLength("calc(2em * sin(90deg))",c)==40);
  CHECK_FALSE(evaluatedLength("calc(90deg)",c));
  CHECK_FALSE(evaluatedLength("asin(1)",c));
  for(auto invalid:{"sin()","sin(1px)","sin(20%)","cos(1,2)","tan(1deg,2deg)",
    "asin(45deg)","atan(1px)","atan2(1)","atan2(1px,1)",
    "atan2(10deg,10px)","atan2(10deg,10%)","atan2(1,1,1)","calc(1deg + 1px)",
    "calc(1deg + 1%)","min(1deg,1)","calc(1deg * 1deg)",
    "pow(1deg,2)","sin(1foo)","sin(1e309deg)"})CHECK_FALSE(evaluateMath(invalid,c));
  auto retained=[](std::string_view input,MathKind type=MathKind::Length) {
    auto v=evaluateMath(input,{},true);REQUIRE(v);CHECK(v->kind==type);
    REQUIRE(!v->expression.instructions.empty());return v->expression;
  };
  auto r=retained("calc(100px * cos(atan2(50% - 100px,100px)))");
  auto x=r.resolve(0),y=r.resolve(200),z=r.resolve(400);
  REQUIRE(x);REQUIRE(y);REQUIRE(z);
  CHECK(*x==Catch::Approx(100*std::sqrt(.5)));CHECK(*y==100);CHECK(*z==Catch::Approx(*x));
  r=retained("calc(100px * sin(atan2(50%,50%)))");
  CHECK(r.resolve(0)==0);auto positive=r.resolve(200);REQUIRE(positive);CHECK(*positive==Catch::Approx(100*std::sqrt(.5)));
  r=retained("asin(sign(50% - 100px))",MathKind::Angle);
  auto inverse=r.resolve(400);REQUIRE(inverse);CHECK(*inverse==Catch::Approx(pi/2));
  r=retained("calc(10px * sin(asin(1 + sign(50% - 100px))))");
  CHECK(r.resolve(100)==0);CHECK(r.resolve(200)==10);CHECK(r.resolve(300)==0);
}

TEST_CASE("CSS compatible dimensional quotients produce typed scalars") {
  using namespace ladybyte::css::detail;
  LengthContext c{.em=20,.rem=16,.percentage=200,.viewportWidth=800,.viewportHeight=600};
  auto scalar=[&](std::string_view input) {
    auto result=evaluateMath(input,c);REQUIRE(result);CHECK(result->kind==MathKind::Number);
    REQUIRE(result->expression.instructions.empty());return result->value;
  };
  CHECK(scalar("calc(1px / 2px)")==.5);
  CHECK(scalar("calc(100vw / 1px)")==800);
  CHECK(scalar("calc(1em / 1rem)")==1.25);
  CHECK(scalar("calc(1in / 24px)")==4);
  CHECK(scalar("calc(1deg / 1deg)")==1);
  CHECK(scalar("calc(.5turn / 90deg)")==Catch::Approx(2));
  CHECK(scalar("calc(100grad / 90deg)")==Catch::Approx(1));
  CHECK(scalar("calc(50% / 25px)")==4);
  CHECK(scalar("calc(50px / 25%)")==1);
  CHECK(scalar("calc(25% / 50%)")==.5);
  CHECK(scalar("calc((50% + 10px) / 10px)")==11);
  CHECK(scalar("calc(1px / -2px)")==-.5);
  CHECK_FALSE(std::signbit(scalar("calc(-0px / 2px)")));
  CHECK(scalar("pow(calc(2em / 10px),2)")==16);
  CHECK(evaluatedLength("calc(1rem * (100vw / 400px))",c)==32);
  CHECK(evaluatedLength("calc(1px * (50% / 25%))",c)==2);
  CHECK_FALSE(evaluatedLength("calc(100vw / 1px)",c));
  for(auto invalid:{"calc(1px / 0px)","calc(1deg / 0deg)","calc(1px / 0%)",
    "calc(1px / 1deg)","calc(1deg / 1px)","calc(1deg / 1%)","calc(1 / 1px)",
    "calc(1px * 1px)","calc(1px / 1px + 1px)","calc(1deg / 1deg + 1deg)"})CHECK_FALSE(evaluateMath(invalid,c));
  auto zeroRatio=evaluateMath("calc(25% / 50%)",LengthContext{.percentage=0});REQUIRE(zeroRatio);CHECK(zeroRatio->value==0);
  CHECK_FALSE(evaluateMath("calc(25% / 50%)"));
  auto retained=[](std::string_view input,MathKind type=MathKind::Length) {
    auto v=evaluateMath(input,{},true);REQUIRE(v);CHECK(v->kind==type);
    REQUIRE(!v->expression.instructions.empty());return v->expression;
  };
  auto r=retained("calc(20px * ((50% + 10px) / 10px))");
  CHECK(r.resolve(0)==20);CHECK(r.resolve(100)==120);CHECK(r.resolve(200)==220);
  r=retained("calc(10px * (100px / 50%))");
  CHECK_FALSE(r.resolve(0));CHECK(r.resolve(100)==20);CHECK(r.resolve(200)==10);
  r=retained("calc(25% / 50%)",MathKind::Number);
  CHECK(r.resolve(0)==0);CHECK(r.resolve(100)==.5);CHECK(r.resolve(200)==.5);
  r=retained("calc(50% / (100px / 50%))");
  CHECK(r.resolve(0)==0); // zero divided by an infinite scalar recovers to zero
  CHECK(r.resolve(100)==25);CHECK(r.resolve(200)==100);
  r=retained("calc(20px * (50% / (50% - 25px)))");
  CHECK(r.resolve(0)==0);CHECK_FALSE(r.resolve(50));CHECK(r.resolve(100)==40);
}

TEST_CASE("CSS compound dimensions cancel through products and inverses") {
  using namespace ladybyte::css::detail;
  LengthContext c{.em=20,.percentage=200};
  auto typed=[&](std::string_view input,MathKind type) {
    auto result=evaluateMath(input,c);REQUIRE(result);CHECK(result->kind==type);
    REQUIRE(result->expression.instructions.empty());return result->value;
  };
  auto length=[&](std::string_view input){return typed(input,MathKind::Length);};
  auto number=[&](std::string_view input){return typed(input,MathKind::Number);};
  CHECK(length("calc(10px * 20px / 5px)")==40);
  CHECK(length("calc(2 / 4px * 8px * 2px)")==8);
  CHECK(length("calc(2 * (8px / 4px) * 2px)")==8);
  CHECK(length("calc(2 * (8px * 2px) / 4px)")==8);
  CHECK(length("calc(20px * 90deg / 45deg)")==Catch::Approx(40));
  CHECK(length("calc((20px * 90deg) / 45deg)")==Catch::Approx(40));
  CHECK(number("calc(2 / 4px * 20px)")==10);
  CHECK(number("calc(2px * 3px / (3px * 2px))")==1);
  CHECK(number("calc(2px / 1deg * 1deg / 2px)")==Catch::Approx(1));
  CHECK(number("calc(2 * (1 / 4px) * 8px)")==4);
  CHECK(number("calc(1px * 1px / 1px / 1px)")==1);
  CHECK(length("calc((10px * 5px + 10px * 5px) / 5px)")==20);
  CHECK(length("calc(min(10px * 20px,4px * 20px) / 5px)")==16);
  CHECK(length("calc(clamp(2px * 2px,3px * 3px,4px * 4px) / 3px)")==3);
  CHECK(length("calc(abs(-2px * 4px) / 2px)")==4);
  CHECK(length("calc(hypot(3px * 1px,4px * 1px) / 1px)")==5);
  CHECK(length("calc(round(3px * 3px,2px * 2px) / 2px)")==4);
  CHECK(length("calc(mod(7px * 1px,3px * 1px) / 1px)")==1);
  CHECK(number("sign(-2px * 4px)")==-1);
  CHECK(typed("calc(2px * 90deg / 2px)",MathKind::Angle)==Catch::Approx(std::numbers::pi_v<double>/2));
  CHECK(number("sin(calc(2px * 90deg / 2px))")==Catch::Approx(1));
  CHECK(length("calc(50% * 20px / 10px)")==200);
  CHECK(length("calc(50% * 50% / 10px)")==1000);
  for(auto invalid:{"calc(1px * 2px)","calc(1px / 1deg)","calc(1 / 1px)",
    "calc(1px * 2px + 2deg * 3deg)","calc(1px * 1deg + 2px * 2px)",
    "calc(min(1px * 1px,1px * 1deg) / 1px)","calc(round(1px * 1px,1px) / 1px)",
    "calc(1px * 1px / 0px)",
    "calc(1px * 1px / 1deg)","sin(1px * 1px)","pow(1px * 1px,2)"})CHECK_FALSE(evaluateMath(invalid,c));
  auto retained=[](std::string_view input,MathKind type=MathKind::Length) {
    auto v=evaluateMath(input,{},true);REQUIRE(v);CHECK(v->kind==type);
    REQUIRE(!v->expression.instructions.empty());return v->expression;
  };
  auto r=retained("calc(50% * 20px / 10px)");
  CHECK(r.resolve(0)==0);CHECK(r.resolve(100)==100);CHECK(r.resolve(200)==200);
  r=retained("calc((50% * 20px + 10px * 10px) / 10px)");
  CHECK(r.resolve(0)==10);CHECK(r.resolve(100)==110);CHECK(r.resolve(200)==210);
  r=retained("calc(10px * 20px / (50% * 2px) * 1px)");
  CHECK_FALSE(r.resolve(0));CHECK(r.resolve(100)==2);CHECK(r.resolve(200)==1);
  r=retained("calc(2 * (1 / 50%) * 100px)",MathKind::Number);
  CHECK_FALSE(r.resolve(0));CHECK(r.resolve(100)==4);CHECK(r.resolve(200)==2);
  CHECK_FALSE(evaluateMath("calc(50% * 1px)",{},true));
  CHECK_FALSE(evaluateMath("calc((50% * 1px + 1px * 1deg) / 1px)",{},true));
}

TEST_CASE("CSS clamp permits omitted lower and upper bounds without fake numeric limits") {
  using namespace ladybyte::css::detail;
  LengthContext c{.em=20,.percentage=100};
  auto typed=[&](std::string_view input,MathKind type) {
    auto result=evaluateMath(input,c);REQUIRE(result);CHECK(result->kind==type);
    REQUIRE(result->expression.instructions.empty());return result->value;
  };
  auto length=[&](std::string_view input){return typed(input,MathKind::Length);};
  auto scalar=[&](std::string_view input){return typed(input,MathKind::Number);};
  CHECK(length("clamp(none,10px,20px)")==10);
  CHECK(length("clamp(none,30px,20px)")==20);
  CHECK(length("clamp(20px,10px,none)")==20);
  CHECK(length("clamp(20px,30px,none)")==30);
  CHECK(length("clamp(none,-20px,none)")==-20);
  CHECK(length("CLAMP(NONE,1em,nOnE)")==20);
  CHECK(length(R"(clamp(\6e one,10px,\4e ONE))")==10);
  CHECK(length("clamp(40px,10px,20px)")==40);
  CHECK(scalar("clamp(none,1 + 2,none)")==3);
  CHECK(scalar("clamp(1.5,1.2,none)")==1.5);
  CHECK(scalar("clamp(none,-20,-10)")==-20);
  CHECK(typed("clamp(none,40%,50%)",MathKind::Percentage)==40);
  CHECK(typed("clamp(50%,40%,none)",MathKind::Percentage)==50);
  CHECK(typed("clamp(none,10%,none)",MathKind::Percentage)==10);
  CHECK(length("clamp(none,75%,60px)")==60);
  CHECK(length("clamp(60%,40px,none)")==60);
  CHECK(length("clamp(25%,50%,40px)")==40);
  CHECK(typed("clamp(none,90deg,.125turn)",MathKind::Angle)==Catch::Approx(std::numbers::pi_v<double>/4));
  CHECK(length("calc(clamp(none,10px * 20px,100px * 1px) / 5px)")==20);
  CHECK_FALSE(evaluatedLength("clamp(none,2,none)",c));
  for(auto invalid:{"none","calc(none)","min(none,10px)","max(10px,none)","clamp(none,none,none)",
    "clamp(none,10px)","clamp(10px,none,20px)","clamp(none,10px,none,20px)",
    "clamp(none + 1px,10px,none)","clamp(none(),10px,none)","clamp(none,10px,none())",
    "clamp(none,10px,2)","clamp(1deg,10px,none)","clamp(10px,10%,1deg)",
    "clamp(none,1px * 1px,none)","clamp(none,1px / 0,none)"})CHECK_FALSE(evaluateMath(invalid,c));
  auto retained=[](std::string_view input) {
    auto v=evaluateMath(input,{},true);REQUIRE(v);CHECK(v->kind==MathKind::Length);
    REQUIRE(!v->expression.instructions.empty());return v->expression;
  };
  auto r=retained("clamp(none,50% + 10px,80px)");
  CHECK(r.resolve(0)==10);CHECK(r.resolve(100)==60);CHECK(r.resolve(200)==80);
  r=retained("clamp(80px,50% + 10px,none)");
  CHECK(r.resolve(0)==80);CHECK(r.resolve(100)==80);CHECK(r.resolve(200)==110);
  r=retained("clamp(none,50% + 10px,none)");
  CHECK(r.resolve(0)==10);CHECK(r.resolve(100)==60);CHECK(r.resolve(200)==110);
  r=retained("clamp(75%,50%,40px)");
  CHECK(r.resolve(100)==75);CHECK(r.resolve(200)==150);
  CHECK(r==retained("clamp(75%,50%,40px)"));
}

TEST_CASE("CSS special values propagate internally and finite results remain usable") {
  using namespace ladybyte::css::detail;
  LengthContext c{.percentage=100};
  auto typed=[&](std::string_view input,MathKind kind) {
    INFO(input);auto v=evaluateMath(input,c);REQUIRE(v);CHECK(v->kind==kind);
    REQUIRE(v->expression.instructions.empty());return v->value;
  };
  auto scalar=[&](std::string_view input){return typed(input,MathKind::Number);};
  auto length=[&](std::string_view input){return typed(input,MathKind::Length);};
  CHECK(length("min(100px,infinity * 1px)")==100);
  CHECK(length("max(100px,-infinity * 1px)")==100);
  CHECK(length("min(10px,1px / 0)")==10);
  CHECK(length("clamp(10px,1px / 0,50px)")==50);
  CHECK(length("min(10px,1e300 * 1e300 * 1px)")==10);
  CHECK(length("calc(10px / infinity)")==0);
  CHECK_FALSE(std::signbit(length("calc(10px / -infinity)")));
  CHECK(scalar("sign(INFINITY)")==1);
  CHECK(scalar(R"(sign(-\69 nfinity))")==-1);
  CHECK(scalar("sign(1 / -0)")==1);
  CHECK(scalar("sign(1 / (-1 * 0))")==-1);
  CHECK_FALSE(std::signbit(scalar("min(0,-0)")));
  CHECK_FALSE(std::signbit(scalar("min(-0,0)")));
  CHECK_FALSE(std::signbit(scalar("max(-0,0)")));
  CHECK_FALSE(std::signbit(scalar("max(0,-0)")));
  CHECK_FALSE(std::signbit(scalar("max(-0,-0)")));
  CHECK(scalar("min(10,pow(0,-1))")==10);
  CHECK(scalar("min(10,sqrt(infinity))")==10);
  CHECK(scalar("exp(-infinity)")==0);
  CHECK(scalar("max(-2,log(0))")==-2);
  CHECK(scalar("max(-2,log(0,0.5))")==-2);
  CHECK(scalar("min(2,log(infinity,2))")==2);
  CHECK(scalar("log(1,0.5)")==0);
  CHECK_FALSE(std::signbit(scalar("log(1,0.5)")));
  CHECK(scalar("sin(atan(infinity))")==Catch::Approx(1));
  CHECK(typed("atan2(infinity,infinity)",MathKind::Angle)==Catch::Approx(std::numbers::pi_v<double>/4));
  CHECK(scalar("min(100,hypot(infinity,2))")==100);
  CHECK(scalar("min(10,round(up,2,infinity))")==10);
  CHECK(scalar("max(-10,round(down,-2,infinity))")==-10);
  CHECK_FALSE(std::signbit(scalar("round(nearest,-2,infinity)")));
  CHECK_FALSE(std::signbit(scalar("round(to-zero,-2,-infinity)")));
  CHECK_FALSE(std::signbit(scalar("round(up,-2,infinity)")));
  CHECK_FALSE(std::signbit(scalar("round(down,2,infinity)")));
  CHECK(scalar("min(10,round(infinity,2))")==10);
  CHECK(scalar("mod(3,infinity)")==3);
  CHECK(scalar("rem(-3,infinity)")==-3);
  CHECK_FALSE(std::signbit(scalar("mod(-0,-infinity)")));
  for(auto value:{"calc(NaN)","min(10,NaN)","max(10,NaN)","min(10,pow(NaN,0))",
    "min(10,hypot(infinity,NaN))","min(10,pow(1,infinity))","max(10,pow(-1,-infinity))",
    "min(10,sqrt(-1))","max(10,log(-1))","min(10,log(1,1))","min(10,sin(infinity))",
    "min(10,round(infinity,infinity))","min(10,round(2,0))",
    "min(10,mod(-3,infinity))","min(10,rem(infinity,2))",
    "min(10,calc(0 / 0))","min(10,calc(infinity - infinity))","min(10,calc(0 * infinity))"}) {
      auto zero=scalar(value);CHECK(zero==0);CHECK_FALSE(std::signbit(zero));
    }
  for(auto invalid:{"infinity","-infinity","NaN","calc(infinity)","calc(-infinity)",
    "min(10px,infinity)","min(10,acos(2))","calc(infinity * 1deg + 1px)"})CHECK_FALSE(evaluateMath(invalid,c));
  auto retained=[](std::string_view input) {
    auto v=evaluateMath(input,{},true);REQUIRE(v);CHECK(v->kind==MathKind::Length);
    REQUIRE(!v->expression.instructions.empty());return v->expression;
  };
  auto r=retained("min(100px,50% + infinity * 1px)");
  CHECK(r.resolve(0)==100);CHECK(r.resolve(200)==100);CHECK_FALSE(r.resolve(-1));
  r=retained("min(100px,infinity * 50%)");
  CHECK(r.resolve(0)==0);CHECK(r.resolve(100)==100);
  r=retained("calc(20px * min(5,10px / (50% - 50px)))");
  CHECK(r.resolve(100)==100);CHECK(r.resolve(200)==4);
  r=retained("calc(50% + NaN * 1px)");CHECK(r.resolve(100)==0);
  CHECK(r==retained("calc(50% + NaN * 1px)"));
  CHECK(!(LengthInstruction{LengthOp::Constant,0.0}==LengthInstruction{LengthOp::Constant,-0.0}));
  CHECK((LengthInstruction{LengthOp::Constant,std::numeric_limits<double>::quiet_NaN()}==
    LengthInstruction{LengthOp::Constant,std::numeric_limits<double>::quiet_NaN()}));
}

TEST_CASE("CSS final NaN and signed zero normalize only after typed calculation") {
  using namespace ladybyte::css::detail;
  LengthContext c{.percentage=100};
  auto typed=[&](std::string_view input,MathKind type) {
    auto v=evaluateMath(input,c);REQUIRE(v);CHECK(v->kind==type);
    REQUIRE(v->expression.instructions.empty());return v->value;
  };
  auto scalar=[&](std::string_view input){return typed(input,MathKind::Number);};
  auto zero=[&](double value){CHECK(value==0);CHECK_FALSE(std::signbit(value));};
  zero(scalar("calc(NaN)"));
  zero(scalar("calc(0 / 0)"));
  zero(scalar("sqrt(-1)"));
  zero(scalar("pow(-2,0.5)"));
  zero(scalar("log(-1)"));
  zero(scalar("log(8,1)"));
  zero(scalar("log(8,0)"));
  zero(scalar("log(8,-2)"));
  zero(typed("asin(2)",MathKind::Angle));
  zero(typed("acos(-2)",MathKind::Angle));
  zero(typed("min(10deg,acos(2))",MathKind::Angle));
  zero(scalar("calc(5 + mod(-1 * 0,infinity))"));
  zero(typed("calc(NaN * 1px)",MathKind::Length));
  zero(typed("round(2px,0px)",MathKind::Length));
  zero(typed("mod(2px,0px)",MathKind::Length));
  zero(scalar("rem(2,0)"));
  zero(scalar("calc(0 / (0px * 1px) * 1px * 1px)"));
  zero(typed("calc(-1 * 0px)",MathKind::Length));
  zero(typed("calc(-1 * 0%)",MathKind::Percentage));
  zero(typed("calc(-1 * 0deg)",MathKind::Angle));
  zero(scalar("calc(-1 * 0)"));
  CHECK(scalar("sign(1 / min(0,-1 * 0))")==-1);
  CHECK(scalar("sign(1 / min(-1 * 0,0))")==-1);
  CHECK(scalar("sign(1 / max(-1 * 0,0))")==1);
  CHECK(scalar("sign(1 / max(-1 * 0,-1 * 0))")==-1);
  CHECK(scalar("sign(1 / sqrt(-1 * 0))")==-1);
  CHECK(scalar("sign(1 / sin(-1 * 0deg))")==-1);
  CHECK(typed("atan2(-1 * 0,-1)",MathKind::Angle)==Catch::Approx(-std::numbers::pi_v<double>));
  CHECK(scalar("sign(1 / round(nearest,-2,infinity))")==-1);
  CHECK(scalar("sign(1 / mod(-1 * 0,-infinity))")==-1);
  CHECK(scalar("sign(1 / (-0px / 1px))")==1);
  CHECK(scalar("sign(1 / (-0% / 1px))")==1);
  CHECK(scalar("sign(1 / sin(-0deg))")==1);
  CHECK_FALSE(evaluatedLength("calc(NaN)",c)); // wrong type
  CHECK_FALSE(evaluatedLength("calc(NaN * 1deg)",c));
  CHECK_FALSE(evaluateMath("calc(NaN * 1px * 1px)",c)); // unresolved compound
  CHECK_FALSE(evaluateMath("calc(NaN + 1px)",c)); // incompatible types
  CHECK_FALSE(evaluateMath("calc(infinity)",c)); // final range handling separate
  auto deferred=evaluateMath("calc(10px * sqrt(sign(50% - 50px)))",{},true);
  REQUIRE(deferred);CHECK(deferred->kind==MathKind::Length);
  auto a=deferred->expression.resolve(20),b=deferred->expression.resolve(100),d=deferred->expression.resolve(200);
  REQUIRE(a);REQUIRE(b);REQUIRE(d);zero(*a);zero(*b);CHECK(*d==10);
  CHECK_FALSE(deferred->expression.resolve(-1));
}

TEST_CASE("CSS range policies clamp only final typed values and used percentages") {
  using namespace ladybyte::css::detail;
  constexpr MathRange geometry{0,262144}, signedGeometry{-262144,262144};
  auto length=[&](std::string_view input,MathRange range={0,262144},LengthContext c={}) {
    auto v=evaluatedLength(input,c,range);REQUIRE(v);CHECK(std::isfinite(*v));return *v;
  };
  CHECK(length("calc(infinity * 1px)")==262144);
  CHECK(length("calc(-infinity * 1px)")==0);
  CHECK(length("calc(-infinity * 1px)",signedGeometry)==-262144);
  CHECK(length("calc(1e30 * 1px)")==262144);
  CHECK(length("1000000px")==262144);
  CHECK(length("min(100px,infinity * 1px)")==100);
  CHECK(length("calc(NaN * 1px)")==0);
  CHECK(length("calc(2px / 0)")==262144);
  CHECK(length("calc(100000000% / 2)",geometry,LengthContext{.percentage=2})==262144);
  CHECK(length("calc(infinity * 50%)",geometry,LengthContext{.percentage=0})==0);
  CHECK(length("calc(infinity * 50%)",geometry,LengthContext{.percentage=100})==262144);
  CHECK_FALSE(evaluatedLength("calc(infinity)",{},geometry));
  CHECK_FALSE(evaluatedLength("calc(infinity * 1deg)",{},geometry));
  CHECK_FALSE(evaluatedLength("calc(1px * 1px)",{},geometry));
  CHECK_FALSE(evaluatedLength("calc(infinity * 50%)",{},geometry));
  CHECK_FALSE(evaluatedLength("calc(1px)",{},MathRange{1,-1}));
  auto retained=[&](std::string_view input) {
    auto v=evaluateMath(input,{},true,geometry);REQUIRE(v);CHECK(v->kind==MathKind::Length);
    REQUIRE(!v->expression.instructions.empty());return v->expression;
  };
  auto r=retained("calc(infinity * 50%)");
  CHECK(r.resolve(0,geometry)==0);CHECK(r.resolve(100,geometry)==262144);
  CHECK_FALSE(r.resolve(-1,geometry));CHECK_FALSE(r.resolve(std::numeric_limits<double>::infinity(),geometry));
  r=retained("calc(1px / (50% - 50px) * 1px)");
  CHECK(r.resolve(50,geometry)==0);CHECK(r.resolve(100,geometry)==262144);
  auto finite=r.resolve(200,geometry);REQUIRE(finite);CHECK(*finite==Catch::Approx(0.02));
  r=retained("calc(50% + 1e30px)");
  CHECK(r.resolve(0,geometry)==262144);CHECK(r.resolve(200,geometry)==262144);
}

TEST_CASE("Typed math accepts only explicitly scoped numeric color-channel keywords") {
  using namespace ladybyte::css::detail;
  const std::pair<std::string_view,double> channels[]={{"r",23.5},{"alpha",.8}};
  const MathEvaluationOptions options{.independentPercentages=true,.numbers=channels};
  const auto red=evaluateMath("calc(R * 2 + 1)",{},false,{},options);
  REQUIRE(red);
  CHECK(red->kind==MathKind::Number);
  CHECK(red->value==48.);
  const auto alpha=evaluateMath("calc(alpha / 2)",{},false,{},options);
  REQUIRE(alpha);
  CHECK(alpha->value==.4);
  CHECK_FALSE(evaluateMath("calc(r + 1)"));
  CHECK_FALSE(evaluateMath("calc(g + 1)",{},false,{},options));
  CHECK_FALSE(evaluateMath("calc(alpha + 10%)",{},false,{},options));
  CHECK_FALSE(evaluateMath("calc(r(1))",{},false,{},options));
}

TEST_CASE("Relative colors preserve processing space channel scales missingness and alpha") {
  using namespace ladybyte::css::detail;using Space=FunctionalColorSpace;
  auto relative=[](std::string_view text) {
    auto parsed=parseColorExpression(text);REQUIRE(parsed);
    REQUIRE(std::holds_alternative<FunctionalColor>(*parsed));return std::get<FunctionalColor>(*parsed);
  };
  auto rgb=relative("rgb(from rgb(20 40 60 / .8) calc(r + 20) b g / calc(alpha / 2))");
  CHECK(rgb.space==Space::Srgb);CHECK(projectSrgb(rgb)==SrgbColor{40,60,40,102});
  CHECK(*rgb.alpha==Catch::Approx(.4));
  CHECK(relative("rgb(from rgb(20 40 60 / .8) r g b)").alpha==.8);
  auto extended=relative("rgb(from red calc(r * 2) -30 20%)");
  CHECK(*extended.channels[0]==2.);CHECK(*extended.channels[1]==Catch::Approx(-30./255.));
  CHECK(extended.channels[2]==.2);
  auto scale=relative("rgb(from rgb(0 0 0 / 60%) alpha 153 153 / 0.9)");
  CHECK(*scale.channels[0]==Catch::Approx(.6/255.));CHECK(*scale.channels[1]==.6);
  auto hsl=relative("hsl(from hsl(90 70% 40% / .5) calc(h + 270) calc(s / 2) l)");
  CHECK(hsl.space==Space::Hsl);CHECK(hsl.channels[0]==0.);CHECK(hsl.channels[1]==.35);CHECK(hsl.channels[2]==.4);
  auto hwb=relative("hwb(from hwb(90 20% 30%) h calc(w + 10) b)");
  CHECK(hwb.space==Space::Hwb);CHECK(hwb.channels[0]==90.);CHECK(hwb.channels[1]==.3);CHECK(hwb.channels[2]==.3);
  auto lab=relative("lab(from lab(25 20 -30) calc(l * 2) b a / 40%)");
  CHECK(lab.space==Space::Lab);CHECK(lab.channels[0]==50.);CHECK(lab.channels[1]==-30.);CHECK(lab.channels[2]==20.);
  auto bounded=relative("lch(from red 200 -30 -40 / 5)");
  CHECK(bounded.channels[0]==100.);CHECK(bounded.channels[1]==0.);CHECK(bounded.channels[2]==320.);CHECK(bounded.alpha==1.);
  auto boundedOk=relative("oklab(from red -2 -3 -4 / -1)");
  CHECK(boundedOk.channels[0]==0.);CHECK(boundedOk.channels[1]==-3.);CHECK(boundedOk.channels[2]==-4.);CHECK(boundedOk.alpha==0.);
  auto lch=relative("lch(from lch(40 50 30deg) l 50% calc(h - 90))");
  CHECK(lch.channels[1]==75.);CHECK(lch.channels[2]==300.);
  auto oklab=relative("oklab(from oklab(54.3% -22.5% -5%) calc(1 - l) calc(a * .8) b)");
  CHECK(*oklab.channels[0]==Catch::Approx(.457));CHECK(*oklab.channels[1]==Catch::Approx(-.072));
  CHECK(*oklab.channels[2]==Catch::Approx(-.02));
  auto oklch=relative("oklch(from oklch(.526 .115 44.6deg) l c calc(h + 90))");
  CHECK(*oklch.channels[2]==Catch::Approx(134.6));
  auto xyz=relative("color(from color(xyz-d50 .2 .3 .4 / .9) xyz-d50 z y x / calc(alpha * 2))");
  CHECK(xyz.space==Space::XyzD50);CHECK(xyz.channels[0]==.4);CHECK(xyz.channels[2]==.2);CHECK(xyz.alpha==1.);
  for(auto space:{"srgb","srgb-linear","display-p3","display-p3-linear","a98-rgb","prophoto-rgb","rec2020","xyz","xyz-d65"}) {
    std::string spaceName=space;
    const auto names=spaceName.starts_with("xyz")?"x y z":"r g b";
    auto converted=relative("color(from red "+spaceName+" "+names+")");
    auto expected=convertColorSpace(srgbColorValue(255,0,0),converted.space);
    for(size_t n=0;n<3;++n)CHECK(*converted.channels[n]==Catch::Approx(*expected.channels[n]).margin(1e-10));
  }
  auto missing=relative("rgb(from rgb(none 40 50 / none) r calc(r + 12) b / alpha)");
  CHECK_FALSE(missing.channels[0]);CHECK(*missing.channels[1]==Catch::Approx(12./255.));CHECK_FALSE(missing.alpha);
  auto cross=relative("oklch(from hsl(none 3% 50%) calc(l * .8) c h)");
  CHECK_FALSE(cross.channels[2]);CHECK(cross.channels[0]);
  auto opacity=relative("alpha(from oklch(.6 .25 315 / .8) / calc(alpha * .5))");
  CHECK(opacity.space==Space::Oklch);CHECK(opacity.channels[0]==.6);CHECK(opacity.channels[1]==.25);
  CHECK(opacity.channels[2]==315.);CHECK(opacity.alpha==.4);
  CHECK_FALSE(relative("alpha(from rgb(1 2 3) / none)").alpha);
  auto nested=relative("color-mix(in srgb,rgb(from red 0 r b),alpha(from blue / 1))");
  CHECK(projectSrgb(nested)==SrgbColor{0,128,128,255});
  for(auto invalid:{"rgb(from red, r, g, b)","rgb(from red r g)","rgb(from red r g b alpha)",
      "rgb(from red r g h)","rgb(from red r g 20deg)","hsl(from red 20% s l)",
      "rgb(from red calc(r + 10%) g b)","rgb(from red r g b / 20deg)",
      "color(from red bogus r g b)","color(from red xyz r g b)",
      "alpha(from red)","alpha(from red / r)","alpha(from red / 90deg)",
      "rgb(from currentColor calc(unknown + 1) g b)"}) {
    INFO(invalid);CHECK_FALSE(parseColorExpressionTree(invalid));
  }
}

TEST_CASE("Relative contextual colors resolve nested origins and freeze system roles") {
  using namespace ladybyte::css::detail;
  auto tree=parseColorExpressionTree("rgb(from color-mix(in srgb,currentColor,CanvasText) calc(r + 10) g b / 50%)");
  REQUIRE(tree);CHECK_FALSE(evaluateColorExpression(*tree,{}));
  ColorLookup origin{srgbColorValue(255,0,0),[](SystemColor){return std::optional(srgbColorValue(0,0,255));}};
  auto first=evaluateColorExpression(*tree,origin);REQUIRE(first);
  CHECK(projectSrgb(*first)==SrgbColor{138,0,128,128});
  CHECK(freezeSystemOperands(*tree,origin));
  ColorLookup child{srgbColorValue(0,255,0),[](SystemColor){return std::optional(srgbColorValue(255,255,255));}};
  auto inherited=evaluateColorExpression(*tree,child);REQUIRE(inherited);
  CHECK(projectSrgb(*inherited)==SrgbColor{10,128,128,128});
  auto copied=*tree;CHECK(copied==*tree);
  auto selected=parseColorExpressionTree("light-dark(red,alpha(from currentColor / 50%))",{},true);
  REQUIRE(selected);auto selectedValue=evaluateColorExpression(*selected,child);REQUIRE(selectedValue);
  CHECK(projectSrgb(*selectedValue)==SrgbColor{0,255,0,128});
}

TEST_CASE("Contrast-color selects black or white against native solid gamut-mapped color") {
  using namespace ladybyte::css::detail;
  auto contrast=[](std::string_view text) {
    auto parsed=parseColorExpression(text);REQUIRE(parsed);
    REQUIRE(std::holds_alternative<FunctionalColor>(*parsed));return projectSrgb(std::get<FunctionalColor>(*parsed));
  };
  CHECK(contrast("contrast-color(white)")==SrgbColor{0,0,0,255});
  CHECK(contrast("contrast-color(black)")==SrgbColor{255,255,255,255});
  CHECK(contrast("contrast-color(#767676)")==SrgbColor{0,0,0,255});
  CHECK(contrast("contrast-color(#757575)")==SrgbColor{255,255,255,255});
  CHECK(contrast("contrast-color(transparent)")==SrgbColor{255,255,255,255});
  CHECK(contrast("contrast-color(rgba(255,255,255,.2))")==SrgbColor{0,0,0,255});
  CHECK(contrast("contrast-color(color(srgb 10 10 10))")==SrgbColor{0,0,0,255});
  CHECK(contrast("contrast-color(color(srgb -10 -10 -10))")==SrgbColor{255,255,255,255});
  CHECK(contrast("contrast-color(contrast-color(black))")==SrgbColor{0,0,0,255});
  CHECK(contrast("contrast-color(rgb(from black r g b))")==SrgbColor{255,255,255,255});
  CHECK(contrast("rgb(from contrast-color(blue) r g b / .5)")==SrgbColor{255,255,255,128});
  CHECK(contrast("color-mix(in srgb,contrast-color(blue),red)")==SrgbColor{255,128,128,255});
  CHECK(contrast(R"(CONTRAST-\63 OLOR(WHITE))")==SrgbColor{0,0,0,255});
  for(auto invalid:{"contrast-color()","contrast-color( )","contrast-color(red,blue)",
      "contrast-color(red blue)","contrast-color(42)","contrast-color(none)",
      "contrast-color(red / .5)","contrast-color(contrast-color())"})
    { INFO(invalid);CHECK_FALSE(parseColorExpressionTree(invalid)); }
  // Exhaustive grey steps and a substantial RGB lattice guarantee that
  // the chosen opaque endpoint maximizes this metric and meets AA contrast.
  auto check=[](int r,int g,int b) {
    auto origin=srgbColorValue(r,g,b);
    auto result=projectSrgb(contrastColor(origin));
    auto linear=[](double channel){channel/=255.;return channel<=.04045?channel/12.92:std::pow((channel+.055)/1.055,2.4);};
    const auto y=.2126*linear(r)+.7152*linear(g)+.0722*linear(b);
    const auto black=(y+.05)/.05,white=1.05/(y+.05);
    CHECK(result.red==(black>white?0:255));
    CHECK(result.red==result.green);CHECK(result.red==result.blue);CHECK(result.alpha==255);
    CHECK((result.red==0?black:white)>=4.5);
  };
  for(int grey=0;grey<256;++grey)check(grey,grey,grey);
  for(int r=0;r<=255;r+=17)for(int g=0;g<=255;g+=17)for(int b=0;b<=255;b+=17)check(r,g,b);
}

TEST_CASE("Contrast-color defers currentColor and freezes originating system roles") {
  using namespace ladybyte::css::detail;
  auto tree=parseColorExpressionTree("contrast-color(color-mix(in srgb,currentColor,CanvasText))");
  REQUIRE(tree);CHECK_FALSE(evaluateColorExpression(*tree,{}));
  ColorLookup origin{srgbColorValue(0,0,0),[](SystemColor){return std::optional(srgbColorValue(255,255,255));}};
  auto first=evaluateColorExpression(*tree,origin);REQUIRE(first);
  CHECK(projectSrgb(*first)==SrgbColor{0,0,0,255});
  CHECK(freezeSystemOperands(*tree,origin));
  ColorLookup child{srgbColorValue(0,0,0),[](SystemColor){return std::optional(srgbColorValue(0,0,0));}};
  auto inherited=evaluateColorExpression(*tree,child);REQUIRE(inherited);
  CHECK(projectSrgb(*inherited)==SrgbColor{0,0,0,255});
  auto contextual=parseColorExpressionTree("contrast-color(currentColor)");
  REQUIRE(contextual);CHECK_FALSE(evaluateColorExpression(*contextual,{}));
  auto dark=evaluateColorExpression(*contextual,child);REQUIRE(dark);
  CHECK(projectSrgb(*dark)==SrgbColor{255,255,255,255});
  child.current=srgbColorValue(255,255,255);
  auto light=evaluateColorExpression(*contextual,child);REQUIRE(light);
  CHECK(projectSrgb(*light)==SrgbColor{0,0,0,255});
}

TEST_CASE("Device CMYK parses modern and historical syntax and projects uncalibrated sRGB") {
  using namespace ladybyte::css::detail;
  auto color=[](std::string_view text) {
    auto parsed=parseColorExpression(text);REQUIRE(parsed);
    REQUIRE(std::holds_alternative<FunctionalColor>(*parsed));return std::get<FunctionalColor>(*parsed);
  };
  auto swatch=color("device-cmyk(0 81% 81% 30%)");
  CHECK(swatch.space==FunctionalColorSpace::Srgb);
  CHECK(*swatch.channels[0]==Catch::Approx(.7));
  CHECK(*swatch.channels[1]==Catch::Approx(.133));
  CHECK(*swatch.channels[2]==Catch::Approx(.133));
  // The documented approximate firebrick example is within one byte.
  const auto paint=projectSrgb(swatch);
  CHECK(std::abs(int(paint.red)-178)<=1);CHECK(paint.green==34);CHECK(paint.blue==34);
  CHECK(projectSrgb(color("device-cmyk(0 0 0 0)"))==SrgbColor{255,255,255,255});
  CHECK(projectSrgb(color("device-cmyk(0 0 0 100%)"))==SrgbColor{0,0,0,255});
  CHECK(projectSrgb(color("device-cmyk(1 0 0 0)"))==SrgbColor{0,255,255,255});
  CHECK(projectSrgb(color("device-cmyk(0 1 0 0)"))==SrgbColor{255,0,255,255});
  CHECK(projectSrgb(color("device-cmyk(0 0 1 0)"))==SrgbColor{255,255,0,255});
  auto legacy=color("DEVICE-CMYK(0, .81, .81, .3)");
  CHECK(legacy==swatch);
  auto typed=color("device-cmyk(calc(50% + 25%) .5 none calc(.1 + .1) / calc(50% - 10%))");
  CHECK(*typed.channels[0]==Catch::Approx(.2));CHECK(*typed.channels[1]==Catch::Approx(.4));
  CHECK(*typed.channels[2]==Catch::Approx(.8));CHECK(typed.alpha==.4);
  CHECK(projectSrgb(typed)==SrgbColor{51,102,204,102});
  auto clamped=color("device-cmyk(-.2 150% 0 -30% / 2)");
  CHECK(projectSrgb(clamped)==SrgbColor{255,0,255,255});
  auto missing=color("device-cmyk(none none none none / none)");
  CHECK(missing.channels[0]==1.);CHECK(missing.channels[1]==1.);CHECK(missing.channels[2]==1.);CHECK_FALSE(missing.alpha);
  CHECK(projectSrgb(color("rgb(from device-cmyk(0 1 1 0 / 80%) g r b / alpha)"))==SrgbColor{0,255,0,204});
  CHECK(projectSrgb(color("color-mix(in srgb,device-cmyk(1 0 1 0),device-cmyk(0 1 1 0))"))==SrgbColor{128,128,0,255});
  CHECK(projectSrgb(color("contrast-color(device-cmyk(0 0 0 1))"))==SrgbColor{255,255,255,255});
  for(auto invalid:{"device-cmyk()","device-cmyk(0 0 0)","device-cmyk(0 0 0 0 0)",
      "device-cmyk(0deg 0 0 0)","device-cmyk(0 0 0 0 / 90deg)",
      "device-cmyk(0,0,0,0 / .5)","device-cmyk(0,0,0,0, .5)",
      "device-cmyk(0,0%,0,0)","device-cmyk(none,0,0,0)","device-cmyk(0 0,0 0)",
      "device-cmyk(from red c m y k)","device-cmyk(0 0 0 0,red)",
      "device-cmyk(calc(.2 + 20%) 0 0 0)"}) {
    INFO(invalid);CHECK_FALSE(parseColorExpressionTree(invalid));
  }
}

TEST_CASE("Scope prelude retains balanced root and limit selector lists with optional root") {
  using namespace ladybyte::css;
  auto omitted=parseScopePrelude(" /* comment */ ");REQUIRE(omitted);
  CHECK_FALSE(omitted->start);CHECK_FALSE(omitted->limit);
  auto root=parseScopePrelude("(.card, :is(#hero, [title='a)']))");REQUIRE(root);
  CHECK(root->start==".card, :is(#hero, [title='a)'])");CHECK_FALSE(root->limit);
  auto both=parseScopePrelude(R"((.card) T\6f  (:scope > .stop, [data-state="hidden"]))");
  REQUIRE(both);CHECK(both->start==".card");CHECK(both->limit==R"(:scope > .stop, [data-state="hidden"])");
  auto limit=parseScopePrelude("to (.limit)");REQUIRE(limit);
  CHECK_FALSE(limit->start);CHECK(limit->limit==".limit");
  for(auto invalid:{"()","( )","(.card","(.card))","(.card) (.limit)",
      "(.card) from (.limit)","(.card) to","to ()","(.card) to(.limit)",
      "(.card) to (.limit) .extra","(.card) to (.a) to (.b)",
      "([id=x)","(.card;)","(.card{foo})"}) {
    INFO(invalid);CHECK_FALSE(parseScopePrelude(invalid));
  }
}

TEST_CASE("Author scope proximity breaks equal-specificity ties before source order") {
  using namespace ladybyte::css;
  AuthorPriority unscoped{.specificity={0,1,0},.sourceOrder=99};
  AuthorPriority near{.specificity={0,1,0},.sourceOrder=1,.scopeDistance=1};
  AuthorPriority far{.specificity={0,1,0},.sourceOrder=100,.scopeDistance=2};
  CHECK(compareAuthorPriority(near,unscoped)>0);
  CHECK(compareAuthorPriority(near,far)>0);
  AuthorPriority self{.specificity={0,1,0},.scopeDistance=0};
  CHECK(compareAuthorPriority(self,near)>0);
  far.specificity={0,2,0};CHECK(compareAuthorPriority(near,far)<0);
  far.specificity=near.specificity;far.important=true;CHECK(compareAuthorPriority(near,far)<0);
  far.important=false;far.inlineStyle=true;CHECK(compareAuthorPriority(near,far)<0);
  far.inlineStyle=false;far.scopeDistance=1;CHECK(compareAuthorPriority(near,far)<0);
}

TEST_CASE("Scope selector lowering and layer registry keep scope identity and source order") {
  using namespace ladybyte::css;
  CHECK(scopeSelectorText("Label, > Button, :scope.hot, &.marked",true)==
    ":where(:scope) Label, :where(:scope) > Button, :scope.hot, :where(:scope).marked");
  CHECK(scopeSelectorText("[title=':scope'], :is(:scope, Label)",true)==
    ":where(:scope) [title=':scope'], :is(:scope, Label)");
  auto parsed=parse("@scope (.outer) {color:red; @layer x {Label {color:blue}} @scope (.inner) to (.stop) { Button {color:green} }} Label {color:black}");
  REQUIRE(parsed);auto expanded=expandNesting(*parsed);REQUIRE(expanded);
  LayerRegistry registry;auto rows=registry.append(*expanded);
  REQUIRE(rows.size()==4);
  CHECK(rows[0].rule->name==":where(:scope)");CHECK(rows[0].scopes.size()==1);
  CHECK(rows[1].rule->name=="Label");CHECK(rows[1].scopes.size()==1);
  CHECK(rows[1].layer!=LayerRegistry::unlayered());
  REQUIRE(rows[2].scopes.size()==2);CHECK(rows[2].scopes[1]->value=="(.inner) to (.stop)");
  CHECK(rows[3].scopes.empty());
  auto nested=parse("Panel.card { @scope (> Panel) { > Button {color:red} } }");
  REQUIRE(nested);auto lowered=expandNesting(*nested);REQUIRE(lowered);
  auto flattened=registry.append(*lowered);
  REQUIRE(flattened.size()==2);REQUIRE(flattened.back().scopes.size()==1);
  CHECK(flattened.back().scopes[0]->value=="(:is(Panel.card) > Panel)");
  CHECK(flattened.back().rule->name==":where(:scope) > Button");
}

TEST_CASE("Registered property syntax preserves ordered alternatives and list multipliers") {
  using T=PropertySyntaxType;
  using M=PropertyMultiplier;
  auto wildcard=parsePropertySyntax(" \t*\n");
  REQUIRE(wildcard);CHECK(wildcard->universal);CHECK(wildcard->alternatives.empty());
  auto syntax=parsePropertySyntax("<length-percentage> | auto | <color># | <number>+ | Red | <transform-list>");
  REQUIRE(syntax);CHECK_FALSE(syntax->universal);
  REQUIRE(syntax->alternatives.size()==6);
  CHECK(syntax->alternatives[0].type==T::LengthPercentage);
  CHECK(syntax->alternatives[1]==PropertySyntaxComponent{T::Literal,M::Single,"auto"});
  CHECK(syntax->alternatives[2]==PropertySyntaxComponent{T::Color,M::CommaList,{}});
  CHECK(syntax->alternatives[3]==PropertySyntaxComponent{T::Number,M::SpaceList,{}});
  CHECK(syntax->alternatives[4].literal=="Red");
  CHECK(syntax->alternatives[5]==PropertySyntaxComponent{T::TransformList,M::Single,{}});
  for(auto word:{"<length>","<number>","<percentage>","<length-percentage>","<string>","<color>",
       "<image>","<url>","<integer>","<angle>","<time>","<resolution>","<transform-function>","<transform-list>","<custom-ident>","café","--word","-word","foo#","foo+"}) {
    CAPTURE(word);CHECK(parsePropertySyntax(word));
  }
  auto escaped=parsePropertySyntax(R"(r\65 d | É)");
  REQUIRE(escaped);CHECK(escaped->alternatives.front().literal=="red");
  CHECK(escaped->alternatives.back().literal=="É");
  for(auto word:{"","*+","* | <number>","<length> +","<transform-list>+","<transform-list>#",
       "<not-a-type>","<Length>","< length>","<length >","<length","length>","<>",
       "foo bar","foo || bar","foo |","| foo","foo?","foo{2}","foo && bar","foo/**/|bar",
       "<length>##","initial","InHeRiT","UNSET","revert-layer","revert","default","1foo","\"foo\""}) {
    CAPTURE(word);CHECK_FALSE(parsePropertySyntax(word));
  }
}

TEST_CASE("Property descriptor candidates follow browser block syntax without activating invalid values") {
  auto candidate=[](std::string_view text) {
    auto tree=parse(text);REQUIRE(tree);REQUIRE_FALSE(tree->rules.empty());
    return parsePropertyRegistrationCandidate(tree->rules.front());
  };
  auto length=candidate(R"(@PROPERTY --My\2d size { syntax:"<length>"; inherits:false; initial-value:2px; ignored: foo; })");
  REQUIRE(length);CHECK(length->name=="--My-size");CHECK_FALSE(length->inherits);CHECK(length->initialValue=="2px");
  CHECK(length->syntax.alternatives.front().type==PropertySyntaxType::Length);
  auto universal=candidate(R"(@property --anything { syntax:"*"; inherits:true; })");
  REQUIRE(universal);CHECK(universal->inherits);CHECK(universal->syntax.universal);CHECK_FALSE(universal->initialValue);
  auto empty=candidate(R"(@property --anything { syntax:"*"; inherits:false; initial-value:; })");
  REQUIRE(empty);REQUIRE(empty->initialValue);CHECK(empty->initialValue->empty());
  auto brace=candidate(R"(@property --anything { syntax:"*"; inherits:false; initial-value:foo{a:b}; })");
  REQUIRE(brace);CHECK(brace->initialValue=="foo{a:b}");
  auto ignored=candidate(R"(@property --anything { syntax:"*"; inherits:false; initial-value:2; initial-value:! wrong; })");
  REQUIRE(ignored);CHECK(ignored->initialValue=="2");
  auto duplicate=candidate(R"(@property --a {syntax:"<number>";syntax:"<bad>";inherits:FALSE;inherits:no;initial-value:1;initial-value:2;})");
  REQUIRE(duplicate);CHECK_FALSE(duplicate->inherits);CHECK(duplicate->initialValue=="2");
  CHECK(duplicate->syntax.alternatives.front().type==PropertySyntaxType::Number);
  auto deferred=candidate(R"(@property --a {syntax:"<length>";inherits:false;initial-value:bad;})");
  REQUIRE(deferred);CHECK(deferred->initialValue=="bad"); // actual type validation belongs to registry activation
  auto quoted=candidate(R"CSS(@property --a {syntax:"*";inherits:false;initial-value:"var(--b)";})CSS");
  REQUIRE(quoted);CHECK(quoted->initialValue=="\"var(--b)\"");
  for(auto word:{
    R"(@property ordinary {syntax:"*";inherits:false;})",
    R"(@property -- {syntax:"*";inherits:false;})",
    R"(@property --a, --b {syntax:"*";inherits:false;})",
    R"(@property --a {syntax:"*";})",
    R"(@property --a {inherits:false;})",
    R"(@property --a {syntax:"<bad>";inherits:false;})",
    R"(@property --a {syntax:"<length>";inherits:false;})",
    R"(@property --a {syntax:"*";inherits:maybe;})",
    R"(@property --a {syntax:"*" !important;inherits:false;})",
    R"(@property --a {syntax:"*";inherits:false !important;})",
    R"(@property --a {syntax:"*";inherits:false;initial-value:var(--b);})",
    R"(@property --a {syntax:"*";inherits:false;initial-value:initial;})",
    R"(@property --a {syntax:"<length>";inherits:false;initial-value:! wrong;})"
  }) {CAPTURE(word);CHECK_FALSE(candidate(word));}
}

TEST_CASE("Registered primitive values compute before substitution and preserve percentage types") {
  using namespace ladybyte::css::detail;
  LengthContext context;context.em=20.;context.rem=16.;
  context.viewportWidth=800.;context.viewportHeight=600.;
  auto compute=[&](std::string_view syntax,std::string_view value,bool initial=false) {
    auto parsed=parsePropertySyntax(syntax);REQUIRE(parsed);
    return computeRegisteredPrimitive({"--probe",*parsed,false,{},{}},value,initial,context);
  };
  CHECK(compute("<length>","2em")=="40px");
  CHECK(compute("<length>","2rem")=="32px");
  CHECK(compute("<length>","2.54cm",true)=="96px");
  CHECK(compute("<length>","1vw",true)=="8px");
  CHECK_FALSE(compute("<length>","0em",true));
  CHECK_FALSE(compute("<length>","calc(0 * 1em)",true));
  CHECK_FALSE(compute("<length>","1cqw",true));
  CHECK_FALSE(compute("<length>","var(--unknown)",true));
  CHECK(compute("<length>","0")=="0px");
  CHECK_FALSE(compute("<length>","calc(0)"));
  CHECK_FALSE(compute("<length>","10%"));
  CHECK_FALSE(compute("<percentage>","1px"));
  CHECK(compute("<percentage>","calc(5% + 15%)")=="20%");
  CHECK(compute("<length-percentage>","calc(2em + 10%)")=="calc(40px + 10%)");
  CHECK_FALSE(compute("<length> | <percentage>","calc(2em + 10%)"));
  CHECK(compute("<length-percentage>","calc(4px + 10%)",true)=="calc(4px + 10%)");
  CHECK(compute("<number>","calc(2 * 3)")=="6");
  CHECK(compute("<integer>","-2")=="-2");
  CHECK_FALSE(compute("<integer>","1.5"));
  CHECK_FALSE(compute("<integer>","1e2"));
  CHECK(compute("<integer>","calc(1.5)")=="2");
  CHECK(compute("<integer>","calc(-1.5)")=="-1");
  CHECK(compute("<angle>","0.5turn")=="180deg");
  CHECK_FALSE(compute("<angle>","0"));
  CHECK(compute("<time>","1500ms")=="1.5s");
  CHECK_FALSE(compute("<time>","0"));
  CHECK(compute("<resolution>","192dpi")=="2dppx");
  CHECK_FALSE(compute("<resolution>","-1dpi"));
  CHECK(compute("auto | <length>","auto")=="auto");
  CHECK_FALSE(compute("auto | <length>","Auto"));
  CHECK(compute("<custom-ident>","café")=="café");
  CHECK_FALSE(compute("<custom-ident>","default"));
  CHECK(compute("<string>",R"("hello world")")==R"("hello world")");
  CHECK(compute("<length>+","1em calc(5px + 5px) 2px")=="20px 10px 2px");
  CHECK(compute("<length>#","1em, calc(5px + 5px), 2px")=="20px, 10px, 2px");
  CHECK(compute("<length>+","1px+2px")=="1px 2px");
  CHECK(compute("<length>+","1px/**/2px")=="1px 2px");
  CHECK(compute("<length>+","calc(1px)calc(2px)")=="1px 2px");
  CHECK_FALSE(compute("<length>#","1em,"));
  CHECK_FALSE(compute("<length>+","1em, 2px"));
  CHECK_FALSE(compute("<length>#","1em 2px"));
  CHECK(compute("*","1em",true)=="1em");
  CHECK(compute("*","",true)=="");
}

TEST_CASE("Registered property registry and shared cascade compute defaults before var resolution") {
  using namespace ladybyte::css::detail;
  LengthContext parentContext;parentContext.em=20.;parentContext.rem=16.;
  LengthContext childContext=parentContext;childContext.em=40.;
  auto evaluator=[](const LengthContext& ctx)->PropertyValueComputer {
    return [ctx](const auto& reg,std::string_view value,bool initial) {
      return computeRegisteredPrimitive(reg,value,initial,ctx);
    };
  };
  PropertyRegistry registry;
  auto definitions=parse(R"CSS(
    @layer early,late;
    @layer late {@property --order {syntax:"<number>";inherits:false;initial-value:2;}}
    @layer early {@property --order {syntax:"<number>";inherits:false;initial-value:1;}}
    @scope (.never) {@property --scoped {syntax:"<number>";inherits:false;initial-value:3;}}
    @property --len {syntax:"<length>";inherits:true;initial-value:2px;}
    @property --num {syntax:"<number>";inherits:false;initial-value:5;}
    @property --univ {syntax:"*";inherits:false;initial-value:3em;}
    @property --missing {syntax:"*";inherits:false;}
    @property --len {syntax:"<length>";inherits:false;initial-value:bad;}
    @property --bad {syntax:"<length>";inherits:false;initial-value:1em;}
    @property --Len {syntax:"<length>";inherits:false;initial-value:1px;}
  )CSS");
  REQUIRE(definitions);
  registry.append(*definitions,evaluator(parentContext));
  const auto& properties=registry.properties();
  CHECK(properties.size()==7);
  CHECK(properties.at("--order").initialValue=="2");
  CHECK(properties.at("--scoped").initialValue=="3");
  CHECK(properties.at("--len").inherits);
  CHECK_FALSE(properties.contains("--bad"));
  auto cascade=[](std::string_view input) {
    auto tree=parse(std::string("Panel{")+std::string(input)+"}");REQUIRE(tree);
    CustomPropertyCascade result;
    for(const auto& declaration:tree->rules.front().children)CHECK(result.add(declaration));
    return result;
  };
  auto parent=cascade("--len:2em;--num:7;--univ:blue;--unknown:2em;--alias:var(--len);")
    .compute({}, {},properties,evaluator(parentContext));
  CHECK(parent.at("--len")=="40px");CHECK(parent.at("--num")=="7");
  CHECK(parent.at("--univ")=="blue");CHECK(parent.at("--unknown")=="2em");
  CHECK(parent.at("--alias")=="40px");
  auto child=cascade("--len:bad;--num:bad;--f:var(--num,99);--n:var(--missing,99);--x:var(--len);")
    .compute(parent,{},properties,evaluator(childContext));
  CHECK(child.at("--len")=="40px");CHECK(child.at("--num")=="5");
  CHECK(child.at("--univ")=="3em");CHECK(child.at("--Len")=="1px");
  CHECK(child.at("--f")=="5");CHECK(child.at("--n")=="99");CHECK(child.at("--x")=="40px");
  auto overrides=cascade("--num:inherit;--len:initial;--univ:unset;--a:var(--num);--b:var(--len);--Len:2em;")
    .compute(parent,{},properties,evaluator(childContext));
  CHECK(overrides.at("--num")=="7");CHECK(overrides.at("--len")=="2px");
  CHECK(overrides.at("--univ")=="3em");CHECK(overrides.at("--a")=="7");
  CHECK(overrides.at("--b")=="2px");CHECK(overrides.at("--Len")=="80px");
  auto cssWide=cascade(R"(--num:var(--undefined,inherit);--len:ini\74 ial;--univ:var(--undefined,unset);)")
    .compute(parent,{},properties,evaluator(childContext));
  CHECK(cssWide.at("--num")=="7");CHECK(cssWide.at("--len")=="2px");CHECK(cssWide.at("--univ")=="3em");
  auto cycle=cascade("--num:var(--len);--len:var(--num);--out:var(--num,99);--ordinary:var(--ordinary);")
    .compute(parent,{},properties,evaluator(childContext));
  CHECK(cycle.at("--num")=="5");CHECK(cycle.at("--len")=="40px");
  CHECK(cycle.at("--out")=="5");CHECK_FALSE(cycle.at("--ordinary"));
  auto defaults=CustomPropertyCascade{}.compute({}, {},properties,evaluator(childContext));
  CHECK(defaults.at("--order")=="2");CHECK(defaults.at("--scoped")=="3");
  CHECK(defaults.at("--len")=="2px");CHECK_FALSE(defaults.at("--missing"));
}

TEST_CASE("Registered property dependency tracker marks the active cycle, not its consumers") {
  using namespace ladybyte::css::detail;
  PropertyDependencyTracker tracker;
  const DependencyKey outer{DependencyKind::Variable,"--outer"},a{DependencyKind::Variable,"--a"},
    b{DependencyKind::Variable,"--b"},font{DependencyKind::FontSize,"font-size"};
  unsigned calls=0;
  auto result=tracker.resolve(outer,[&]()->std::optional<std::string> {
    auto computed=tracker.resolve(a,[&]()->std::optional<std::string> {
      auto child=tracker.resolve(b,[&]() -> std::optional<std::string> {
        return tracker.resolve(font,[&]()->std::optional<std::string> {
          ++calls;
          auto cycle=tracker.resolve(a,[]{return std::optional(std::string("wrong"));});
          CHECK_FALSE(cycle);
          return "fallback";
        });
      });
      CHECK_FALSE(child);return "fallback";
    });
    CHECK_FALSE(computed);return "safe";
  });
  CHECK(result=="safe");CHECK(calls==1);
  CHECK(tracker.state(outer)==DependencyState::Computed);
  CHECK(tracker.state(a)==DependencyState::Cyclic);
  CHECK(tracker.state(b)==DependencyState::Cyclic);
  CHECK(tracker.state(font)==DependencyState::Cyclic);
  CHECK(tracker.resolve(outer,[&]{++calls;return std::optional(std::string("wrong"));})=="safe");
  CHECK(calls==1);
  const DependencyKey sameSpelling{DependencyKind::LineHeight,"--a"};
  CHECK(tracker.resolve(sameSpelling,[]{return std::optional(std::string("12px"));})=="12px");
  CHECK(tracker.state(sameSpelling)==DependencyState::Computed);
}

TEST_CASE("Registered property dependency scanner distinguishes syntactic branches from lazy var lookups") {
  using namespace ladybyte::css::detail;
  auto units=propertyUnitDependencies(R"CSS(calc(2em + 1rem + 1lh + 1rlh + 2ch + 1rex + 1cqw) "9rcap" /* 2ric */)CSS");
  CHECK(units.elementFont);CHECK(units.rootFont);CHECK(units.elementMetrics);CHECK(units.rootMetrics);
  CHECK(units.elementLine);CHECK(units.rootLine);CHECK(units.container);
  CHECK(propertyUnitDependencies(R"CSS(calc(2px + 1vw) "1em" /* 1ch */)CSS")==PropertyUnitDependencies{});
  CHECK(propertyUnitDependencies(R"(1\65 m)").elementFont);
  auto refs=variableReferences(R"CSS(var(--first,var(--Fallback, var(--first))) env(some, var(--inside)) "var(--fake)" /* var(--ignored) */)CSS");
  CHECK(refs==std::vector<std::string>{"--first","--Fallback","--inside"});
  std::vector<std::string> looked;
  auto value=substituteFunctionsWithLookup("var(--first,var(--Fallback))",[&](const std::string& name){
    looked.push_back(name);
    return std::optional(std::string("42px"));
  });
  CHECK(value=="42px");CHECK(looked==std::vector<std::string>{"--first"});
}

TEST_CASE("Lazy registered-property evaluation uses actual font dependencies and rejects cycles") {
  using namespace ladybyte::css::detail;
  const DependencyKey fontKey{DependencyKind::FontSize,"font-size"},lineKey{DependencyKind::LineHeight,"line-height"};
  LengthContext independent;independent.em=20.;independent.rem=16.;independent.lineHeight=40.;independent.rootLineHeight=19.;
  auto definitions=parse(R"CSS(@property --s {syntax:"<length>";inherits:false;initial-value:3px;}
    @property --inherited {syntax:"<length>";inherits:true;initial-value:2px;}
    @property --universal {syntax:"*";inherits:false;initial-value:12px;})CSS");
  REQUIRE(definitions);PropertyRegistry registry;
  registry.append(*definitions,[&](const auto& reg,std::string_view value,bool initial){return computeRegisteredPrimitive(reg,value,initial,independent);});
  auto declarations=[](std::string_view source) {
    auto css=parse(std::string("Panel{")+std::string(source)+"}");REQUIRE(css);
    CustomPropertyCascade cascade;for(const auto& d:css->rules.front().children)CHECK(cascade.add(d));
    return cascade.specified();
  };
  struct Run {
    std::optional<std::string> font,line;CustomProperties vars;
    DependencyState fontState,lineState,sState,nState,uState;
  };
  auto run=[&](std::string_view source,std::string fontSize,std::string lineHeight,CustomProperties inherited={}) {
    std::function<std::optional<std::string>()> evaluateFont,evaluateLine;
    ContextualPropertyComputer compute=[&](const auto& property,std::string_view value,bool initial,
        const PropertyUnitDependencies& units,RegisteredPropertyEvaluation& transaction) {
      auto context=independent;
      if(!initial&&units.elementFont) {
        auto font=transaction.external(fontKey,evaluateFont);
        if(!font)return std::optional<std::string>{};
        auto length=parseLength(*font);if(!length)return std::optional<std::string>{};
        context.em=resolveLengthDouble(*length,context);
      }
      if(!initial&&units.elementLine) {
        auto line=transaction.external(lineKey,evaluateLine);
        if(!line)return std::optional<std::string>{};
        auto length=parseLength(*line);if(!length)return std::optional<std::string>{};
        context.lineHeight=resolveLengthDouble(*length,context);
      }
      return computeRegisteredPrimitive(property,value,initial,context);
    };
    RegisteredPropertyEvaluation transaction(declarations(source),std::move(inherited),{},registry.properties(),compute);
    evaluateFont=[&]{return transaction.substitute(fontSize);};
    evaluateLine=[&]{return transaction.substitute(lineHeight);};
    auto font=transaction.external(fontKey,evaluateFont),line=transaction.external(lineKey,evaluateLine);
    auto vars=transaction.all();
    return Run{font,line,std::move(vars),transaction.state(fontKey),transaction.state(lineKey),
      transaction.state({DependencyKind::Variable,"--s"}),transaction.state({DependencyKind::Variable,"--n"}),
      transaction.state({DependencyKind::Variable,"--u"})};
  };
  auto ordinary=run("--s:2em;","30px","60px");
  CHECK(ordinary.font=="30px");CHECK(ordinary.vars.at("--s")=="60px");
  auto cycle=run("--s:2em;","var(--s)","40px");
  CHECK_FALSE(cycle.font);CHECK(cycle.fontState==DependencyState::Cyclic);
  CHECK(cycle.vars.at("--s")=="3px");CHECK(cycle.sState==DependencyState::Cyclic);
  auto lineCycle=run("--s:2lh;","20px","var(--s)");
  CHECK_FALSE(lineCycle.line);CHECK(lineCycle.lineState==DependencyState::Cyclic);
  CHECK(lineCycle.vars.at("--s")=="3px");
  auto transitive=run("--s:2em;--n:var(--s);","var(--n)","40px");
  CHECK_FALSE(transitive.font);CHECK_FALSE(transitive.vars.at("--n"));
  CHECK(transitive.nState==DependencyState::Cyclic);
  CHECK(transitive.vars.at("--s")=="3px");
  auto untyped=run("--u:2em;--s:var(--u);","var(--s)","40px");
  CHECK_FALSE(untyped.font);CHECK(untyped.vars.at("--u")=="2em");
  CHECK(untyped.uState==DependencyState::Computed);
  auto rootRef=run("--s:2rem;","var(--s)","40px");
  CHECK(rootRef.font=="32px");CHECK(rootRef.vars.at("--s")=="32px");
  auto unusedTypedFallback=run("--a:12px;--s:var(--a,2em);","var(--s)","40px");
  CHECK_FALSE(unusedTypedFallback.font);CHECK(unusedTypedFallback.vars.at("--s")=="3px");
  auto unusedConsumerFallback=run("--a:12px;--s:2em;","var(--a,var(--s))","40px");
  CHECK(unusedConsumerFallback.font=="12px");CHECK(unusedConsumerFallback.vars.at("--s")=="24px");
  auto child=run("--inherited:bad;","40px","80px",{{"--inherited","40px"}});
  CHECK(child.vars.at("--inherited")=="40px");
  auto nonInherited=run("--s:var(--universal);","var(--s)","40px",{{"--universal","2em"}});
  CHECK(nonInherited.font=="12px");CHECK(nonInherited.vars.at("--s")=="12px");
  CHECK(nonInherited.vars.at("--universal")=="12px");
  auto staticCycle=run("--a:var(--b,5px);--b:var(--a);--s:var(--a);","20px","40px");
  CHECK_FALSE(staticCycle.vars.at("--a"));CHECK_FALSE(staticCycle.vars.at("--b"));CHECK(staticCycle.vars.at("--s")=="3px");
}

TEST_CASE("Registered color values preserve computed precision and contextual color identity") {
  using namespace ladybyte::css::detail;
  auto syntax=parsePropertySyntax("<color>");REQUIRE(syntax);
  PropertyRegistrationCandidate color{"--color",*syntax,true,"red",{}};
  RegisteredColorContext context;
  context.darkScheme=[] {return std::optional(true);};
  context.system=[](SystemColor role)->std::optional<FunctionalColor>{
    if(role==SystemColor::CanvasText)return srgbColorValue(250,240,230);
    if(role==SystemColor::Canvas)return srgbColorValue(20,30,40);
    return {};
  };
  auto compute=[&](std::string_view input,bool initial=false) {
    return computeRegisteredPrimitive(color,input,initial,{},context);
  };
  for(auto input:{"rgb(123.456 23.45 56.789 / .123456)","color(display-p3 1.2 -.1 .4 / .9)",
      "oklch(.65 .3 40 / .5)","lab(52 30 -40)","hsl(35 70% 40% / .73)",
      "hwb(75 27% 10%)","color(xyz-d50 none .3 .2 / none)",
      "color-mix(in oklab, oklab(.6 .1 .1), blue)"}) {
    CAPTURE(input);auto value=compute(input);REQUIRE(value);
    auto before=parseColorExpressionTree(input);auto after=parseColorExpressionTree(*value);
    REQUIRE(before);REQUIRE(after);
    auto a=evaluateColorExpression(*before,{});auto b=evaluateColorExpression(*after,{});
    REQUIRE(a);REQUIRE(b);CHECK(a->space==b->space);
    for(size_t n=0;n<3;++n) {
      CHECK(bool(a->channels[n])==bool(b->channels[n]));
      if(a->channels[n]&&b->channels[n])CHECK(*a->channels[n]==Catch::Approx(*b->channels[n]).margin(1e-12));
    }
    CHECK(bool(a->alpha)==bool(b->alpha));
    if(a->alpha&&b->alpha)CHECK(*a->alpha==Catch::Approx(*b->alpha).margin(1e-12));
    CHECK(projectSrgb(*a)==projectSrgb(*b));
  }
  CHECK(compute("CURRENTcolor",true)=="currentcolor");
  auto dark=compute("light-dark(white,Canvas)",true);REQUIRE(dark);
  CHECK(parseSrgbColor(*dark)==SrgbColor{20,30,40,255});
  auto mix=compute("color-mix(in srgb, currentColor 25%, CanvasText 75%)");
  REQUIRE(mix);CHECK(mix->find("currentcolor")!=std::string::npos);CHECK(mix->find("CanvasText")==std::string::npos);
  for(auto rgb:{srgbColorValue(255,0,0),srgbColorValue(0,255,0)}) {
    auto tree=parseColorExpressionTree(*mix);REQUIRE(tree);
    auto actual=evaluateColorExpression(*tree,{rgb,{}});REQUIRE(actual);
    auto source=parseColorExpressionTree("color-mix(in srgb, currentcolor 25%, CanvasText 75%)");REQUIRE(source);
    auto expected=evaluateColorExpression(*source,{rgb,context.system});REQUIRE(expected);
    CHECK(projectSrgb(*actual)==projectSrgb(*expected));
  }
  LengthContext refs;refs.em=20.;
  auto relative=computeRegisteredPrimitive(color,"rgb(from currentcolor calc(r + 1em / 1px) g b)",false,refs,context);
  REQUIRE(relative);CHECK(relative->find("em")==std::string::npos);
  auto expression=parseColorExpressionTree(*relative);REQUIRE(expression);
  auto actual=evaluateColorExpression(*expression,{srgbColorValue(100,20,30),{}});REQUIRE(actual);
  CHECK(projectSrgb(*actual)==SrgbColor{120,20,30,255});
  CHECK_FALSE(computeRegisteredPrimitive(color,"rgb(from currentcolor calc(r + 1em / 1px) g b)",true,refs,context));
  CHECK_FALSE(compute("not-a-color"));
  CHECK_FALSE(compute("light-dark(red, not-a-color)"));
  CHECK_FALSE(compute("url(secret.png)"));
  auto listSyntax=parsePropertySyntax("<color>#");REQUIRE(listSyntax);
  auto list=computeRegisteredPrimitive({"--colors",*listSyntax,false,{},{}},
    "color-mix(in srgb, red, blue), CanvasText, currentColor",false,{},context);
  REQUIRE(list);CHECK(list->find("currentcolor")!=std::string::npos);
  CHECK(list->find("CanvasText")==std::string::npos);
}

TEST_CASE("Registered numeric dimensions compute time resolution and nonfinite values") {
  using namespace ladybyte::css::detail;
  auto compute=[](std::string_view syntax,std::string_view value) {
    auto parsed=parsePropertySyntax(syntax);REQUIRE(parsed);
    return computeRegisteredPrimitive({"--probe",*parsed,false,{},{}},value,false);
  };
  CHECK(compute("<time>","calc(1s + 250ms)")=="1.25s");
  CHECK(compute("<time>","min(500ms, 1s)")=="0.5s");
  CHECK(compute("<time>","calc(-1s + 250ms)")=="-0.75s");
  CHECK(compute("<resolution>","calc(96dpi + .5dppx)")=="1.5dppx");
  CHECK(compute("<number>","calc(500ms / 2s)")=="0.25");
  CHECK(compute("<number>","calc(10% / 5%)")=="2");
  CHECK(compute("<length>","calc(3px * 2s / 500ms)")=="12px");
  CHECK(compute("<resolution>","calc(-1dppx)")=="0dppx");
  CHECK_FALSE(compute("<resolution>","-1dppx"));
  CHECK_FALSE(compute("<time>","calc(1px + 1s)"));
  CHECK_FALSE(compute("<number>","calc(1s / 1px)"));
  CHECK(compute("<number>","calc(NaN)")=="0");
  CHECK(compute("<length>","calc(NaN * 1px)")=="0px");
  CHECK(compute("<length>","calc(infinity * 1px)")=="33554431px");
  for(auto [syntax,value]:std::array<std::pair<std::string_view,std::string_view>,5>{{
    {"<number>","calc(infinity)"},{"<time>","calc(infinity * 1s)"},{"<resolution>","calc(infinity * 1dppx)"},
    {"<percentage>","calc(infinity * 1%)"},{"<angle>","calc(infinity * 1deg)"}}}) {
    CAPTURE(syntax);auto result=compute(syntax,value);REQUIRE(result);
    CHECK(result->find("inf")==std::string::npos);CHECK(result->find("nan")==std::string::npos);
  }
}

TEST_CASE("Registered computed layer rollback evaluates only selected lower dependencies") {
  using namespace ladybyte::css::detail;
  auto syntax=parsePropertySyntax("<length>");REQUIRE(syntax);
  RegisteredProperties registry{{"--r",{"--r",*syntax,false,"3px",{}}}};
  auto run=[&](std::string y) {
    CustomProperties specified{{"--r","var(--missing,revert-layer)"},{"--y",std::move(y)},{"--ok","2px"},{"--z","var(--y)"}};
    RegisteredPropertyEvaluation transaction(std::move(specified),{}, {},registry,
        [](const auto& property,std::string_view value,bool initial,const auto&,auto&) {
          return computeRegisteredPrimitive(property,value,initial,{});
        },{{"--r",{"var(--y,1px)"}}});
    const auto font=transaction.substitute("var(--z,20px)");
    const auto all=transaction.all();return std::pair{font,all};
  };
  auto [safe,values]=run("var(--ok,var(--r))");
  CHECK(safe=="2px");CHECK(values.at("--r")=="2px");
  CHECK(values.at("--y")=="2px");CHECK(values.at("--z")=="2px");
  auto [cycle,cycled]=run("var(--r)");
  CHECK(cycle=="20px");CHECK(cycled.at("--r")=="3px");
  CHECK_FALSE(cycled.at("--y"));CHECK_FALSE(cycled.at("--z"));
}

TEST_CASE("Media queries use viewport values, initial typography and exact ranges") {
  MediaEnvironment env{{800,600}};
  env.resolutionDppx=1;
  env.preferredDark=false;
  env.reducedMotion=false;
  const std::pair<std::string_view,bool> cases[]={
    {"",true},{"all",true},{"screen",true},{"print",false},{"not print",true},
    {"only screen",true},{"not unknown-type",true},{"(width)",true},{"(height)",true},
    {"(orientation:landscape)",true},{"(orientation:portrait)",false},
    {"(width:800px)",true},{"(width > 800px)",false},{"(width >= 800px)",true},
    {"(min-width:800px)",true},{"(max-width:800px)",true},
    {"(800px <= width < 801px)",true},{"(800px < width <= 801px)",false},
    {"(height:600px)",true},{"(aspect-ratio:800/600)",true},
    {"(min-aspect-ratio:800/600)",true},{"(aspect-ratio > 800/600)",false},
    {"(width:50em)",true},{"(width:50rem)",true},{"(width:100vw)",true},{"(height:100vh)",true},
    {"(width:calc(50vw + 50vw))",true},{"(width:100%)",false},{"(width:0)",false},
    {"(unknown-feature)",false},{"not (unknown-feature)",false},
    {"(unknown-feature) or (width > 0px)",true},{"(unknown-feature) and (width > 0px)",false},
    {"not ((unknown-feature) and (width > 99999px))",true},
    {"(width > 0px) and (height > 0px)",true},{"(width > 99999px), (height > 0px)",true},
    {"not (width > 99999px)",true},{"screen and (width > 0px)",true},
    {"(width > 0px) and (height > 0px) or (orientation:portrait)",false},
    {"(orientation:landscape) or (orientation:portrait)",true},
    {"(min-width)",false},{"(width: auto)",false},{"(width:-1px)",false},
    {"(width:calc(10px / 0))",false},{"(prefers-color-scheme:light)",true},
    {"(prefers-color-scheme:dark)",false},{"(resolution:1dppx)",true},
    {"(min-resolution:96dpi)",true},{"(resolution > 1dppx)",false},
    {"(width > -1px)",true},{"(width:calc(400px + 25rem))",true},
    {"(801px > width >= 800px)",true},{"(801px < width >= 800px)",false},
    {"not (width:100%)",false},{"not (unknown-feature:value)",false},
    {"not screen and (width > 0px)",false},{"not print and (width > 0px)",true},
    {"screen and ((width > 0px) or (height > 0px))",true},
    {"screen and (width > 0px) or (height > 0px)",false},
    {"(prefers-reduced-motion)",false},{"(prefers-reduced-motion:no-preference)",true},
    {"(prefers-reduced-motion:reduce)",false},
    {"(WIDTH: 800PX)",true},{"(\u0077idth:800px)",true},
    {"(width > = 800px)",false},{"(width >/**/= 0px)",true},{"(width > /**/= 0px)",false},{"(width>800px),screen",true},
    {"(resolution > -1dpi)",false},{"not (resolution > -1dpi)",false},
    {"(resolution > calc(-1dpi))",true},{"(resolution:1x)",true},
    {"(aspect-ratio:4/3)",true},{"(aspect-ratio:1.3333333333)",true},
    {"(aspect-ratio < 0/0)",true},{"not (aspect-ratio:0/0)",true},
    {"(width:800px) or ()",true},{"not ()",false},
    {"(aspect-ratio < 1/calc(-1))",true},{"(aspect-ratio:calc(4/3))",false},
    {"(width:800px) or (invalid syntax",true},{"not layer",false},
    {"not (width = 800px)",false},{"(width >= 800px) and not (height)",false}
  };
  for(const auto& [q,wanted]:cases){CAPTURE(q);CHECK(matchesMediaQuery(q,env)==wanted);}
  env.viewport={600,800};env.preferredDark=true;env.reducedMotion=true;env.resolutionDppx=2;
  CHECK(matchesMediaQuery("(orientation:portrait) and (height:800px)",env));
  CHECK(matchesMediaQuery("(aspect-ratio:3/4) and (resolution:2dppx)",env));
  CHECK(matchesMediaQuery("(prefers-reduced-motion) and (prefers-color-scheme:dark)",env));
  CHECK(matchesMediaQuery("(width:37.5em)",env));
  env.viewport={600,600};CHECK(matchesMediaQuery("(orientation:portrait)",env));
  env.initialFontSize=20;CHECK(matchesMediaQuery("(width:30rem)",env));
  env.viewportVariants=MediaViewportVariants{MediaSize{500,500},MediaSize{800,700},MediaSize{600,600}};
  CHECK(matchesMediaQuery("(width:75lvw) and (height:120svh) and (width:100dvw)",env));
  env.viewportVariants->large.reset();
  CHECK(matchesMediaQuery("(width:600px) and (width:100dvw)",env));
  CHECK_FALSE(matchesMediaQuery("not (width:100lvw)",env));
  CHECK_FALSE(matchesMediaQuery("(width:100vw)",env));
  env.preferredDark.reset();env.reducedMotion.reset();env.resolutionDppx.reset();
  CHECK_FALSE(matchesMediaQuery("not (prefers-color-scheme:dark)",env));
  CHECK_FALSE(matchesMediaQuery("not (resolution > 1dppx)",env));
  CHECK_FALSE(matchesMediaQuery("(prefers-reduced-motion:no-preference)",env));
}

TEST_CASE("Interaction media queries distinguish primary pointer, hover and the union of available devices") {
  MediaEnvironment env{{800,600}};
  using P=MediaPointer;
  auto check=[&](std::initializer_list<std::string_view> yes,std::initializer_list<std::string_view> no){
    for(auto q:yes){CAPTURE(q);CHECK(matchesMediaQuery(q,env));}
    for(auto q:no){CAPTURE(q);CHECK_FALSE(matchesMediaQuery(q,env));}
  };
  // No host data is not the same as a known keyboard-only profile.
  check({},{"(pointer)","(pointer:none)","(hover:none)","(any-pointer:none)","(any-hover:none)",
       "not (pointer:fine)","not (hover)","not (any-pointer)","not (any-hover: hover)"});
  env.input={.primaryPointer=P::Coarse,.primaryHover=false,.anyCoarse=true,.anyFine=true,.anyHover=true};
  check({"(pointer:coarse)","(pointer)","(hover:none)","(any-pointer:coarse) and (any-pointer:fine)",
         "(any-pointer)","(any-hover:hover)","(any-hover)","not (hover)","(pointer: CoArSe)"},
        {"(pointer:fine)","(pointer:none)","(hover)","(any-pointer:none)","(any-hover:none)","not (any-pointer:coarse)"});
  env.input={.primaryPointer=P::Fine,.primaryHover=false,.anyCoarse=false,.anyFine=true,.anyHover=false};
  check({"(pointer:fine)","(hover:none)","(any-pointer:fine)","(any-hover:none)"},
        {"(pointer:coarse)","(any-pointer:coarse)","(hover)","(any-hover)"});
  // A keyboard-first environment may have an optional mouse.
  env.input={.primaryPointer=P::None,.primaryHover=false,.anyCoarse=false,.anyFine=true,.anyHover=true};
  check({"(pointer:none)","(hover:none)","not (pointer)","(any-pointer:fine)","(any-hover)"},
        {"(pointer)","(any-pointer:none)","(any-hover:none)","(hover:hover)"});
  env.input={.anyCoarse=false,.anyFine=false}; // Proven empty set implies no pointer/hover.
  check({"(pointer:none)","(hover:none)","(any-pointer:none)","(any-hover:none)","not (any-pointer)"},
        {"(pointer)","(hover)","(any-pointer)","(any-hover)"});
  env.input={.anyFine=true}; // Presence of a mouse does not identify primary or rule out touch.
  check({"(any-pointer:fine)","(any-pointer)","not (any-pointer:none)"},
        {"(pointer:fine)","not (pointer:fine)","(pointer:none)","(any-pointer:coarse)","not (any-pointer:coarse)","(any-hover:none)"});
  env.input={.anyCoarse=false};
  check({"not (any-pointer:coarse)"},{"(any-pointer)","not (any-pointer)","(any-pointer:none)","not (any-pointer:none)"});
  env.input={.primaryPointer=P::Fine,.primaryHover=true}; // Logical implication, not a second hardware guess.
  check({"(any-pointer:fine)","(any-hover)","(pointer: \\66 ine)","(hover: HOVER)"},
        {"(any-pointer:coarse)","not (any-pointer:coarse)","(any-hover:none)"});
  env.input={.anyHover=true};
  check({"(any-hover)","(any-pointer)","not (any-pointer:none)"},
        {"(any-pointer:fine)","(any-pointer:coarse)","(pointer:fine)","(hover)","not (hover)"});
  env.input={.primaryHover=true,.anyFine=false};
  check({"(pointer:coarse)","(pointer)","(hover)","(any-pointer:coarse)","(any-hover)"},
        {"(pointer:fine)","(pointer:none)","(any-pointer:fine)","(any-pointer:none)"});
  env.input={.anyCoarse=false,.anyHover=true};
  check({"(any-pointer:fine)","(any-hover)"},{"(pointer:fine)","not (pointer:fine)","(any-pointer:coarse)"});
  check({"(width>0px) or (pointer:unknown)"},{"(pointer:unknown)","not (pointer:unknown)","not (min-pointer:fine)",
        "not (pointer = fine)","not (any-hover > hover)","not (hover:fine)","not (any-pointer:1)","not (any-hover:hover none)"});
}

TEST_CASE("Media accessibility preferences have independent discrete and unknown semantics") {
  MediaEnvironment env{{800,600}};
  using C=MediaContrast;
  auto check=[&](std::initializer_list<std::string_view> yes,std::initializer_list<std::string_view> no){
    for(auto q:yes){CAPTURE(q);CHECK(matchesMediaQuery(q,env));}
    for(auto q:no){CAPTURE(q);CHECK_FALSE(matchesMediaQuery(q,env));}
  };
  check({},{"(prefers-contrast)","not (prefers-contrast)","(prefers-contrast:no-preference)",
    "not (prefers-contrast:more)","(prefers-reduced-transparency)","not (prefers-reduced-transparency)",
    "(prefers-reduced-transparency:no-preference)","not (prefers-reduced-transparency:reduce)"});
  env.accessibility={.contrast=C::NoPreference,.reducedTransparency=false};
  check({"(prefers-contrast:no-preference)","not (prefers-contrast)",
    "(prefers-reduced-transparency:no-preference)","not (prefers-reduced-transparency)"},
    {"(prefers-contrast)","(prefers-contrast:more)","(prefers-contrast:less)","(prefers-contrast:custom)",
    "(prefers-reduced-transparency)","(prefers-reduced-transparency:reduce)"});
  env.accessibility={.contrast=C::More,.reducedTransparency=true};
  check({"(prefers-contrast)","(prefers-contrast:more)","(prefers-contrast:MORE)",
    "(prefers-reduced-transparency:reduce)","(prefers-reduced-transparency)",
    "(prefers-contrast:more) and (prefers-reduced-transparency:reduce)",
    "not (prefers-contrast:less)","screen and (prefers-contrast:more)"},
    {"(prefers-contrast:no-preference)","(prefers-contrast:less)","(prefers-contrast:custom)",
    "(prefers-reduced-transparency:no-preference)","not (prefers-reduced-transparency)"});
  env.accessibility={.contrast=C::Less};
  check({"(prefers-contrast:less)","(prefers-contrast)","not (prefers-contrast:more)"},
    {"(prefers-contrast:custom)","(prefers-reduced-transparency)","not (prefers-reduced-transparency)"});
  env.accessibility={.contrast=C::Custom,.reducedTransparency=false};
  check({"(prefers-contrast:custom)","(prefers-contrast)","(prefers-reduced-transparency:no-preference)"},
    {"(prefers-contrast:more)","(prefers-contrast:less)","(prefers-contrast:no-preference)","(prefers-reduced-transparency)"});
  env.accessibility={.reducedTransparency=true};
  check({"(prefers-reduced-transparency)","(prefers-contrast:more) or (prefers-reduced-transparency)"},
    {"(prefers-contrast)","not (prefers-contrast)","(prefers-contrast:no-preference)",
    "(prefers-contrast:more) and (prefers-reduced-transparency)"});
  env.accessibility={.contrast=C::More,.reducedTransparency=true};
  check({},{"not (prefers-contrast:high)","not (min-prefers-contrast:more)",
    "not (prefers-contrast = more)","not (prefers-contrast > less)",
    "not (prefers-reduced-transparency:more)","not (max-prefers-reduced-transparency:reduce)",
    "not (prefers-reduced-transparency = reduce)","not (prefers-reduced-transparency:1)",
    "not (prefers-contrast:more less)"});
}

TEST_CASE("Forced colors media reflects actual renderer palette enforcement") {
  MediaEnvironment env{{800,600}};
  using C=MediaContrast;
  auto check=[&](std::initializer_list<std::string_view> yes,std::initializer_list<std::string_view> no){
    for(auto q:yes){CAPTURE(q);CHECK(matchesMediaQuery(q,env));}
    for(auto q:no){CAPTURE(q);CHECK_FALSE(matchesMediaQuery(q,env));}
  };
  check({"(forced-colors:none)","not (forced-colors)","not (forced-colors:active)"},
    {"(forced-colors:active)","(forced-colors)","not (forced-colors:none)"});
  env.accessibility.contrast=C::More;
  check({"(forced-colors:none) and (prefers-contrast:more)"},
    {"(forced-colors:active)","(prefers-contrast:custom)"});
  env.forcedColors={.active=true};
  check({"(forced-colors)","(forced-colors:ACTIVE)","(prefers-contrast:custom)",
    "(forced-colors:active) and (prefers-contrast:custom)"},
    {"(forced-colors:none)","not (forced-colors)","(prefers-contrast:more)","(prefers-contrast:no-preference)"});
  env.forcedColors.paletteContrast=C::Less;
  check({"(prefers-contrast:less)","(forced-colors:active) and (prefers-contrast:less)"},
    {"(prefers-contrast:custom)","(prefers-contrast:more)"});
  env.forcedColors.paletteContrast=C::More;
  check({"(prefers-contrast:more)","(forced-colors) and (prefers-contrast)"},
    {"(prefers-contrast:less)","(prefers-contrast:custom)"});
  env.forcedColors.paletteContrast=C::NoPreference;
  check({"(prefers-contrast:custom)"},{"(prefers-contrast:no-preference)"});
  env.forcedColors={.active=false,.paletteContrast=C::Less};
  check({"(forced-colors:none)","(prefers-contrast:more)"},{"(prefers-contrast:less)"});
  check({"(width>0px) or (forced-colors:unknown)"},
    {"not (forced-colors:unknown)","not (forced-colors = active)","not (min-forced-colors:active)",
    "not (max-forced-colors:none)","not (forced-colors:1)","not (forced-colors:active none)"});
}

TEST_CASE("Output color depth media queries keep integer values and unknown facts distinct") {
  MediaEnvironment env{{800,600}};
  auto check=[&](std::initializer_list<std::string_view> yes,std::initializer_list<std::string_view> no){
    for(auto q:yes){CAPTURE(q);CHECK(matchesMediaQuery(q,env));}
    for(auto q:no){CAPTURE(q);CHECK_FALSE(matchesMediaQuery(q,env));}
  };
  check({"(width:800px) or (color)","not ((color) and (width > 10000px))"},
    {"(color)","not (color)","(color:0)","not (color:0)","(min-color:-1)",
     "(monochrome)","not (monochrome)","(monochrome:0)","not (monochrome:0)",
     "(color-index:0)","not (color-index:0)","(color-index > -1)","not (color-index)"});
  env.output={8,0,0};
  check({"(color)","(color:8)","(COLOR:+008)","(color = 8)","(min-color:8)",
         "(max-color:8)","(color >= 8)","(7 < color <= 8)","(9 > color >= 8)",
         "(color > -1)","(min-color:-1)","not (color:-1)","not (max-color:-1)",
         "(color:calc(7.5))","(color:calc(8.49))","(color:calc(15/2))","(color:min(8,9))",
         "(color:round(8.1))","(color:clamp(7,8,9))","(color:calc(1px / 1px * 8))",
         "(color < calc(infinity))","(color > calc(-infinity))",
         "(color < 999999999999999999999999999999999999999999999999)",
         "not (color:calc(NaN))","(monochrome:0)","not (monochrome)",
         "(color-index:0)","not (color-index)","(color-index:calc(-0.5))",
         "(monochrome:calc(0.49))","(color-index:calc(NaN))"},
    {"(color:0)","(min-color:9)","(color > 8)","(max-color:-1)","(color:-1)",
     "(color < -1)","(color:calc(8.5))","(color:8.0)","not (color:8.0)",
     "(color:8e0)","not (color:8e0)","(color:8px)","not (color:8px)",
     "not (color:calc(8px))","not (color:8%)","not (min-color)",
     "not (color:var(--depth))","not (color:8 8)","not (color:calc(8 + ))",
     "not (7 < color >= 8)","not (color:calc(8.1%))",
     "(monochrome)","(color-index)","(color-index:calc(-1/0))"});
  env.output={.colorBits=2,.colorIndexEntries=256};
  check({"(color:2) and (color-index:256)","(color-index >= 256)","(255 < color-index <= 256)",
         "(min-color-index:256)","(color-index)"},
    {"(color:8)","(monochrome:0)","not (monochrome)","(color-index:0)","(color-index > 256)"});
  env.output={.colorBits=0,.monochromeBits=4,.colorIndexEntries=0};env.type=MediaType::Print;
  check({"print and (monochrome)","(monochrome:4)","(min-monochrome:2)",
         "(color:0) and (monochrome > 0)","not (color)","(color-index:0)"},
    {"screen and (monochrome)","(color)","(monochrome:0)","(min-monochrome:5)","(color-index)"});
  env.output.colorIndexEntries=std::numeric_limits<std::uint32_t>::max();
  check({"(color-index:2147483647)","(color-index:99999999999999999999)"},
    {"(color-index > 2147483647)"});
}

TEST_CASE("Media traversal preserves leaf identity but only active branches establish layer and registration order") {
  using namespace ladybyte::css::detail;
  auto source=parse(R"CSS(
    @media (width >= 700px) {
      @layer high,low;
      @layer low {
        @property --x { syntax:"<length>";inherits:false;initial-value:7px; }
      }
      @scope (.outer) {Label{color:red}}
      @media (height < 100px) { #never {color:white} }
    }
    @layer low {
      @property --x {syntax:"<length>";inherits:false;initial-value:9px}
      #target {color:red}
    }
    @layer high {#target {color:blue}}
    @media (width < 700px) {@property --x {syntax:"<length>";inherits:false;initial-value:15px}}
  )CSS");
  REQUIRE(source);
  LayerRegistry compile;
  auto all=compile.appendAllMedia(*source);
  REQUIRE(all.size()==7);
  for(std::size_t i=0;i<all.size();++i)CHECK(all[i].sourceOrdinal==i);
  REQUIRE(all[1].scopes.size()==1);
  // Preserve the existing nonconditional API until host integration.
  LayerRegistry legacy;
  auto unexpanded=legacy.append(*source);
  REQUIRE(unexpanded.size()==5);
  CHECK(unexpanded.front().rule->name=="media");

  MediaEnvironment wide{{800,600}},narrow{{600,800}};
  LayerRegistry first,second;
  auto w=first.append(*source,wide),n=second.append(*source,narrow);
  REQUIRE(w.size()==5);REQUIRE(n.size()==4);
  const std::size_t expectedW[]={0,1,3,4,5},expectedN[]={3,4,5,6};
  for(std::size_t i=0;i<w.size();++i){
    CHECK(w[i].sourceOrdinal==expectedW[i]);CHECK(w[i].rule==all[expectedW[i]].rule);
  }
  for(std::size_t i=0;i<n.size();++i){
    CHECK(n[i].sourceOrdinal==expectedN[i]);CHECK(n[i].rule==all[expectedN[i]].rule);
  }
  CHECK(w[1].scopes==all[1].scopes);
  CHECK(w[3].layer>w[4].layer); // wide: high declared before low
  CHECK(n[1].layer<n[2].layer); // narrow: false @media did not establish order
  PropertyValueComputer compute=[](const auto& reg,std::string_view value,bool initial){
    return computeRegisteredPrimitive(reg,value,initial,{});
  };
  PropertyRegistry wideProperties,narrowProperties;
  wideProperties.append(*source,compute,wide);narrowProperties.append(*source,compute,narrow);
  REQUIRE(wideProperties.properties().contains("--x"));
  REQUIRE(narrowProperties.properties().contains("--x"));
  CHECK(wideProperties.properties().at("--x").initialValue=="9px");
  CHECK(narrowProperties.properties().at("--x").initialValue=="15px");

  auto declaration=parse("@media (width >= 700px) {@layer first,second;}");
  auto later=parse("@layer second {Label{color:blue}} @layer first {Label{color:red}}");
  REQUIRE(declaration);REQUIRE(later);
  LayerRegistry w2,n2;
  CHECK(w2.append(*declaration,wide).empty());
  CHECK(n2.append(*declaration,narrow).empty());
  auto wr=w2.append(*later,wide),nr=n2.append(*later,narrow);
  REQUIRE(wr.size()==2);REQUIRE(nr.size()==2);
  CHECK(wr[0].layer>wr[1].layer);
  CHECK(nr[0].layer<nr[1].layer);
  CHECK(wr[0].sourceOrdinal==0);CHECK(nr[1].sourceOrdinal==1);
}

TEST_CASE("Media-conditioned package imports preserve source and only active layer order") {
  auto main=parse(R"CSS(
    @import "parts/child.css" layer(high) (width >= 700px);
    @layer low {#target{color:red}}
    @layer high {#target{color:blue}}
  )CSS");
  auto child=parse("#target{padding:9px}");
  REQUIRE(main);REQUIRE(child);
  auto spec=parseImport(main->rules.front());REQUIRE(spec);
  CHECK(spec->uri=="parts/child.css");
  CHECK(spec->layer==std::optional<std::string>{"high"});
  CHECK(spec->media==std::optional<std::string>{"(width >= 700px)"});
  child->rules.front().sourceUri="app://parts/child.css";
  child->rules.front().children.front().sourceUri="app://parts/child.css";
  Stylesheet expanded;
  appendImportedRules(expanded,main->rules.front(),*spec,*child);
  expanded.rules.insert(expanded.rules.end(),main->rules.begin()+1,main->rules.end());
  REQUIRE(expanded.rules.size()==3);
  CHECK(expanded.rules.front().name=="media");
  CHECK(expanded.rules.front().children.front().name=="layer");
  auto& inner=expanded.rules.front().children.front().children.front();
  CHECK(inner.sourceUri=="app://parts/child.css");
  CHECK(inner.children.front().sourceUri=="app://parts/child.css");
  LayerRegistry w,n;
  auto wide=w.append(expanded,MediaEnvironment{{800,600}}),narrow=n.append(expanded,MediaEnvironment{{600,800}});
  REQUIRE(wide.size()==3);REQUIRE(narrow.size()==2);
  CHECK(wide[0].sourceOrdinal==0);
  CHECK(narrow[0].sourceOrdinal==1);
  CHECK(wide[1].layer>wide[2].layer); // high first when the conditional import is active
  CHECK(narrow[0].layer<narrow[1].layer); // no inactive layer declaration
  for(auto text:{"@import 'x' layer (width >= 700px);","@import 'x' layer/**/(width >= 700px);"}){
    auto anonymous=parse(text);REQUIRE(anonymous);
    auto value=parseImport(anonymous->rules.front());REQUIRE(value);
    CHECK(value->layer==std::optional<std::string>{""});
    CHECK(value->media==std::optional<std::string>{"(width >= 700px)"});
  }
  auto plain=parse("@layer earlier;@import 'x' screen and (orientation:portrait);");
  REQUIRE(plain);auto value=parseImport(plain->rules.back());REQUIRE(value);
  CHECK_FALSE(value->layer);CHECK(value->media==std::optional<std::string>{"screen and (orientation:portrait)"});
  CHECK(parse("@import 'x' supports(display:grid) screen;"));
}

TEST_CASE("CSS supports conditions preserve specified declaration capabilities and boolean grammar") {
  SupportsEnvironment env;
  env.declaration=[](std::string_view property,std::string_view value){
    if(property.starts_with("--"))return property=="--x"||property=="--Case";
    if(property=="color")return value=="red"||value=="blue"||value=="RED"||
      value=="var(--missing)";
    return property=="display"&&value=="flex";
  };
  env.selector=[](std::string_view selector){
    return selector==".foo"||selector=="Panel > Button"||selector==":is(.foo,.bar)";
  };
  const std::pair<std::string_view,bool> cases[]={
    {"(color: red)",true},{"(COLOR: red)",true},{"(color: RED!important)",true},
    {"(color: red !/**/\\69mportant)",true},{"(c\\6flor:red)",true},
    {"(color: red;)",false},{"(color: red; color: blue)",false},{"(color:)",false},
    {"(--x:)",true},{"(--x: !important)",true},{"(--x: {a:b})",true},
    {"(--Case: a)",true},{"(--case: a)",false},{"(--x: a ! b)",false},{"(--x: a;b)",false},
    {"(color: var(--missing))",true},{"(color: var())",false},{"(color:url(foo))",false},
    {"not (nonsense: yes)",true},{"not (color: red;)",true},{"not ()",true},
    {"not (123)",true},{"not (not (color:red) garbage)",true},
    {"not ((color:red) garbage)",true},
    {"not ((color:red) and (color:red) or (color:red))",true},
    {"(color:red)and(color:red)",false},{"(color:red)and (color:red)",true},
    {"(color:red)/**/and/**/(color:red)",true},{"(color:red) AND (color:blue)",true},
    {"not(color:red)",false},{"not not(color:red)",true},
    {"not (color:red) or (color:red)",false},
    {"(color:red) or (color:red) and (color:red)",false},
    {"(color:red) or ((color:blue) and (color:red))",true},
    {"(color:red) and ((display:grid) or (display:flex))",true},
    {"selector(.foo)",true},{"selector(.foo,.bar)",false},{"selector(:is(.foo,.bar))",true},
    {"selector(:is(.foo,:nonsense))",false},{"selector(Panel > Button)",true},
    {"not selector(:nonsense)",true},{"selector (div)",false},{"not selector (div)",false},
    {"unknown(foo)",false},{"not unknown(foo)",true},{"not (unknown(foo))",true},
    {"not (foo { bar })",true},{"not (foo [bar])",true},{"not (foo [bar))",false},
    {"not (color: red !important !important)",true},{"not (color: [)])",false},
    {"color:red",false},{"(color:red), (color:blue)",false},
    {"not (color:red) and unknown(foo)",false},{"font-tech(variations)",false},
    {"not font-format(woff2)",true},{"not selector()",true},{"",false},
    {"not (color:red",false}
  };
  for(auto [query,expected]:cases){CAPTURE(query);CHECK(matchesSupportsCondition(query,env)==expected);}
  CHECK_FALSE(matchesSupportsCondition("(color:red)",{}));
  CHECK(matchesSupportsCondition("not (color:red)",{}));
  CHECK_FALSE(matchesSupportsCondition(std::string(65,'(')+"color:red"+std::string(65,')'),env));
  CHECK_FALSE(matchesSupportsCondition(std::string(65537,' '),env));
  CHECK_FALSE(matchesSupportsCondition("not (foo \"unterminated)",env));
}

TEST_CASE("Static supports selection shares source ordinals with media and registration cascades") {
  auto sheet=parse(R"CSS(
    @supports (display:grid) {
      @layer high;
      @layer broken,invalid { Unknown{bogus:syntax} }
      @scope (bad) { #ignored {color:red} }
      @property --ignored {syntax:"<length>";inherits:false;initial-value:99px}
    }
    @layer low { #box{color:red} }
    @layer high { #box{color:blue} }
    @supports (color:red) {
      @media (width >= 700px) {
        @property --size {syntax:"<length>";inherits:false;initial-value:21px}
        #box {padding:9px}
      }
    }
    @supports (color:red) { @media (width < 700px) { #box{padding:3px} } }
  )CSS");
  REQUIRE(sheet);
  unsigned calls=0;
  auto selection=compileSupportsSelection(*sheet,SupportsEnvironment{[&](std::string_view key,std::string_view value){
    ++calls;return key=="color"&&value=="red";
  },{}});
  CHECK(calls==2);CHECK_FALSE(selection.empty());
  LayerRegistry compile,wide,narrow;
  const auto all=compile.appendAllMedia(*sheet,selection);
  const MediaEnvironment w{{800,600}},n{{600,800}};
  const auto a=wide.append(*sheet,w,selection),b=narrow.append(*sheet,n,selection);
  REQUIRE(all.size()==5);REQUIRE(a.size()==4);REQUIRE(b.size()==3);
  for(std::size_t i=0;i<all.size();++i)CHECK(all[i].sourceOrdinal==i+3);
  CHECK(a[0].layer<a[1].layer);CHECK(b[0].layer<b[1].layer);
  CHECK(a.back().sourceOrdinal==6);CHECK(b.back().sourceOrdinal==7);
  CHECK(calls==2); // no re-evaluation on selection or viewport changes
  PropertyValueComputer compute=[](const auto& reg,std::string_view value,bool initial){
    return detail::computeRegisteredPrimitive(reg,value,initial,{});
  };
  PropertyRegistry wr,nr;
  wr.append(*sheet,compute,w,selection);nr.append(*sheet,compute,n,selection);
  CHECK_FALSE(wr.properties().contains("--ignored"));
  REQUIRE(wr.properties().contains("--size"));
  CHECK(wr.properties().at("--size").initialValue=="21px");
  CHECK_FALSE(nr.properties().contains("--size"));
  CHECK(calls==2);
}

TEST_CASE("Import feature conditions normalize declarations and enclose media and layers") {
  auto sheet=parse(R"CSS(
    @import 'x' layer(high) s\75 pports(color: red) (width >= 700px);
    @import 'y' supports((color: red) and selector(Panel > Label));
    @import 'z' supports(background-image: url(test.png));
    @import 'q' supports(--custom: { nested: [a; b] });
  )CSS");
  REQUIRE(sheet);REQUIRE(sheet->rules.size()==4);
  auto feature=parseImport(sheet->rules[0]);REQUIRE(feature);
  CHECK(feature->supports==std::optional<std::string>{"(color: red)"});
  CHECK(feature->layer==std::optional<std::string>{"high"});
  CHECK(feature->media==std::optional<std::string>{"(width >= 700px)"});
  CHECK(parseImport(sheet->rules[1])->supports==std::optional<std::string>{"(color: red) and selector(Panel > Label)"});
  CHECK(parseImport(sheet->rules[2])->supports==std::optional<std::string>{"(background-image: url(test.png))"});
  CHECK(parseImport(sheet->rules[3])->supports==std::optional<std::string>{"(--custom: { nested: [a; b] })"});
  auto child=parse("#target{padding:9px}");REQUIRE(child);
  child->rules[0].sourceUri="app://x";
  Stylesheet expanded;
  appendImportedRules(expanded,sheet->rules[0],*feature,*child);
  const auto& outer=expanded.rules[0];CHECK(outer.name=="supports");
  CHECK(outer.children[0].name=="media");CHECK(outer.children[0].children[0].name=="layer");
  CHECK(outer.children[0].children[0].children[0].sourceUri=="app://x");
  for(auto invalid:{"@import 'x' supports();","@import 'x' supports(/**/);",
      "@import 'x' supports (color:red);","@import 'x' supports/**/(color:red);",
      "@import 'x' supports(color:red) supports(color:blue);",
      "@import 'x' screen and supports(color:red);",
      "@import 'x' supports(color:red) layer(high);",
      "@import 'x' supports(color:red) screen and (foo:url(evil));",
      "@import 'x' supports((color:red]);"}) {
    INFO(invalid);CHECK_FALSE(parse(invalid));
  }
}

TEST_CASE("Output gamut and dynamic range are cumulative intersections of renderer and display evidence") {
  MediaEnvironment env{{800,600}};
  auto yes=[&](std::initializer_list<const char*> queries){for(auto q:queries){CAPTURE(q);CHECK(matchesMediaQuery(q,env));}};
  auto no=[&](std::initializer_list<const char*> queries){for(auto q:queries){CAPTURE(q);CHECK_FALSE(matchesMediaQuery(q,env));}};
  no({"(color-gamut)","not (color-gamut)","(color-gamut:srgb)","not (color-gamut:srgb)",
      "(dynamic-range)","not (dynamic-range)","(dynamic-range:standard)","not (dynamic-range:high)"});
  // Neither a depth fact nor a screen-only capability proves presentation.
  env.output={10,0,0,{.rec2020=true,.highRange=true}};
  no({"(color-gamut:srgb)","(color-gamut:p3)","(color-gamut:rec2020)","(dynamic-range:standard)","(dynamic-range:high)"});
  env.rendererColor={.srgb=true,.p3=false,.standardRange=true,.highRange=false};
  yes({"(color-gamut)","(COLOR-GAMUT:SRGB)","(dynamic-range)","(dynamic-range:standard)",
       "not (color-gamut:p3)","not (color-gamut:rec2020)","not (dynamic-range:high)"});
  no({"(color-gamut:p3)","(color-gamut:rec2020)","(dynamic-range:high)","not (color-gamut)","not (dynamic-range)"});
  // The renderer alone rules out wider/higher output, but does not prove sRGB.
  env.output.visual={};
  yes({"not (color-gamut:p3)","not (color-gamut:rec2020)","not (dynamic-range:high)"});
  no({"(color-gamut)","not (color-gamut)","(dynamic-range:standard)","not (dynamic-range:standard)"});
  // A positive higher threshold implies every lower one; absence of a
  // still wider gamut is not implied by that positive threshold.
  env.rendererColor={.rec2020=true,.highRange=true};
  env.output.visual={.p3=true,.highRange=true};
  yes({"(color-gamut:srgb)","(color-gamut:p3)","(color-gamut)","(dynamic-range:high) and (dynamic-range:standard)","(dynamic-range)"});
  no({"(color-gamut:rec2020)","not (color-gamut:rec2020)","not (dynamic-range:standard)"});
  env.output.visual.rec2020=true;
  yes({"(color-gamut:rec2020) and (color-gamut:srgb) and (color-gamut:p3)","(dynamic-range:HIGH)"});
  // Confirmed below-sRGB output has a false boolean, not an invented "none" keyword.
  env.output.visual={.srgb=false,.standardRange=false};
  yes({"not (color-gamut)","not (color-gamut:p3)","not (color-gamut:rec2020)","not (dynamic-range)","not (dynamic-range:high)"});
  no({"(color-gamut:srgb)","(dynamic-range:standard)","(color-gamut:none)","not (color-gamut:none)"});
  // Conflicting evidence produces unknown at the disputed thresholds.
  env.output.visual={.srgb=false,.rec2020=true,.standardRange=false,.highRange=true};
  no({"(color-gamut)","not (color-gamut)","(color-gamut:p3)","not (color-gamut:p3)",
      "(color-gamut:rec2020)","not (color-gamut:rec2020)","(dynamic-range)","not (dynamic-range)",
      "(dynamic-range:high)","not (dynamic-range:high)"});
  env.output.visual={.rec2020=true,.highRange=true};
  no({"not (min-color-gamut:p3)","not (max-dynamic-range:high)","not (color-gamut = p3)",
      "not (dynamic-range > standard)","not (color-gamut:1)","not (color-gamut:srgb p3)",
      "not (color-gamut:srgb!important)","not (dynamic-range:hdr)","not (dynamic-range:)",
      "not (video-color-gamut:srgb)","not (video-dynamic-range:high)"});
  yes({"(color-gamut:p3) or (unknown-feature)","(color-gamut:rec2020) and (dynamic-range:high)"});
}

TEST_CASE("Video-prefixed media use only verified topology and effective presentation facts") {
  MediaEnvironment env{{800,600}};
  auto yes=[&](std::initializer_list<const char*> qs){for(auto q:qs){CAPTURE(q);CHECK(matchesMediaQuery(q,env));}};
  auto no=[&](std::initializer_list<const char*> qs){for(auto q:qs){CAPTURE(q);CHECK_FALSE(matchesMediaQuery(q,env));}};
  const MediaColorCapabilities sdr{.srgb=true,.p3=false,.standardRange=true,.highRange=false};
  const MediaColorCapabilities hdr{.rec2020=true,.highRange=true};
  env.rendererColor=sdr;env.output.visual=hdr;
  no({"(video-color-gamut)","not (video-color-gamut)","(video-color-gamut:srgb)","not (video-color-gamut:srgb)",
      "(video-dynamic-range:standard)","not (video-dynamic-range:standard)","(video-dynamic-range:high)","not (video-dynamic-range:high)"});
  env.video={MediaVideoPlane::Shared,hdr,hdr}; // separate facts ignored for a confirmed shared plane
  yes({"(video-color-gamut:srgb)","(video-color-gamut)","(video-dynamic-range)","(video-dynamic-range:standard)",
       "not (video-color-gamut:p3)","not (video-color-gamut:rec2020)","not (video-dynamic-range:high)"});
  no({"(video-color-gamut:p3)","(video-dynamic-range:high)"});
  env.video={MediaVideoPlane::Independent,hdr,hdr};
  yes({"(video-color-gamut:srgb) and (video-color-gamut:p3) and (video-color-gamut:rec2020)",
       "(video-dynamic-range:standard) and (video-dynamic-range:high)","(VIDEO-DYNAMIC-RANGE:HIGH)",
       "(video-dynamic-range:high) and (not (dynamic-range:high))"});
  env.video.output={.p3=true,.standardRange=true,.highRange=false};
  yes({"(video-color-gamut:p3)","(video-color-gamut:srgb)","not (video-dynamic-range:high)"});
  no({"(video-color-gamut:rec2020)","not (video-color-gamut:rec2020)"});
  env.video.output={};no({"(video-dynamic-range:standard)","not (video-dynamic-range:standard)"});
  env.video.renderer=sdr;yes({"not (video-dynamic-range:high)","not (video-color-gamut:p3)"});
  env.video.renderer=hdr;env.video.output={.srgb=false,.rec2020=true,.standardRange=false,.highRange=true};
  no({"(video-color-gamut)","not (video-color-gamut)","(video-dynamic-range)","not (video-dynamic-range)"});
  env.video.output=hdr;
  no({"not (video-color-gamut:none)","not (video-dynamic-range:hdr)","not (min-video-color-gamut:p3)",
      "not (video-color-gamut = srgb)","not (video-dynamic-range > standard)","not (video-dynamic-range:)",
      "not (video-color-gamut:srgb p3)","not (video-dynamic-range:1)"});
  env.video={};yes({"(video-color-gamut:srgb) or (color-gamut:srgb)"});
}

TEST_CASE("Display mode is a discrete applied presentation snapshot") {
  using D=MediaDisplayMode;
  MediaEnvironment env{{800,600}};
  const std::pair<D,const char*> modes[]{
    {D::Fullscreen,"fullscreen"},{D::Standalone,"standalone"},
    {D::MinimalUi,"minimal-ui"},{D::Browser,"browser"},
    {D::PictureInPicture,"picture-in-picture"},{D::WindowControlsOverlay,"window-controls-overlay"},
    {D::Tabbed,"tabbed"},{D::Unframed,"unframed"}};
  CHECK_FALSE(matchesMediaQuery("(display-mode)",env));
  CHECK_FALSE(matchesMediaQuery("not (display-mode)",env));
  for(auto [mode,name]:modes) {
    const auto q=std::string("(display-mode:")+name+")";
    CAPTURE(name);
    CHECK_FALSE(matchesMediaQuery(q,env));
    CHECK_FALSE(matchesMediaQuery("not "+q,env));
  }
  for(auto [mode,name]:modes) {
    env.displayMode=mode;
    CHECK(matchesMediaQuery("(display-mode)",env));
    CHECK_FALSE(matchesMediaQuery("not (display-mode)",env));
    for(auto [other,word]:modes) {
      CAPTURE(name,word);
      const auto q=std::string("(display-mode:")+word+")";
      CHECK(matchesMediaQuery(q,env)==(mode==other));
      CHECK(matchesMediaQuery("not "+q,env)==(mode!=other));
    }
  }
  env.displayMode=D::Fullscreen;
  CHECK(matchesMediaQuery("(DISPLAY-MODE:FULLSCREEN) and (width:800px)",env));
  CHECK(matchesMediaQuery("(display-mode:browser) or (display-mode:fullscreen)",env));
  env.viewport={300,200};
  CHECK(matchesMediaQuery("(display-mode:fullscreen)",env));
  for(auto q:{"not (display-mode:unknown)","not (display-mode:none)","not (display-mode:)",
       "not (min-display-mode:fullscreen)","not (max-display-mode:fullscreen)",
       "not (display-mode = fullscreen)","not (display-mode > standalone)",
       "not (display-mode:fullscreen standalone)","not (display-mode:1)"})
    CHECK_FALSE(matchesMediaQuery(q,env));
  env.displayMode.reset();
  CHECK(matchesMediaQuery("(display-mode:fullscreen) or (width:300px)",env));
  CHECK_FALSE(matchesMediaQuery("(display-mode:fullscreen) and (width:300px)",env));
}

TEST_CASE("Update media describes actual presentation update ability") {
  using U=MediaUpdate;
  MediaEnvironment env{{800,600}};
  const std::pair<U,const char*> modes[]{{U::None,"none"},{U::Slow,"slow"},{U::Fast,"fast"}};
  CHECK_FALSE(matchesMediaQuery("(update)",env));
  CHECK_FALSE(matchesMediaQuery("not (update)",env));
  for(auto [mode,name]:modes) {
    const auto query=std::string("(update:")+name+")";
    CAPTURE(name);
    CHECK_FALSE(matchesMediaQuery(query,env));
    CHECK_FALSE(matchesMediaQuery("not "+query,env));
  }
  for(auto [mode,name]:modes) {
    env.update=mode;
    CHECK(matchesMediaQuery("(update)",env)==(mode!=U::None));
    CHECK(matchesMediaQuery("not (update)",env)==(mode==U::None));
    for(auto [other,word]:modes) {
      CAPTURE(name,word);
      const auto query=std::string("(update:")+word+")";
      CHECK(matchesMediaQuery(query,env)==(mode==other));
      CHECK(matchesMediaQuery("not "+query,env)==(mode!=other));
    }
  }
  env.update=U::Slow;env.reducedMotion=false;
  CHECK(matchesMediaQuery("(UPDATE:SLOW) and (width:800px)",env));
  CHECK(matchesMediaQuery("(update:slow) or (update:fast)",env));
  env.viewport={300,200};env.reducedMotion=true;
  CHECK(matchesMediaQuery("(update:slow)",env));
  for(auto q:{"not (update:unknown)","not (update:1)","not (update:)",
       "not (min-update:fast)","not (max-update:slow)","not (update = fast)",
       "not (update > slow)","not (update:slow fast)","not (update:\"fast\")"})
    CHECK_FALSE(matchesMediaQuery(q,env));
  env.update.reset();
  CHECK(matchesMediaQuery("(update:fast) or (width:300px)",env));
  CHECK_FALSE(matchesMediaQuery("(update:fast) and (width:300px)",env));
  // A verified static print output explicitly supplies None. Merely
  // selecting the media type is not a native print provider.
  env.type=MediaType::Print;CHECK_FALSE(matchesMediaQuery("print and (update:none)",env));
  env.update=U::None;CHECK(matchesMediaQuery("print and (update:none)",env));
  CHECK(matchesMediaQuery("not (update)",env));CHECK_FALSE(matchesMediaQuery("screen and (update:none)",env));
}

TEST_CASE("Overflow media queries describe independent host affordances") {
  using B=MediaOverflowBlock;using I=MediaOverflowInline;
  MediaEnvironment e{{800,600}};
  const std::pair<B,const char*> blocks[]{{B::None,"none"},{B::Scroll,"scroll"},{B::Paged,"paged"}};
  const std::pair<I,const char*> inlines[]{{I::None,"none"},{I::Scroll,"scroll"}};
  for(auto q:{"(overflow-block)","not (overflow-block)","(overflow-inline)","not (overflow-inline)",
      "(overflow-block:scroll)","not (overflow-block:scroll)","(overflow-inline:none)","not (overflow-inline:none)"})
    CHECK_FALSE(matchesMediaQuery(q,e));
  for(auto [b,bn]:blocks)for(auto [i,in]:inlines){
    e.overflow={b,i};
    CHECK(matchesMediaQuery("(overflow-block)",e)==(b!=B::None));
    CHECK(matchesMediaQuery("not (overflow-block)",e)==(b==B::None));
    CHECK(matchesMediaQuery("(overflow-inline)",e)==(i!=I::None));
    CHECK(matchesMediaQuery("not (overflow-inline)",e)==(i==I::None));
    for(auto [v,n]:blocks){
      const auto q=std::string("(overflow-block:")+n+")";
      CHECK(matchesMediaQuery(q,e)==(b==v));
      CHECK(matchesMediaQuery("not "+q,e)==(b!=v));
    }
    for(auto [v,n]:inlines){
      const auto q=std::string("(overflow-inline:")+n+")";
      CHECK(matchesMediaQuery(q,e)==(i==v));
      CHECK(matchesMediaQuery("not "+q,e)==(i!=v));
    }
  }
  e.overflow={B::Paged,{}};
  CHECK(matchesMediaQuery("(OVERFLOW-BLOCK:PAGED)",e));
  CHECK_FALSE(matchesMediaQuery("not (overflow-inline:none)",e));
  CHECK(matchesMediaQuery("(overflow-block:paged) or (overflow-inline:scroll)",e));
  CHECK_FALSE(matchesMediaQuery("(overflow-block:paged) and (overflow-inline:scroll)",e));
  e.overflow={{},I::Scroll};
  CHECK(matchesMediaQuery("(overflow-inline:scroll)",e));
  CHECK_FALSE(matchesMediaQuery("not (overflow-block:none)",e));
  for(auto q:{"not (overflow-inline:paged)","not (overflow-block:clip)",
      "not (min-overflow-block:scroll)","not (max-overflow-inline:scroll)",
      "not (overflow-block = scroll)","not (overflow-inline > none)",
      "not (overflow-inline:1)","not (overflow-block:scroll paged)","not (overflow-inline:)"})
    CHECK_FALSE(matchesMediaQuery(q,e));
  e.type=MediaType::Print;
  CHECK_FALSE(matchesMediaQuery("print and (overflow-block:paged)",e));
  e.overflow={B::Paged,I::None};
  CHECK(matchesMediaQuery("print and (overflow-block:paged) and (overflow-inline:none)",e));
  e.viewport={600,800};CHECK(matchesMediaQuery("(overflow-block:paged)",e));
}

TEST_CASE("Inverted colors requires an independent full output inversion fact") {
  MediaEnvironment e{{800,600}};
  for(auto q:{"(inverted-colors)","not (inverted-colors)",
      "(inverted-colors:none)","(inverted-colors:inverted)",
      "not (inverted-colors:none)","not (inverted-colors:inverted)"})
    CHECK_FALSE(matchesMediaQuery(q,e));
  e.preferredDark=true;e.forcedColors.active=true;
  e.accessibility.contrast=MediaContrast::More;
  CHECK_FALSE(matchesMediaQuery("(inverted-colors)",e));
  CHECK_FALSE(matchesMediaQuery("not (inverted-colors)",e));
  for(bool inverted:{false,true}){
    e.invertedColors=inverted;
    CHECK(matchesMediaQuery("(inverted-colors)",e)==inverted);
    CHECK(matchesMediaQuery("not (inverted-colors)",e)==!inverted);
    CHECK(matchesMediaQuery("(inverted-colors:none)",e)==!inverted);
    CHECK(matchesMediaQuery("(INVERTED-COLORS:INVERTED)",e)==inverted);
    CHECK(matchesMediaQuery("not (inverted-colors:none)",e)==inverted);
    CHECK(matchesMediaQuery("not (inverted-colors:inverted)",e)==!inverted);
    for(auto q:{"not (inverted-colors:smart)","not (inverted-colors:1)",
        "not (inverted-colors:inverted none)","not (inverted-colors:)",
        "not (min-inverted-colors:inverted)","not (max-inverted-colors:none)",
        "not (inverted-colors = inverted)","not (inverted-colors > none)"})
      CHECK_FALSE(matchesMediaQuery(q,e));
  }
  e.invertedColors.reset();
  CHECK(matchesMediaQuery("(inverted-colors:inverted) or (width:800px)",e));
  CHECK_FALSE(matchesMediaQuery("(inverted-colors:inverted) and (width:800px)",e));
}

TEST_CASE("Environment blending queries describe physical output medium, not author blending") {
  using B=MediaEnvironmentBlending;
  MediaEnvironment e{{800,600}};
  for(auto q:{"(environment-blending)","not (environment-blending)",
      "(environment-blending:opaque)","not (environment-blending:opaque)",
      "(environment-blending:additive)","not (environment-blending:additive)",
      "(environment-blending:subtractive)","not (environment-blending:subtractive)"})
    CHECK_FALSE(matchesMediaQuery(q,e));
  e.preferredDark=true;e.accessibility.reducedTransparency=true;e.forcedColors.active=true;
  e.rendererColor.srgb=true;
  CHECK_FALSE(matchesMediaQuery("(environment-blending)",e));
  CHECK_FALSE(matchesMediaQuery("not (environment-blending)",e));
  const std::pair<B,const char*> modes[]{{B::Opaque,"opaque"},{B::Additive,"additive"},{B::Subtractive,"subtractive"}};
  for(auto [mode,name]:modes){
    e.environmentBlending=mode;
    CHECK(matchesMediaQuery("(environment-blending)",e));
    CHECK_FALSE(matchesMediaQuery("not (environment-blending)",e));
    for(auto [value,word]:modes){
      const auto q=std::string("(environment-blending:")+word+")";
      CHECK(matchesMediaQuery(q,e)==(mode==value));
      CHECK(matchesMediaQuery("not "+q,e)==(mode!=value));
    }
    for(auto q:{"not (environment-blending:none)","not (environment-blending:1)",
        "not (environment-blending:transparent)","not (environment-blending:additive subtractive)",
        "not (environment-blending:)","not (environment-blending = opaque)",
        "not (min-environment-blending:opaque)","not (max-environment-blending:additive)",
        "not (environment-blending > subtractive)"})
      CHECK_FALSE(matchesMediaQuery(q,e));
  }
  e.environmentBlending=B::Opaque;
  CHECK(matchesMediaQuery("(ENVIRONMENT-BLENDING:OPAQUE)",e));
  e.environmentBlending.reset();
  CHECK(matchesMediaQuery("(environment-blending:opaque) or (width:800px)",e));
  CHECK_FALSE(matchesMediaQuery("(environment-blending:opaque) and (width:800px)",e));
  e.type=MediaType::Print;
  CHECK_FALSE(matchesMediaQuery("print and (environment-blending:opaque)",e));
  e.environmentBlending=B::Opaque;
  CHECK(matchesMediaQuery("print and (environment-blending:opaque)",e));
}

TEST_CASE("Nav controls queries distinguish discoverable Back from none and unknown") {
  using N=MediaNavControls;
  MediaEnvironment e{{800,600}};
  e.displayMode=MediaDisplayMode::Standalone;
  for(auto q:{"(nav-controls)","not (nav-controls)","(nav-controls:none)",
      "not (nav-controls:none)","(nav-controls:back)","not (nav-controls:back)"})
    CHECK_FALSE(matchesMediaQuery(q,e));
  for(auto mode:{N::None,N::Back}){
    e.navControls=mode;
    const bool back=mode==N::Back;
    CHECK(matchesMediaQuery("(nav-controls)",e)==back);
    CHECK(matchesMediaQuery("not (nav-controls)",e)==!back);
    CHECK(matchesMediaQuery("(nav-controls:none)",e)==!back);
    CHECK(matchesMediaQuery("(NAV-CONTROLS:BACK)",e)==back);
    CHECK(matchesMediaQuery("not (nav-controls:none)",e)==back);
    CHECK(matchesMediaQuery("not (nav-controls:back)",e)==!back);
    for(auto q:{"not (nav-controls:back-button)","not (navigation-controls:back)",
        "not (nav-controls:1)","not (nav-controls:back none)","not (nav-controls:)",
        "not (min-nav-controls:back)","not (max-nav-controls:none)",
        "not (nav-controls = back)","not (nav-controls > none)"})
      CHECK_FALSE(matchesMediaQuery(q,e));
  }
  e.navControls.reset();
  CHECK(matchesMediaQuery("(nav-controls:back) or (width:800px)",e));
  CHECK_FALSE(matchesMediaQuery("(nav-controls:back) and (width:800px)",e));
}

TEST_CASE("Scripting media queries describe document script lifetime, not application interactivity") {
  using S=MediaScripting;
  MediaEnvironment e{{800,600}};
  e.displayMode=MediaDisplayMode::Standalone;
  e.navControls=MediaNavControls::Back;
  for(auto q:{"(scripting)","not (scripting)","(scripting:none)","not (scripting:none)",
      "(scripting:initial-only)","not (scripting:initial-only)",
      "(scripting:enabled)","not (scripting:enabled)"})
    CHECK_FALSE(matchesMediaQuery(q,e));
  const std::pair<S,const char*> modes[]{{S::None,"none"},{S::InitialOnly,"initial-only"},{S::Enabled,"enabled"}};
  for(auto [mode,name]:modes){
    e.scripting=mode;
    CHECK(matchesMediaQuery("(scripting)",e)==(mode!=S::None));
    CHECK(matchesMediaQuery("not (scripting)",e)==(mode==S::None));
    for(auto [value,word]:modes){
      const auto q=std::string("(scripting:")+word+")";
      CHECK(matchesMediaQuery(q,e)==(mode==value));
      CHECK(matchesMediaQuery("not "+q,e)==(mode!=value));
    }
    for(auto q:{"not (scripting:javascript)","not (scripting:1)","not (scripting:enabled none)",
        "not (scripting:)","not (min-scripting:enabled)","not (max-scripting:none)",
        "not (scripting = enabled)","not (scripting > none)"})
      CHECK_FALSE(matchesMediaQuery(q,e));
  }
  CHECK(matchesMediaQuery("(SCRIPTING:ENABLED)",e));
  e.scripting.reset();
  CHECK(matchesMediaQuery("(scripting:enabled) or (width:800px)",e));
  CHECK_FALSE(matchesMediaQuery("(scripting:enabled) and (width:800px)",e));
}

TEST_CASE("Viewport segment media queries use independently known physical axis counts") {
  MediaEnvironment e{{800,600}};
  for(auto feature:{"horizontal-viewport-segments","vertical-viewport-segments"}) {
    auto query=[&](std::string value){return "("+std::string(feature)+value+")";};
    for(auto suffix:{"",":1",":2",":0"," < 2"," > -1"}) {
      CHECK_FALSE(matchesMediaQuery(query(suffix),e));
      CHECK_FALSE(matchesMediaQuery("not "+query(suffix),e));
    }
    auto& axis=std::string_view(feature).starts_with("horizontal")?e.segments.horizontal:e.segments.vertical;
    axis=0;
    CHECK_FALSE(matchesMediaQuery(query(":0"),e));
    CHECK_FALSE(matchesMediaQuery("not "+query(""),e));
    for(std::uint32_t n:{1u,2u,3u}) {
      axis=n;
      CHECK(matchesMediaQuery(query(""),e));
      CHECK_FALSE(matchesMediaQuery("not "+query(""),e));
      CHECK(matchesMediaQuery(query(":"+std::to_string(n)),e));
      CHECK(matchesMediaQuery(query(" >= 1"),e));
      CHECK(matchesMediaQuery(query(" > -1"),e));
      CHECK(matchesMediaQuery("(min-"+std::string(feature)+":1)",e));
      CHECK(matchesMediaQuery("(max-"+std::string(feature)+":3)",e));
      CHECK(matchesMediaQuery("(0 < "+std::string(feature)+" <= 3)",e));
      CHECK(matchesMediaQuery("(3 >= "+std::string(feature)+" > 0)",e));
      CHECK(matchesMediaQuery(query(":calc("+std::to_string(n)+" - .5)"),e));
      CHECK_FALSE(matchesMediaQuery(query(":-1"),e));
      CHECK_FALSE(matchesMediaQuery(query(":0"),e));
      CHECK(matchesMediaQuery("not "+query(":-1"),e));
      CHECK_FALSE(matchesMediaQuery(query(" < 0"),e));
      for(auto suffix:{":1px",":1.0",":1e0",":two",":1 2",":calc(2px)"}) {
        CHECK_FALSE(matchesMediaQuery(query(suffix),e));
        CHECK_FALSE(matchesMediaQuery("not "+query(suffix),e));
      }
    }
    axis.reset();
  }
  e.segments={2,{}};
  CHECK(matchesMediaQuery("(horizontal-viewport-segments:2)",e));
  CHECK_FALSE(matchesMediaQuery("not (vertical-viewport-segments:1)",e));
  CHECK_FALSE(matchesMediaQuery("(horizontal-viewport-segments:2) and (vertical-viewport-segments:1)",e));
  CHECK(matchesMediaQuery("(horizontal-viewport-segments:2) or (vertical-viewport-segments:1)",e));
  e.segments={2,1};
  CHECK(matchesMediaQuery("(horizontal-viewport-segments:2) and (vertical-viewport-segments:1)",e));
  e.viewport={300,900};
  CHECK(matchesMediaQuery("(horizontal-viewport-segments:2) and (vertical-viewport-segments:1)",e));
  e.segments={1,2};
  CHECK(matchesMediaQuery("(horizontal-viewport-segments:1) and (vertical-viewport-segments:2)",e));
  e.segments={};e.type=MediaType::Print;
  CHECK_FALSE(matchesMediaQuery("(horizontal-viewport-segments:1)",e));
  CHECK_FALSE(matchesMediaQuery("not (vertical-viewport-segments)",e));
}

TEST_CASE("Grid and scan media queries distinguish bitmap from fixed character cells and verified scan modes") {
  using S=MediaScan;
  MediaEnvironment e{{800,600}};
  for(auto q:{"(grid)","(grid:0)","(grid:1)","(scan)","(scan:interlace)","(scan:progressive)"}) {
    CHECK_FALSE(matchesMediaQuery(q,e));CHECK_FALSE(matchesMediaQuery("not "+std::string(q),e));
  }
  for(bool grid:{false,true}) {
    e.displayCharacteristics.grid=grid;
    CHECK(matchesMediaQuery("(grid)",e)==grid);
    CHECK(matchesMediaQuery("not (grid)",e)==!grid);
    for(auto q:{"(grid:0)","(grid:-0)","(grid:+0)","(grid:00)","(grid:calc(.4))",
        "(grid:calc(-.5))","(grid:calc(NaN))","(grid:min(0,1))"})
      CHECK(matchesMediaQuery(q,e)==!grid);
    for(auto q:{"(grid:1)","(grid:+1)","(grid:01)","(grid:calc(.5))","(grid:calc(1.4))",
        "(grid:calc(10px / 10px))"})CHECK(matchesMediaQuery(q,e)==grid);
    for(auto q:{"(grid:-1)","(grid:2)","(grid:0.0)","(grid:1e0)","(grid:0px)","(grid:calc(2))",
        "(grid:calc(1.5))","(grid:calc(-.6))","(grid:calc(infinity))","(grid:calc(1px))",
        "(grid=0)","(grid >= 0)","(min-grid:0)","(max-grid:1)","(grid:bitmap)"}) {
      CHECK_FALSE(matchesMediaQuery(q,e));CHECK_FALSE(matchesMediaQuery("not "+std::string(q),e));
    }
  }
  e.displayCharacteristics.grid.reset();
  for(auto scan:{S::NotApplicable,S::Interlace,S::Progressive}) {
    e.displayCharacteristics.scan=scan;
    CHECK(matchesMediaQuery("(scan)",e)==(scan!=S::NotApplicable));
    CHECK(matchesMediaQuery("not (scan)",e)==(scan==S::NotApplicable));
    CHECK(matchesMediaQuery("(scan:interlace)",e)==(scan==S::Interlace));
    CHECK(matchesMediaQuery("(SCAN:PROGRESSIVE)",e)==(scan==S::Progressive));
    CHECK(matchesMediaQuery("not (scan:interlace)",e)==(scan!=S::Interlace));
    CHECK(matchesMediaQuery("not (scan:progressive)",e)==(scan!=S::Progressive));
    for(auto q:{"(scan:none)","(scan:unknown)","(scan:1)","(scan:progressive interlace)",
        "(min-scan:progressive)","(scan = progressive)"}) {
      CHECK_FALSE(matchesMediaQuery(q,e));CHECK_FALSE(matchesMediaQuery("not "+std::string(q),e));
    }
    CHECK_FALSE(matchesMediaQuery("not (grid:0)",e));
  }
  e.displayCharacteristics={false,S::Progressive};
  CHECK(matchesMediaQuery("(grid:0) and (scan:progressive)",e));
  CHECK_FALSE(matchesMediaQuery("(grid) or (scan:interlace)",e));
  e.displayCharacteristics={true,{}};
  CHECK(matchesMediaQuery("(grid) or (scan:progressive)",e));
  CHECK_FALSE(matchesMediaQuery("(grid) and (scan:progressive)",e));
  e.displayCharacteristics={};e.type=MediaType::Print;
  CHECK_FALSE(matchesMediaQuery("not (scan)",e));
  CHECK_FALSE(matchesMediaQuery("(grid:0)",e));
}

TEST_CASE("Verified actual output scan ordering is independent of grid and an explicit scan override") {
  using S=MediaScan;
  MediaEnvironment e{{800,600}};
  e.output.scan=S::Interlace;
  CHECK(matchesMediaQuery("(scan)",e));
  CHECK(matchesMediaQuery("(scan:interlace)",e));
  CHECK_FALSE(matchesMediaQuery("(scan:progressive)",e));
  CHECK_FALSE(matchesMediaQuery("(grid:0)",e));
  e.displayCharacteristics.grid=false;
  CHECK(matchesMediaQuery("(grid:0) and (scan:interlace)",e));
  e.displayCharacteristics.scan=S::Progressive;
  CHECK(matchesMediaQuery("(scan:progressive)",e));
  CHECK_FALSE(matchesMediaQuery("(scan:interlace)",e));
  e.displayCharacteristics.scan=S::NotApplicable;
  CHECK(matchesMediaQuery("not (scan)",e));CHECK(matchesMediaQuery("not (scan:interlace)",e));
  CHECK_FALSE(matchesMediaQuery("not (scan:none)",e));
  e.displayCharacteristics.scan.reset();CHECK(matchesMediaQuery("(scan:interlace)",e));
  e.output={};CHECK_FALSE(matchesMediaQuery("not (scan)",e));CHECK(matchesMediaQuery("(grid:0)",e));
}

TEST_CASE("Reduced data is a discrete preference independent of motion and network facts") {
  MediaEnvironment e{{800,600}};
  const std::vector<std::string> invalid={
    "(prefers-reduced-data:more)","(prefers-reduced-data:none)","(prefers-reduced-data:1)",
    "(prefers-reduced-data:reduce no-preference)","(min-prefers-reduced-data:reduce)",
    "(max-prefers-reduced-data:no-preference)","(prefers-reduced-data = reduce)",
    "(prefers-reduced-data >= reduce)","(prefers-reduced-data:calc(1))"};
  e.reducedMotion=true;e.accessibility.reducedTransparency=true;
  for(auto state:{std::optional<bool>{},std::optional<bool>{false},std::optional<bool>{true}}){
    e.reducedData=state;
    CHECK(matchesMediaQuery("(prefers-reduced-data)",e)==(state==true));
    CHECK(matchesMediaQuery("not (prefers-reduced-data)",e)==(state==false));
    CHECK(matchesMediaQuery("(PREFERS-REDUCED-DATA:REDUCE)",e)==(state==true));
    CHECK(matchesMediaQuery("(prefers-reduced-data:no-preference)",e)==(state==false));
    CHECK(matchesMediaQuery("not (prefers-reduced-data:reduce)",e)==(state==false));
    CHECK(matchesMediaQuery("not (prefers-reduced-data:no-preference)",e)==(state==true));
    CHECK(matchesMediaQuery("(prefers-reduced-motion) and (prefers-reduced-data)",e)==(state==true));
    CHECK(matchesMediaQuery("(prefers-reduced-motion) or (prefers-reduced-data)",e));
    CHECK(matchesMediaQuery("(prefers-reduced-data:reduce), (width:800px)",e));
    for(const auto& q:invalid){CHECK_FALSE(matchesMediaQuery(q,e));CHECK_FALSE(matchesMediaQuery("not "+q,e));}
  }
  e.reducedData=true;e.reducedMotion=false;
  CHECK(matchesMediaQuery("(prefers-reduced-data) and (not (prefers-reduced-motion))",e));
  e.type=MediaType::Print;
  CHECK(matchesMediaQuery("print and (prefers-reduced-data:reduce)",e));
}

TEST_CASE("Custom media definitions parse extension names and typed boolean or list values") {
  for(const auto& [source,name]:std::vector<std::pair<std::string,std::string>>{
      {"--query (max-width:30em)","--query"},{"--query (color), (hover)","--query"},
      {"--query not all and (hover:hover)","--query"},{"-- true","--"},
      {"--foo/* */(width > 42px)","--foo"},{"--empty","--empty"},
      {"--Case true","--Case"},{R"(--\43 ase true)","--Case"}}) {
    CAPTURE(source);auto result=parseCustomMediaDefinition(source);
    REQUIRE(result);CHECK(result->name==name);
  }
  auto yes=parseCustomMediaDefinition("--a TrUe");REQUIRE(yes);CHECK(std::get<bool>(yes->query));
  auto no=parseCustomMediaDefinition("--a false");REQUIRE(no);CHECK_FALSE(std::get<bool>(no->query));
  auto empty=parseCustomMediaDefinition("--empty /*comment*/");REQUIRE(empty);CHECK(std::get<std::string>(empty->query).empty());
  auto list=parseCustomMediaDefinition("--a (color), (hover)");REQUIRE(list);CHECK(std::get<std::string>(list->query)=="(color), (hover)");
  for(auto invalid:{"","query ()","query (max-width:30em)","--query(max-width:30em)",
      "--query(max-width:30em) !","-query(max-width:30em)","--query true!","--query false true",
      "--x true, screen","--x {color:red}","--x ; screen","@custom-media --x true"}) {
    CAPTURE(invalid);CHECK_FALSE(parseCustomMediaDefinition(invalid));
  }
}

TEST_CASE("Custom media values are logically grouped and use final case-sensitive declarations") {
  CustomMediaRegistry registry;
  REQUIRE(registry.declare("--choice (--wide) or (--small)"));
  REQUIRE(registry.declare("--wide (width > 1000px)"));
  REQUIRE(registry.declare("--small (width < 600px)"));
  REQUIRE(registry.declare("--list (color), (hover)"));
  REQUIRE(registry.declare("--Case true"));
  REQUIRE(registry.declare("--case false"));
  REQUIRE(registry.declare("--empty"));
  REQUIRE(registry.declare("--missing-ref (--missing)"));
  REQUIRE(registry.declare("-- --missing"));
  REQUIRE(registry.declare("-- print"));
  REQUIRE(registry.declare("--unknown (prefers-reduced-data)"));
  MediaEnvironment env{{500,800}};
  env.output.colorBits=8;env.input.primaryHover=false;
  auto values=registry.resolve(env);
  CHECK(matchesMediaQuery("(--choice)",env,values));
  CHECK_FALSE(matchesMediaQuery("(--wide)",env,values));
  CHECK(matchesMediaQuery("(--small)",env,values));
  CHECK_FALSE(matchesMediaQuery("(--list) and (width > 1024px)",env,values));
  CHECK(matchesMediaQuery("(--list)",env,values));
  CHECK(matchesMediaQuery("(--Case)",env,values));
  CHECK_FALSE(matchesMediaQuery("(--case)",env,values));
  CHECK(matchesMediaQuery(R"((--\43 ase))",env,values));
  CHECK(matchesMediaQuery("(--empty)",env,values));
  CHECK_FALSE(matchesMediaQuery("(--missing-ref)",env,values));
  CHECK(matchesMediaQuery("not (--missing-ref)",env,values));
  CHECK_FALSE(matchesMediaQuery("not (--missing)",env,values));
  CHECK(matchesMediaQuery("not (--unknown)",env,values)); // defined list does not match
  CHECK_FALSE(matchesMediaQuery("(--)",env,values));
  CHECK(matchesMediaQuery("not (--)",env,values));
  for(auto invalid:{"(--Case:true)","(--Case = true)","(min---Case:1)","(--Case > 0)"}) {
    CHECK_FALSE(matchesMediaQuery(invalid,env,values));
    CHECK_FALSE(matchesMediaQuery("not "+std::string(invalid),env,values));
  }
  CHECK_FALSE(matchesMediaQuery("(--Case)",env)); // existing API has no registry
  CHECK_FALSE(matchesMediaQuery("not (--Case)",env));
  REQUIRE(registry.declare("--small false"));
  CHECK_FALSE(registry.declare("--small true!")); // invalid override doesn't replace
  values=registry.resolve(env);
  CHECK_FALSE(matchesMediaQuery("(--choice)",env,values));
  env.viewport={1200,800};values=registry.resolve(env);
  CHECK(matchesMediaQuery("(--choice)",env,values));
  CHECK(matchesMediaQuery("(--list) and (width > 1024px)",env,values));
  env.type=MediaType::Print;values=registry.resolve(env);
  CHECK(matchesMediaQuery("(--)",env,values));
}

TEST_CASE("All circular custom media definitions are undefined even across valid alternative query branches") {
  CustomMediaRegistry registry;
  REQUIRE(registry.declare("--a (--b), (--c), screen"));
  REQUIRE(registry.declare("--b (--a)"));
  REQUIRE(registry.declare("--c (--b)"));
  REQUIRE(registry.declare("--self screen, (--self)"));
  REQUIRE(registry.declare("--masked ((--masked) or (width > 0px))"));
  REQUIRE(registry.declare("--ancestor (--a), screen"));
  REQUIRE(registry.declare("--ordinary (width > 0px)"));
  REQUIRE(registry.declare("--opaque unknown((--opaque))")); // no dependency in general-enclosed function
  REQUIRE(registry.declare("--invalid-member (--invalid-member) and, screen"));
  REQUIRE(registry.declare("--malformed-tail screen, (--malformed-tail), ([)]"));
  REQUIRE(registry.declare("--bad-nested (not (--bad-nested) trailing)"));
  MediaEnvironment env{{800,600}};
  auto values=registry.resolve(env);
  for(auto name:{"--a","--b","--c","--self","--masked","--malformed-tail"}) {
    CAPTURE(name);CHECK_FALSE(values.contains(name));
    CHECK_FALSE(matchesMediaQuery("("+std::string(name)+")",env,values));
    CHECK_FALSE(matchesMediaQuery("not ("+std::string(name)+")",env,values));
  }
  CHECK(values.at("--ancestor"));CHECK(values.at("--ordinary"));
  CHECK_FALSE(values.at("--opaque"));
  CHECK(values.at("--invalid-member"));
  CHECK_FALSE(values.at("--bad-nested"));
  REQUIRE(registry.declare("--b true")); // replacing the critical edge removes the SCC
  values=registry.resolve(env);
  CHECK(values.at("--a"));CHECK(values.at("--b"));CHECK(values.at("--c"));
  REQUIRE(registry.declare("--self false"));
  values=registry.resolve(env);CHECK(values.contains("--self"));CHECK_FALSE(values.at("--self"));
}

TEST_CASE("Top-level custom media collection owns definitions and bounds graph size") {
  CustomMediaRegistry registry;
  auto sheet=parse(R"CSS(
    @media (--narrow) { .test { color:red } }
    @custom-media --narrow (width < 600px);
    @custom-media --narrow true;
    @custom-media --bad false true;
    @layer base { @custom-media --nested true; }
    @custom-media --block { .x {color:red} }
  )CSS");
  REQUIRE(sheet);CHECK(registry.appendTopLevel(*sheet)==2);
  MediaEnvironment env{{800,600}};auto values=registry.resolve(env);
  CHECK(values.at("--narrow"));CHECK_FALSE(values.contains("--bad"));
  CHECK_FALSE(values.contains("--nested"));CHECK_FALSE(values.contains("--block"));
  auto second=parse("@CUSTOM-MEDIA --narrow false; @custom-media --empty;");
  REQUIRE(second);CHECK(registry.appendTopLevel(*second)==2);
  values=registry.resolve(env);CHECK_FALSE(values.at("--narrow"));CHECK(values.at("--empty"));
  // Forward chain and cycle graph are evaluated once per member, not
  // expanded exponentially; enforce the explicit registry bound.
  CustomMediaRegistry large;
  for(int i=0;i<511;++i)
    REQUIRE(large.declare("--n"+std::to_string(i)+" (--n"+std::to_string(i+1)+")"));
  REQUIRE(large.declare("--n511 true"));
  CHECK(large.size()==512);CHECK_FALSE(large.declare("--overflow true"));
  auto resolved=large.resolve(env);CHECK(resolved.size()==512);CHECK(resolved.at("--n0"));
  REQUIRE(large.declare("--n511 (--n0)"));CHECK(large.resolve(env).empty());
  CHECK_FALSE(large.declare(std::string(65537,'x')));
}
