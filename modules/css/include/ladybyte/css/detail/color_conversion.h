#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

namespace ladybyte::css::detail::color_conversion {
  using Triple=std::array<double,3>;
  using Matrix=std::array<Triple,3>;

  inline Triple transform(const Matrix& matrix,const Triple& value) {
    Triple result{};
    for(std::size_t row=0;row<3;++row)
      for(std::size_t col=0;col<3;++col)
        result[row]+=matrix[row][col]*value[col];
    return result;
  }

  // Colorimetry constants: CSS Color 4 §10.11 and §19, D50/D65
  // reference white, Bradford chromatic adaptation, sRGB primaries and
  // Oklab cone-response transforms. Keep conversion in double precision
  // without clipping individual channels.
  inline constexpr Triple d50White{0.9642956764295677,1.,0.8251046025104601};
  inline constexpr Matrix bradfordD50ToD65{{
    {0.955473421488075,-0.02309845494876471,0.06325924320057072},
    {-0.0283697093338637,1.0099953980813041,0.021041441191917323},
    {0.012314014864481998,-0.020507649298898964,1.330365926242124}
  }};
  inline constexpr Matrix xyzD65ToLinearSrgb{{
    {12831./3959.,-329./214.,-1974./3959.},
    {-851781./878810.,1648619./878810.,36519./878810.},
    {705./12673.,-2585./12673.,705./667.}
  }};
  inline constexpr Matrix linearSrgbToXyzD65{{
    {506752./1228815.,87881./245763.,12673./70218.},
    {87098./409605.,175762./245763.,12673./175545.},
    {7918./409605.,87881./737289.,1001167./1053270.}
  }};
  // Linear RGB to XYZ matrices from the primary chromaticities and
  // reference white in CSS Color 4 §10 and §19.
  inline constexpr Matrix linearP3ToXyzD65{{
    {608311./1250200.,189793./714400.,198249./1000160.},
    {35783./156275.,247089./357200.,198249./2500400.},
    {0.,32229./714400.,5220557./5000800.}
  }};
  inline constexpr Matrix linearA98ToXyzD65{{
    {573536./994567.,263643./1420810.,187206./994567.},
    {591459./1989134.,6239551./9945670.,374412./4972835.},
    {53769./1989134.,351524./4972835.,4929758./4972835.}
  }};
  inline constexpr Matrix linearProPhotoToXyzD50{{
    {0.79776664490064230,0.13518129740053308,0.03134773412839220},
    {0.28807482881940130,0.71183523424187300,0.00008993693872564},
    {0.,0.,0.82510460251046020}
  }};
  inline constexpr Matrix linearRec2020ToXyzD65{{
    {63426534./99577255.,20160776./139408157.,47086771./278816314.},
    {26158966./99577255.,472592308./697040785.,8267143./139408157.},
    {0.,19567812./697040785.,295819943./278816314.}
  }};
  inline constexpr Matrix oklabToRootLms{{
    {1.,0.3963377773761749,0.2158037573099136},
    {1.,-0.1055613458156586,-0.0638541728258133},
    {1.,-0.0894841775298119,-1.2914855480194092}
  }};
  inline constexpr Matrix lmsToXyzD65{{
    {1.2268798758459243,-0.5578149944602171,0.2813910456659647},
    {-0.0405757452148008,1.1122868032803170,-0.0717110580655164},
    {-0.0763729366746601,-0.4214933324022432,1.5869240198367816}
  }};

  inline constexpr Matrix xyzD65ToLms{{
    {0.8190224379967030,0.3619062600528904,-0.1288737815209879},
    {0.0329836539323885,0.9292868615863434,0.0361446663506424},
    {0.0481771893596242,0.2642395317527308,0.6335478284694309}
  }};
  inline constexpr Matrix rootLmsToOklab{{
    {0.2104542683093140,0.7936177747023054,-0.0040720430116193},
    {1.9779985324311684,-2.4285922420485799,0.4505937096174110},
    {0.0259040424655478,0.7827717124575296,-0.8086757549230774}
  }};

  // This guard is only for the numeric conversion, not the typed CSS
  // channels. The cube of this magnitude, even after the linear transforms,
  // is representable in double. Keep finite coordinates in proportion if
  // they exceed the safe magnitude; infinite coordinates use signed limits.
  inline Triple safeCoordinates(Triple value) {
    constexpr double limit=1e98;
    double largest=0.;
    bool infinite=false;
    for(auto& channel:value) {
      if(std::isnan(channel))channel=0.;
      if(std::isinf(channel))infinite=true;
      else largest=std::max(largest,std::abs(channel));
    }
    if(infinite)
      for(auto& channel:value)channel=std::isinf(channel)?std::copysign(limit,channel):0.;
    else if(largest>limit)
      for(auto& channel:value)channel=(channel/largest)*limit;
    return value;
  }

  inline double decodeSrgb(double encoded) {
    const double m=std::abs(encoded);
    const double linear=m<=0.04045?m/12.92:std::pow((m+0.055)/1.055,2.4);
    return std::copysign(linear,encoded);
  }

  inline double decodeA98(double encoded) {
    return std::copysign(std::pow(std::abs(encoded),563./256.),encoded);
  }

  inline double decodeProPhoto(double encoded) {
    const double m=std::abs(encoded);
    return m<=16./512.?encoded/16.:std::copysign(std::pow(m,1.8),encoded);
  }

  inline double decodeRec2020(double encoded) {
    // The current CSS Color 4 §10.8 specifies the display-referred
    // BT.1886 gamma 2.4, not the earlier piecewise camera OETF.
    return std::copysign(std::pow(std::abs(encoded),2.4),encoded);
  }

  inline double encodeSrgb(double linear) {
    const double magnitude=std::abs(linear);
    const double encoded=magnitude<=0.0031308?12.92*magnitude:
      1.055*std::pow(magnitude,1./2.4)-0.055;
    return std::copysign(encoded,linear);
  }

  inline Triple xyzToEncodedSrgb(Triple xyz) {
    auto result=transform(xyzD65ToLinearSrgb,xyz);
    for(auto& channel:result)channel=encodeSrgb(channel);
    return result;
  }

  inline Triple linearToEncodedSrgb(Triple linear) {
    for(auto& channel:linear)channel=encodeSrgb(channel);
    return linear;
  }

  // Convert an authored RGB triple with its transfer curve and white point.
  // Limit only numerically extreme inputs at the conversion boundary.
  using Transfer=double(*)(double);
  inline Triple rgbToEncodedSrgb(Triple input,const Matrix& primaries,
                                Transfer decode=nullptr,bool d50=false) {
    input=safeCoordinates(input);
    if(decode)for(auto& channel:input)channel=decode(channel);
    auto xyz=transform(primaries,input);
    if(d50)xyz=transform(bradfordD50ToD65,xyz);
    return xyzToEncodedSrgb(xyz);
  }

  inline Triple labToXyzD50(Triple lab) {
    // Piecewise inverse of the CIE Lab lightness response, expressed
    // using delta=6/29.  The linear branch extends below black.
    lab=safeCoordinates(lab);
    constexpr double delta=6./29.;
    const double l=lab[0]/116.;
    // Keep the offset from the linear intercept separate: subtracting
    // the intercept again would erase tiny nonzero near-black values.
    const Triple offset{l+lab[1]/500.,l,l-lab[2]/200.};
    Triple xyz{};
    for(std::size_t i=0;i<3;++i) {
      const auto x=offset[i]+4./29.;
      const double linear=x>delta?x*x*x:3.*delta*delta*offset[i];
      xyz[i]=linear*d50White[i];
    }
    return xyz;
  }

  inline Triple oklabToXyzD65(Triple lab) {
    auto lms=transform(oklabToRootLms,safeCoordinates(lab));
    for(auto& channel:lms)channel=channel*channel*channel;
    return transform(lmsToXyzD65,lms);
  }

  inline Triple xyzD65ToOklab(Triple xyz) {
    auto root=transform(xyzD65ToLms,xyz);
    for(auto& channel:root)channel=std::cbrt(channel);
    return transform(rootLmsToOklab,root);
  }

  inline Triple encodedSrgbToOklab(Triple encoded) {
    encoded=safeCoordinates(encoded);
    for(auto& channel:encoded)channel=decodeSrgb(channel);
    return xyzD65ToOklab(transform(linearSrgbToXyzD65,encoded));
  }

  inline Triple oklabToEncodedSrgb(Triple lab) {
    return xyzToEncodedSrgb(oklabToXyzD65(lab));
  }

  inline Triple polarToCartesian(Triple lch) {
    // Hue is already normalized in the parser. Cardinal directions
    // have exact zeros, including when chroma is unbounded.
    const double angle=lch[2];
    double a,b;
    if(angle==0){a=1.;b=0.;}
    else if(angle==90){a=0.;b=1.;}
    else if(angle==180){a=-1.;b=0.;}
    else if(angle==270){a=0.;b=-1.;}
    else {
      const double radians=angle*std::numbers::pi_v<double>/180.;
      a=std::cos(radians);b=std::sin(radians);
    }
    const double c=std::min(lch[1],1e98);
    return {lch[0],c*a,c*b};
  }
}
