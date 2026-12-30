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
