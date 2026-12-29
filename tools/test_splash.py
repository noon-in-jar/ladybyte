"""Startup configuration and native packaging tests without a target SDK."""
import json
from pathlib import Path
import plistlib
import runpy
import subprocess
import sys
import tempfile
import unittest
import xml.etree.ElementTree as ET

import android
import splash

TOOLS = Path(__file__).resolve().parent
CLI = TOOLS / "ladybyte"


class Splash(unittest.TestCase):
    def setUp(self):
        temp=tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root=Path(temp.name).resolve()
        self.logo=self.root/"logo.png"
        self.logo.write_bytes(runpy.run_path(str(CLI))["png"]((10,20,30)))
        self.video=self.root/"intro.webm"
        self.video.write_bytes(b"\x1a\x45\xdf\xa3fixture")
        self.options=splash.settings({"enabled":True,"background":"#102030","foreground":"#FFFFFF",
                                       "image":"logo.png","web_video":"intro.webm"},self.root)

    def test_validation(self):
        self.assertFalse(splash.settings({},self.root)["enabled"])
        for table in ({"enabled":True,"background":"url(https://example.org)"},
                      {"enabled":True,"image":"../logo.png"},
                      {"enabled":True,"image":str(self.logo)},
                      {"enabled":True,"web_video":"logo.png"},
                      {"image":"logo.png"}):
            with self.subTest(table=table),self.assertRaises(ValueError):
                splash.settings(table,self.root)
        (self.root/"invalid.png").write_bytes(b"invalid")
        with self.assertRaises(ValueError):
            splash.settings({"enabled":True,"image":"invalid.png"},self.root)
        out=self.root/"splash_config.h"
        splash.header(self.options,out)
        self.assertIn("enabled = true",out.read_text())
        self.assertIn("background = {16,32,48}",out.read_text())
        self.assertIn(f"unsigned char,{len(self.logo.read_bytes())}> image",out.read_text())

    def test_android_launch_theme(self):
        stage=self.root/"stage"
        android.stage_android_project(TOOLS/"platforms/android",stage,"org.example.splash","Splash","1.0.0",
                                      (37,0),"9.1.1","37.0.0","9.3.1",self.options,{"image":str(self.logo)})
        src=stage/"src/main"
        ns="{http://schemas.android.com/apk/res/android}"
        activity=ET.parse(src/"AndroidManifest.xml").find("./application/activity")
        self.assertEqual(activity.attrib[ns+"theme"],"@style/LadybyteStartingTheme")
        modern=ET.parse(src/"res/values-v31/ladybyte_splash.xml")
        self.assertEqual(modern.find(".//item[@name='android:windowSplashScreenBackground']").text,"#102030")
        self.assertEqual(modern.find(".//item[@name='android:windowSplashScreenAnimatedIcon']").text,
                         "@drawable/ladybyte_splash_image")
        legacy=ET.parse(src/"res/drawable/ladybyte_splash.xml")
        self.assertEqual(legacy.getroot().tag,"layer-list")
        self.assertEqual((src/"res/drawable-nodpi/ladybyte_splash_image.png").read_bytes(),self.logo.read_bytes())
        self.assertNotIn("windowSplashScreenBackground",(src/"res/values/ladybyte_splash.xml").read_text())
        values=ET.parse(src/"res/values/ladybyte_splash.xml")
        self.assertEqual(values.find("./color[@name='ladybyte_splash_background']").text,"#102030")
        self.assertEqual(values.find("./color[@name='ladybyte_splash_foreground']").text,"#FFFFFF")
        self.assertEqual(values.find("./bool[@name='ladybyte_splash_progress']").text,"true")
        self.assertIn('android:icon="@mipmap/ic_launcher"',(src/"AndroidManifest.xml").read_text())
        self.assertTrue((src/"res/mipmap-xxxhdpi/ic_launcher.png").is_file())


    def test_apple_runtime_and_launch_storyboard(self):
        bundle=self.root/"Probe.app";bundle.mkdir()
        (bundle/"Info.plist").write_bytes(plistlib.dumps({"CFBundleIdentifier":"org.example.probe","UILaunchScreen":{}}))
        splash.apple_resources(bundle,self.options)
        self.assertEqual(plistlib.loads((bundle/"LadybyteSplash.plist").read_bytes())["Background"],"#102030")
        self.assertEqual((bundle/"LadybyteSplash.png").read_bytes(),self.logo.read_bytes())
        calls=[]
        def run(*args):
            calls.append(tuple(map(str,args)))
            if "actool" in args:(bundle/"Assets.car").write_bytes(b"mock Xcode catalog")
            if "ibtool" in args:(bundle/"LadybyteLaunch.storyboardc").mkdir()
        splash.ios_launch(bundle,self.options,run,"iphonesimulator",self.root/"build")
        info=plistlib.loads((bundle/"Info.plist").read_bytes())
        self.assertEqual(info["UILaunchStoryboardName"],"LadybyteLaunch")
        self.assertNotIn("UILaunchScreen",info)
        self.assertIn("ibtool",calls[0]);self.assertIn("actool",calls[1])
        storyboard=ET.parse(self.root/"build/LadybyteLaunch.storyboard")
        self.assertEqual(storyboard.getroot().attrib["launchScreen"],"YES")
        self.assertIn("toolsVersion",storyboard.getroot().attrib)
        self.assertIsNotNone(storyboard.find("./dependencies/deployment"))
        self.assertIn("version",storyboard.find("./dependencies/plugIn").attrib)
        self.assertEqual(storyboard.find(".//imageView").attrib["image"],"LadybyteSplash")
        catalog=json.loads((self.root/"build/LadybyteLaunch.xcassets/LadybyteSplash.imageset/Contents.json").read_text())
        self.assertEqual(catalog["images"][0]["filename"],"splash.png")
        disabled=splash.settings({},self.root)
        splash.apple_resources(bundle,disabled)
        splash.ios_launch(bundle,disabled,run,"iphonesimulator",self.root/"build")
        self.assertFalse((bundle/"LadybyteSplash.png").exists())
        self.assertFalse((bundle/"Assets.car").exists())
        self.assertFalse((bundle/"LadybyteLaunch.storyboardc").exists())
        self.assertEqual(plistlib.loads((bundle/"Info.plist").read_bytes())["UILaunchScreen"],{})

    def test_android_native_icon_xml_override(self):
        native=self.root/"android-res"/"mipmap-anydpi-v26"
        native.mkdir(parents=True)
        (native/"ic_launcher.xml").write_text('<adaptive-icon xmlns:android="http://schemas.android.com/apk/res/android"/>')
        stage=self.root/"NativeIcon"
        android.stage_android_project(TOOLS/"platforms/android",stage,"org.example.nativeicon","NativeIcon","1.0.0",
                                      (37,0),"9.1.1","37.0.0","9.3.1",icons={"android":str(native.parent)})
        self.assertEqual((stage/"src/main/res/mipmap-anydpi-v26/ic_launcher.xml").read_text(),
                         (native/"ic_launcher.xml").read_text())
        manifest=(stage/"src/main/AndroidManifest.xml").read_text()
        self.assertIn('android:icon="@mipmap/ic_launcher"',manifest)

    def test_android_native_override_preserves_splash_and_density_resources(self):
        import icons
        res=self.root/"native-res"
        files={
            "mipmap-mdpi/ic_launcher.png":self.logo.read_bytes(),
            "mipmap-anydpi-v26/ic_launcher.xml":b'<adaptive-icon xmlns:android="http://schemas.android.com/apk/res/android"/>',
            "drawable/launch_art.xml":b'<vector xmlns:android="http://schemas.android.com/apk/res/android"/>',
            "animator/nod.xml":b'<objectAnimator xmlns:android="http://schemas.android.com/apk/res/android"/>',
            "values-v31/ladybyte_splash.xml":b'<resources><style name="LadybyteStartingTheme"><item name="android:windowSplashScreenAnimatedIcon">@drawable/launch_art</item></style></resources>',
        }
        for name,data in files.items():
            path=res/name;path.parent.mkdir(parents=True,exist_ok=True);path.write_bytes(data)
        options=icons.settings({"image":"logo.png","android":"native-res"},self.root)
        stage=self.root/"NativeFull"
        android.stage_android_project(TOOLS/"platforms/android",stage,"org.example.native","Native","1.0.0",
                                      (37,0),"9.1.1","37.0.0","9.3.1",self.options,options)
        output=stage/"src/main/res"
        for name,data in files.items():
            self.assertEqual((output/name).read_bytes(),data)
            self.assertEqual((res/name).read_bytes(),data)
        self.assertTrue((output/"drawable-nodpi/ladybyte_splash_image.png").is_file())
        self.assertFalse((output/"mipmap-xxxhdpi/ic_launcher.png").exists())

    def test_manifest_opt_in_and_web_package(self):
        project=self.root/"Probe"
        subprocess.run([sys.executable,CLI,"create",project,"--name","Probe"],check=True)
        manifest=project/"ladybyte.toml"
        shutil_logo=project/"logo.png";shutil_logo.write_bytes(self.logo.read_bytes())
        (project/"intro.webm").write_bytes(self.video.read_bytes())
        manifest.write_text(manifest.read_text().replace("enabled = false\nbackground","enabled = true\nbackground",1)
                            .replace('# image = "resources/images/splash.png"','image = "logo.png"')
                            .replace('# web_video = "resources/video/splash.webm"','web_video = "intro.webm"'))
        config=json.loads(subprocess.check_output([sys.executable,CLI,"manifest","--manifest",manifest]))
        self.assertTrue(config["splash"]["enabled"])
        package=runpy.run_path(str(TOOLS.parent/"modules/web/bundle.py"))["package"]
        site=self.root/"site"
        package(config["config"],config["resources"],site,*config["styles"],splash=config["splash"])
        index=(site/"index.html").read_text()
        self.assertIn('id="lb-startup-video" data-src="startup/intro.webm"',index)
        self.assertIn("media-src 'self'",index)
        self.assertIn('id="lb-startup-progress" max="1"',index)
        self.assertNotIn('id="lb-startup-progress" value=',index)
        self.assertEqual((site/"startup/intro.webm").read_bytes(),self.video.read_bytes())
        self.assertEqual((site/"startup/logo.png").read_bytes(),self.logo.read_bytes())
        package(config["config"],config["resources"],site,*config["styles"],splash={"enabled":False})
        self.assertNotIn('id="lb-startup"',(site/"index.html").read_text())
        self.assertFalse((site/"startup/intro.webm").exists())
        self.assertFalse((site/"startup/logo.png").exists())


if __name__=="__main__":
    unittest.main()
