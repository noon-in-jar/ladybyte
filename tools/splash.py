"""Opt-in startup assets are independent of the normal resource catalog."""
import argparse
import json
from pathlib import Path
import plistlib
import re
import shutil
import struct


def settings(table, root):
    root = Path(root).resolve()
    result = {"enabled": False, "background": "#FFFFFF", "foreground": "#222222",
              "progress": True, "image": "", "web_video": ""}
    result.update(table)
    for key in ("background", "foreground"):
        if not re.fullmatch(r"#[0-9A-Fa-f]{6}", result[key]):
            raise ValueError(f"splash.{key} must be an opaque #RRGGBB color")
    for key, suffix, maximum in (("image", ".png", 2*1024*1024),
                                 ("web_video", ".webm", 32*1024*1024)):
        name = result[key]
        if not name:
            continue
        path = root / name
        if Path(name).is_absolute() or ".." in Path(name).parts or "\\" in name:
            raise ValueError(f"splash.{key} must be a project-relative path")
        if any(p.is_symlink() for p in (path, *path.parents)) or not path.is_file():
            raise ValueError(f"Missing or linked splash asset: {name}")
        if path.suffix.lower()!=suffix or path.stat().st_size>maximum:
            raise ValueError(f"Invalid or oversized splash.{key} ({suffix})")
        with path.open("rb") as source:
            header=source.read(24)
        if key=="image":
            if len(header)!=24 or header[:8]!=b"\x89PNG\r\n\x1a\n" or header[12:16]!=b"IHDR":
                raise ValueError("Invalid splash PNG")
            width,height=struct.unpack(">II",header[16:24])
            if not (0<width<=2048 and 0<height<=2048):
                raise ValueError("Splash PNG dimensions must be at most 2048 × 2048")
        elif header[:4]!=b"\x1a\x45\xdf\xa3":
            raise ValueError("Invalid WebM/EBML splash header")
        result[key]=str(path.resolve())
    if not result["enabled"] and (result["image"] or result["web_video"]):
        raise ValueError("Enable splash.enabled to configure startup assets")
    return result


def write_if_changed(path, data):
    path=Path(path)
    path.parent.mkdir(parents=True,exist_ok=True)
    if not path.exists() or path.read_bytes()!=data:
        path.write_bytes(data)


def header(options, output):
    image=Path(options["image"]).read_bytes() if options["enabled"] and options["image"] else b""
    def color(key):
        value=options[key][1:]
        return ",".join(str(int(value[i:i+2],16)) for i in (0,2,4))
    # Desktop/SDL startup can decode this PNG before mounting resources.
    values=",\n".join(",".join(str(x) for x in image[i:i+32]) for i in range(0,len(image),32))
    text=f"""#pragma once
#include <array>
namespace ladybyte::project::splash {{
inline constexpr bool enabled = {str(options['enabled']).lower()};
inline constexpr bool progress = {str(options['progress']).lower()};
inline constexpr std::array<unsigned char,3> background = {{{color('background')}}};
inline constexpr std::array<unsigned char,3> foreground = {{{color('foreground')}}};
inline constexpr std::array<unsigned char,{len(image)}> image = {{{values}}};
}}
"""
    write_if_changed(output,text.encode())


def android_resources(stage, options):
    if not options["enabled"]:
        return
    root=Path(stage)/"src/main"
    manifest=root/"AndroidManifest.xml"
    text=manifest.read_text(encoding="utf-8")
    # Keep the application theme unchanged; only the launching activity
    # receives the startup theme (switched back before SDL creates its view).
    text=text.replace('android:name="org.ladybyte.LadybyteActivity"',
        'android:name="org.ladybyte.LadybyteActivity" android:theme="@style/LadybyteStartingTheme"')
    manifest.write_text(text,encoding="utf-8")
    res=root/"res"
    bg=options["background"]
    icon=bool(options["image"])
    # The legacy window background is a static layer list. Android 12+
    # owns the system icon animation; do not launch a second activity.
    drawable='<layer-list xmlns:android="http://schemas.android.com/apk/res/android">\n'
    drawable+='  <item android:drawable="@color/ladybyte_splash_background"/>\n'
    if icon:
        path=res/"drawable-nodpi/ladybyte_splash_image.png"
        path.parent.mkdir(parents=True,exist_ok=True)
        shutil.copyfile(options["image"],path)
        drawable+='  <item android:gravity="center" android:width="160dp" android:height="160dp" android:drawable="@drawable/ladybyte_splash_image"/>\n'
    drawable+='</layer-list>\n'
    write_if_changed(res/"drawable/ladybyte_splash.xml",drawable.encode())
    legacy=f'''<resources>
<color name="ladybyte_splash_background">{bg}</color>
<color name="ladybyte_splash_foreground">{options["foreground"]}</color>
<bool name="ladybyte_splash_progress">{str(options["progress"]).lower()}</bool>
<style name="LadybyteStartingTheme" parent="@android:style/Theme.Material.NoActionBar">
    <item name="android:windowBackground">@drawable/ladybyte_splash</item>
</style></resources>'''
    modern=f'''<resources><style name="LadybyteStartingTheme" parent="@android:style/Theme.Material.NoActionBar">
    <item name="android:windowSplashScreenBackground">{bg}</item>
    <item name="android:windowBackground">{bg}</item>
''' + ('    <item name="android:windowSplashScreenAnimatedIcon">@drawable/ladybyte_splash_image</item>\n' if icon else '') + '</style></resources>'
    write_if_changed(res/"values/ladybyte_splash.xml",legacy.encode())
    write_if_changed(res/"values-v31/ladybyte_splash.xml",modern.encode())


def apple_resources(resources, options):
    """Runtime host reads a tiny independent plist and optional image."""
    resources=Path(resources)
    path=resources/"LadybyteSplash.plist"
    image=resources/"LadybyteSplash.png"
    if not options["enabled"]:
        path.unlink(missing_ok=True)
        image.unlink(missing_ok=True)
        return
    if options["image"]:
        shutil.copyfile(options["image"],image)
    else:
        image.unlink(missing_ok=True)
    plist=({"Background":options["background"],"Foreground":options["foreground"],
            "Progress":options["progress"],"Image":"LadybyteSplash.png" if options["image"] else ""})
    write_if_changed(path,plistlib.dumps(plist))


def ios_launch(bundle, options, run, sdk, build, icons=False):
    """Use a real compiled static launch storyboard, never application code."""
    bundle,build=Path(bundle),Path(build)
    info=bundle/"Info.plist"
    data=plistlib.loads(info.read_bytes())
    compiled=bundle/"LadybyteLaunch.storyboardc"
    if compiled.exists():
        shutil.rmtree(compiled)
    # Own only the catalog generated by this launcher, never an unrelated
    # consumer catalog. The marker is packaged alongside our Assets.car.
    marker=bundle/"LadybyteLaunchAssets.marker"
    if marker.is_file():
        (bundle/"Assets.car").unlink(missing_ok=True)
        marker.unlink()
        if data.get("CFBundleIconName") == "AppIcon":
            # The previous Ladybyte catalog owned these generated icon keys.
            for key in ("CFBundleIconName", "CFBundleIconFile", "CFBundleIconFiles",
                        "CFBundleIcons", "CFBundleIcons~ipad"):
                data.pop(key, None)
    catalog=build/"LadybyteLaunch.xcassets"
    if not icons:
        shutil.rmtree(catalog/"AppIcon.appiconset",ignore_errors=True)
    if not options["enabled"] or not options.get("image"):
        shutil.rmtree(catalog/"LadybyteSplash.imageset",ignore_errors=True)
    if not icons and not options["enabled"]:
        shutil.rmtree(catalog,ignore_errors=True)
    if catalog.is_dir() and not any(child.is_dir() for child in catalog.iterdir()):
        shutil.rmtree(catalog)
    if not options["enabled"]:
        if data.get("UILaunchStoryboardName")=="LadybyteLaunch":
            data.pop("UILaunchStoryboardName")
            data.setdefault("UILaunchScreen",{})
    else:
        # Keep the launch screen responsive and minimal. The system owns
        # its duration; progress belongs to the live UIKit view.
        rgb=[int(options["background"][i:i+2],16)/255 for i in (1,3,5)]
        image=bool(options["image"])
        if image:
            if (bundle/"Assets.car").exists():
                raise ValueError("An existing Assets.car requires integrating the launch image in that asset catalog")
            catalog=build/"LadybyteLaunch.xcassets"
            imageset=catalog/"LadybyteSplash.imageset"
            imageset.mkdir(parents=True,exist_ok=True)
            shutil.copyfile(options["image"],imageset/"splash.png")
            write_if_changed(catalog/"Contents.json",b'{"info":{"author":"ladybyte","version":1}}')
            write_if_changed(imageset/"Contents.json",b'{"images":[{"filename":"splash.png","idiom":"universal"}],"info":{"author":"ladybyte","version":1}}')
        image_markup='''<subviews><imageView userInteractionEnabled="NO" contentMode="scaleAspectFit" image="LadybyteSplash" translatesAutoresizingMaskIntoConstraints="NO" id="splash-image"><rect key="frame" x="116" y="338" width="160" height="160"/></imageView></subviews>''' if image else ""
        constraints='''<constraints><constraint firstItem="splash-image" firstAttribute="centerX" secondItem="launch-view" secondAttribute="centerX" id="center-x"/><constraint firstItem="splash-image" firstAttribute="centerY" secondItem="launch-view" secondAttribute="centerY" id="center-y"/><constraint firstItem="splash-image" firstAttribute="width" constant="160" id="image-width"/><constraint firstItem="splash-image" firstAttribute="height" constant="160" id="image-height"/></constraints>''' if image else ""
        resources='<resources><image name="LadybyteSplash" width="160" height="160"/></resources>' if image else ""
        storyboard=f'''<?xml version="1.0" encoding="UTF-8"?>
<document type="com.apple.InterfaceBuilder3.CocoaTouch.Storyboard.XIB" version="3.0" toolsVersion="23700" targetRuntime="iOS.CocoaTouch" useAutolayout="YES" launchScreen="YES" initialViewController="launch-controller">
    <dependencies><deployment identifier="iOS"/><plugIn identifier="com.apple.InterfaceBuilder.IBCocoaTouchPlugin" version="23700"/></dependencies>
    <scenes><scene sceneID="launch-scene"><objects><viewController id="launch-controller" sceneMemberID="viewController"><view key="view" contentMode="scaleToFill" id="launch-view"><rect key="frame" x="0" y="0" width="393" height="852"/>
    {image_markup}<color key="backgroundColor" red="{rgb[0]}" green="{rgb[1]}" blue="{rgb[2]}" alpha="1" colorSpace="custom" customColorSpace="sRGB"/>{constraints}</view></viewController><placeholder placeholderIdentifier="IBFirstResponder" id="first-responder" sceneMemberID="firstResponder"/></objects></scene></scenes>{resources}</document>'''
        source=build/"LadybyteLaunch.storyboard"
        write_if_changed(source,storyboard.encode())
        run("xcrun","--sdk",sdk,"ibtool","--compile",compiled,source,
            "--minimum-deployment-target","15.0","--target-device","iphone","--target-device","ipad")
        data.pop("UILaunchScreen",None)
        data["UILaunchStoryboardName"]="LadybyteLaunch"
    catalog=build/"LadybyteLaunch.xcassets"
    if catalog.is_dir():
        partial=build/"LadybyteLaunchAssetInfo.plist"
        partial.unlink(missing_ok=True)
        command=["xcrun","--sdk",sdk,"actool","--compile",bundle,"--platform",sdk,
                 "--minimum-deployment-target","15.0","--target-device","iphone","--target-device","ipad",
                 "--output-partial-info-plist",partial]
        if (catalog/"AppIcon.appiconset").is_dir():
            command.extend(("--app-icon","AppIcon"))
            data["CFBundleIconName"]="AppIcon"
        else:
            data.pop("CFBundleIconName",None)
        command.append(catalog)
        run(*command)
        if icons and partial.is_file():
            # actool's actual device-specific entries are authoritative;
            # keep unrelated Info.plist keys from the application intact.
            generated=plistlib.loads(partial.read_bytes())
            for key in ("CFBundleIconName", "CFBundleIconFile", "CFBundleIconFiles",
                        "CFBundleIcons", "CFBundleIcons~ipad"):
                if key in generated:
                    data[key]=generated[key]
        write_if_changed(marker,b"Ladybyte launch and application icon catalog")
    write_if_changed(info,plistlib.dumps(data))


if __name__=="__main__":
    parser=argparse.ArgumentParser()
    parser.add_argument("--header",type=Path,required=True)
    parser.add_argument("--json",required=True)
    args=parser.parse_args()
    header(json.loads(args.json),args.header)
