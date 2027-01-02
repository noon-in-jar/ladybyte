# CSS parity roadmap

This is an inventory of CSS support, not a claim that the native renderer
implements a browser layout engine. Ladybyte uses native UI widgets and
a shared CSS evaluator; Web renders browser HTML/CSS. The goal is the
same authored UI when the semantics make sense on all six targets, with
explicit documented differences rather than silent no-ops.

## Audited baseline

- Ladybyte unified branch baseline:
  `bf098785783d2caf378d77d29038f8625ed2ecbd4d82a7bcc343cfc2f8f5a43e`.
- MDN [CSS properties](https://developer.mozilla.org/en-US/docs/Web/CSS/Reference/Properties),
  [selectors](https://developer.mozilla.org/en-US/docs/Web/CSS/Reference/Selectors),
  [at-rules](https://developer.mozilla.org/en-US/docs/Web/CSS/Reference/At-rules)
  and [values](https://developer.mozilla.org/en-US/docs/Web/CSS/Reference/Values).
  Machine-readable [mdn/data](https://github.com/mdn/data) snapshot
  `89c6f2971e9c9218bae30f3e7e18b2b18e498e88` (CC0).
- The snapshot lists **676 property names/patterns**: 502 standard,
  119 nonstandard, 40 experimental and 15 obsolete. It also lists
  144 selector entries, 19 top-level at-rules, 110 function entries
  and 30 unit entries.
- A compiled enumeration of `supportsBasicDeclaration()` in the
  shared native evaluator recognizes **106 MDN property names**.
  SDL adds nine recognized names (background-image, four transition
  longhands, three overflow properties, scrollbar-width), plus the
  custom-property pattern `--*`. This is **116 of 502 standard names**
  recognized by at least the SDL UI evaluator, and **386 standard
  names not recognized**. The Apple style evaluator recognizes 106
  basic names plus custom properties before renderer-specific limits.
  Extensions such as placeholder-color and scrollbar-size are not counted.
- Recognition is **not** full grammar/rendering support. For example
  background currently accepts a color subset, not the full shorthand;
  width accepts auto/px, border styles are partial, gap is a single
  length, and transition longhands are SDL-only. Inspect
  [Styles](../ui/Styles.md) for implemented value grammars.
- The CSS parser can retain more syntax than the native UI evaluator
  executes. Web delegates CSS to the browser with Ladybyte type aliases,
  scope boundaries and safe resource/runtime restrictions. Individual
  Web features and versions are not certified by this source audit.

The complete [sortable inventory (CSV)](ParityInventory.csv) contains
one entry per property, selector, at-rule, function and unit, plus two
selector-foundation entries: **981 rows**. Each row has its MDN status,
module family, implementation stage, SDL/Apple status and reference URL.
The baseline classification is deliberately conservative; update a row
when tests establish its actual grammar and projection.

## Implementation stages

| Stage | Work and completion boundary | Status |
| --- | --- | --- |
| 01A | Compound type/class/ID/universal selectors, escaped identifiers in packaged CSS; comma-separated compound lists; exact lexicographic specificity using only the best matching arm; retained rich text and scoped Web | Implemented and tested |
| 01B-1 | Descendant, child, adjacent and subsequent siblings; explicit scope; retained tree/inline ancestry and sibling order; reparenting, keyed reorder and invalidation | Implemented and tested |
| 01B-2 | Structural pseudo-classes first/last/only/nth child and type, empty; logical sibling and content invalidation; column combinator deferred to stage 13 | Implemented and tested |
| 01C-1 | Attribute existence/equality/token/dash/prefix/suffix/substring/case flags; portable data-* and authored state metadata, inline attributes, retained invalidation and Web projection | Implemented and tested; Apple device runtime pending |
| 01C-2 | Functional pseudo-classes :is, :where, :not, :has; scoped relative selectors and nth-child of selector lists | Implemented and tested; Apple device runtime pending |
| 01C-3A | Enabled, disabled and checked state selectors; effective ancestor disablement, retained toggle update, scope, specificity, nested relational and filtered selectors | Implemented and tested; Apple device runtime pending |
| 01C-3B1 | Content-language metadata, :lang() including extended range filtering, inherited runtime context and localization, retained invalidation and Web projection | Implemented; test Apple device runtime; LBX inline language authoring and registry alias canonicalization remain separate |
| 01C-3B2A | Semantic direction selectors :dir(ltr/rtl), authored direction and context localization, first-strong auto text, nested rich inline isolates, retained invalidation; preserve independent CSS and paragraph bidi rendering | Implementation tested; Apple device runtime pending |
| 01C-3B2B1 | Editor required/optional, read-only/read-write, placeholder-shown, authored required/readonly attributes, retained invalidation | Implemented and tested; actual Apple IME/device runtime pending |
| 01C-3B2B2A | Open, popover-open and modal selectors for retained Details, Dialog, ComboBox/Select and Popup; authored Dialog open attribute | Implemented and tested for these widgets; Apple device runtime pending; platform-specific picker lifecycle deferred |
| 01C-3B2B2B1 | :valid/:invalid for TextInput, TextArea, Form and Fieldset, shared callback-free committed validity snapshots and logical aggregation | Implemented for editor constraints; Apple device runtime pending |
| 01C-3B2B2B2 | :user-valid/:user-invalid for retained editors after committed edits or submission, reset interaction state without resetting app values | Implemented for editor constraints; Apple device runtime pending |
| 01C-3B2B2B3A | :in-range/:out-of-range for enabled Slider and SpinBox; finite decimal drafts, cancellation and bound updates | Implemented for numeric controls; actual Apple device runtime pending |
| 01C-3B2B2B3B1 | :focus/:focus-visible/:focus-within on native authored focus including composite SpinBox; native responder mapping and retained invalidation | Portable Apple evaluator and Web verified; actual Apple device runtime pending |
| 01C-3B2B2B3B2A | Hover/active on SDL authored boxes and real browser CSS; inclusive ancestry, primary press lifecycle, touch hover suppression, clipping, relational invalidation, shared Apple state evaluator | SDL and Web tested; Apple projection addressed by next substage; individual inline hit testing pending |
| 01C-3B2B2B3B2B | UIKit/AppKit actual native pointer observation, authored owner mapping, primary activation and cancellation, top-layer lifecycle | Native adapter source implemented; portable evaluator tested and installed SDK verified; Apple Xcode/device verification pending |
| 01C-3B2B2B3B2C1 | Safe hyperlink :any-link/:link and privacy-preserving :visited policy; actual anchor hover/active using shaped fragments, scoped relational selectors and retained cancellation | SDL/Web tested; portable Apple evaluator tested; native Apple adapter source and SDK verified; Apple device verification pending |
| 01C-3B2B2B3B2C2A | :default first authored submit; :indeterminate empty direct radio groups, retained role/group/order changes | SDL/Web tested; portable Apple evaluator tested; native Apple source SDK verified; Apple device runtime pending |
| 01C-3B2B2B3B2C2B1 | Individual inline anchor focus, focus-visible and focus-within; keyboard and pointer selection, containing inline ancestors and native responder identity | Implemented; SDL/Web and portable Apple tests; Apple Xcode/device verification pending |
| 01C-3B2B2B3B2C2B2A | SDL authored non-link inline designation; coalesced runs, wrapped/bidi ranges, inclusive ancestry, press cancellation and atomic ruby group | SDL and real Web tested; shared Apple evaluator tested; separate Apple fragment projection and individual ruby rows pending |
| 01C-3B2B2B3B2C2B2B1 | Apple non-link inline pointer projection using original Core Text glyph indices and UTF-16 ownership; shared state lifecycle and exact SDK source packaging | Native adapter source implemented; portable Apple tests and SDL/Web regression passing; actual Xcode/device verification pending |
| 01C-3B2B2B3B2C2B2B2A | Independent Ruby base/reading row authored ranges, SDL shaped row hit rectangles, Apple base glyph ownership, real Web ruby | SDL and Web verified; portable Apple tests passed; Apple device runtime pending; independent Apple reading renderer deferred explicitly to 04-Ruby |
| 01C-3B2B2B3B2C2B2B2B1 | Explicit mixed CheckBox state and CSS :indeterminate precedence over :checked; silent assignment, actual user activation, native/Web projection and LBX | Implemented and tested; Apple Xcode/device runtime pending |
| 01C-3B2B2B3B2C2B2B2B2A | Explicit unknown ProgressBar with retained determinate value, real browser progress, native activity, CSS indeterminate and no zero regression | Implemented and tested; Apple Xcode/device runtime pending |
| 01C-3B2B2B3B2C2B2B2B2B1 | Authored default checkedness for CheckBox/RadioButton; independent live/default/mixed state and retained CSS matching | Implemented and tested; Apple Xcode/device runtime pending |
| 01C-3B2B2B3B2C2B2B2B2B2 | Audit remaining selector rows against implemented widget/host contracts; allocate genuine deferred prerequisites without marking them supported | Audit complete, outstanding host cases listed below |
| 01D | Generated pseudo-elements and paint/interaction overlays: before/after, marker, placeholder, selection, first-letter/line, backdrop, picker/file control parts; define native lifetime, accessibility and event behavior | Foundation slices implemented; outstanding host-dependent work remains open |
| 01D-1A | Basic before/after string content and color on plain text hosts; originating selector match, independent presentation text, scoped retention and real browser pseudo-elements | Implemented and tested; Apple device runtime pending |
| 01D-1B1 | Generated presentation boxes in ordinary stacks, intrinsic size, padding/background, empty-string box lifetime, RTL and no authored child or focus mutation | Implemented and tested; Apple device runtime pending |
| 01D-1B2A | Independent generated stack width/height/min/max and uniform corner rounding; same border-box convention on SDL/Web, native Apple constraints and frame projection | Implemented and tested; Apple device runtime pending |
| 01D-1B2B1 | Before/after around rich text hosts and Ruby; independent generated runs, rebased shaped byte and Apple UTF-16 hit ownership, retained authored links and row geometry | Implemented and tested; Apple device runtime pending |
| 01D-1B2B2A | Before/after string and color on Button captions; native button projection, authored title, single click/focus identity, no generated control children | Implemented and tested; Apple device runtime pending |
| 01D-1B2B2B | Individual inline child generation, remaining control chrome and specialized containers; remaining paint and accessibility/event ownership | Open: 04/06/09/10/13 host dependencies |
| 01D-2A | TextInput/TextArea placeholder pseudo-element color; scoped selector matching, custom variables, currentColor and retained native hint projection | Implemented and tested; independent placeholder typography/opacity and device runtime pending |
| 01D-2B | Remaining placeholder paint and typography; selection, marker, backdrop and related presentation pseudo-elements | In progress |
| 01D-2B1 | List item marker-only color on actual SDL/UIKit/AppKit markers and real browser list elements; retained order/visibility and RTL | Implemented and tested; Apple device runtime pending |
| 01D-2B2 | Selection, backdrop and other presentation pseudo-elements; remaining marker/placeholder typography and paint | In progress |
| 01D-2B2A | Modal Dialog background-color backdrop, real viewport including safe areas, separate stacked modal paint, passive AppKit view and unchanged blocking | Implemented and tested; Apple device runtime pending |
| 01D-2B2B | Selection, remaining backdrop hosts/paint and related presentation pseudo-elements | Open: 04/05/06/07/14 host dependencies |
| 01D-PickerRows | Authored Option/Optgroup identity in the shared logical choice tree; default/selected state independent of selection, styled recycled popup rows, real Web option projection, native picker limitations | Backlog / picker projection dependency |
| 01D-3 | Audit remaining pseudo-elements against real renderer/host contracts; allocate outstanding dependencies without claiming support | Audit complete; see boundary below |
| 02 | Cascade correctness: ordinary important priority, declaration/shorthand competition, CSS-wide inherit/initial/unset/revert/revert-layer, custom properties and registered properties, nesting, layer ordering, standard scope and imports | Backlog |
| 02A | Ordinary author declaration importance across specificity, source order, inline styles, supported shorthand/longhand and logical direction; rich text and supported pseudo-elements | Implemented and tested; Apple device runtime pending |
| 02B | CSS-wide origin reset and inheritance foundation for supported ordinary properties and generated presentations; contextual dependencies allocated | Implemented and audited; see 02B1–02B3 and notes |
| 02B1 | Author-origin revert for ordinary shared declarations, logical/physical longhands, retained rich text, and supported SDL scroll, image and transition properties | Implemented; see native tests |
| 02B2 | Remaining pseudo-element reset semantics, CSS-wide reset audit and keyword-specific native initial values | In progress |
| 02B2A | Presentation pseudo-element author rollback: native placeholder, list marker, modal scrim, supported generated text/box resets | Implemented; see native tests |
| 02B2B | Explicit generated pseudo box inheritance from computed host values; audit keyword-specific native defaults and assign contextual dependencies | Implemented and audited; see notes below |
| 02B3 | CSS all shorthand on the supported ordinary property set; preserve direction and custom properties; integrate with later layers | Implemented; see native tests |
| 02C | Author layers, nesting, standard scope/import and registered custom property rules; remaining origin/layer precedence | In progress |
| 02C1A | Shared named/nested/anonymous layer registry with statement order, cross-sheet reopening, transactional grammar and exact author-priority comparator | Implemented and tested |
| 02C1B | Integrate shared registry into SDL/Apple ordinary, custom property, rich and pseudo cascades; preserve active stylesheet order and packaged scoped resources | Implemented and tested; Apple device runtime pending |
| 02C2 | Layer-local revert-layer rollback, layered imports and name-defining priority foundation | Implemented and audited; host dependencies below |
| 02C2A | Actual layer-local rollback for supported ordinary/custom/rich/pseudo values, shorthand and all competition, important interval and special inline fallback | Implemented; see native tests |
| 02C2B | Layered imports and supported name-defining at-rule ordering | Implemented and audited |
| 02C2B1 | Unconditional named/nested/anonymous package imports; ordering before rules, repeat/reopen identity, resource origins, bounded expansion and Web projection | Implemented; see parser, resource, portable UI and Web tests |
| 02C2B2 | Native packaged font-face alias selection by normal layer and source order, resource provenance, rich weight/style and fallback; Apple physical registration and exact font-file identity tracked in 04, keyframes in 07 and registered properties in 02C3 | Implemented; see UI/resource and Web packaging tests |
| 02C3 | CSS nesting, scope proximity, standard imports, safe inline runtime layer groups and registered custom properties | In progress |
| 02C3A | Standard nested selectors and ordered declaration runs, zero-specificity top-level &, maximum parent specificity, nested layers, resource/scoped/rich/pseudo projection | Implemented; see native and Web packaging tests; browser runtime verification pending |
| 02C3B | Standard @scope start/limit selector and scope proximity across cascade, including nested scope | Implemented; shared root/limit matching, nested scope and declaration runs, specificity/proximity/layers, rich/pseudo, separate component boundary, packaged and resource-free Web scope projection; targeted Chromium 156 DOM tests passed; Apple device runtime pending |
| 02C3C | Safe resource-free runtime group support and registered custom property grammar/inheritance/initial values; conditional import host constraints | In progress |
| 02C3C1A | Registered-property descriptor/syntax parser, layer/source registry and shared primitive computation/defaulting foundation | Implemented; browser grammar/initial-value comparison 104/104 supported cases, packaged descriptor blocks tested; activated by 02C3C1B1 |
| 02C3C1B | Activate document-level registered properties across native presentations and complete remaining type contracts | In progress; scalar/color integration implemented, remaining typed resource/transform and animation contracts below |
| 02C3C1B1 | Packaged global registered scalar/list/color values in ordinary, rich and supported pseudo cascades, contextual units, computed dependency cycles, layer rollback, time/resolution math and nonfinite normalization | Implemented; SDL and Apple portable shared cascade, computed origin preservation, symbolic currentColor, theme system colors, scoped rejection and reload/detach coverage; Apple device runtime not verified |
| 02C3C1B2 | Registered image/URL/transform types and registered-value animation interpolation | Pending shared resource/transform and animation contracts; native validation diagnoses these unsupported typed registrations |
| 02C3C2 | Safe resource-free runtime groups and active conditional group/import registration | In progress |
| 02C3C2A | Resource-free document Head @layer statements/blocks and @property registrations | Implemented; same global cascade, nested selector projection and resource-policy checks; component-scoped runtime groups remain restricted |
| 02C3C2B | Safe scoped runtime group semantics and active conditional group/import registration | In progress; 08A1/A2 native viewport conditional activation implemented; remaining host features, scoped runtime layer order and browser selector-query projection remain pending; safe runtime media groups and conditional package imports implemented in 08A3C1/C2A/C2B |
| 03 | Typed values and functions (color-scheme accelerated for Linguora startup): use one stylesheet across all targets and resolve values rather than only accepting syntax | In progress; prioritize before remaining 02C3 work |
| 03A | Typed length parsing and absolute units; use standard CSS reference-pixel conversions in the shared evaluator | Implemented and tested; contextual values handled in 03B/03C; Apple device and browser runtime unverified |
| 03B | Font-relative units: computed font-size against parent and root (including percentages), then em/rem for ordinary shared lengths, logical aliases, shorthands and supported generated/rich styles | Implemented and tested; native Apple device and browser runtime unverified; geometry percentages remain 03C |
| 03C | Percentage lengths with actual containing-block/axis and property-specific references; resolve geometry at layout time, not during stylesheet parsing | Implemented for ordinary and supported generated boxes; specialized layout/motion references remain later work |
| 03C1 | Ordinary preferred/min/max physical and logical percentage dimensions against definite content-box axes, with fixed/known stretch references, resizing, reparenting, and native scrollbar references | Implemented and tested for definite native stack contexts; actual Apple device/browser runtime unverified; intrinsic flex/grid/table and transition cases remain later layout/motion work |
| 03C2 | Percentage padding and margins against containing inline size, and percentage gap with appropriate axis and indefinite-size rules | Implemented and tested for nonnegative physical/logical edges and single-axis native stack gap; negative/auto margins and two-axis gap remain later work; Apple device/browser runtime unverified |
| 03C3 | Percentage border radii and generated box geometry, remaining property-specific references | Implemented for supported ordinary/stack-generated boxes |
| 03C3A | Ordinary box percentage and elliptical corner radii: separate axes, slash shorthand, logical longhands, used border box and overlap normalization | Native SDL and shared Apple projection tested; actual Apple device/browser runtime unverified; clipping/hit geometry and interpolation remain later work |
| 03C3B | Generated box percentage dimensions, padding and corner geometry using actual layout references | Shared native layout and portable Apple tests; real Apple device/browser runtime pending; margins and specialized origins remain deferred |
| 03D | Viewport units, environment values and remaining font metric units with actual native metrics and resize/scale invalidation | In progress; 03D1A/B, safe-area 03D2 and 03D3A/B/C1 implemented; 03D3C2A shared rich cascade and SDL spacing implemented; exact native line boxes deferred to 04 |
| 03D1A | Classic viewport units vw/vh/vi/vb/vmin/vmax using actual full logical host dimensions; ordinary, generated and rich-font cascade | Native/portable tests; Apple device/browser runtime pending |
| 03D1B | Small/large/dynamic viewport variants, distinct actual native metrics or explicitly equivalent fixed viewport hosts | Implemented; explicit host variant snapshots and fixed native viewport fallback tested; actual Apple/browser runtime pending |
| 03D2 | CSS env() substitution, four actual physical logical safe-area insets, invalid computed values, nested var/env fallbacks, ordinary/generated/rich | Implemented for provided safe-area snapshots; other environment names use fallback; Apple device/browser runtime pending |
| 03D2-host | Additional environment data: maximum insets, titlebar overlay, keyboard, viewport segments, preferred text zoom, author-defined and SVG link parameters | Deferred until reliable host metrics/feature contracts exist; no fabricated values |
| 03D3 | Font metric and root-font metric units, line height references | In progress; measurement, glyph units and paragraph line-height/line-relative lengths and rich inline cascade implemented; exact heterogeneous line-box projection deferred to 04 |
| 03D3A | Unshaped native font-map measurement service, cache and shared horizontal CSS fallback contract | Implemented; does not yet enable CSS metric units |
| 03D3B | Resolve ch/ex/cap/ic and root equivalents through actual SDL and Apple font selection in retained and rich CSS | Implemented; native geometry and portable Apple contract tested; actual Apple device/browser runtime pending |
| 03D3C | Computed line-height and lh/rlh using real line metrics | In progress; ordinary/paragraph C1 and shared inline C2A implemented; C2B native geometry remains |
| 03D3C1 | Computed normal/factor/length line-height and lh/rlh; actual SDL multiline and Apple paragraph projection | Implemented for retained widgets and inherited rich paragraph font references; actual Apple device/browser runtime pending |
| 03D3C2 | Inline-specific line-height, heterogeneous rich line boxes and native control projection/limitations | Partially implemented; C2A available; C2B remains in typography |
| 03D3C2A | Compute inherited inline line-height and lh/rlh references; project SDL run heights and browser CSS | Implemented; portable Apple computed values, SDL attributed run spacing; actual Apple/browser runtime pending |
| 03D3C2B / 04-LineBox | Exact per-line baseline strut, empty/nested inline fragments, mixed face/ruby geometry and Apple native projection, native control limits | Deferred to Stage 04 typography; no claim of full heterogeneous line-box parity |
| 03E | Typed calc/min/max/clamp and math, variable fallbacks, dimension checking and transactional invalid values | In progress; known-reference calculations, pure percentages and retained size/spacing/radius expressions implemented; advanced math next |
| 03E1 | Lexer-aware calc/min/max/clamp, numbers and lengths, contextual font/viewport references, pure percentages, shorthand and generated/rich cascade | Implemented for computed known references and pure percentage expressions; actual Apple/browser runtime pending |
| 03E2 | Retained mixed length-percentage expressions for containing-block width/height/spacing/radii, correct used values on resize and reset | Implemented for existing supported native layouts; exact intrinsic signed margins and independent grid/flex gaps remain later |
| 03E2A | Retained nonlinear mixed length-percentage expressions for ordinary and generated dimensions, logical min/max, actual resize, reset and indefinite references | Implemented; native geometry and portable Apple constraints; actual Apple/browser runtime pending |
| 03E2B | Mixed length-percentage padding, margin and gap using containing inline and actual stack axes | Implemented; ordinary/root/generated native geometry and portable Apple contract; actual device/browser runtime pending; exact intrinsic signed margin and independent grid/flex gaps remain later |
| 03E2C | Mixed length-percentage elliptical corner geometry against used border box | Implemented; SDL painted path geometry and portable Apple shape selection; actual device/browser runtime pending; clipping/hit geometry and interpolation remain later |
| 03E3 | Remaining typed dimensional arithmetic, constants and advanced math functions | In progress; finite stepped/sign, exponential and trigonometric functions implemented; dimensional arithmetic next |
| 03E3A | Finite abs/sign/hypot/round/mod/rem, typed known and retained nonlinear expressions | Implemented; native geometry and portable Apple contract; actual browser/device runtime pending; nonfinite behavior remains separate |
| 03E3B | Finite pi/e constants and pow/sqrt/log/exp | Implemented; typed scalar folding and retained native geometry, portable Apple contract; actual browser/device runtime pending |
| 03E3C | Trigonometric functions and canonical angle units | Implemented finite typed calculations; native geometry and portable Apple contract; angle-valued properties and actual browser/device runtime pending |
| 03E3D | General dimensional arithmetic and nonfinite CSS math semantics | In progress |
| 03E3D1 | Finite compatible dimensional quotients, retaining actual percentage bases | Implemented; native geometry and portable Apple contract; actual browser/device runtime pending |
| 03E3D2 | Compound dimensional product/inverse type algebra | Implemented finite integer exponents for supported lengths and angles; native geometry and portable Apple contract; fractional powers and additional dimension types pending |
| 03E3D3 | CSS nonfinite values, signed-zero and range semantics; unbounded clamp bounds | In progress |
| 03E3D3A | Optional lower/upper clamp bounds with none | Implemented; typed finite evaluation, retained native geometry and portable Apple contract; actual browser/device runtime pending |
| 03E3D3B | Nonfinite numeric keywords and internal propagation | Implemented; shared internal propagation, finite boundary guard; native geometry and portable Apple contract; actual browser/device runtime pending |
| 03E3D3C | Property range/computed semantics and retained nonfinite results | In progress |
| 03E3D3C1 | Final NaN and signed-zero normalization | Implemented for typed known and retained calculations; zero-size native font projection and actual browser/device runtime pending |
| 03E3D3C2 | Final infinity and native property-specific range handling | In progress |
| 03E3D3C2A | Native geometry ranges and used-value clamping | Implemented; finite bounded layout and portable Apple contract; actual browser/device runtime pending |
| 03E3D3C2B | Positive typography ranges and bounded unitless/absolute line-height | Implemented; shared native and portable Apple contract; actual device/browser runtime pending |
| 03E3D3C2C | Zero-size native fonts, including rich runs and controls; remaining numeric properties with their own future typed contexts | In progress |
| 03E3D3C2C1 | Shared computed zero font size, ordinary SDL projection, rich inline zero and positive recovery | Implemented; portable Apple cascade tested; actual Apple projection pending |
| 03E3D3C2C2 | UIKit/AppKit zero-size glyph/control projection and further rich/ruby/caret edge cases | In progress |
| 03E3D3C2C2A | Plain Apple labels and push buttons: zero text extent, retained semantics and positive recovery | Shared projection tested against SDL and portable Apple; native bridge source implemented, Xcode/device verification pending |
| 03E3D3C2C2B | Apple rich text, editors, other controls and exact native line-box/accessibility verification | In progress; device-dependent work remains |
| 03E3D3C2C2B1 | Logical Apple rich size recovery, uniform zero caption extent, nonpainting mixed zero runs | Shared contract tested; bridge source and probe published; Xcode and mixed zero advance unverified |
| 03E3D3C2C2B2 | Mixed zero advances, rich/ruby links, editors, toggles, list markers and actual Apple line-box/accessibility validation | Deferred until Xcode/device available; independent CSS work may continue |
| 03F | Color functions, modern color spaces and remaining typed values | In progress |
| 03F1 | All 148 named sRGB colors, transparent, escaped/case-insensitive keywords and hex tokens | Implemented; shared native and Apple portable contract, actual device/browser runtime pending |
| 03F2 | Contextual currentcolor and system/theme colors | Implemented for supported color properties; device/browser runtime pending, accent-color/forced-colors later |
| 03F2A | Contextual currentcolor | Implemented; native and portable contracts; actual Apple/browser runtime pending |
| 03F2A1 | Ordinary foreground and background currentcolor, including inherited symbolic background and theme fallback | Implemented; SDL and Apple portable contract tests; actual Apple/browser runtime pending |
| 03F2A2 | Rich inline text, generated content, markers, placeholder and backdrop contextual color | Implemented; actual Apple/browser runtime pending |
| 03F2A2A | Rich inline currentcolor, host color, explicit symbolic background inheritance and nested paint | Implemented; SDL glyph paint and Apple portable contract tested; actual Apple/browser runtime pending |
| 03F2A2B | Generated content, marker, placeholder and backdrop contextual color; modern backdrop inheritance | Implemented; SDL paint and Apple portable contract tested; actual Apple/browser runtime pending |
| 03F2B | All CSS Color 4 system color roles and legacy aliases; concrete inheritance and native/token-theme palette projection | Implemented for ordinary, frame, rich and pseudo colors; SDL paint and Apple portable contracts tested, actual Apple/browser runtime pending; accent-color and forced-colors later |
| 03F3 | RGB/RGBA and HSL/HSLA functions, legacy/modern syntax, percentages, alpha, typed channel math and contextual font/viewport inputs | Implemented; byte sRGB paint and portable contracts; perceptual gamut mapping 03F4D implemented; full precision/missing-component propagation into interpolation remains 03F5; actual Apple/browser runtime pending |
| 03F4 | HWB, Lab/LCH, Oklab/OkLCh and explicit color spaces/gamut mapping | Implemented for native sRGB paint; actual Apple/browser runtime pending; full computed precision/interpolation tracked in 03F5 |
| 03F4A | Absolute HWB and reusable floating-point encoded sRGB conversion | Implemented; 314 native tests, Apple portable contracts, generated FeatureLab syntax and installed SDK verified; native gamut mapping implemented in 03F4D; actual Apple/browser runtime pending |
| 03F4B | Lab/LCH, OKLab/OKLCh and D50/D65 conversion | Implemented; shared native and portable paint contracts; perceptual mapping 03F4D implemented; full interpolation 03F5 pending; actual device/browser runtime pending |
| 03F4C | Predefined color() spaces | Implemented; ten CSS Color 4 identifiers, typed coordinates, transfer curves and floating native sRGB conversion; native gamut mapping implemented in 03F4D; actual Apple/browser runtime pending |
| 03F4D | Perceptual sRGB gamut mapping | Implemented; CSS Color 4 binary search local MINDE, exact in-gamut preservation, extended HSL/HWB, endpoint and alpha handling; native and portable regression coverage; actual Apple/browser runtime pending |
| 03F5 | Relative colors, color-mix(), light-dark(), context and interpolation | In progress; color form, exact contextual precision, color-mix and relative colors implemented; contrast-color and uncalibrated CMYK display projection implemented; image form and custom profiles pending |
| 03F5A | light-dark() color form, final inherited color-scheme and host appearance preferences | Implemented; shared native/portable color cascade, SDL application theme event and Apple host refresh integration; real Apple/browser runtime pending; image form deferred |
| 03F5B | Floating computed-color precision and missing component propagation through native cascade/inheritance | Implemented; exact native computed values and contextual color-mix evaluation verified; relative color syntax implemented in 03F5D |
| 03F5B1 | Exact ordinary foreground/background computed channels, space and missingness through native cascade | Implemented; byte paint remains unchanged; shared cascade and Apple portable contract verified; actual device runtime pending |
| 03F5B2 | Exact frame, placeholder, rich, generated, marker and backdrop colors | Implemented; exact native computed presentation values alongside byte paint; actual device runtime pending; contextual mix integration verified in 03F5C2 |
| 03F5B2A | Exact border/outline and placeholder colors, including logical shorthands and contextual currentColor | Implemented; shared native cascade and Apple portable contracts; paint unchanged; actual device runtime pending |
| 03F5B2B | Exact rich inline foreground/background and inherited runs | Implemented; separate computed author color and flattened glyph paint, both native and Apple portable contracts; actual device runtime pending |
| 03F5B2C | Exact generated text, markers and backdrop colors | Implemented; shared pseudo cascade and Apple portable contracts; exact originating color and generated box background retained; paint unchanged; actual device runtime pending |
| 03F5B3 | Complete exact contextual lookup for interpolation and relative colors | Implemented; exact typed operands, deferred mix expression inheritance and final used foreground lookup; relative syntax implemented in 03F5D |
| 03F5B3A | Shared typed absolute/currentColor/system-color operands and light-dark selection | Implemented; common declaration grammar and exact contextual lookup verified; paint unchanged |
| 03F5B3B | Property-aware final foreground evaluation and deferred contextual expressions for nested color functions | Implemented for color-mix; origin system-role freeze and inherited/current foreground semantics; relative syntax implemented in 03F5D |
| 03F5C | color-mix() interpolation in supported color spaces, alpha/hue/missing components | Implemented for absolute and deferred contextual mixes; native/portable contract; actual browser/device runtime pending |
| 03F5C1 | Absolute color-mix() across predefined spaces: bidirectional conversion, missing components and sets, powerless hue, premultiplication, hue arcs, weighted variadic/default syntax | Implemented; common native evaluator including nested absolute mixes, color-form light-dark and substituted variables; actual device/browser runtime pending |
| 03F5C2 | Contextual color-mix() expressions, including inherited currentColor and system-color operands at the correct used-value point (depends on 03F5B3B) | Implemented; ordinary, frame, placeholder, rich, generated, marker and backdrop contexts; actual device/browser runtime pending |
| 03F5D | Relative color syntax and channel math | Implemented for predefined spaces and draft alpha(); shared absolute/contextual evaluation, actual browser/device runtime pending |
| 03F5D1 | Scoped typed channel math and absolute relative RGB/HSL/HWB/Lab/LCH/OKLab/OKLCh/predefined color() and alpha() | Implemented; channel ranges, missingness, origin conversion, alpha, channel math and numeric/invalid reference tests |
| 03F5D2 | Deferred relative currentColor and system-color origins, nested expressions and explicit inheritance | Implemented; native and both Apple portable presentation contracts; generated FeatureLab and installed SDK checked; actual device/browser runtime pending |
| 03F5E | light-dark() image form, contrast-color(), custom color profiles and remaining color functions | In progress; automatic contrast and uncalibrated screen CMYK implemented; image and ICC profile dependencies remain |
| 03F5E1 | contrast-color() absolute/contextual automatic contrasting black or white | Implemented; native mapped sRGB relative-luminance metric, exact deferred input, shared native/portable tests and WPT reference grammar/result checks; actual browser/device runtime pending |
| 03F5E2 | device-cmyk() uncalibrated display approximation | Implemented; modern and four-number legacy syntax, typed channels and alpha, shared sRGB display conversion and native/portable tests; calibrated profiles and printing remain separate |
| 03F5E3 | light-dark() image form | Pending / shared native image model and image paints |
| 03F5E4 | @color-profile, custom color() spaces and calibrated CMYK | Pending / profile loading, ICC mapping and color management |
| 04 | Typography and text: font shorthand/family/size/weight/style variants, font-face descriptors, exact physical face identity and Apple bundled face registration, line-height, text alignment/indent/spacing/transform/wrapping, decoration and shadows, bidi and ruby; accessible text and selection | Backlog |
| 04-Language | Canonical language registry aliases and rich inline language authoring; preserve language inheritance and matching | Backlog / typography and locale dependency |
| 04-Ruby | Independent UIKit/AppKit attributed annotation rows and hit geometry; preserve native typography, wrapping, bidi and atomic logical selection; verify real Xcode/device rendering | Backlog / Apple renderer dependency |
| 05 | Paint and surfaces: all border/outline styles, radii, images, background shorthand/layers/position/size/repeat, gradients, shadows, opacity, object fit, filters, masks and blend modes; use shared graphics, native fallbacks and theme overrides | Backlog |
| 06 | Interaction and scrolling: visibility, caret/accent, cursor, selection, pointer events, appearance, scrollbars, overflow, scroll snap/overscroll and touch policies; geometry-dependent behavior must be validated on the existing layout engine | Backlog |
| 07 | Transforms, transform-origin, transform lists, transition shorthand/lists, animations and keyframes, timing, interruption, reduced motion and scroll-driven/other advanced motion; reuse the animation module | Backlog |
| 08 | Conditional style evaluation and feature queries: media (viewport/density/theme/preferences), supports, containment; container size queries deferred until layout contracts exist | In progress |
| 08A1 | Shared media-query evaluator and conditional layer/registration traversal foundation | Implemented internally; current host size, orientation, aspect ratio, range syntax, typed initial-font and viewport lengths, optional host resolution and preferences, list/three-valued boolean evaluation; active layer order and stable source ordinals tested against Chromium. Native widget cascade not yet enabled |
| 08A2 | Native active media styles and invalidation on resize, rotation, root viewport changes, ordinary/rich/pseudo styles and active registrations | Implemented for packaged/direct native viewport queries with safe-area independence, active registration/layer order and SDL font-face selection; Apple portable tested; physical devices and remaining host features/runtime supports remain pending |
| 08A3 | Actual host preferences, display density, input and remaining media feature providers, resource-free runtime media groups / conditional imports | In progress |
| 08A3A | Native actual display density and host system color preference, independent of selected application theme | Implemented; SDL viewport scale/system theme, UIKit trait display scale/appearance and AppKit backing scale/appearance hooks; portable and native tests; physical Apple runtime unverified |
| 08A3B | Remaining actual host reduced-motion/input/media feature providers | In progress |
| 08A3B1 | Actual reduced-motion host preference and invalidation | Implemented; shared native and Apple host hooks in 08A3B1A; SDL OS providers in 08A3B1B; physical OS runtime verification pending |
| 08A3B1A | Shared native reduced-motion media cascade and UIKit/AppKit host preference hooks | Implemented; optional host snapshot, ordinary/registration/layer/font/rich/pseudo invalidation, no change on equal preference; native/Apple portable and actual Chromium tested; physical Apple runtime unverified |
| 08A3B1B | SDL actual Windows/macOS/iOS fallback/Android/Linux reduced-motion preference providers | Implemented; shared one-second main-thread sample, native Windows/Apple/Android source hooks, optional nonblocking Linux Settings portal; real GVariant decoding, headless unknown, multiwindow live sample/cascade and installed SDK verified; live platform preference changes remain unverified |
| 08A3B2 | Actual primary/any pointer and hover media features | Implemented shared evaluator and OS evidence providers; independently unknown unsupported/incomplete device facts and physical-platform verification remain explicit |
| 08A3B2A | Typed pointer/hover media conditions and live common native snapshot/cascade | Implemented; primary vs any input, mixed coarse/fine union, partial unknowns, invalid discrete grammar, ordinary/rich/generated/registration/layer/font invalidation and real Chromium reference plus fixed-viewport live touch emulation |
| 08A3B2B | Actual SDL and UIKit/AppKit input capability providers | Implemented source providers; shared SDL sampling/Linux evidence, Windows/Android, UIKit/SDL iOS, AppKit/SDL Mac; unknown facts and device SDK/runtime validation tracked explicitly |
| 08A3B2B1A | Shared SDL input snapshot sampling and Linux Wayland/X11 device evidence | Implemented; live cached multiwindow cascade, stable primary policy, synthetic ID/indirect touch filtering, Wayland seat cursor and direct touch, X11 positive direct touch only; unknown pen and incomplete hardware facts retained; native tests; physical Wayland/X11 and other OS providers pending |
| 08A3B2B1B | Windows and Android native input device providers | Implemented source hooks; Windows Raw Input/pointer digitizer inventory and conservative remote/tablet policy; Android enabled nonvirtual InputDevice source classification and touch-first policy; native classifier tests and host syntax check with real JNI headers; Windows x86/x64 and Android ABI/device builds remain unverified |
| 08A3B2B1C | Further Linux X11 precision evidence independent of synthetic master mouse | Implemented; optional local XInput2 checked XCB queries, enabled attached slave relative X/Y and button classes plus read-only Device Node property presence; master/direct-touch/disabled/floating and unbacked synthetic devices excluded, incomplete/remote/unsupported evidence stays unknown; generated system XCB ABI/accessor and parser tests; physical X11 runtime unavailable |
| 08A3B2B2 | UIKit/AppKit and SDL Apple native input providers | Implemented source providers and portable cascade tests; physical Apple SDK/device runtime pending |
| 08A3B2B2A | UIKit and SDL iOS native touch/mouse capability providers | Implemented source hooks; real phone/pad idiom touch-first, GCMouse mouse-positive evidence, foreground/scene/connection notifications and coherent UIKit snapshot, SDL shared sample, Mac-hosted iOS/Catalyst unclassified; portable classifier/live cascade tests, physical UIKit/iOS SDK builds pending |
| 08A3B2B2B | AppKit and SDL macOS pointer/touch capability providers | Implemented source hooks; physical HID transport and usage-pair metadata, explicit synthetic and touchscreen/pen alias exclusion, positive fine/hover and direct touch union, AppKit IOKit service notification/activation/display snapshot and SDL shared sampling; no device open or input routing changes; portable classifier/live cascade tests, physical Mac SDK/runtime unverified |
| 08A3B3 | Remaining standard media capability features beyond size/density/theme/reduced-motion/pointer | In progress; audit MDN/W3C interaction and accessibility preferences, forced colors/contrast/transparency, color output and other applicable host capabilities; keep unsupported or unavailable facts unknown. Container queries remain layout-dependent. |
| 08A3B3A | Typed accessibility media preferences and actual host contrast/reduced-transparency semantics | Implemented shared typed snapshot/cascade and documented Apple, Windows, Linux and Android source hooks; unavailable settings remain unknown; physical host verification pending |
| 08A3B3A1 | Shared discrete contrast and reduced-transparency media conditions | Implemented; typed independent optional contrast (no-preference/more/less/custom) and reduced transparency; boolean, strict grammar/unknown logic, native ordinary/rich/generated/registration/layer/font cascade and Apple portable snapshot tests; actual Chromium emulates all four contrast and both transparency states at fixed viewport; actual host sources tracked in A2/A3 |
| 08A3B3A2 | Apple actual contrast/reduced-transparency preference providers | Implemented source hooks; UIKit public increase-contrast/reduce-transparency notifications and app/scene activation; AppKit NSWorkspace accessibility display notifications; SDL shared one-second host sample, pure mapping and portable cascade tests; physical Apple SDK/device runtime unverified |
| 08A3B3A3 | Other native OS accessibility preference providers | Implemented source hooks; Windows SPI_GETHIGHCONTRAST and optional WinRT transparency effects, Android API34+ UiModeManager contrast, Linux asynchronous Settings portal contrast alongside motion; independent unknown facts preserved, native tests and Android JNI syntax verification; physical OS/SDK verification pending |
| 08A3B3B | Forced colors and forced-color-adjust with actual enforced palette semantics | Implemented source/portable contract for supported paint paths; Windows SDL actual provider and activation, SDL static capability, Web browser, remaining OS audit completed; physical OS and unexposed Apple native paint channels tracked separately |
| 08A3B3B1 | Forced-colors discrete renderer state, palette contrast classification, native inactive cascade and Web reference | Implemented; no native active mode exposed before used-color enforcement; actual Chromium active/inactive and opt-out checks |
| 08A3B3B2 | Native used-color enforcement, system palette, inherited forced-color-adjust and ordinary/rich/generated paint | Implemented for existing SDL and Apple source/portable paint contracts with injected palette; actual host activation and OS/device verification remain separate |
| 08A3B3B2A | Inherited forced-color-adjust grammar/cascade and typed system palette projection | Implemented; SDL/Apple ordinary and rich computed state, CSS-wide resets/variables/layers and pure palette used-color roles, explicit system roles, opt-out and alpha; SDL supports enabled after actual paint/host integration in B3B; Apple basic capability conservative |
| 08A3B3B2B | Actual SDL used-color enforcement including root, widget, rich and generated paint | Implemented for supported SDL UI paint paths with private injected palette; author opt-outs, semantic colors and actual drawing tested; global activation followed in B3A2 |
| 08A3B3B2B1 | Retain resolved system roles and ordinary SDL used fill/text paint | Implemented; ordinary CSS system-role inheritance/reset, tested private palette injection, actual display-list fills and glyphs, explicit system colors and opt-outs; Apple portable metadata tested |
| 08A3B3B2B2 | SDL borders, outline, focus, interactive widget and selection paint | Implemented; frame/focus, base controls, editor selection and popup/menu/picker paint tested with private injected palette |
| 08A3B3B2B2A | SDL frame, native focus, toggle/range/stepper indicator paint and live palette replacement | Implemented; preserve geometry, explicit semantic roles, opt-out; use actual widget display-list paint for legacy and token themes; global activation followed in B3A2 |
| 08A3B3B2B2B | SDL editor selection, popup/menu/picker and remaining direct interaction paints | Implemented; editor selection, dropdown/suggestion, menu and picker popup roles tested |
| 08A3B3B2B2B1 | SDL editor selection and dropdown/suggestion popup roles | Implemented; selected text over Highlight uses clipped HighlightText, IME underline untouched; Field/FieldText and disabled GrayText popup rows; opt-outs and actual paint tested |
| 08A3B3B2B2B2 | SDL menu/picker and remaining raw theme interaction paints | Implemented; menu canvas/highlight/disabled/border roles, inherited opt-out without author MenuBar CSS, picker Field/FieldText and selected date HighlightText; literal color swatches retained; actual display-list paint tested |
| 08A3B3B2B3 | SDL rich/generated/pseudo and root canvas paint coverage | Implemented; rich inline, supported presentation pseudos, viewport and direct opt-outs verified; host activation remains separate |
| 08A3B3B2B3A | SDL rich inline author/used color separation | Implemented; inherited opt-outs and preserve-parent-color, LinkText/MarkText and Mark backgrounds, explicit system roles, glyph paint and live palette replacement tested |
| 08A3B3B2B3B | SDL generated, marker, backdrop and root canvas paint | Implemented for existing declaration subsets; explicit system roles, generated and placeholder inheritance, backdrop alpha, opaque viewport Canvas, safe area and root opt-out tested |
| 08A3B3B2B3C | Direct pseudo-element forced-color-adjust and final SDL coverage audit | Implemented; direct opt-outs on before/after/placeholder/backdrop, inherited-only marker behavior and placeholder GrayText verified against Chromium; remaining raw SDL theme paths audited, images/swatches/custom drawing retained; no global activation |
| 08A3B3B2C | Portable Apple used-color enforcement and native-renderer integration | Implemented source/portable projection of available native paint paths; actual Apple SDK/device runtime and inaccessible OS-owned channels remain unverified |
| 08A3B3B2C1 | Apple shared ordinary author/used color and surface projection | Implemented; separate author cascade and private injected palette used ink/surface, native default absence, system roles, inherited opt-outs, alpha/currentColor and replacement tested in both portable suites |
| 08A3B3B2C2 | UIKit/AppKit used-paint integration including frame, controls, rich/pseudo, scene and interaction paths | Implemented source/portable integration of available ordinary, control, rich/generated/pseudo, scene and interaction paths; actual device validation pending |
| 08A3B3B2C2A | Shared ordinary button/field semantic used ink and surface | Implemented; inherited arbitrary vs explicit system color, disabled roles, background alpha, opt-outs and preserve-parent-color; SDL paint, Apple portable and actual Chromium control roles |
| 08A3B3B2C2B | UIKit/AppKit ordinary surfaces, frame and focus presentation | Implemented source wiring and portable contract; separate used surfaces, uniform border paint, supplemental noninteractive native focus cue, unchanged inactive author geometry; actual Apple SDK/device runtime unverified |
| 08A3B3B2C2C | UIKit/AppKit control, interaction, rich/pseudo and remaining scene paint | Implemented portable/source contract for available native control, interaction, rich/pseudo and scene channels; OS-owned paint and actual device verification pending |
| 08A3B3B2C2C1 | Apple toggle and range indicator/track roles | Implemented portable contract and source wiring for UIKit native symbols/switch tint/slider/meter/progress and spinner; AppKit native checkbox/radio tint, slider fill and meter thresholds; OS-owned switch/progress and unexposed tint channels remain pending; actual device validation pending |
| 08A3B3B2C2C2 | Apple editors, stepper, choice/suggestion and interaction palettes | Implemented portable/source interaction contract for existing editor, stepper, choice and picker channels; OS-owned channels and actual Apple-device verification remain open |
| 08A3B3B2C2C2A1 | Apple placeholder, caret and owned text-view selection paint | Implemented portable author/used contract with direct hint adjustments; UIKit native caret tint and AppKit privately owned multiline selected-text/insertion-point source wiring; actual Apple device and exact UIKit selection channels pending |
| 08A3B3B2C2C2A2 | AppKit shared single-line field editor palette ownership | Implemented source wiring and portable lifecycle contract; exact confirmed field-editor owner, per-channel restoration, reentrant end/commit guard, secure replacement/disable/disconnect cleanup; actual AppKit SDK/device runtime pending |
| 08A3B3B2C2C2B | Apple stepper, choice/suggestion and popup interaction paint | Implemented portable/source contract for dropdowns, suggestions, stepper and available native picker paint channels; OS-owned chrome remains native |
| 08A3B3B2C2C2B1 | Apple native dropdown and suggestion popup palette | Implemented portable Field/FieldText, Highlight/HighlightText, disabled GrayText and ButtonBorder; native table cell/row paint and realized-row refresh, default restoration and lazy suggestion propagation; actual Apple SDK/device runtime pending |
| 08A3B3B2C2C2B2 | Apple stepper and picker interaction colors | Implemented portable semantic button and field states, UIKit +/- state-specific paint and picker accent, AppKit numeric-field and date-field public paint, default restoration and literal swatches preserved; OS-owned AppKit stepper arrows/color panel and UIKit picker internals are not recolored directly; actual Apple SDK/device runtime pending |
| 08A3B3B2C2C3 | Apple rich text, generated/marker/backdrop and remaining scene paint | Implemented rich inline, generated/marker/backdrop and scene source projection; actual Apple SDK/device runtime pending |
| 08A3B3B2C2C3A | Apple rich inline native used colors | Implemented separate author and used rich resolvers and host plain-run ink, semantic links/marks, explicit system roles, nested opt-outs, alpha and currentColor; author metrics, link identity and ruby rows retained; actual Apple SDK/device rendering pending |
| 08A3B3B2C2C3B | Apple generated content, markers and dialog backdrop used colors | Implemented independent before/after used ink and fill, inherited marker adjustment, authored dialog backdrop and UIKit existing default scrim projection; author geometry and native fallback preserved; AppKit retains absent default scrim; actual Apple SDK/device runtime pending |
| 08A3B3B2C2C3C | Apple remaining scene and direct pseudo audit | Implemented opaque forced Canvas baseline under transparent/translucent root, hidden/no-root and safe areas, source-over once, toolbar default surface, AppKit generated rounded-box relayout uses used paint; native defaults restored on opt-out/teardown; actual Apple SDK/device runtime, OS-owned paint and unsupported mixed/non-solid/outline CSS remain pending |
| 08A3B3B3 | Actual host palette activation and native-platform verification | Implemented source contract and host audit; Windows SDL activation and static capability, no fabricated palette for other hosts; physical verification remains B3V |
| 08A3B3B3A1 | Windows contrast theme and coherent palette acquisition | Implemented Win32 source provider and portable contract: documented mode flag and eight opaque system colors, stable repeated observation, semantic aliases, actual Canvas contrast classification; incomplete/unknown/off do not supply a palette; actual Windows compilation/runtime pending; activation in A2 |
| 08A3B3B3A2 | Windows SDL host palette activation and live media/cascade invalidation | Implemented source wiring and controlled native host snapshot tests: shared sampling, complete active palette, media/used paint/registered values/rich/pseudo cascade, scheme and contrast classification, restore on off/unknown, independent test injection; actual Windows runtime pending; static capability in B3B |
| 08A3B3B3B | Remaining native host palette and static capability audit | Implemented SDL static property capability via actual SDL declaration validator even when media inactive; packaged imports/runtime Head and scoped Style; Chromium grammar and live conditions; Apple basic conservative; audited public Apple/Android/Linux contrast/theme APIs without inferring a forced palette |
| 08A3B3B3V | Physical native host verification | Pending actual Windows SDK/device contrast-theme activation and restoration; Apple native SDK/device paint and OS-owned channels; verify other host contrast preferences independently |
| 08A3B3C | Remaining standard output/environment media features | In progress; typed color-depth queries and native/portable cascade implemented; actual providers, gamut/dynamic-range, display mode, update and other features remain |
| 08A3B3C1A | Color, monochrome and color-index typed integer media conditions and live cascade | Implemented grammar, boolean/range/negative comparisons, math integer rounding, separately unknown/zero facts, native and Apple portable output snapshot invalidation; actual browser comparison; physical host providers pending |
| 08A3B3C1B | Actual per-display color-depth, monochrome and indexed-output facts | Source implementation/audit complete: Windows SDL and macOS AppKit/SDL actual source providers; Linux/Android/iOS unsupported depth facts remain unknown; physical native verification and future public API availability remain open |
| 08A3B3C1B1 | Windows SDL output acquisition and per-window sampling | Implemented source and portable contract: exact HWND/monitor, periodic and monitor-change refresh, DXGI active RGB wire depth with GDI palette status, known zero vs unavailable, no primary fallback or texture-format inference; actual Windows SDK/hardware verification pending |
| 08A3B3C1B2 | Apple desktop output capability source | Implemented source and portable contract: actual NSWindow.screen and NSScreen depth, known direct RGB/gray per-component sample precision; unknown or unsupported depth remains unknown; SDL Cocoa per-window sampling and AppKit display-change/configuration refresh; no primary-screen fallback, indexed count inference or physical panel claim; actual macOS SDK/hardware verification pending |
| 08A3B3C1B3 | Linux, Android and iOS output capability audit/providers | Source audit complete: X11 visuals/Wayland buffers/DRM max bpc do not prove current monitor depth; Android fixed RGBA_8888 getter and UIKit traits/render formats do not report depth/palette. Actual public provider unavailable on these hosts; SDL clears and UIKit leaves facts unknown. Dummy and portable unknown tests; hardware/public API verification remains separate. |
| 08A3B3C1V | Actual native output-depth platform verification and missing public evidence | Pending; verify Windows/macOS providers on hardware, revisit Linux/Android/iOS only with trustworthy documented per-output evidence; unsupported facts are not complete parity |
| 08A3B3C2 | Color gamut and dynamic range | Source providers, typed graphics/video conditions and video audit implemented; actual physical verification (C2H) and native playback integration (C2V1) remain |
| 08A3B3C2A | Typed `color-gamut` and `dynamic-range` conditions and live cascade | Implemented; effective renderer/output intersection, cumulative sRGB/P3/Rec.2020 and standard/HDR thresholds, unknown and conflicting evidence, strict discrete syntax, conditional cascade in SDL/Apple portable; Chromium reference |
| 08A3B3C2B | Actual renderer and display capabilities | Source implementation/audit complete; native authored CSS renderer ceiling and actual visual output providers; unsupported gamut/HDR facts stay unknown, physical validation separate |
| 08A3B3C2B1 | Native authored CSS renderer capability ceiling | Implemented; Cairo RGB24/SDL XRGB8888 upload and AppKit/UIKit color projection use mapped byte sRGB; stable host renderer facts independently rule out P3/Rec.2020/HDR, standalone contexts and unknown display facts remain unknown; controlled wide/HDR display tests |
| 08A3B3C2B2 | Actual display color gamut and standard-range providers | Source implementation/audit complete; actual Apple screen gamut and native visual standard-range evidence; physical platform validation separate |
| 08A3B3C2B2A | AppKit/UIKit actual screen gamut and standard range | Implemented; native and SDL Apple actual window screen, public gamut facts independent of depth, missing display remains unknown, no HDR or Rec.2020 inference; portable classification and cascade tested; actual SDK/device pending |
| 08A3B3C2B2B | Windows/Linux/Android actual display evidence | Implemented source and tested contract: exact Windows window monitor, SDL X11 window intersection and Wayland compositor output event, Android Activity WindowManager valid associated display; standard range only, unknown gamut/HDR/depth facts preserved; actual device validation pending |
| 08A3B3C2H | Physical display gamut and range verification | Pending; verify native providers on actual Windows, macOS, Linux, Android and iOS systems; revisit unsupported specific gamut evidence only with reliable public APIs |
| 08A3B3C2V | Video-plane color gamut and dynamic range | Typed evaluator and live native/portable cascade implemented; explicit shared/independent topology follows MQ5, unverified video remains unknown. Native playback pipeline not present; Web delegates actual queries to browser (headless Chromium reference reported both unknown); native provider deferred. |
| 08A3B3C2V1 | Native video presentation providers | Pending until actual native media playback is implemented; verify real shared or independent planes, no invented video decoder or inference from graphics only |
| 08A3B3C3 | Applied display-mode media conditions | In progress; typed strict discrete evaluation and native/portable cascade implemented; desktop SDL, Apple and Android source providers implemented/audited; physical verification and unconfirmed mobile fullscreen evidence remain |
| 08A3B3C3A | Typed display-mode conditions and live cascade | Implemented; MQ5 modes and separately identified Manifest Incubations extensions; exclusive current mode, unknown distinct from mismatch; native/portable fixed-viewport registered and generated style updates; Chromium reference |
| 08A3B3C3B | Actual host presentation providers | Source implementation/audit complete for desktop SDL, Apple and Android; physical platform checks and unconfirmed mobile fullscreen evidence remain |
| 08A3B3C3B1 | Desktop SDL applied presentation | Implemented source and tested contract: Windows/Cocoa/X11/Wayland actual SDL window identity and visible native window/surface/toplevel, applied fullscreen flag distinct from maximized/borderless, live events and frame refresh; hidden/minimized/external/popup/headless unknown. Mobile SDL flags and stale native surface properties are not reliable presentation evidence; Apple native scene source handled in B2A, Android activity/surface B2B. |
| 08A3B3C3B2 | Native AppKit/UIKit and mobile SDL presentation | Source implementation/audit complete for AppKit, native UIKit, SDL UIKit and Android activity/surface; confirmed mobile fullscreen evidence remains unavailable and physical checks pending. |
| 08A3B3C3B2A | Native AppKit and UIKit/SDL UIKit applied presentation | Implemented source and portable contract: actual attached visible AppKit NSWindow and applied fullscreen style, miniaturized/hidden unknown; attached visible UIKit root-controller window in its own foreground scene is standalone, detached/hidden/background unknown; SDL UIKit fullscreen/borderless style request unclassified. Exact window/scene notifications, fixed-viewport registry/generated cascade and SDL frame refresh; actual Xcode/device verification pending. |
| 08A3B3C3B2B | Android native activity/window presentation | Implemented source and tested contract: UI-thread started Activity, exact attached/aggregated-visible SDL surface and decor, valid created/ready Surface; volatile generation/mode snapshot and current JNI Activity/native window identity; actual PiP observation, standalone shell, ambiguous fullscreen/borderless request unknown. Clear before surface destruction/detach/stop; no View calls on render thread. Official API35 Java compile, pure JVM lifecycle and host JNI syntax; physical runtime pending. |
| 08A3B3C3H | Physical display-mode verification | Pending actual desktop and mobile runtime fullscreen/standalone transitions; headless and controlled source contracts do not prove physical OS behavior. |
| 08A3B3C4 | Display update media conditions | In progress; typed discrete evaluation and native/portable live cascade implemented; platform source audit complete, actual native capability evidence and physical verification remain |
| 08A3B3C4A | Typed update conditions and live cascade | Implemented; exclusive none/slow/fast and boolean false for none, unknown distinct from known mismatch even under negation; independent of viewport/media type/reduced motion; fixed-viewport registered and generated styles, Chromium screen/print reference |
| 08A3B3C4B | Actual presentation update capability source audit | Source audit complete; SDL Cairo image/surface updates and Apple native view invalidation establish dynamic renderer paths, not verified presentation speed. Windows DEVMODE/DXGI, Cocoa CGDisplayMode/CVDisplayLink, UIKit/Android maximum/nominal refresh, XRandR, Wayland and DRM timing are modes/limits, not smooth content update measurements. No native static print pipeline identified. Automatic native snapshot stays unknown; explicit verified Context/portable lookup retained. SDL dummy and Apple portable no-provider tests; Web actual screen/print behavior verified. |
| 08A3B3C4H | Native update provider evidence and physical verification | Pending reliable renderer/output evidence for none/slow/fast on real native presentation, including actual slow/e-ink devices and static output if added; do not infer speed from nominal Hz or reduced motion. |
| 08A3B3C5 | Block and inline overflow media conditions | In progress; typed evaluation and native/portable live cascade implemented; SDL and Apple source providers implemented; native Apple SDK/device and physical platform verification remain. |
| 08A3B3C5A | Typed overflow-block and overflow-inline conditions | Implemented; block none/scroll/paged, inline none/scroll only, strict discrete grammar, boolean false for none, independent unknown axes; fixed-viewport registry/generated cascade; Chromium screen/print and authored root overflow independence. Host facts describe initial containing block affordances, never current content or authored overflow. |
| 08A3B3C5B | Actual native host overflow affordance providers | Implemented source and tested contract: SDL WindowUiHost supports both root scroll axes (including software/mobile paths); root overflow still opt-in, hidden scrollers and content size do not affect media. AppKit exact attached root NSScrollView/document, clip-width layout and explicit x-offset reset give block scroll/inline none; UIKit exact attached controller/splash app host uses direct safe-area constraints, no root scroller, block none/inline none. Unknown for unmatched Apple host/embedding; nested scrolling is unrelated. Native layout currently has horizontal writing only (RTL changes inline direction, not axes); no native print pipeline. Physical Apple/Android/desktop runtime checks pending. |
| 08A3B3C5H | Native overflow provider physical verification | Pending actual AppKit/UIKit SDK and device/desktop runtime verification; SDL software-window scroll behavior verified. Revisit axis mapping if vertical writing or a native root pagination pipeline is implemented. |
| 08A3B3C6 | Inverted-colors media conditions | In progress; evaluator, live cascade, mobile source providers and desktop source audit implemented; physical runtime and desktop evidence pending. |
| 08A3B3C6A | Typed inverted-colors conditions | Implemented; strict discrete none/inverted, boolean false for none, independently unknown under negation; full non-content-aware output inversion only, independent of dark mode and forced colors. Explicit Context snapshot and portable Apple lookup recascade ordinary, registered and generated styles at fixed viewport. Chromium comparisons use measured browser state (unknown across observed profiles). [Media Queries 5 §6.6](https://www.w3.org/TR/mediaqueries-5/#inverted-colors). |
| 08A3B3C6B | Actual host inversion evidence | Source providers and audit complete. UIKit/SDL iOS: documented [Classic Invert getter](https://developer.apple.com/documentation/uikit/uiaccessibility/isinvertcolorsenabled), actual foreground attached primary phone/pad scene, status notification and current viewport refresh; no Mac-hosted/secondary screen inference. Android: [public secure inversion setting](https://developer.android.com/reference/android/provider/Settings.Secure#ACCESSIBILITY_DISPLAY_INVERSION_ENABLED) ([full display behavior](https://support.google.com/accessibility/android/answer/6151800)), strict 0/1/unknown read-only content and display observation on UI thread, valid current primary attached surface and lifecycle, volatile generation snapshot and checked JNI read; no off-thread View operations. macOS generic [NSWorkspace invert flag](https://developer.apple.com/documentation/appkit/nsworkspace/accessibilitydisplayshouldinvertcolors) cannot distinguish Smart/Classic or per-output state; Windows Chromium ColorFiltering registry observation not stable Microsoft API, [Magnification API](https://learn.microsoft.com/en-us/windows/win32/winauto/magapi/entry-magapi-sdk) is magnifier-only and lacks WOW64, high contrast/UISettings palette not output inversion; [Linux Settings portal](https://flatpak.github.io/xdg-desktop-portal/docs/doc-org.freedesktop.portal.Settings.html) has no standardized inversion evidence. Desktop, external and detached hosts stay unknown; no OS settings mutated. |
| 08A3B3C6H | Full inversion physical verification and missing desktop evidence | Pending actual iOS SDK/device and Android NDK/device Classic/full inversion toggles, primary versus secondary display behavior; verified public full inversion provider evidence on macOS, Windows x86/x64 and Linux pending. Do not equate Smart Invert, inverted grayscale or arbitrary compositor transforms with full inversion. |
| 08A3B3C7 | Environment-blending media conditions | In progress; typed evaluation, native/portable live cascade and source audit implemented; reliable actual host output-medium evidence pending. |
| 08A3B3C7A | Typed environment-blending conditions | Implemented; strict discrete opaque/additive/subtractive, all known values true in boolean context, unknown independently nonmatching under negation. Host fact denotes the actual physical display medium: conventional opaque, optical additive (black transparent), subtractive (white transparent); never authored opacity, transparent background, material, color blend or offscreen buffer. Explicit Context snapshot and portable Apple lookup recascade ordinary, registered and generated styles at fixed viewport. [Media Queries 5](https://www.w3.org/TR/mediaqueries-5/#environment-blending). |
| 08A3B3C7B | Actual output technology source audit | Audited current targets; no reliable automatic physical medium provider. SDL Cairo RGB24 paints an opaque image and uploads XRGB8888 to an SDL window surface, but that is a renderer/compositor input, not evidence of physical optics. Windows [DISPLAYCONFIG_VIDEO_OUTPUT_TECHNOLOGY](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/ne-wingdi-displayconfig_video_output_technology) describes connectors (including embedded links); DXGI color space/depth concerns the signal. macOS [Quartz Display Services](https://developer.apple.com/documentation/coregraphics/quartz-display-services) identifies displays/modes and built-in status, not optical mixing; AppKit window opacity/material is compositing. UIKit [UIScreen](https://developer.apple.com/documentation/uikit/uiscreen) reports associated screen bounds, brightness, reference mode and traits, and expressly cautions against screen assumptions in compatible visionOS apps. Android [Display](https://developer.android.com/reference/android/view/Display) flags/modes/HDR and [DisplayManager](https://developer.android.com/reference/android/hardware/display/DisplayManager) virtual/external displays do not specify physical blending. Linux [Wayland output geometry](https://wayland.freedesktop.org/docs/html/apa.html#protocol-spec-wl_output) and [DRM/KMS](https://docs.kernel.org/gpu/drm-kms.html) modes/connectors/EDID do not establish optical properties; XRandR output/visual metadata likewise describes raster output. No native XR presentation pipeline or native print output identified in repository. [OpenXR environment blend modes](https://registry.khronos.org/OpenXR/specs/1.1/man/html/XrEnvironmentBlendMode.html) describe supported and actual submitted frame mode; alpha blend is not CSS subtractive; no XR dependency or renderer added. Automatic native mode stays unknown; explicit Context/Apple lookup retains verified caller-supplied values across rendering, resizing and author paint. SDL dummy and Apple portable no-provider tests pass. |
| 08A3B3C7H | Actual physical display-medium evidence | Pending reliable provider tied to the actual presentation (including conventional opaque or real optical additive/subtractive output), SDK/device verification and future XR/print presentation if implemented. No claim inferred from existing software output. |
| 08A3B3C8 | Navigation-control media conditions | In progress; typed evaluation, native/portable live cascade and shell source audit complete; reliable actual host control evidence pending. |
| 08A3B3C8A | Typed nav-controls conditions | Implemented; strict discrete none/back, boolean false for none, unknown independently nonmatching under negation. A discoverable UA-provided Back control counts regardless of enabled state or history; application-authored controls, navigation stack and Back events alone are not evidence. Explicit Context snapshot and portable Apple lookup recascade ordinary, registered and generated styles at fixed viewport. [Media Queries 5](https://www.w3.org/TR/mediaqueries-5/#nav-controls). |
| 08A3B3C8B | Actual native shell control source audit | Audited current targets. Android LadybyteActivity forwards legacy Back and API 33+ committed gestures through the SDL Back key pair; [OnBackInvokedDispatcher](https://developer.android.com/reference/android/window/OnBackInvokedDispatcher) registers delivery, not proof of a discoverable control. [WindowInsets.Type](https://developer.android.com/reference/android/view/WindowInsets.Type) describes bar/gesture/tappable areas, not the identity of a Back control; bars can be hidden or a taskbar, gesture insets can represent multiple actions, [KeyCharacterMap](https://developer.android.com/reference/android/view/KeyCharacterMap) key capability does not establish a labeled/discoverable system control or its routing to this window. No private navigation-mode setting or heuristic used. UIKit owns a direct LBController, not a UINavigationController; [UIKit navigation-controller Back](https://developer.apple.com/documentation/uikit/uinavigationcontroller) belongs to its app navigation hierarchy, not separately supplied Ladybyte chrome. AppKit creates a titled/resizable window with standard close/minimize/zoom and Quit; [NSWindow](https://developer.apple.com/documentation/appkit/nswindow) window actions do not navigate application history. SDL desktop creates ordinary decorated or borderless windows; [Win32 window styles](https://learn.microsoft.com/en-us/windows/win32/winmsg/window-styles), X11 window-manager decorations and [Wayland xdg-shell](https://wayland.app/protocols/xdg-shell) window actions do not expose a history Back control or establish absence of other discoverable host affordances. Ladybyte authored navigation regions, modal dismissal and cancellable Back events do not prove host UI. Automatic facts remain unknown; explicit verified None/Back unchanged across render/resize, history entry/exit and authored button; native SDL and Apple portable regressions added. No Back behavior or platform UI changed. |
| 08A3B3C8H | Reliable navigation affordance evidence and physical verification | Pending verified discoverable UA/system Back or definite absence in the actual active presentation and physical device checks, including Android button/gesture/immersive and external window modes, Apple and desktop embedding. Explicit host facts supported; do not infer from event delivery, history or window close. |
| 08A3B3C9 | Document scripting media conditions | Implemented for the owned native and browser document pipelines; explicit embedded host facts supported, Apple SDK/device smoke verification remains pending. |
| 08A3B3C9A | Typed scripting conditions | Implemented; strict none/initial-only/enabled, boolean false for none, independent unknown under negation. Actual current document script availability over the document lifetime, not compiled LBX C++ application logic, event handlers, WASM or CSS. Explicit Context snapshot and portable Apple lookup recascade ordinary, registered and generated styles at fixed viewport. Chromium observes actual enabled/disabled/re-enabled CSS through a static test document with DevTools script execution disabled before navigation, no page-side script required to read computed CSS. No script element or engine added. [Media Queries 5](https://www.w3.org/TR/mediaqueries-5/#scripting). |
| 08A3B3C9B | Native owned-pipeline document script evidence | Implemented; SDL desktop and mobile WindowUiHost renders native C++ controls with Cairo/SDL, and UIKit/AppKit bridges mount native retained descriptions through their own StyleTree. LBX compiles expressions and callbacks to C++; no document scripting executes at initial load or later in these pipelines. Set known none when constructing the actual owned host, not a platform or display heuristic. Bare Context/StyleTree stays unknown, explicit verified host snapshot or lookup may override/clear it. Real SDL software window tests exercise bound C++ state, click callbacks, rendering, resize and override retention; Apple portable tests exercise the exact owned capability, generated styles and lookup removal. No script engine, JS element or change to application interactivity. Actual Apple SDK and mobile runtime smoke verification remains pending. |
| 08A3B3C10 | Viewport segment media conditions | In progress; typed evaluation, live cascade and native topology source audit implemented; trustworthy native topology provider and physical verification pending. |
| 08A3B3C10A | Typed horizontal/vertical viewport-segments conditions | Implemented; independent optional physical-axis logical segment counts; zero/unverified remains unknown, strict integer range and calculated values, boolean and negative-range semantics, min/max and chained comparison grammar. [Media Queries 5 sections 4.7/4.8](https://www.w3.org/TR/mediaqueries-5/#horizontal-viewport-segments). Context and portable Apple lookup refresh registered and generated CSS at fixed viewport; no automatic folding heuristic. Chromium tests measure actual one-by-one baseline and DevTools emulated vertical/horizontal hardware divider (two-by-one/one-by-two) and restore baseline; actual packaged CSS and native comparison pass. Current Chromium does not match legacy min-/max- segment prefixes even with known counts; the native evaluator follows MQ5 range grammar; use modern comparison operators (e.g. `(horizontal-viewport-segments >= 2)`) for portable author CSS. Actual native topology and segment geometry environment values are separate follow-ups. |
| 08A3B3C10B | Native viewport-segment topology evidence | Source audit complete; no reliable automatic provider in the currently owned native host APIs. SDL WindowUiHost samples window, pixel and scale geometry and [SDL_GetWindowSafeArea](https://wiki.libsdl.org/SDL3/SDL_GetWindowSafeArea), which provides an unobscured interactive rectangle; [SDL_GetDisplayForWindow](https://wiki.libsdl.org/SDL3/SDL_GetDisplayForWindow) identifies the display containing the window center, not its logical divisions. Android generated SafeSurface consumes stable bars, [DisplayCutout](https://developer.android.com/reference/android/view/DisplayCutout) and gesture insets; [WindowMetrics](https://developer.android.com/reference/android/view/WindowMetrics) gives bounds and insets; hinge-angle sensors measure posture, not a separating feature in this window. Android's documented [WindowManager FoldingFeature](https://developer.android.com/reference/androidx/window/layout/FoldingFeature) provides actual window-coordinate bounds and separation status via WindowLayoutInfo, but the AndroidX library is not currently a dependency. Do not guess a hinge from a cutout or posture or call hidden vendor APIs. Win32 [MonitorFromWindow](https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-monitorfromwindow) and monitor rectangles do not describe physical dividers; UWP [DisplayRegion](https://learn.microsoft.com/en-us/windows/uwp/api/windows.ui.windowmanagement.displayregion) also represents logical display areas/work areas and is not used by this SDL HWND backend. AppKit [NSWindow.screen](https://developer.apple.com/documentation/appkit/nswindow/screen) is the screen containing most of a window, and [safeAreaInsets](https://developer.apple.com/documentation/appkit/nsview/safeareainsets) represents unobscured edges; UIKit [UIWindowScene](https://developer.apple.com/documentation/uikit/uiwindowscene) has associated screen and geometry, and [UIView.safeAreaInsets](https://developer.apple.com/documentation/uikit/uiview/safeareainsets) describes edges obscured by ancestors/bars. Linux SDL X11 [RandR](https://www.x.org/releases/current/doc/randrproto/randrproto.txt) outputs and Wayland [wl_output](https://wayland.freedesktop.org/docs/html/apa.html#protocol-spec-wl_output) geometry/surface enter/leave identify output topology, not full-span hardware separators inside the application viewport. No inferred 1×1 or split from ordinary window size, safe area, authored two-pane UI or number of displays. Explicit verified per-axis Context/Apple snapshots still work and clear to unknown; SDL real dummy-window resize/event route, supplied safe area and both Apple portable tests verify no invented segments. No dependency or OS API changes. |
| 08A3B3C10H | Actual native viewport-segment provider and physical verification | Pending a supported window-specific source (e.g. optional authorized AndroidX WindowManager integration, verified attached surface bounds, complete separating feature geometry and lifecycle invalidation); independent counts remain unknown otherwise. Actual Android foldable/device, Xcode and desktop runtime checks pending. |
| 08A3B3C10G | Viewport-segment environment coordinates | Pending explicit verified segment rectangles in viewport CSS pixel coordinates and indexed env(viewport-segment-width/height/top/right/bottom/left ...) resolution; cannot infer geometry from counts alone. |
| 08A3B3C11 | Display type and console-grid media conditions | In progress; typed evaluation, live cascade and native fixed bitmap presentation implemented; actual scan mode sources and verification remain pending. |
| 08A3B3C11A | Typed grid and scan media conditions | Implemented; [Media Queries 5 scan and grid](https://www.w3.org/TR/mediaqueries-5/#scan) discrete conditions. Grid describes fixed character-cell versus bitmap output, not CSS Grid layout; strict mq-boolean syntactic integer 0/1 including signed zero and CSS integer calculations, invalid min/max/range and unknown under negation. Scan accepts only interlace/progressive; an explicitly established not-applicable output is false for both and boolean query, distinct from unverified; not-applicable is not an author CSS keyword. Separate host facts recascade registered/generated styles without resize, Apple portable equivalent. Actual Chromium profiles and real screen/print CSS match bitmap 0 and known nonmatching scan; comparison tracks Chromium accepting decimal/exponent integral grid literals outside standard integer grammar. Prefer plain 0/1 in portable CSS. No native automatic scan or console type inference yet. |
| 08A3B3C11B | Native owned bitmap presentation and scan source audit | Implemented; current SDL WindowUiHost paints spatially positioned glyphs and graphics via Cairo RGB24 and SDL XRGB8888 surface, and AppKit/UIKit own native widget views with individually sized glyphs and arbitrary coordinates. Their owned presentation is not a fixed character-cell terminal, so initialize grid:0 once via the shared nativeBitmapDisplayCharacteristics helper. No default for an arbitrary embedded Context/StyleTree; explicit verified caller snapshots replace/clear the fact and survive render/resize. Scan stays independently unknown: public SDL_DisplayMode exposes format, dimensions, pixel density and refresh, not scan ordering; SDL Windows/X11/Cocoa internal mode data is not a public host API. Windows [DISPLAYCONFIG_SCANLINE_ORDERING](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/ne-wingdi-displayconfig_scanline_ordering) and [active path target information](https://learn.microsoft.com/en-us/windows/desktop/api/wingdi/ns-wingdi-displayconfig_path_target_info) provide actual output image ordering if an unambiguous active target can be associated with the current HWND; DEVMODE current settings are a candidate requiring validated flags and clone handling. macOS [CGDisplayModeGetIOFlags](https://developer.apple.com/documentation/coregraphics/cgdisplaymode/ioflags) and [interlace mode flag](https://developer.apple.com/documentation/coregraphics/kcgdisplaymodeisinterlaced) are candidate current-mode evidence, not proof from refresh rate. X11 [RandR](https://www.x.org/releases/current/doc/randrproto/randrproto.txt) mode flags and actual CRTC mapping can provide interlace timing; Wayland wl_output mode events do not convey scan ordering. UIKit current scene screen modes and Android [Display.Mode](https://developer.android.com/reference/android/view/Display.Mode) expose dimensions and refresh, not scan ordering. Neither raster painting nor display-link cadence proves physical scan; distinguish confirmed active output ordering from panel internals and unverified/ambiguous or unsupported outputs; further native acquisition is separate. SDL actual dummy event resize/render and independently verified explicit override, both Apple portable owned capability and lookup lifecycle tests pass. |
| 08A3B3C11C | Native actual scan ordering provider | In progress; Windows, macOS and Linux X11 current-mode sources implemented with portable/wire regressions; physical verification and unsupported host providers remain pending. Keep scan unknown for untrusted, unavailable or ambiguous modes; no default from display age or refresh. |
| 08A3B3C11C1 | Windows active output scan ordering | Implemented; visible non-minimized HWND maps to the actual monitor (no primary fallback), monitor GDI name matches [DISPLAYCONFIG_SOURCE_DEVICE_NAME](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/ns-wingdi-displayconfig_source_device_name) in [QueryDisplayConfig QDC_ONLY_ACTIVE_PATHS](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-querydisplayconfig), with virtual-mode-aware index handling where available, bounded buffer retries and validated source/target mode identities. Confirm all active targets of the source; reject removed, forced, indirect/virtual/wireless, remote, missing, unsupported or disagreeing paths, malformed target modes, unknown scan values, duplicates and inconsistent snapshots. Prefer actual target [video signal ordering](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/ns-wingdi-displayconfig_video_signal_info) to path ordering when present, require agreement if both known. Double sample exact path/adapter/target/active mode signature and monitor identity around palette/color acquisition. Report active progressive or interlaced ordering, not a claim about panel deinterlacing internals. Output scan independent of bitmap grid; explicit host scan overrides take precedence, clear restores the automatic fact; unknown on removal. Existing per-window sampler refreshes on output identity/change and periodic check; global SDL DisplayEvent invalidates snapshots on actual mode/topology events (including same-monitor changes), hidden/minimized refresh. Native pure classification, sampler lifecycle, actual SDL dummy display event and Apple portable explicit/automatic cascade tests pass; Windows SDK/x86/x64 hardware build/runtime not verified on this Linux host. |
| 08A3B3C11C2 | macOS and Linux current output scan mode | Source implementation and evidence audit complete; macOS and X11 providers verified by portable/checked wire regressions; real display verification remains pending. Wayland and mobile public APIs do not supply scan ordering. |
| 08A3B3C11C2A | macOS Quartz current scan mode | Implemented source and portable verification; both AppKit and SDL Cocoa use the exact current NSWindow screen display ID, never the primary fallback. Sample [CGDisplayCopyDisplayMode](https://developer.apple.com/documentation/coregraphics/cgdisplaycopydisplaymode(_:)) and [IOKit mode flags](https://developer.apple.com/documentation/coregraphics/cgdisplaymode/ioflags) only while visible, non-minimized, online, active, awake and outside mirror sets. Require a valid usable current mode with nonzero logical/pixel dimensions, and reject changing screen identity, mode ID, flags, dimensions or refresh between samples around depth/gamut acquisition. Report interlaced if the documented interlaced flag is set, progressive otherwise for validated mode; never infer from refresh itself, panel technology or rendering surface. Independent depth/gamut facts are preserved when scan is unknown; explicit scan overrides retain precedence. Existing AppKit screen/window notifications and SDL per-window/topology refresh maintain live updates. Portable regressions cover stable, absent, changed, invalid and ambiguous evidence; actual macOS SDK/hardware build and runtime remain pending. |
| 08A3B3C11C2B | Linux current output scan mode | Implemented; optional dynamically resolved libxcb-randr on actual local SDL X11 connection only, checked XCB replies, no event ownership/version changes, primary fallback or new library dependency. Require advertised RandR extension, viewable InputOutput window, actual root and translated client rectangle contained in exactly one active CRTC whose geometry equals SDL's current associated display bounds. Validate bounded [RandR resource, CRTC, output and mode fields](https://www.x.org/releases/current/doc/randrproto/randrproto.txt), unique IDs, current mode timing and rotated dimensions; reject overlapping, cloned, panning, transformed, missing, disconnected and ambiguous outputs. Require complete checksummed EDID connector evidence (not a physical panel guarantee or a scan source); never infer from EDID preference, names, refresh or pixel format. Two coherent snapshots compare window/root, timestamps, CRTC/output/mode identity and flags; report actual active RR_Interlace bit or progressive when clear. Public Wayland mode events and iOS/Android mode APIs lack ordering, so do not infer it; remote/virtual/no-EDID outputs remain unknown absent verified evidence. Independent visual range and explicit scan override priority retained; existing topology events/periodic sampler refresh. Wire offsets verified against installed X11/XCB headers, synthetic valid/invalid packet, mode, association and actual dynamic symbol tests pass; real X server/display and device validation pending. |
| 08A3B3C11D | Physical scan-ordering verification and remaining hosts | Pending real Windows x86/x64, macOS and X11 outputs including mode changes and mirrored/remote/unavailable cases; Wayland/UIKit/Android remain unknown unless a documented trustworthy current-mode provider is available. |
| 08A3B3C12 | Reduced-data media preference | Pending standardized prefers-reduced-data evaluator and native preference evidence audit; no inference from network speed, metering or application setting alone. |
| 08A3B3C13 | Custom media definitions | Pending standard @custom-media parsing, alias resolution/cycle rejection and conditional cascade integration; assess browser support. |
| 08A3C | Resource-free runtime media groups and conditional package imports | Implemented for packaged imports and runtime media groups; runtime supports tracked in 08B3 |
| 08A3C1 | Resource-free runtime Head and component-scoped media groups | Implemented; shared responsive selection, nested selector projection and conditional global registrations, safe resource policy; scoped layer/registration definitions remain prohibited |
| 08A3C2 | Conditional package import media/supports and layer semantics | Implemented; see 08A3C2A/B |
| 08A3C2A | Packaged media-conditioned imports with optional named/anonymous layer | Implemented; conditional outer layer order and registered/face metadata, source origins, resize/rotation activation and real Chromium packaged projection; runtime imports remain prohibited |
| 08A3C2B | supports() import conditions | Implemented; native static feature selection before child access, combined media/layers and original resource origins, packaged Web conditional wrapper and syntax-only query URLs; selector query projection tracked in 08B3 |
| 08B | Native @supports declaration/selector feature queries and conditional groups | Implemented for shared native capabilities and packaged/resource-free runtime Web projection; see 08B1–08B3 |
| 08B1 | Shared condition grammar and declaration/selector capability predicates | Implemented internally; bounded boolean/general-enclosed evaluation, specified values and single selector grammar; fixture compared to actual Chromium, native renderer capability activation implemented in 08B2 |
| 08B2 | Actual supported native declaration/selector capabilities, active conditional layer/registration/font candidates and style cascade | Implemented for packaged and direct native styles; runtime feature groups implemented in 08B3; package supports() imports implemented in 08A3C2B |
| 08B2A | Native specified-value and strict selector capability predicates | Implemented internally; native SDL grammar and Apple basic style grammar (including contextual lengths and unresolved valid substitutions), explicit unsupported values, strict nested selector support, no loading or computed-value dependencies; conditional cascade activation implemented in 08B2B |
| 08B2B | Active conditional groups, layer/registration/font candidates and native cascade | Implemented for packaged/direct native styles; static support selections reused across dynamic media, false groups skip resource and style validation and do not establish layer order, stable leaf ordinals and active registration/font candidates; Apple portable, fresh SDK FeatureLab and actual Chromium packaged style reference tested |
| 08B3 | Resource-free runtime feature-query groups and browser projection | Implemented; declaration and strict selector feature conditions in packaged/import and resource-free runtime Head/component styles |
| 08B3A | Resource-free runtime Head and component feature groups | Implemented; active global registrations/layers, nested media and scoped boundaries, native selector capability predicates and actual browser declaration queries; strict runtime resource policy preserved |
| 08B3B | Browser selector-query projection for packaged/import and runtime feature conditions | Implemented; packaged/import and runtime feature selector projection |
| 08B3B1 | Packaged selector-query projection and supports() imports | Implemented; strict authored widget/inline grammar, functional/structural lists, semantic state and Body projection, scoped/package imports; actual Chromium tested |
| 08B3B2 | Runtime Head/component selector-query projection | Implemented; strict original selector validation before CSSOM, existing semantic widget projection, active conditional scope/nesting/layers; resource policy checked before false branch skipping; actual Chromium tested |
| 08C | Container query style/size and containment semantics | Pending shared layout contracts |
| 09 | Generated content, marker and counter styles, list images and positions; semantic and accessibility projection | Backlog |
| 10 | Box sizing, intrinsic/min/max/aspect sizes, physical and logical margins/padding/insets, normal flow/display/position/z-index and box alignment; finish layout-independent properties first | **Deferred: layout** |
| 11 | Flexbox: flow/direction/justify/align/grow/shrink/basis/gap/wrap, min/max/auto sizing, order and RTL; grid-independent algorithm tests | **Deferred: layout** |
| 12 | Grid: track sizing/repeat/minmax, areas, item placement, auto flow, spans/subgrid, alignment and RTL | **Deferred: layout** |
| 13 | Remaining layout: table sizing/collapse and column combinator, multicol, fragmentation, writing modes, float/shape and anchors | **Deferred: layout** |
| 14 | SVG/MathML styling, print/paged/speech and specialized document/media/runtime states; implement after the relevant Ladybyte content model, with an explicit scope decision | Backlog / dependency |
| 14-Forms | Actual native and browser autofill provenance, system picker lifecycle, extra constraint models (choice, radio, file, date and numeric controls); explicit interaction/reset state | Backlog / host dependency |
| 14-Print | Real paginated document/print host, @page :first/:left/:right/:blank selectors and page-rule rendering | Backlog / host dependency |
| 14-Media | Real playback/timeline and cue identity (including :current/:past/:future); media and WebVTT state selectors and pseudo-elements | Backlog / host dependency |
| 15 | Experimental, nonstandard, vendor-prefixed and obsolete compatibility entries; evaluate standards relevance and portable equivalents (including standardized prefixed compatibility names) individually | Scope decision |

Layout-related property names remain in the inventory rather than being
marked supported merely because a parser accepts them. Finish the
independent CSS foundations before introducing Flexbox and Grid. Browser
document/history/Shadow DOM, media playback, print and SVG-specific
features require the corresponding Ladybyte host or content model;
avoid silently emulating a feature with no equivalent native semantics.

## Stage 03 cross-platform acceptance target

The same authored declarations (whether global, scoped, inline or loaded
from several files) should resolve consistently across SDL, AppKit, UIKit
and the browser. The following is the combined 03B/03C target fixture. The font-relative
parts are implemented in 03B, ordinary definite percentage dimensions in 03C1, and percentage spacing in 03C2:

```css
:root { font-size: 16px; }
.card {
  width: 75%;
  padding: 1rem;
  font-size: 1.25em;
  gap: 0.5em;
}
.card > Label { font-size: 80%; }
```

With a 400px definite containing-block width and a 16px inherited font,
the card's authored width is 300 logical px, its padding is 16px on each
side, its font is 20px and its gap is 10px. Its label font is 16px.
The exact outer box depends on the specified box-sizing model; box-sizing
and other deferred layout algorithms must be tracked separately. Recompute
when the root/parent font, containing block, or applicable cascade changes.
No platform-specific duplicate class rules or silent pixel fallbacks.
Assert computed styles and actual layout in tests; flag unsupported
references separately rather than accepting a declaration that has no
effect. See [CSS Values and Units Level 4](https://www.w3.org/TR/css-values-4/).

## Stage 01D foundation boundary and remaining work

The shared selector machinery now projects generated host decorations,
ordinary stack boxes, native Button captions, hint color, marker color
and modal Dialog backdrops. These are deliberately bounded slices, not
complete pseudo-element parity. Continue with declaration cascade and
relative values before tackling properties that require them. The
inventory retains every remaining row and its actual dependency:

- **04 / 09:** independent inline child generation and Ruby reading
  materialization need shaped fragment ownership and independent
  typography. First-line/letter, spelling/grammar marks and the
  marker/placeholder font metrics likewise need actual text layout.
  Counter/quotes/generated marker content and disclosure body
  presentation remain generated-content work.
- **05 / 06 / 09:** remaining generated paint, placeholder opacity,
  selection and named highlights need real paint/selection ranges,
  including public platform editor APIs. File selector buttons, native
  control chrome and indicators must remain actual independent parts;
  do not replace the browser/theme's own check/radio indicators with
  generated text. Scroll markers require an actual scrolling navigation
  model. Picker rows and indicators remain open in 01D-PickerRows.
- **10 / 13:** specialized table/list/root containers and independent
  generated box margins, positioned flow and specialized size resolution require
  real layout contracts, not merely parsing declarations.
- **07 / 14:** view-transition snapshots, fullscreen/popover backdrop
  hosts, media cues, target-text, exposed parts and slots need the
  associated presentation/host models. Do not introduce user-facing
  JavaScript or Shadow DOM APIs to claim native support.

No unimplemented entry has been checked off; move to Stage 02's cascade
foundation next, with these dependencies still scheduled.

## Stage 01C completion boundary and outstanding dependencies

The ordinary selector foundation for existing authored widgets and retained
rich text is implemented. The final audit classifies remaining MDN selector
entries; it does **not** make an unsupported selector supported. Keep the
following work open in its designated stage, with real host behavior:

- **01D-PickerRows:** `:default` and `:checked` on contextual Option
  rows need distinct declarative default/selected semantics and identity
  through recycled rows. Option is currently a contextual value rather
  than an authored native selector node. Do not equate Select's current
  selectedIndex with its default or invent native row styling.
- **14-Forms:** `:autofill` must distinguish actual automatic filling
  from application assignment, paste, and user keystrokes. Add a real,
  consent-respecting platform provider and prove provenance, clearing on
  editing, scoped/relational matching and keyboard behavior. The remaining
  :open system-picker lifecycle, required/optional, valid/invalid,
  user-valid/user-invalid, and range cases require actual constraints
  and native presentation APIs on those controls. Existing editor and
  numeric contracts remain supported. FormReset stays application-owned.
- **14-Print:** page pseudo-classes :first, :left, :right and :blank
  select actual printed pages within @page, not ordinary widget
  children. Experimental blank-field semantics are a different proposal
  and belong to stage 15.
- **14-Media:** :current, :past and :future are defined relative to an
  actual host-defined timeline; captions and time-based content need a
  real media model. They are not aliases for selected, hovered or
  current-clock widgets.
- **04-Language:** registry aliases and rich inline authored language;
  **04-Ruby:** Apple annotation rows need independent shaping and hit
  geometry. Keep both out of the completed selector foundation scope.
- **14/15:** document/history, user agent, Shadow DOM, fullscreen,
  custom-state, view-transition, XR and other specialized selectors
  remain listed in the inventory. No script runtime is implied. Assess
  applicability to Ladybyte's actual content model before implementing.

The MDN "Pseudo-classes" entry is a category page rather than syntax
that could match an element. It is included for inventory integrity,
not as an implemented selector. Consult
[Selectors Level 4](https://drafts.csswg.org/selectors-4/),
[Selectors Level 5](https://drafts.csswg.org/selectors-5/),
[HTML's matching semantics](https://html.spec.whatwg.org/multipage/semantics-other.html)
and [CSS Paged Media](https://drafts.csswg.org/css-page-3/) when completing
the host-specific work.

The next independent implementation stage is 01D. Begin with a narrow
generated pseudo-element contract (originating authored element, style
cascade, lifecycle, accessibility and event ownership). Distinguish
renderable boxes from native system-control parts; implement content and
painting together rather than accepting selectors that never render.
Full counters, advanced generated text and layout-dependent behavior are
still tracked in their respective later stages.

## Stage 01A acceptance

```css
Button.action, #fallback { color: red; }
.action.active { color: green; }
Button#save.action { border-radius: 12px; }
```

With a Button whose ID is not fallback and classes action and active,
only the first list arm matches. Its specificity is (0,1,1), and the
second rule's (0,2,0) wins. Multiple matching arms use the strongest
matched arm once, an ID outranks arbitrarily many classes, and source
order resolves ties. Update the classes or ID without recreating the
widget. Check scoped and global sheets, retained inline text, and failure
of malformed SDL selector lists (Apple packaged styles retain their warning-and-skip policy). Apple state-dependent focus selectors
were deferred to 01C and are addressed by the native focus projection stage.

## Definition of done for each later stage

1. Add parser and value/evaluation tests for accepted and invalid syntax.
2. Integrate the shared evaluator, real native rendering and Web aliasing.
   Verify dynamic changes, inherited values, scope, specificity, source
   order, rollback, RTL, and interaction/accessibility where applicable.
3. Add a FeatureLab case and document imperative and LBX examples.
4. Test native SDL, portable UIKit/AppKit, actual Emscripten browser
   behavior, and installed SDK content. Verify real Apple, Windows and
   Android builds/devices where available and name limitations honestly.
5. Update inventory rows only after evidence; review and publish a
   small stage commit on the unified branch. No new dependencies merely
   for selector parsing.


### CSS-wide reset audit (02B2B)

- Native `initial` uses concrete shared defaults for supported padding,
  margin, border, outline, weight, style, text-decoration, direction, and
  explicit auto/unbounded dimension constraints. Native `revert` restores
  the inherited or theme baseline instead of another author declaration.
- Generated box `inherit` uses computed originating-host padding,
  background, preferred/min/max sizes, and corner radii; typed percentages
  survive inheritance and resolve at layout time; automatic
  dimensions stay automatic (never copied from measured bounds). The
  generated box does not inherit these non-inherited values by default.
  `content: inherit` is normal/no generated content while ordinary content
  replacement is outside the native supported set. Modal backdrop
  inheritance selects its own initial transparent color; the native scrim
  remains the revert baseline.
- Remaining native `initial` system-text-color mapping (CanvasText),
  including independent pseudo foreground vs inherited foreground, is
  tracked with system/color values in 03 and text metrics in 04. Font
  size/family and explicitly inherited unstyled-parent font values need
  the actual backend font context, not a hardcoded pixel size. Native
  theme defaults currently remain the fallback.
- Intrinsic auto/min/max/overflow behavior beyond the current native
  projection needs geometry and scroll contracts in 06/10–13. Mixed
  generated radii need the independent paint geometry in 05/09.
  Ordinary `all` shorthand resets the supported standard properties in
  cascade order and preserves direction, custom properties and nonstandard
  extensions (02B3). Pseudo-specific all expansion stays with its host
  properties. `revert-layer` uses the real layer cascade in 02C2A; registered-property
  initial values remain 02C3. Unsupported properties are not marked
  implemented by this audit.
- References: [CSS Cascade Level 5](https://www.w3.org/TR/css-cascade-5/),
  [tree-abiding pseudo-elements](https://www.w3.org/TR/css-pseudo-4/#treelike),
  [MDN backdrop semantics](https://developer.mozilla.org/en-US/docs/Web/CSS/Reference/Selectors/::backdrop).
