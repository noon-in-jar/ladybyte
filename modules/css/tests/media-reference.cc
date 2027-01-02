// Test-only bridge for media-reference.mjs; not installed as an SDK tool.
#include <ladybyte/css/media.h>
#include <iostream>
#include <limits>
#include <string>

int main(int argc,char** argv){
  if(argc!=7&&argc!=12&&argc!=14&&argc!=15&&argc!=18&&argc!=23&&argc!=28&&argc!=29&&argc!=30&&argc!=31&&argc!=33&&argc!=34&&argc!=35&&argc!=36&&argc!=37&&argc!=39&&argc!=41&&argc!=42)return 2;
  ladybyte::css::MediaEnvironment env{{std::stod(argv[1]),std::stod(argv[2])}};
  env.resolutionDppx=std::stod(argv[3]);
  env.preferredDark=std::string_view(argv[4])=="dark";
  env.reducedMotion=std::string_view(argv[5])=="reduce";
  env.initialFontSize=std::stod(argv[6]);
  if(argc>=12){
    using P=ladybyte::css::MediaPointer;
    auto primary=std::string_view(argv[7]);
    if(primary=="none")env.input.primaryPointer=P::None;
    else if(primary=="coarse")env.input.primaryPointer=P::Coarse;
    else if(primary=="fine")env.input.primaryPointer=P::Fine;
    else if(primary!="unknown")return 2;
    auto flag=[](std::string_view value)->std::optional<bool>{
      if(value=="1")return true;
      if(value=="0")return false;
      return {};
    };
    env.input.primaryHover=flag(argv[8]);
    env.input.anyCoarse=flag(argv[9]);
    env.input.anyFine=flag(argv[10]);
    env.input.anyHover=flag(argv[11]);
    if(argc>=14){
      using C=ladybyte::css::MediaContrast;
      const auto contrast=std::string_view(argv[12]);
      if(contrast=="no-preference")env.accessibility.contrast=C::NoPreference;
      else if(contrast=="more")env.accessibility.contrast=C::More;
      else if(contrast=="less")env.accessibility.contrast=C::Less;
      else if(contrast=="custom")env.accessibility.contrast=C::Custom;
      else if(contrast!="unknown")return 2;
      env.accessibility.reducedTransparency=flag(argv[13]);
      if(argc>=15) {
        const auto mode=std::string_view(argv[14]);
        if(mode=="active") {
          env.forcedColors.active=true;
          env.forcedColors.paletteContrast=env.accessibility.contrast;
        } else if(mode!="none") return 2;
      }
    }
  }
  if(argc>=18) {
    auto output=[](std::string_view text)->std::optional<std::uint32_t>{
      if(text=="unknown")return {};
      auto value=std::stoull(std::string(text));
      if(value>std::numeric_limits<std::uint32_t>::max())throw std::out_of_range("output");
      return static_cast<std::uint32_t>(value);
    };
    env.output={output(argv[15]),output(argv[16]),output(argv[17])};
  }
  if(argc>=23) {
    auto flag=[](std::string_view value)->std::optional<bool>{
      if(value=="1")return true;
      if(value=="0")return false;
      return {};
    };
    // Browser observations are effective UA/output facts. Feed that
    // measured intersection to both sides of the test-only evaluator.
    env.output.visual={flag(argv[18]),flag(argv[19]),flag(argv[20]),flag(argv[21]),flag(argv[22])};
    env.rendererColor=env.output.visual;
    if(argc>=28) {
      env.video.plane=ladybyte::css::MediaVideoPlane::Independent;
      env.video.renderer={flag(argv[23]),flag(argv[24]),flag(argv[25]),flag(argv[26]),flag(argv[27])};
      env.video.output=env.video.renderer;
    }
  }
  if(argc>=29){
    using D=ladybyte::css::MediaDisplayMode;
    const auto mode=std::string_view(argv[28]);
    if(mode=="fullscreen")env.displayMode=D::Fullscreen;
    else if(mode=="standalone")env.displayMode=D::Standalone;
    else if(mode=="minimal-ui")env.displayMode=D::MinimalUi;
    else if(mode=="browser")env.displayMode=D::Browser;
    else if(mode=="picture-in-picture")env.displayMode=D::PictureInPicture;
    else if(mode=="window-controls-overlay")env.displayMode=D::WindowControlsOverlay;
    else if(mode=="tabbed")env.displayMode=D::Tabbed;
    else if(mode=="unframed")env.displayMode=D::Unframed;
    else if(mode!="unknown")return 2;
  }
  if(argc>=30){
    using U=ladybyte::css::MediaUpdate;
    const auto capability=std::string_view(argv[29]);
    if(capability=="none")env.update=U::None;
    else if(capability=="slow")env.update=U::Slow;
    else if(capability=="fast")env.update=U::Fast;
    else if(capability!="unknown")return 2;
  }
  if(argc>=31){
    const auto type=std::string_view(argv[30]);
    if(type=="print")env.type=ladybyte::css::MediaType::Print;
    else if(type!="screen")return 2;
  }
  if(argc>=33){
    using B=ladybyte::css::MediaOverflowBlock;
    using I=ladybyte::css::MediaOverflowInline;
    const auto block=std::string_view(argv[31]),inlineAxis=std::string_view(argv[32]);
    if(block=="none")env.overflow.block=B::None;
    else if(block=="scroll")env.overflow.block=B::Scroll;
    else if(block=="paged")env.overflow.block=B::Paged;
    else if(block!="unknown")return 2;
    if(inlineAxis=="none")env.overflow.inlineAxis=I::None;
    else if(inlineAxis=="scroll")env.overflow.inlineAxis=I::Scroll;
    else if(inlineAxis!="unknown")return 2;
  }
  if(argc>=34){
    const auto value=std::string_view(argv[33]);
    if(value=="inverted")env.invertedColors=true;
    else if(value=="none")env.invertedColors=false;
    else if(value!="unknown")return 2;
  }
  if(argc>=35){
    using B=ladybyte::css::MediaEnvironmentBlending;
    const auto value=std::string_view(argv[34]);
    if(value=="opaque")env.environmentBlending=B::Opaque;
    else if(value=="additive")env.environmentBlending=B::Additive;
    else if(value=="subtractive")env.environmentBlending=B::Subtractive;
    else if(value!="unknown")return 2;
  }
  if(argc>=36){
    using N=ladybyte::css::MediaNavControls;
    const auto value=std::string_view(argv[35]);
    if(value=="none")env.navControls=N::None;
    else if(value=="back")env.navControls=N::Back;
    else if(value!="unknown")return 2;
  }
  if(argc>=37){
    using S=ladybyte::css::MediaScripting;
    const auto value=std::string_view(argv[36]);
    if(value=="none")env.scripting=S::None;
    else if(value=="initial-only")env.scripting=S::InitialOnly;
    else if(value=="enabled")env.scripting=S::Enabled;
    else if(value!="unknown")return 2;
  }
  if(argc>=39){
    auto count=[](std::string_view text)->std::optional<std::uint32_t>{
      if(text=="unknown")return {};
      auto value=std::stoull(std::string(text));
      if(value>std::numeric_limits<std::uint32_t>::max())throw std::out_of_range("segments");
      return static_cast<std::uint32_t>(value);
    };
    env.segments={count(argv[37]),count(argv[38])};
  }
  if(argc>=41){
    using S=ladybyte::css::MediaScan;
    auto grid=std::string_view(argv[39]),scan=std::string_view(argv[40]);
    if(grid=="0")env.displayCharacteristics.grid=false;
    else if(grid=="1")env.displayCharacteristics.grid=true;
    else if(grid!="unknown")return 2;
    if(scan=="interlace")env.displayCharacteristics.scan=S::Interlace;
    else if(scan=="progressive")env.displayCharacteristics.scan=S::Progressive;
    else if(scan=="not-applicable")env.displayCharacteristics.scan=S::NotApplicable;
    else if(scan!="unknown")return 2;
  }
  if(argc>=42){
    auto reducedData=std::string_view(argv[41]);
    if(reducedData=="reduce")env.reducedData=true;
    else if(reducedData=="no-preference")env.reducedData=false;
    else if(reducedData!="unknown")return 2;
  }
  std::string query;
  while(std::getline(std::cin,query))
    std::cout<<(ladybyte::css::matchesMediaQuery(query,env)?"1":"0")<<'\n';
}
