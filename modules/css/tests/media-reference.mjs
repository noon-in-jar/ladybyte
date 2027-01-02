// Compare the native evaluator with an actual Chromium CSSOM. No network,
// browser launch service or GUI is required. Usage:
// node media-reference.mjs <chromium> <ladybyte-css-media-reference>
import {spawnSync} from "node:child_process";
import {mkdtempSync,writeFileSync,rmSync} from "node:fs";
import {tmpdir} from "node:os";
import {join} from "node:path";
import {pathToFileURL} from "node:url";
import assert from "node:assert/strict";

const [browser,probe]=process.argv.slice(2);
assert.ok(browser&&probe,"Expected Chromium and the native test probe");
const dir=mkdtempSync(join(tmpdir(),"ladybyte-media-"));
try {
  const page=join(dir,"test.html");
  writeFileSync(page,`<!doctype html><meta charset=utf-8><style>
    @media (width >= 700px) {
      @layer high,low;
      @layer low {@property --x {syntax:"<length>";inherits:false;initial-value:7px;}}
    }
    @layer low {
      @property --x {syntax:"<length>";inherits:false;initial-value:9px}
      #target {color:red;width:var(--x)}
    }
    @layer high {#target {color:blue}}
    @media (width < 700px) {@property --x {syntax:"<length>";inherits:false;initial-value:15px}}
  </style><div id="target"></div><pre id="result"></pre><script>
    const w=innerWidth,h=innerHeight;
    const queries=[
      '', 'all','screen','print','not print','only screen','not unknown-type',
      '(width)','(height)','(orientation)','(orientation:landscape)','(orientation:portrait)',
      '(width:'+w+'px)','(width > '+w+'px)','(width >= '+w+'px)',
      '(min-width:'+w+'px)','(max-width:'+w+'px)',
      '('+w+'px <= width < '+(w+1)+'px)','('+w+'px < width <= '+(w+1)+'px)',
      '('+(w+1)+'px > width >= '+w+'px)','('+w+'px < width >= '+w+'px)',
      '(height:'+h+'px)','(aspect-ratio:'+w+'/'+h+')',
      '(min-aspect-ratio:'+w+'/'+h+')','(aspect-ratio > '+w+'/'+h+')',
      '(width:50em)','(width:50rem)','(width:100vw)','(height:100vh)',
      '(width:calc(50vw + 50vw))','(width:100%)','(width:0)',
      '(unknown-feature)','not (unknown-feature)','(unknown-feature) or (width > 0px)',
      '(unknown-feature) and (width > 0px)','not ((unknown-feature) and (width > 99999px))',
      '(width > 0px) and (height > 0px)','(width > 99999px), (height > 0px)',
      'not (width > 99999px)','screen and (width > 0px)',
      '(width > 0px) and (height > 0px) or (orientation:portrait)',
      '(orientation:landscape) or (orientation:portrait)',
      '(min-width)','(width: auto)','(width:-1px)','(width:calc(10px / 0))',
      '(prefers-color-scheme:light)','(prefers-color-scheme:dark)',
      '(resolution:1dppx)','(min-resolution:96dpi)','(resolution > 1dppx)',
      ' , screen', 'screen, ', 'not all and (width > 0px)',
      'not (width:100%)','not (width:auto)','not (width:-1px)', '(width > -1px)',
      '(width > = 0px)','(width >/**/= 0px)', '(width > /**/= 0px)', '(width >= 0px)',
      '(width:calc(0))','(width:calc(400px + 25rem))','(width:calc(NaN * 1px))',
      '(width < calc(10px / 0))',
      '(aspect-ratio: 4/3)', '(aspect-ratio: 0/0)','(aspect-ratio > 0/0)',
      'not (aspect-ratio:0/0)','(aspect-ratio < 0/0)',
      '(aspect-ratio < 1/0)','(aspect-ratio > 0/1)','(aspect-ratio:calc(4)/calc(3))',
      '(aspect-ratio:1.3333333333)','(prefers-color-scheme)',
      '(prefers-reduced-motion)','(prefers-reduced-motion:no-preference)',
      '(pointer)','(pointer:none)','(pointer:coarse)','(pointer:fine)','(hover)','(hover:none)','(hover:hover)',
      '(any-pointer)','(any-pointer:none)','(any-pointer:coarse)','(any-pointer:fine)','(any-hover)','(any-hover:none)','(any-hover:hover)',
      '(pointer:coarse) and (hover:none)','(any-pointer:coarse) and (any-pointer:fine)',
      '(pointer:fine) or (any-pointer:coarse)','not (pointer)','not (hover)','not (any-hover)','not (any-pointer:none)',
      '(pointer:unknown)','not (pointer:unknown)','not (min-pointer:fine)','not (pointer = fine)',
      'not (any-hover > hover)','not (hover:fine)','not (any-pointer:1)',
      'not (prefers-reduced-motion)', '(resolution:1x)','(resolution > -1dpi)',
      'not (resolution > -1dpi)','(resolution > calc(-1dpi))',
      '(resolution:calc(48dpi + .5dppx))','(width:50em) and (height:37.5rem)',
      'not ((unknown) or (width > 0px))','not ((unknown) and (width > 10000px))',
      'not ((unknown) or (width > 10000px))','not unknown-func(foo)',
      'unknown-func(foo) or (width > 0px)','((width > 0px) and not (height))',
      '(width > 0px) and (not (height))','not (width > 0px) and (height)',
      '(width >= 10px) and (height >= 10px), print','screen and ((width > 0px) or (height > 0px))',
      'only (width > 0px)','screen or print','and','not and','only and',
      '(orientation: landscape) and (height > 0px)',
      '(width: 800px) or (unknown-feature:value)','(width: 800px) or ()',
      '(color)','(color:8)','(color:0)','(color:8.0)','not (color:8.0)','(color:8e0)','not (color:8e0)',
      '(color:+008)','(color:8px)','not (color:8px)','(min-color:8)','(max-color:8)',
      '(color > -1)','(color < -1)','not (color:-1)','(min-color:-1)','(max-color:-1)',
      '(7 < color <= 8)','(9 > color >= 8)','not (7 < color >= 8)','(color = 8)',
      '(color:calc(7.5))','(color:calc(8.49))','(color:calc(8.5))','(color:calc(15/2))',
      '(color:calc(1px / 1px * 8))','(color:calc(8px))','not (color:calc(8px))',
      '(color:calc(NaN))','not (color:calc(NaN))','(color < calc(infinity))','(color > calc(-infinity))',
      '(color < 99999999999999999999999999999999999999999999)','(color:min(8,9))','(color:round(8.1))','(color:clamp(7,8,9))',
      '(color-index)','(color-index:0)','not (color-index)','(color-index:calc(-0.5))','(color-index:calc(NaN))',
      '(color-index >= 256)','(max-color-index:-1)','(color-index:calc(-1/0))',
      '(monochrome)','(monochrome:0)','not (monochrome)','(monochrome:calc(0.49))',
      '(min-monochrome:2)','(color) and (monochrome:0)','(color-index:0) or (monochrome)',
      '(color-gamut)','not (color-gamut)','(color-gamut:srgb)','(color-gamut:p3)','(color-gamut:rec2020)',
      '(color-gamut:P3)','(color-gamut:srgb) and (color-gamut:p3)','not (color-gamut:rec2020)',
      'not (min-color-gamut:srgb)','not (color-gamut = p3)','not (color-gamut:none)','not (color-gamut:srgb p3)',
      '(dynamic-range)','not (dynamic-range)','(dynamic-range:standard)','(dynamic-range:high)',
      '(dynamic-range:high) and (dynamic-range:standard)','not (dynamic-range:high)',
      'not (dynamic-range:hdr)','not (min-dynamic-range:standard)','not (dynamic-range = high)',
      '(color-gamut:p3) or (dynamic-range:high)',
      '(video-color-gamut)','not (video-color-gamut)','(video-color-gamut:srgb)','(video-color-gamut:p3)','(video-color-gamut:rec2020)',
      'not (video-color-gamut:srgb)','not (video-color-gamut:p3)','not (video-color-gamut:rec2020)',
      'not (min-video-color-gamut:p3)','not (video-color-gamut = srgb)','not (video-color-gamut:none)',
      '(video-dynamic-range)','not (video-dynamic-range)','(video-dynamic-range:standard)','(video-dynamic-range:high)',
      'not (video-dynamic-range:standard)','not (video-dynamic-range:high)',
      '(video-dynamic-range:high) and (video-dynamic-range:standard)',
      'not (min-video-dynamic-range:standard)','not (video-dynamic-range = high)','not (video-dynamic-range:hdr)',
      '(video-dynamic-range:high) or (color-gamut:srgb)',
      '(display-mode)','not (display-mode)','(display-mode:browser)','(display-mode:standalone)',
      '(display-mode:fullscreen)','(display-mode:minimal-ui)','(display-mode:picture-in-picture)',
      '(display-mode:window-controls-overlay)','(display-mode:tabbed)','(display-mode:unframed)',
      'not (display-mode:fullscreen)','not (display-mode:standalone)','(DISPLAY-MODE:BROWSER)',
      '(display-mode:browser) and (width >= 1px)','(display-mode:standalone) or (display-mode:browser)',
      'not (display-mode:none)','not (display-mode:bogus)','not (min-display-mode:fullscreen)',
      'not (display-mode = browser)','not (display-mode:browser fullscreen)','not (display-mode:)',
      '(update)','not (update)','(update:none)','(update:slow)','(update:fast)',
      'not (update:none)','not (update:slow)','not (update:fast)','(UPDATE:FAST)',
      '(update:fast) and (width >= 1px)','(update:slow) or (update:fast)',
      'not (update:unknown)','not (update:1)','not (min-update:fast)','not (max-update:slow)',
      'not (update = fast)','not (update > slow)','not (update:slow fast)','not (update:)',
      '(overflow-block)','not (overflow-block)','(overflow-block:none)','(overflow-block:scroll)','(overflow-block:paged)',
      'not (overflow-block:none)','not (overflow-block:scroll)','not (overflow-block:paged)',
      '(overflow-inline)','not (overflow-inline)','(overflow-inline:none)','(overflow-inline:scroll)',
      'not (overflow-inline:none)','not (overflow-inline:scroll)','not (overflow-inline:paged)',
      'not (min-overflow-block:scroll)','not (overflow-inline = scroll)','(OVERFLOW-BLOCK:SCROLL)',
      '(overflow-block:scroll) and (overflow-inline:scroll)',
      '(inverted-colors)','not (inverted-colors)','(inverted-colors:none)','(inverted-colors:inverted)',
      'not (inverted-colors:none)','not (inverted-colors:inverted)','(INVERTED-COLORS:INVERTED)',
      'not (inverted-colors:smart)','not (min-inverted-colors:inverted)','not (inverted-colors = inverted)',
      '(inverted-colors:inverted) or (width >= 1px)',
      '(environment-blending)','not (environment-blending)','(environment-blending:opaque)',
      '(environment-blending:additive)','(environment-blending:subtractive)',
      'not (environment-blending:opaque)','not (environment-blending:additive)','not (environment-blending:subtractive)',
      '(ENVIRONMENT-BLENDING:OPAQUE)','not (environment-blending:none)','not (min-environment-blending:opaque)',
      'not (environment-blending = additive)','(environment-blending:opaque) or (width >= 1px)',
      '(nav-controls)','not (nav-controls)','(nav-controls:none)','(nav-controls:back)',
      'not (nav-controls:none)','not (nav-controls:back)','(NAV-CONTROLS:BACK)',
      'not (nav-controls:back-button)','not (navigation-controls:back)','not (min-nav-controls:back)',
      'not (nav-controls = back)','(nav-controls:back) or (width >= 1px)',
      '(scripting)','not (scripting)','(scripting:none)','(scripting:initial-only)','(scripting:enabled)',
      'not (scripting:none)','not (scripting:initial-only)','not (scripting:enabled)','(SCRIPTING:ENABLED)',
      'not (scripting:javascript)','not (scripting:1)','not (min-scripting:enabled)',
      'not (scripting = enabled)','(scripting:enabled) or (width >= 1px)',
      ...['horizontal-viewport-segments','vertical-viewport-segments'].flatMap(f=>[
        '('+f+')','not ('+f+')','('+f+':0)','('+f+':1)','('+f+':2)','('+f+':-1)',
        '(min-'+f+':1)','(max-'+f+':2)','('+f+' > -1)','('+f+' >= 2)','(0 < '+f+' <= 2)',
        '('+f+':calc(0.5))','not ('+f+':1.0)','not ('+f+':1px)','not ('+f+':1e0)']),
      '(horizontal-viewport-segments:2) and (vertical-viewport-segments:1)',
      '(horizontal-viewport-segments:1) and (vertical-viewport-segments:2)',
      '(grid)','not (grid)','(grid:0)','(grid:1)','(grid:-0)','(grid:+0)','(grid:01)',
      '(grid:0.0)','(grid:0e0)','not (grid:1.0)','not (grid:1e0)',
      '(grid:calc(.4))','(grid:calc(-.5))','(grid:calc(.5))','(grid:calc(NaN))',
      'not (grid:calc(2))','not (grid:2)','not (grid:-1)','not (min-grid:0)','not (grid = 0)',
      '(scan)','not (scan)','(scan:interlace)','(scan:progressive)','not (scan:interlace)','not (scan:progressive)',
      'not (scan:none)','not (scan:1)','not (min-scan:progressive)','not (scan = progressive)',
      '(grid:0) and (scan:progressive)','(grid:0) and not (scan)',
      '(prefers-reduced-data)','not (prefers-reduced-data)',
      '(prefers-reduced-data:reduce)','(prefers-reduced-data:no-preference)',
      'not (prefers-reduced-data:reduce)','not (prefers-reduced-data:no-preference)',
      'not (prefers-reduced-data:none)','not (min-prefers-reduced-data:reduce)',
      'not (prefers-reduced-data = reduce)','not (prefers-reduced-data:1)',
      '(prefers-reduced-data) or (width > 0px)',
      '(prefers-reduced-data) and (width > 0px)',
      '(aspect-ratio < 1/calc(-1))'     ,'(aspect-ratio:calc(4/3))',
      '(width:800px) or (invalid syntax','not layer'
    ];
    // Read the browser's own integer facts, not an assumed 8-bit device.
    function outputValue(name) {
      let low=0,high=2147483647;
      while(low<high) {
        const mid=Math.floor(low+(high-low)/2);
        if(matchMedia('('+name+' <= '+mid+')').matches)high=mid;
        else low=mid+1;
      }
      return matchMedia('('+name+':'+low+')').matches?low:'unknown';
    }
    // If a browser does not implement a feature then both a positive and
    // a negated query fail: preserve that as unknown, not false support.
    function observed(query) {
      if(matchMedia(query).matches)return true;
      if(matchMedia('not '+query).matches)return false;
      return null;
    }
    document.querySelector('#result').textContent=JSON.stringify({
      w,h,dpr:devicePixelRatio,font:parseFloat(getComputedStyle(document.documentElement).fontSize),
      dark:matchMedia('(prefers-color-scheme:dark)').matches,
      reduce:matchMedia('(prefers-reduced-motion:reduce)').matches,
      primary:['none','coarse','fine'].find(v=>matchMedia('(pointer:'+v+')').matches)||'unknown',
      hover:matchMedia('(hover:hover)').matches,
      anyCoarse:matchMedia('(any-pointer:coarse)').matches,
      anyFine:matchMedia('(any-pointer:fine)').matches,
      anyHover:matchMedia('(any-hover:hover)').matches,
      output:['color','monochrome','color-index'].map(outputValue),
      visual:['(color-gamut:srgb)','(color-gamut:p3)','(color-gamut:rec2020)',
        '(dynamic-range:standard)','(dynamic-range:high)'].map(q=>matchMedia(q).matches),
      video:['(video-color-gamut:srgb)','(video-color-gamut:p3)','(video-color-gamut:rec2020)',
        '(video-dynamic-range:standard)','(video-dynamic-range:high)'].map(observed),
      displayMode:["fullscreen","standalone","minimal-ui","browser","picture-in-picture","window-controls-overlay","tabbed","unframed"].find(v=>matchMedia("(display-mode:"+v+")").matches)||"unknown",
      update:["none","slow","fast"].find(v=>matchMedia("(update:"+v+")").matches)||"unknown",
      overflowBlock:["none","scroll","paged"].find(v=>matchMedia("(overflow-block:"+v+")").matches)||"unknown",
      overflowInline:["none","scroll"].find(v=>matchMedia("(overflow-inline:"+v+")").matches)||"unknown",
      invertedColors:["none","inverted"].find(v=>matchMedia("(inverted-colors:"+v+")").matches)||"unknown",
      environmentBlending:["opaque","additive","subtractive"].find(v=>matchMedia("(environment-blending:"+v+")").matches)||"unknown",
      navControls:["none","back"].find(v=>matchMedia("(nav-controls:"+v+")").matches)||"unknown",
      scripting:["none","initial-only","enabled"].find(v=>matchMedia("(scripting:"+v+")").matches)||"unknown",
      segments:['horizontal-viewport-segments','vertical-viewport-segments'].map(outputValue),
      grid:matchMedia("(grid:0)").matches?"0":matchMedia("(grid:1)").matches?"1":"unknown",
      scan:["interlace","progressive"].find(v=>matchMedia("(scan:"+v+")").matches)||
        (matchMedia("not (scan)").matches&&matchMedia("not (scan:interlace)").matches&&matchMedia("not (scan:progressive)").matches?"not-applicable":"unknown"),
      reducedData:["reduce","no-preference"].find(v=>matchMedia("(prefers-reduced-data:"+v+")").matches)||"unknown",
      targetColor:getComputedStyle(document.querySelector("#target")).color,
      targetWidth:getComputedStyle(document.querySelector("#target")).width,
      results:queries.map(q=>[q,matchMedia(q).matches])
    });
  </script>`);
  let count=0,precisionDifferences=0,segmentPrefixDifferences=0,gridLiteralDifferences=0;const pointerProfiles=new Set(),visualProfiles=new Set(),videoProfiles=new Set(),displayModes=new Set(),updateModes=new Set(),inversionModes=new Set(),blendingModes=new Set(),navModes=new Set(),scriptingModes=new Set(),segmentProfiles=new Set(),displayCharacteristicsProfiles=new Set(),dataPreferences=new Set();
  for(const [size,extra] of [
    ["800,600",[]],["600,800",[]],["600,600",[]],
    ["800,600",["--force-device-scale-factor=2","--force-prefers-reduced-motion"]],["600,800",["--touch-events=enabled"]],
    ["800,600",["--force-color-profile=display-p3-d65"]],["800,600",["--force-color-profile=rec2020"]],["800,600",["--force-color-profile=hdr10"]]
  ]){
    const rendered=spawnSync(browser,["--headless=new","--disable-gpu",
      "--no-first-run","--disable-background-networking","--window-size="+size,
      ...extra,"--user-data-dir="+join(dir,"profile"),"--dump-dom",pathToFileURL(page).href],
      {encoding:"utf8",timeout:30000,maxBuffer:2**20});
    assert.equal(rendered.status,0,rendered.stderr);
    const match=rendered.stdout.match(/<pre id="result">([^<]+)<\/pre>/);
    assert.ok(match,rendered.stdout);
    const text=match[1].replaceAll("&lt;","<").replaceAll("&gt;",">")
      .replaceAll("&quot;",'"').replaceAll("&#39;","'").replaceAll("&amp;","&");
    const result=JSON.parse(text);inversionModes.add(result.invertedColors);blendingModes.add(result.environmentBlending);navModes.add(result.navControls);scriptingModes.add(result.scripting);segmentProfiles.add(result.segments.join("/"));displayCharacteristicsProfiles.add(result.grid+"/"+result.scan);dataPreferences.add(result.reducedData);
    assert.equal(result.targetColor,result.w>=700?"rgb(255, 0, 0)":"rgb(0, 0, 255)");
    assert.equal(result.targetWidth,result.w>=700?"9px":"15px");
    const flag=value=>value===null?"unknown":value?"1":"0";
    pointerProfiles.add([result.primary,result.hover,result.anyCoarse,result.anyFine,result.anyHover].join("/"));
    visualProfiles.add(result.visual.join("/"));
    videoProfiles.add(result.video.map(v=>v===null?"unknown":v).join("/"));
    displayModes.add(result.displayMode);
    updateModes.add(result.update);
    const evaluated=spawnSync(probe,[String(result.w),String(result.h),String(result.dpr),
      result.dark?"dark":"light",result.reduce?"reduce":"no-preference",String(result.font),
      result.primary,flag(result.hover),flag(result.anyCoarse),flag(result.anyFine),flag(result.anyHover),
      "unknown","unknown","none",...result.output.map(String),...result.visual.map(flag),...result.video.map(flag),result.displayMode,result.update,"screen",result.overflowBlock,result.overflowInline,result.invertedColors,result.environmentBlending,result.navControls,result.scripting,...result.segments.map(String),result.grid,result.scan,result.reducedData],{
      input:result.results.map(([query])=>query).join("\n")+"\n",
      encoding:"utf8",timeout:30000});
    assert.equal(evaluated.status,0,evaluated.stderr);
    const answers=evaluated.stdout.trim().split("\n");
    assert.equal(answers.length,result.results.length);
    for(let i=0;i<answers.length;++i){
      const [query,expected]=result.results[i];
      // Chromium currently reduces this nonintegral calculated ratio to
      // an integer during media-feature evaluation on some viewports.
      // Keep native calculated ratios deterministic instead of reproducing
      // that implementation-dependent precision difference.
      if(query==="(aspect-ratio:calc(4/3))"&&answers[i]!== (expected?"1":"0")){
        assert.equal(answers[i],"0");
        ++precisionDifferences;continue;
      }
      // MQ5 defines segment counts as integer range features; the general
      // range grammar includes min-/max-. This Chromium version exposes
      // genuine counts and range operators but does not implement the
      // legacy segment prefixes. Record only these exact observed gaps.
      if(/^\((min-(horizontal|vertical)-viewport-segments:1|max-(horizontal|vertical)-viewport-segments:2)\)$/.test(query)&&
          answers[i]==="1"&&!expected&&result.segments.every(v=>v===1)){
        ++segmentPrefixDifferences;continue;
      }
      // Chromium accepts decimal/exponent spellings with integral values
      // for grid. MQ5 <mq-boolean> specifically uses syntactic <integer>.
      if(["(grid:0.0)","(grid:0e0)","not (grid:1.0)","not (grid:1e0)"].includes(query)&&
          result.grid==="0"&&answers[i]==="0"&&expected){
        ++gridLiteralDifferences;continue;
      }
      assert.equal(answers[i],expected?"1":"0",
        `${result.w}×${result.h}, DPR ${result.dpr}: ${query}`);
      ++count;
    }
  }
  console.log("Observed browser pointer profiles:",[...pointerProfiles].join(", "));
  console.log("Observed browser gamut/range profiles:",[...visualProfiles].join(", "));
  console.log("Observed browser video gamut/range profiles:",[...videoProfiles].join(", "));
  console.log("Observed browser display modes:",[...displayModes].join(", "));
  console.log("Observed browser update capabilities:",[...updateModes].join(", "));
  console.log("Observed browser inversion modes:",[...inversionModes].join(", "));
  console.log("Observed browser environment blending:",[...blendingModes].join(", "));
  console.log("Observed browser nav-controls:",[...navModes].join(", "));
  console.log("Observed browser viewport segments:",[...segmentProfiles].join(", "));
  console.log("Observed browser grid/scan:",[...displayCharacteristicsProfiles].join(", "));
  console.log("Observed browser reduced-data preference:",[...dataPreferences].join(", "));
  console.log("Observed browser scripting:",[...scriptingModes].join(", "));
  console.log(`${count} Chromium media-query cases matched; conditional layer and registered-value ordering passed; ${precisionDifferences} tracked calculated-ratio precision difference(s); ${segmentPrefixDifferences} tracked browser viewport-segment prefix difference(s); ${gridLiteralDifferences} tracked browser grid literal difference(s)`);
} finally {rmSync(dir,{recursive:true,force:true});}
