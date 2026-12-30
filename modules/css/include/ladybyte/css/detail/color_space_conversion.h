#pragma once
#include <ladybyte/css/detail/color_function.h>

namespace ladybyte::css::detail::color_conversion {
  // All matrices operate on the same connection space (XYZ D65). The
  // inverse of each existing primary matrix avoids a second independent
  // set of rounded coefficients. CSS Color 4 §10 and §19.
  constexpr Matrix inverse(const Matrix& m) {
    const double a=m[0][0],b=m[0][1],c=m[0][2];
    const double d=m[1][0],e=m[1][1],f=m[1][2];
    const double g=m[2][0],h=m[2][1],i=m[2][2];
    Matrix adj{{{e*i-f*h,c*h-b*i,b*f-c*e},
                {f*g-d*i,a*i-c*g,c*d-a*f},
                {d*h-e*g,b*g-a*h,a*e-b*d}}};
    const double determinant=a*adj[0][0]+b*adj[1][0]+c*adj[2][0];
    for(auto& row:adj)for(auto& channel:row)channel/=determinant;
    return adj;
  }

  inline constexpr Matrix xyzD65ToLinearP3=inverse(linearP3ToXyzD65);
  inline constexpr Matrix xyzD65ToLinearA98=inverse(linearA98ToXyzD65);
  inline constexpr Matrix xyzD50ToLinearProPhoto=inverse(linearProPhotoToXyzD50);
  inline constexpr Matrix xyzD65ToLinearRec2020=inverse(linearRec2020ToXyzD65);
  inline constexpr Matrix bradfordD65ToD50=inverse(bradfordD50ToD65);

  inline double encodeA98(double linear) {
    return std::copysign(std::pow(std::abs(linear),256./563.),linear);
  }
  inline double encodeProPhoto(double linear) {
    const auto magnitude=std::abs(linear);
    return magnitude<=1./512.?16.*linear:std::copysign(std::pow(magnitude,1./1.8),linear);
  }
  inline double encodeRec2020(double linear) {
    return std::copysign(std::pow(std::abs(linear),1./2.4),linear);
  }

  inline Triple encodeRgb(Triple xyz,const Matrix& primaries,Transfer encode=nullptr) {
    auto result=transform(primaries,xyz);
    if(encode)for(auto& channel:result)channel=encode(channel);
    return result;
  }

  inline Triple xyzD50ToLab(Triple xyz) {
    constexpr double delta=6./29.;
    constexpr double intercept=4./29.;
    // Offset from the linear intercept retains tiny, nonzero lightness
    // values below the CIE response knee in the same way as the inverse.
    for(std::size_t i=0;i<3;++i) {
      const auto ratio=xyz[i]/d50White[i];
      xyz[i]=ratio>delta*delta*delta?std::cbrt(ratio)-intercept:ratio/(3.*delta*delta);
    }
    return {116.*xyz[1],500.*(xyz[0]-xyz[1]),200.*(xyz[1]-xyz[2])};
  }

  inline double normalizedHue(double hue) {
    hue=std::fmod(hue,360.);
    return hue<0?hue+360.:hue;
  }

  using Components=std::array<std::optional<double>,3>;
  inline Components cartesianToPolar(const Triple& lab) {
    const double chroma=std::hypot(lab[1],lab[2]);
    std::optional<double> hue;
    if(chroma!=0.)hue=normalizedHue(std::atan2(lab[2],lab[1])*180./std::numbers::pi_v<double>);
    return {lab[0],chroma,hue};
  }

  inline std::optional<double> rgbHue(const Triple& rgb,double maximum,double delta) {
    if(delta==0.)return {};
    const auto [r,g,b]=rgb;
    const auto h=maximum==r?(g-b)/delta:maximum==g?(b-r)/delta+2.:(r-g)/delta+4.;
    return normalizedHue(h*60.);
  }
  inline Components encodedSrgbToHsl(Triple rgb) {
    rgb=safeCoordinates(rgb);
    const auto [minimum,maximum]=std::minmax_element(rgb.begin(),rgb.end());
    const double light=(*minimum+*maximum)/2.;
    const double delta=*maximum-*minimum;
    auto hue=rgbHue(rgb,*maximum,delta);
    // CSS Color 4 HSL conversion uses a near-endpoint guard and rotates
    // hue by half a turn for negative saturation of out-of-gamut colors.
    constexpr double epsilon=1e-5;
    double saturation=(std::abs(light)<=epsilon||std::abs(1.-light)<epsilon)?
      0.:delta/(2.*std::min(light,1.-light));
    if(saturation<0.) {
      saturation=-saturation;
      if(hue)hue=normalizedHue(*hue+180.);
    }
    if(saturation==0.)hue.reset();
    return {hue,saturation,light};
  }
  inline Components encodedSrgbToHwb(Triple rgb) {
    rgb=safeCoordinates(rgb);
    const auto [minimum,maximum]=std::minmax_element(rgb.begin(),rgb.end());
    return {rgbHue(rgb,*maximum,*maximum-*minimum),*minimum,1.-*maximum};
  }

  inline Triple colorToXyzD65(const FunctionalColor& value) {
    using Space=FunctionalColorSpace;
    Triple channels{};
    for(std::size_t i=0;i<3;++i)channels[i]=value.channels[i].value_or(0.);
    channels=safeCoordinates(channels);
    auto rgb=[&](const Matrix& primaries,Transfer decode=nullptr) {
      if(decode)for(auto& channel:channels)channel=decode(channel);
      return transform(primaries,channels);
    };
    switch(value.space) {
      case Space::XyzD65:return channels;
      case Space::XyzD50:return transform(bradfordD50ToD65,channels);
      case Space::Srgb:return rgb(linearSrgbToXyzD65,decodeSrgb);
      case Space::SrgbLinear:return rgb(linearSrgbToXyzD65);
      case Space::DisplayP3:return rgb(linearP3ToXyzD65,decodeSrgb);
      case Space::DisplayP3Linear:return rgb(linearP3ToXyzD65);
      case Space::A98Rgb:return rgb(linearA98ToXyzD65,decodeA98);
      case Space::ProPhotoRgb:return transform(bradfordD50ToD65,rgb(linearProPhotoToXyzD50,decodeProPhoto));
      case Space::Rec2020:return rgb(linearRec2020ToXyzD65,decodeRec2020);
      case Space::Lch:channels=polarToCartesian(channels);[[fallthrough]];
      case Space::Lab:return transform(bradfordD50ToD65,labToXyzD50(channels));
      case Space::Oklch:channels=polarToCartesian(channels);[[fallthrough]];
      case Space::Oklab:return oklabToXyzD65(channels);
      case Space::Hsl:case Space::Hwb:channels=safeCoordinates(floatingSrgb(value));return rgb(linearSrgbToXyzD65,decodeSrgb);
    }
    return {};
  }

  inline Components colorFromXyzD65(Triple xyz,FunctionalColorSpace target) {
    using Space=FunctionalColorSpace;
    Triple channels{};
    switch(target) {
      case Space::XyzD65:channels=xyz;break;
      case Space::XyzD50:channels=transform(bradfordD65ToD50,xyz);break;
      case Space::Srgb:channels=xyzToEncodedSrgb(xyz);break;
      case Space::SrgbLinear:channels=transform(xyzD65ToLinearSrgb,xyz);break;
      case Space::DisplayP3:channels=encodeRgb(xyz,xyzD65ToLinearP3,encodeSrgb);break;
      case Space::DisplayP3Linear:channels=encodeRgb(xyz,xyzD65ToLinearP3);break;
      case Space::A98Rgb:channels=encodeRgb(xyz,xyzD65ToLinearA98,encodeA98);break;
      case Space::ProPhotoRgb:channels=encodeRgb(transform(bradfordD65ToD50,xyz),xyzD50ToLinearProPhoto,encodeProPhoto);break;
      case Space::Rec2020:channels=encodeRgb(xyz,xyzD65ToLinearRec2020,encodeRec2020);break;
      case Space::Lab:channels=xyzD50ToLab(transform(bradfordD65ToD50,xyz));break;
      case Space::Lch:return cartesianToPolar(xyzD50ToLab(transform(bradfordD65ToD50,xyz)));
      case Space::Oklab:channels=xyzD65ToOklab(xyz);break;
      case Space::Oklch:return cartesianToPolar(xyzD65ToOklab(xyz));
      case Space::Hsl:return encodedSrgbToHsl(xyzToEncodedSrgb(xyz));
      case Space::Hwb:return encodedSrgbToHwb(xyzToEncodedSrgb(xyz));
    }
    return {channels[0],channels[1],channels[2]};
  }
}

namespace ladybyte::css::detail {
  // A numeric conversion, not gamut mapping or interpolation. Preserve
  // identical-space values exactly, and alpha in all spaces. Cross-space
  // missing components are replaced by zero for conversion; analogous
  // missing components/sets are carried forward by the interpolation
  // caller as prescribed in CSS Color 4 §13.4.
  inline FunctionalColor convertColorSpace(const FunctionalColor& source,FunctionalColorSpace target) {
    using Space=FunctionalColorSpace;
    using namespace color_conversion;
    if(source.space==target)return source;
    Components channels;
    if(target==Space::Srgb) {
      const auto rgb=floatingSrgb(source);
      channels={rgb[0],rgb[1],rgb[2]};
    } else if(target==Space::Hsl||target==Space::Hwb) {
      const auto rgb=floatingSrgb(source);
      channels=target==Space::Hsl?encodedSrgbToHsl(rgb):encodedSrgbToHwb(rgb);
    } else channels=colorFromXyzD65(colorToXyzD65(source),target);
    // Conversion results are modern coordinates and may be outside the
    // destination gamut; painting maps them only at the existing boundary.
    return {target,channels,source.alpha,false,true};
  }
}
