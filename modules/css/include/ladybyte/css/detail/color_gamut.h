#pragma once
#include <ladybyte/css/detail/color_conversion.h>
#include <optional>

namespace ladybyte::css::detail::color_conversion {
  inline bool inSrgbGamut(const Triple& rgb) {
    return std::all_of(rgb.begin(),rgb.end(),[](double c){return c>=0.&&c<=1.;});
  }

  inline Triple clipSrgb(Triple rgb) {
    for(auto& c:rgb)c=std::isnan(c)?0.:std::clamp(c,0.,1.);
    return rgb;
  }

  inline double deltaEOk(const Triple& a,const Triple& b) {
    return std::hypot(a[0]-b[0],a[1]-b[1],a[2]-b[2]);
  }

  /// CSS Color 4 §14.2.1: binary search with local MINDE in OKLCh.
  /// https://www.w3.org/TR/css-color-4/#GMA-Binary-local-MINDE
  /// The search stays on the constant L/h ray; the candidate is only
  /// clipped when its perceptual distance from that clip is below a JND.
  /// In-gamut colors take the exact no-conversion path.
  inline Triple gamutMapSrgb(const Triple& encoded,std::optional<Triple> authoredOklab={}) {
    if(inSrgbGamut(encoded))return encoded;
    constexpr double jnd=.02,tolerance=.0001;
    // Use original OKLab coordinates when available, rather than a
    // round trip through encoded RGB (especially important near L=0/1).
    auto origin=authoredOklab.value_or(Triple{});
    if(!authoredOklab)origin=encodedSrgbToOklab(encoded);
    else {
      auto axes=safeCoordinates({0.,origin[1],origin[2]});
      origin[1]=axes[1];origin[2]=axes[2];
    }
    const auto l=origin[0];
    // Treat machine-precision excursions at the endpoints as the
    // endpoints themselves. Do not snap perceptibly near-white colors.
    constexpr double endpointEpsilon=1e-12;
    if(l>=1.-endpointEpsilon)return {1.,1.,1.};
    if(l<=endpointEpsilon)return {0.,0.,0.};
    auto base=clipSrgb(encoded);
    if(!std::isfinite(l))return base;
    if(deltaEOk(origin,encodedSrgbToOklab(base))<jnd)return base;
    const double chroma=std::hypot(origin[1],origin[2]);
    // Neutral, including undefined hue, needs no chroma search.
    if(!(chroma>0.)||!std::isfinite(chroma))
      return clipSrgb(oklabToEncodedSrgb({l,0.,0.}));

    // The direction of a/b is the constant OKLCh hue. Searching along
    // this vector avoids repeated angle conversion or wrap-around.
    const double a=origin[1]/chroma,b=origin[2]/chroma;
    double accepted=0.;
    // In the sRGB cube all three linear-sRGB -> LMS coordinates are
    // in [0,1]. With the rootLmsToOklab matrix, |a| < 2.43 and
    // |b| < .81. Thus even a candidate within a .02 JND of a clipped
    // color has C < 3. This conservative bound also ensures rapid
    // convergence for arbitrarily large finite authored coordinates.
    double rejected=std::min(chroma,3.);
    auto best=clipSrgb(oklabToEncodedSrgb({l,0.,0.}));
    for(unsigned iteration=0;iteration<32&&rejected-accepted>tolerance;++iteration) {
      const double c=accepted+(rejected-accepted)*.5;
      const Triple candidate{l,a*c,b*c};
      const auto rgb=oklabToEncodedSrgb(candidate);
      const auto clipped=clipSrgb(rgb);
      const double difference=inSrgbGamut(rgb)?0.:
        deltaEOk(candidate,encodedSrgbToOklab(clipped));
      if(difference<jnd) {
        best=clipped;
        accepted=c;
        if(jnd-difference<tolerance)return best;
      } else rejected=c;
    }
    // Return the accepted side of the final bracket, never a clip
    // whose measured perceptual error exceeds the JND.
    return best;
  }
}
