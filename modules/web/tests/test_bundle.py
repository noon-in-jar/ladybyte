import json
import runpy
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import bundle


class Bundle(unittest.TestCase):
    def setUp(self):
        work = tempfile.TemporaryDirectory()
        self.addCleanup(work.cleanup)
        self.root = Path(work.name)
        self.resources = self.root / "public"
        self.resources.mkdir()
        self.config = self.root / "resources.toml"
        self.config.write_text("""
[resources]
root = "public"
[[package]]
name = "app"
exclude = ["hidden/**", "private/**"]
[[package]]
name = "hidden"
mount = "cache://"
include = ["hidden/**"]
""")

    def build(self, source, name="main.css"):
        (self.resources / name).write_text(source)
        site = self.root / "site"
        bundle.package(self.config, self.resources, site, "app://" + name)
        return json.loads((site / "resources.json").read_text())

    def test_persistent_storage_bridge_packaged_before_dom(self):
        self.build("Label { color: red; }")
        site = self.root / "site"
        self.assertEqual((site / "storage.js").read_bytes(),
                         (Path(bundle.__file__).parent / "storage.js").read_bytes())
        index = (site / "index.html").read_text()
        self.assertLess(index.index('src="storage.js"'), index.index('src="dom.js"'))

    def test_selectors(self):
        result = self.build(r"""
/* Panel {} */
@media screen {
  P\61 nel:is(button, .label) > Label[data-name="Panel"] {
    content: "url(invalid) }"; --kind: Panel;
    & > Slider { width: 40%; }
  }
}
@keyframes test { from {opacity:0} to {opacity:1} }""")
        css = result["css"]["app://main.css"]
        for token in ('div:where([data-lb="panel" i])', ':is(button:where(', 'input:where(',
                      '[data-name="Panel"]', '"url(invalid) }"', '--kind: Panel'):
            self.assertIn(token, css)
        self.assertNotIn("app://main.css", result["scoped"])

    def test_generated_pseudo_elements(self):
        result=self.build('Label::before, Label.active::after {content:"x";color:green}')
        for css in (result["css"]["app://main.css"],result["scoped"]["app://main.css"]):
            self.assertIn('label:where([data-lb="label" i])',css.lower())
            self.assertIn('::before',css)
            self.assertIn('::after',css)
            self.assertNotIn('::before:where',css)
            self.assertNotIn('::after:where',css)

    def test_generated_button_caption(self):
        result=self.build('Button.save::before {content:"[ ";color:#116655} Button.save::after {content:" ✓"}')
        for css in (result["css"]["app://main.css"],result["scoped"]["app://main.css"]):
            self.assertIn('button:where([data-lb="button" i])',css.lower())
            self.assertIn('.save::before',css)
            self.assertIn('.save::after',css)
            self.assertNotIn('::before:where',css)
            self.assertNotIn('::after:where',css)

    def test_placeholder_pseudo_element(self):
        result=self.build('TextInput:placeholder-shown::placeholder {color:#116655} TextArea::placeholder {color:currentColor}')
        for css in (result["css"]["app://main.css"],result["scoped"]["app://main.css"]):
            self.assertIn('input:where([data-lb="textinput" i])',css.lower())
            self.assertIn('textarea:where([data-lb="textarea" i])',css.lower())
            self.assertIn('::placeholder',css)
            self.assertNotIn('::placeholder:where',css)
            self.assertIn('color:currentColor',css.replace(" ",""))

    def test_marker_pseudo_element(self):
        result=self.build('Ol > Li:first-child::marker {color:#116655} Li::marker {color:currentColor}')
        for css in (result["css"]["app://main.css"],result["scoped"]["app://main.css"]):
            self.assertIn('li:where([data-lb="li" i])',css.lower())
            self.assertIn('::marker',css)
            self.assertNotIn('::marker:where',css)
            self.assertIn('color:currentColor',css.replace(" ",""))

    def test_rgb_hsl_functional_color_css(self):
        result=self.build('Panel {color:rgb(calc(100 + 1em / 1px) 20 30 / 50%);background:rgba(50%,20%,0%,50%);border:2px solid hsl(120 100% 50%);--ink:rgb(10 20 30 / 25%)} Panel::before {content:"";background-color:var(--ink)} Dialog:modal::backdrop {background-color:hsla(.5turn, 100%, 50%, .5)}')
        for css in (result["css"]["app://main.css"],result["scoped"]["app://main.css"]):
            normalized=css.replace(" ","")
            for declaration in ("color:rgb(calc(100+1em/1px)2030/50%)","background:rgba(50%,20%,0%,50%)","border:2pxsolidhsl(120100%50%)","--ink:rgb(102030/25%)","background-color:var(--ink)","background-color:hsla(.5turn,100%,50%,.5)"):
                self.assertIn(declaration,normalized)
    def test_system_colors_preserve_browser_semantics(self):
        result=self.build('Panel {color:CanvasText;background:Canvas;border:2px solid ButtonBorder;color-scheme:dark;--ink:AccentColor} Panel::before {content:"";color:AccentColorText;background-color:var(--ink)} Dialog:modal::backdrop {background-color:Mark;color:MarkText} TextInput::placeholder {color:FieldText}')
        for css in (result["css"]["app://main.css"],result["scoped"]["app://main.css"]):
            normalized=css.replace(" ","")
            for declaration in ("color:CanvasText","background:Canvas","border:2pxsolidButtonBorder","color-scheme:dark","--ink:AccentColor","background-color:var(--ink)","background-color:Mark","color:MarkText","color:FieldText"):
                self.assertIn(declaration,normalized)
    def test_backdrop_pseudo_element(self):
        result=self.build('Dialog {--scrim:#12345680;background-color:currentColor} Dialog:modal::backdrop {background-color:#12345680} Dialog.contextual::backdrop {background-color:currentColor;color:var(--scrim)} Dialog.inherited::backdrop {background-color:inherit;color:tomato}')
        for css in (result["css"]["app://main.css"],result["scoped"]["app://main.css"]):
            self.assertIn('dialog:where([data-lb="dialog" i])',css.lower())
            self.assertIn('::backdrop',css)
            self.assertNotIn('::backdrop:where',css)
            normalized=css.replace(" ","")
            for declaration in ("background-color:#12345680","--scrim:#12345680","background-color:currentColor","color:var(--scrim)","background-color:inherit"):
                self.assertIn(declaration,normalized)

    def test_ordinary_important_priority(self):
        result=self.build('Button {color:#116655 !important; padding:8px !important} Button::before {content:"[" !important;color:red !important}')
        for css in (result["css"]["app://main.css"],result["scoped"]["app://main.css"]):
            self.assertEqual(css.count("!important"),4)
            self.assertIn('button:where([data-lb="button" i])',css.lower())
            self.assertIn('::before',css)

    def test_author_origin_revert(self):
        result=self.build('Panel {color:green} Button {padding:8px;color:red} Button.native {padding-inline-start:revert;color:revert !important}')
        for css in (result["css"]["app://main.css"],result["scoped"]["app://main.css"]):
            normalized=css.replace(" ","")
            self.assertIn("padding-inline-start:revert",normalized)
            self.assertIn("color:revert!important",normalized)

    def test_pseudo_author_reset(self):
        result=self.build('TextInput::placeholder {color:revert !important} Li::marker {color:revert} Dialog:modal::backdrop {background-color:initial} Panel::before {content:unset;padding-left:revert}')
        for css in (result["css"]["app://main.css"],result["scoped"]["app://main.css"]):
            normalized=css.replace(" ","")
            for declaration in ("color:revert!important","color:revert","background-color:initial","content:unset","padding-left:revert"):
                self.assertIn(declaration,normalized)
            for pseudo in ("::placeholder","::marker","::backdrop","::before"):
                self.assertIn(pseudo,normalized)

    def test_pseudo_box_explicit_inheritance(self):
        result=self.build('Panel {padding:11px;width:80px} Panel::before {content:"Before";padding:inherit;width:inherit;background-color:inherit;border-radius:inherit} Panel::after {content:inherit}')
        for css in (result["css"]["app://main.css"],result["scoped"]["app://main.css"]):
            normalized=css.replace(" ","")
            for declaration in ("padding:inherit","width:inherit","background-color:inherit","border-radius:inherit","content:inherit"):
                self.assertIn(declaration,normalized)

    def test_all_shorthand(self):
        result=self.build('Panel {--ink:red;direction:rtl} Button {all:unset !important;color:var(--ink)!important} Button.reset {all:var(--missing,revert)}')
        for css in (result["css"]["app://main.css"],result["scoped"]["app://main.css"]):
            normalized=css.replace(" ","")
            for declaration in ("--ink:red","direction:rtl","all:unset!important","color:var(--ink)!important","all:var(--missing,revert)"):
                self.assertIn(declaration,normalized)

    def test_named_cascade_layers_preserve_web_order_and_scope(self):
        result=self.build('@layer reset,theme;@layer theme {Button {color:blue;--ink:blue!important} @layer nested {Label {color:red}}} @layer reset {Button#id {color:red!important} Button::before {content:"R"}} Button {color:var(--ink)}')
        for css in (result["css"]["app://main.css"],result["scoped"]["app://main.css"]):
            normalized=css.replace(" ","")
            self.assertIn("@layerreset,theme;",normalized)
            self.assertIn("@layertheme{",normalized)
            self.assertIn("@layernested{",normalized)
            self.assertIn("@layerreset{",normalized)
            self.assertIn("color:red!important",normalized)
            self.assertIn("::before",normalized)
            self.assertLess(normalized.index("@layerreset,theme;"),normalized.index("@layertheme{"))

    def test_revert_layer_packaging(self):
        result=self.build('@layer early,mid; @layer early {Button {color:green;--ink:green}} @layer mid {Button {color:revert-layer!important;--ink:revert-layer!important;padding-inline-start:var(--missing,revert-layer)} Panel {all:revert-layer}}')
        for css in (result["css"]["app://main.css"],result["scoped"]["app://main.css"]):
            normalized=css.replace(" ","")
            for declaration in ("color:revert-layer!important","--ink:revert-layer!important","padding-inline-start:var(--missing,revert-layer)","all:revert-layer"):
                self.assertIn(declaration,normalized)

    def test_generated_stack_boxes(self):
        result=self.build('Panel::before {content:"";padding:6px;background-color:#123456} Panel > Label:only-child {color:red}')
        for css in (result["css"]["app://main.css"],result["scoped"]["app://main.css"]):
            self.assertIn('::before',css)
            self.assertIn('padding:6px',css.replace(" ",""))
            self.assertIn('background-color:#123456',css.replace(" ",""))
            self.assertNotIn('::before:where',css)

    def test_semantic_element_selectors(self):
        result = self.build("html, :root { color: red } main, section, div, span { padding: 2px }")
        css = result["css"]["app://main.css"]
        self.assertIn("html, :root", css)
        for tag in ("main", "section", "div", "span"):
            self.assertIn(tag + ':where([data-lb="' + tag + '" i]' + (',[data-lb-inline]' if tag in ("span", "br") else "") + ')', css)

    def test_semantic_list_selectors(self):
        result = self.build("ul, ol, li, menu, ListMenu, dl, dt, dd { color: red }")
        css = result["css"]["app://main.css"]
        for tag in ("ul", "ol", "li", "dl", "dt", "dd"):
            self.assertIn(tag + ':where([data-lb="' + tag + '" i])', css)
        self.assertIn('menu:where([data-lb="listmenu" i])', css)
        self.assertNotIn('[data-lb="menu" i]', css)

    def test_form_selectors(self):
        result = self.build("Form, Fieldset, Legend, Label, Output, Meter { color: red }")
        css = result["css"]["app://main.css"]
        for tag in ("form", "fieldset", "legend", "label", "output", "meter"):
            self.assertIn(tag + ':where([data-lb="' + tag + '" i])', css)

    def test_disclosure_selectors(self):
        names=("details","summary")
        result=self.build(", ".join(names)+" {color:red}")
        css=result["css"]["app://main.css"]
        for tag in names:
            self.assertIn(tag+':where([data-lb="'+tag+'" i])',css)

    def test_table_selectors(self):
        names = ("table", "caption", "colgroup", "col", "thead", "tbody", "tfoot", "tr", "th", "td")
        result = self.build(", ".join(names) + " { color: red }")
        css = result["css"]["app://main.css"]
        for tag in names:
            self.assertIn(tag + ':where([data-lb="' + tag + '" i])', css)

    def test_document_selectors(self):
        result = self.build("Window, html, :root, body, h1, p, pre, blockquote, br, hr { color: red }")
        css = result["css"]["app://main.css"]
        self.assertIn('html:where([data-lb="window" i])', css)
        self.assertIn("html, :root, body", css)
        for tag in ("h1", "p", "pre", "blockquote", "br", "hr"):
            self.assertIn(tag + ':where([data-lb="' + tag + '" i]' + (',[data-lb-inline]' if tag in ("span", "br") else "") + ')', css)

    def test_compound_lists(self):
        result = self.build("Button.hot, #never, Panel.player {color:red}")
        css=result["css"]["app://main.css"]
        self.assertIn('button:where([data-lb="button" i]).hot',css)
        self.assertIn('div:where([data-lb="panel" i]).player',css)
        scoped=result["scoped"]["app://main.css"]
        self.assertIn('button:where([data-lb="button" i]):where(:scope, :scope *):where([data-lb], [data-lb-inline]).hot',scoped)
        self.assertIn(':where(:scope, :scope *):where([data-lb], [data-lb-inline])#never',scoped)

    def test_relationship_selectors(self):
        result = self.build("Panel.group > Button.hot + Label, Window > Body > Panel, .host > Button {color:red}")
        css=result["css"]["app://main.css"]
        self.assertIn('div:where([data-lb="panel" i]).group > button:where([data-lb="button" i]).hot + label:where([data-lb="label" i])',css)
        self.assertIn('Body:where(body[data-lb="Body" i]) > :where([data-lb-document-host]) > div:where([data-lb="panel" i])',css)
        self.assertIn('.host:where(body[data-lb="Body" i]) > :where([data-lb-document-host]) > button:where([data-lb="button" i])',css)
        scoped=result["scoped"]["app://main.css"]
        self.assertIn('):where(:scope, :scope *):where([data-lb], [data-lb-inline]).group > button',scoped)
        self.assertIn(':where([data-lb-document-host])',scoped)

    def test_structural_selectors(self):
        result=self.build("Button:nth-of-type(2n+1), Label:empty, Panel > :nth-last-child(-n+2) {color:red}")
        css=result["css"]["app://main.css"]
        self.assertIn(':nth-child(2n+1 of :where([data-lb="button" i]))',css)
        self.assertIn('[data-lb-empty]',css)
        self.assertIn(':nth-last-child(-n+2 of :where([data-lb], [data-lb-inline]))',css)
        self.assertIn(':where(:scope, :scope *)',result["scoped"]["app://main.css"])
        escaped=self.build(r"Panel > Button:nth-of-type(2\6e-1), Button:nth-child(+/**/n) {color:red}")
        self.assertIn(':nth-child(2n-1 of :where([data-lb="button" i]))',escaped["css"]["app://main.css"])
        self.assertIn(':nth-child(+n of :where([data-lb], [data-lb-inline]))',escaped["css"]["app://main.css"])

    def test_attribute_selectors(self):
        result=self.build('Panel[data-state="Ready" s] > Button[data-value^=pre i][data-empty=""], Button[dir=RTL], CheckBox[checked], Label[data-text="a],b" s] {color:red}')
        css=result["css"]["app://main.css"]
        self.assertIn('[data-state="Ready"]',css)
        self.assertIn('[data-value^=pre i]',css)
        self.assertIn('[data-empty=""]',css)
        self.assertIn('[data-lb-a-dir=RTL i]',css)
        self.assertIn('[data-lb-a-checked]',css)
        self.assertIn('[data-text="a],b"]',css)
        self.assertIn('[data-state="Ready"]',result["scoped"]["app://main.css"])
        escaped=self.build(r'Button[d\69 r=RTL s] {color:red}')
        self.assertIn('[data-lb-a-dir=RTL]',escaped["css"]["app://main.css"])
        invalid=self.build('Button[dir^ =RTL] {color:red}')
        self.assertNotIn('[data-lb-a-dir^=RTL',invalid["css"]["app://main.css"])

    def test_functional_selectors(self):
        result=self.build('Panel:has(> Button[data-state=ready] + Label), Button:is(.hot,#absent):not(:where(.cold)), Button:nth-child(2 of Button.hot, Label.active), Panel:has(> Button:nth-child(odd of Button.hot)) {color:red}')
        css=result["css"]["app://main.css"]
        self.assertIn(':has(> button:where([data-lb="button" i]):where([data-lb], [data-lb-inline])[data-state=ready]',css)
        self.assertIn(':is(:where([data-lb], [data-lb-inline]).hot,:where([data-lb], [data-lb-inline])#absent)',css)
        self.assertIn(':not(:where([data-lb], [data-lb-inline]):where(',css)
        self.assertIn(':nth-child(2 of  button:where([data-lb="button" i])',css)
        self.assertIn(':nth-child(odd of  button:where([data-lb="button" i])',css)
        scoped=result["scoped"]["app://main.css"]
        self.assertIn(':has(> button:where([data-lb="button" i]):where(:scope, :scope *):where([data-lb], [data-lb-inline])',scoped)
        self.assertIn('> :where([data-lb-document-host]) >',scoped)

    def test_control_state_selectors(self):
        result = self.build('Button:enabled, SpinBox:disabled, CheckBox:checked + Label, '
                            'Panel:has(> Switch:checked), :nth-child(2 of RadioButton:checked) '
                            '{color:red} [data-name=":checked"] {padding:1px}')
        for css in (result["css"]["app://main.css"], result["scoped"]["app://main.css"]):
            self.assertIn('[data-lb="SpinBox" i]', css)
            self.assertIn(':not([data-lb-a-disabled], [data-lb-a-disabled] *)', css)
            self.assertIn(':is([data-lb-a-disabled], [data-lb-a-disabled] *)', css)
            self.assertIn('[data-lb="Switch" i])[data-lb-a-checked]', css)
            self.assertIn(':has(', css)
            self.assertIn(':nth-child(2 of ', css)
            self.assertIn('[data-name=":checked"]', css)

    def test_open_state_selectors(self):
        result = self.build('Details:open, Dialog:modal, ComboBox:open, Select:open, '
                            'Panel:has(> Popover:popover-open) {color:red} Dialog[open] {padding:1px}')
        for css in (result["css"]["app://main.css"], result["scoped"]["app://main.css"]):
            self.assertIn('[data-lb="Details" i]', css)
            self.assertIn('[data-lb="Dialog" i]):modal', css)
            self.assertIn('[data-lb="Popup" i]):popover-open', css)
            self.assertIn('[data-lb="Select" i]):open', css)
            self.assertIn('[data-lb-a-open]', css)
            self.assertIn(':has(', css)

    def test_validity_selectors(self):
        result = self.build('TextInput:valid, TextArea:invalid + Label, '
                            'Panel:has(> TextInput:invalid) {padding:8px}')
        for css in (result["css"]["app://main.css"], result["scoped"]["app://main.css"]):
            self.assertIn('[data-lb-validation="valid"]', css)
            self.assertIn('[data-lb-validation="invalid"]', css)
            self.assertIn(':where(:not([data-lb-a-disabled], [data-lb-a-disabled] *, [data-lb-a-readonly]))', css)
            self.assertIn(':has(', css)

    def test_form_choice_selectors(self):
        result = self.build('Button:default, CheckBox:default, RadioButton:default, RadioButton:indeterminate, ProgressBar:indeterminate, CheckBox:indeterminate:checked {padding:19px}')
        for css in (result["css"]["app://main.css"], result["scoped"]["app://main.css"]):
            self.assertIn('[data-lb-default]', css)
            self.assertIn('[data-lb-indeterminate]', css)
            self.assertIn('[data-lb="CheckBox" i]',css)

    def test_hyperlink_selectors(self):
        result = self.build('a:any-link {color:green} a:link {color:blue} '
                            'a:visited {color:red} P:has(a:is(:link,:hover)) {padding:8px}')
        for css in (result["css"]["app://main.css"], result["scoped"]["app://main.css"]):
            self.assertIn(':where([data-lb-inline]):any-link', css)
            self.assertIn(':where(:not([data-lb-inline])):visited', css)
            self.assertIn(':has(', css)

    def test_pointer_selectors(self):
        result = self.build('Label:hover + Button, Panel:has(> Label:active), '
                            'Panel:hover {padding:8px}')
        for css in (result["css"]["app://main.css"], result["scoped"]["app://main.css"]):
            self.assertIn(':hover', css)
            self.assertIn(':active', css)
            self.assertIn(':has(', css)

    def test_composite_focus_selectors(self):
        result = self.build('SpinBox:focus, SpinBox:focus-visible, '
                            'Panel:has(> SpinBox:focus) {padding:8px} '
                            'Panel:focus-within {color:red}')
        for css in (result["css"]["app://main.css"], result["scoped"]["app://main.css"]):
            self.assertIn('[data-lb-focus]', css)
            self.assertIn('[data-lb-focus-visible]', css)
            self.assertIn(':has(', css)
            self.assertIn(':focus-within', css)

    def test_range_selectors(self):
        result = self.build('SpinBox:out-of-range + Label, Slider:in-range, '
                            'Panel:has(> SpinBox:out-of-range) {padding:8px}')
        for css in (result["css"]["app://main.css"], result["scoped"]["app://main.css"]):
            self.assertIn('[data-lb-range-state="in-range"]', css)
            self.assertIn('[data-lb-range-state="out-of-range"]', css)
            self.assertIn('[data-lb="SpinBox" i]', css)
            self.assertIn(':has(', css)

    def test_user_validity_selectors(self):
        result = self.build('TextInput:user-valid, TextArea:user-invalid + Label, '
                            'Panel:has(> TextInput:user-invalid) {padding:8px}')
        for css in (result["css"]["app://main.css"], result["scoped"]["app://main.css"]):
            self.assertIn('[data-lb-validation-interacted]', css)
            self.assertIn('[data-lb-validation="valid"]', css)
            self.assertIn('[data-lb-validation="invalid"]', css)
            self.assertIn(':has(', css)

    def test_editor_state_selectors(self):
        result = self.build('TextInput:required, TextArea:optional, Panel:has(> TextInput:read-only), '
                            'SpinBox:read-write, TextInput:placeholder-shown + Label {padding:8px} '
                            'TextInput[required][readonly] {color:red}')
        for css in (result["css"]["app://main.css"], result["scoped"]["app://main.css"]):
            self.assertIn('[data-lb-a-required]', css)
            self.assertIn(':not([data-lb-a-required])', css)
            self.assertIn('[data-lb-a-readonly]', css)
            self.assertIn('[data-lb="SpinBox" i]', css)
            self.assertIn(':placeholder-shown', css)
            self.assertIn(':has(', css)

    def test_direction_selectors(self):
        result = self.build('Label:dir(rtl), Panel:has(> TextInput:dir(LTR)) {color:red} Label:dir(future) {padding:99px} [dir=rtl] {padding:1px}')
        for css in (result["css"]["app://main.css"], result["scoped"]["app://main.css"]):
            self.assertIn('[data-lb-semantic-dir="rtl"]', css)
            self.assertIn('[data-lb-semantic-dir="ltr"]', css)
            self.assertIn('[data-lb-semantic-dir="never"]', css)
            self.assertIn('[data-lb-a-dir=rtl', css)
            self.assertIn(':has(', css)

    def test_language_selectors(self):
        result = self.build('Label:lang(de-DE, "fr-*"), Span:lang("*-Latn"), '
                            'Panel:has(> Label:lang("")) {color:red} '
                            'Label[lang="DE-de"] {padding:8px} '
                            'Label[lang="DE-de" s] {margin:9px}')
        for css in (result["css"]["app://main.css"], result["scoped"]["app://main.css"]):
            self.assertIn('[data-lb-lang-match~="x64652d6465"]', css)
            self.assertIn('[data-lb-lang-match~="x66722d2a"]', css)
            self.assertIn('[data-lb-lang-match~="x2a2d6c61746e"]', css)
            self.assertIn('[data-lb-lang-match~="x"]', css)
            self.assertIn('[data-lb-a-lang="DE-de" i]', css)
            self.assertIn('[data-lb-a-lang="DE-de"]', css)
            self.assertNotIn(':lang(', css)

    def test_picture_selector(self):
        result = self.build("Picture { width: 120px }")
        self.assertIn('picture:where([data-lb="picture" i])', result["css"]["app://main.css"])

    def test_spin_and_separator_selectors(self):
        result = self.build("SpinBox, Separator { color: red }")
        css = result["css"]["app://main.css"]
        for name in ("spinbox", "separator"):
            self.assertIn('div:where([data-lb="' + name + '" i])', css)

    def test_selection_type_selectors(self):
        result = self.build("ComboBox, Select { color: red }")
        css = result["css"]["app://main.css"]
        for name in ("combobox", "select"):
            self.assertIn('select:where([data-lb="' + name + '" i])', css)

    def test_toggle_type_selectors(self):
        result = self.build("CheckBox, RadioButton, Switch { color: red }")
        css = result["css"]["app://main.css"]
        for name in ("checkbox", "radiobutton", "switch"):
            self.assertIn('button:where([data-lb="' + name + '" i])', css)

    def test_relative_import_and_exclusions(self):
        for folder in ("hidden", "private", "styles"):
            (self.resources / folder).mkdir()
            (self.resources / folder / "extra.css").write_text("Label { color: red }")
        data = self.build('@import url("extra.css");', "styles/main.css")
        self.assertEqual(len(data["css"]), 2)
        self.assertEqual(data["css"]["app://styles/extra.css"], data["css"]["app://styles/main.css"])

    def test_layered_imports_preserve_order_scope_and_resources(self):
        (self.resources / "styles").mkdir()
        (self.resources / "styles/child.css").write_text('@layer nested {Label {color:red}} Panel {padding:7px;background-image:url(icon.png)}')
        cli = Path(__file__).resolve().parents[3] / "tools/ladybyte"
        (self.resources / "styles/icon.png").write_bytes(runpy.run_path(str(cli))["png"]((4,5,6)))
        css = '@layer base,theme; @import "styles/child.css" layer(theme.inner); @import url(styles/child.css) layer; @import "styles/child.css" layer(theme.inner);'
        data = self.build(css)
        main = data["css"]["app://main.css"]
        self.assertEqual(main.count("@layer theme.inner{"), 2)
        self.assertEqual(main.count("@layer {"), 1)
        self.assertEqual(main.count("@layer nested"), 3)
        self.assertLess(main.index("@layer base,theme;"),main.index("@layer theme.inner{"))
        self.assertEqual(main.count(data["images"]["app://styles/icon.png"]),3)
        self.assertIn("@layer theme.inner{",data["scoped"]["app://main.css"])
        self.assertIn(":scope",data["scoped"]["app://main.css"])

    def test_css_nesting_preserves_list_specificity_source_order_and_scope(self):
        css = 'Panel.group,#unused {color:red; > Button, &.hot {color:blue} & {color:green} color:black; @layer theme { > Label {padding:7px} }}'
        lowered=bundle.lower_nesting(css)
        self.assertIn(':is(Panel.group, #unused) > Button',lowered.replace('Panel.group,#unused','Panel.group, #unused'))
        self.assertLess(lowered.index("color:red"),lowered.index("color:blue"))
        self.assertLess(lowered.index("color:green"),lowered.index("color:black"))
        self.assertIn("@layer theme",lowered)
        data=self.build(css)
        for key in ("css","scoped"):
            translated=data[key]["app://main.css"]
            self.assertIn(":is(",translated)
            self.assertIn("#unused",translated)
            self.assertIn('button:where([data-lb="button" i])',translated)
            self.assertNotIn("&.hot",translated)
        self.assertIn(":scope",data["scoped"]["app://main.css"])

    def test_standard_scope_projects_roots_limits_and_nested_selectors(self):
        css = ('@scope (Panel.outer) to (Panel.stop) { color:red; '
               '@scope (.inner) { > Button {color:blue} } :scope > Label {color:green} } '
               'Panel.wrapper { @scope (> Panel) { > Label {padding:8px} } }')
        data=self.build(css)
        global_css=data["css"]["app://main.css"]
        component=data["scoped"]["app://main.css"]
        self.assertIn('@scope (div:where([data-lb="panel" i])',global_css)
        self.assertIn('to (',global_css)
        self.assertIn('.stop',global_css)
        self.assertIn(':where(',global_css)
        self.assertIn('color:red',global_css)
        self.assertIn('button:where([data-lb="button" i])',global_css)
        self.assertIn('label:where([data-lb="label" i])',global_css)
        self.assertIn(bundle.COMPONENT_SCOPE_GUARD,component)
        self.assertIn(':is(',component)
        self.assertIn(':where(:scope, :scope *)',component)
        self.assertNotIn('data-lb-component-scope-placeholder',global_css)
        for css in ('@scope () {Label{color:red}}','@scope (.outer) to () {Label{color:red}}',
                    '@scope (.outer::before) {Label{color:red}}','@scope (.outer) to(.limit) {Label{color:red}}'):
            with self.subTest(css=css),self.assertRaises(ValueError):
                self.build(css)

    def test_rootless_scope_uses_document_or_retained_component_root(self):
        result=self.build('@scope {color:red; > Label{color:blue}}')
        self.assertIn('@scope (:root)',result["css"]["app://main.css"])
        self.assertIn('@scope (:scope)',result["scoped"]["app://main.css"])
        self.assertIn('color:red',result["css"]["app://main.css"])

    def test_registered_property_descriptor_blocks_remain_data_and_global(self):
        cli=Path(__file__).resolve().parents[3]/"tools/ladybyte"
        (self.resources/"img.png").write_bytes(runpy.run_path(str(cli))["png"]((4,5,6)))
        css='@property --payload {syntax:"*";inherits:false;initial-value:{image:url(img.png); color:red};} Panel {color:red}'
        data=self.build(css)
        translated=data["css"]["app://main.css"]
        self.assertIn('@property --payload',translated)
        self.assertIn('initial-value:{image:url(',translated)
        self.assertIn(data["images"]["app://img.png"],translated)
        self.assertNotIn("app://main.css",data["scoped"])
        with self.assertRaises(ValueError):
            self.build('@property --payload {syntax:"*";inherits:false;initial-value:{image:url(https://example.org/a.png)};}')

    def test_nested_rules_do_not_reinterpret_custom_property_blocks(self):
        cli=Path(__file__).resolve().parents[3]/"tools/ladybyte"
        (self.resources/"img.png").write_bytes(runpy.run_path(str(cli))["png"]((4,5,6)))
        css='Panel {--data:{color:red; image:url(img.png)}; > Label {color:blue}}'
        data=self.build(css)
        for key in ("css","scoped"):
            translated=data[key]["app://main.css"]
            self.assertIn("--data:{color:red; image:url(",translated)
            self.assertIn(data["images"]["app://img.png"],translated)
            self.assertIn('label:where([data-lb="label" i])',translated)
        with self.assertRaises(ValueError):
            self.build('Panel {--data:{image:url(https://example.org/a.png)}; > Label {color:blue}}')

    def test_nested_selector_references_and_pseudo_runs(self):
        lowered=bundle.lower_nesting('Label, Label::before {color:red; &{color:green} color:blue} Panel {+ Label + &{padding:3px} :not(&){color:red}} &{color:black} Label[data-name="a&b"]{color:red}')
        self.assertIn(':is(Label, Label::before){color:green}',lowered)
        self.assertIn('Label, Label::before{ color:blue}',lowered)
        self.assertIn(':is(Panel) + Label + :is(Panel)',lowered)
        self.assertIn(':where(:scope)',lowered)
        self.assertIn('data-name="a&b"',lowered)
        for css in ("Panel {&Suffix{color:red}}","Panel {@import 'outside.css';}", "Panel {@layer a,b;}"):
            with self.subTest(css=css),self.assertRaises(ValueError):
                self.build(css)

    def test_layered_font_faces_keep_global_order_and_origin(self):
        (self.resources / "theme").mkdir()
        (self.resources / "theme/fonts.css").write_text('@font-face {font-family:Alias;src:url(font.ttf)}')
        (self.resources / "theme/font.ttf").write_bytes(b"\0\1\0\0" + b"test data")
        data=self.build('@layer reset,theme;@import "theme/fonts.css" layer(theme);@layer reset {Label {font-family:Alias}}')
        css=data["css"]["app://main.css"]
        self.assertIn("@layer theme{@font-face",css)
        self.assertIn(data["assets"]["app://theme/font.ttf"],css)
        self.assertNotIn("app://main.css",data["scoped"])

    def test_packaged_feature_query_groups_preserve_nested_cascade(self):
        data = self.build("""
            Label#probe{color:red}
            @supports (color: red) {
              Label#probe{color:green}
              @media (min-width: 700px) {Label#probe{padding:20px}}
            }
            @supports (ladybyte-unknown-feature: yes) {Label#probe{color:red}}
        """)
        css = data["css"]["app://main.css"]
        self.assertIn("@supports (color: red)", css)
        self.assertIn("@media (min-width: 700px)", css)
        self.assertIn("@supports (ladybyte-unknown-feature: yes)", css)
        self.assertEqual(css.count('label:where([data-lb="label" i])#probe'), 4)
        self.assertLess(css.index("color:green"), css.index("padding:20px"))

    def test_packaged_selector_feature_queries_are_strict_and_projected(self):
        (self.resources / "child.css").write_text("Label{padding:9px}")
        data = self.build(r"""
            @import "child.css" supports(selector(Panel > Label));
            @supports s\65 lector(P\61 nel > Label) {Label{color:red}}
            @supports (selector(Body > Panel) and selector(CheckBox:checked)) {Label{color:green}}
            @supports selector(Panel:is(Label, MissingWidget)) {Label{color:pink}}
            @supports not selector(Panel:where(Label, :missing())) {Label{color:blue}}
            @supports (selector(Panel:has(> Label)) or selector(Label:nth-child(2n of Button, Label))) {Label{color:lime}}
            @supports (--probe: selector(MissingWidget)) {Label{color:purple}}
            @supports unknown(selector(MissingWidget)) {Label{color:orange}}
            @supports selector/**/(Panel) {Label{color:gray}}
            @supports selector(Label[data-name="MissingWidget"]):foo {Label{color:black}}
        """)
        for css in (data["css"]["app://main.css"], data["scoped"]["app://main.css"]):
            self.assertIn('selector(div:where([data-lb="panel" i]) > label:where([data-lb="label" i]))', css)
            self.assertIn('selector(Body > div:where([data-lb="panel" i])) and selector(Body:where(body[data-lb="Body" i])', css)
            self.assertIn('selector(button:where([data-lb="checkbox" i]):is(', css)
            self.assertIn("@supports (ladybyte-unknown-feature: yes)", css)
            self.assertIn("@supports not (ladybyte-unknown-feature: yes)", css)
            self.assertIn(":has(>", css)
            self.assertIn(":nth-child(2n of", css)
            self.assertIn("(--probe: selector(MissingWidget))", css)
            self.assertIn("unknown(selector(MissingWidget))", css)
            self.assertIn("selector/**/(Panel)", css)
            self.assertIn('[data-name="MissingWidget"]', css)
        for query in ("Label, Button", "", "Unknown", "Panel:is(Label, > Button)",
                      "Panel:where(Label, :bogus)", "Label:nth-child(1 of Unknown)",
                      "Panel:has(:has(Label))", "Panel:is(Label, #)", "Label::placeholder",
                      "Strong::before", "Label:lang(123)", "Label:dir(auto)", "Panel:lang()",
                      "Panel:is(Label,)", "Panel > > Label", "Label[checked~=]",
                      "Panel:is(Unknown, Label)", "ScrollBar", "input", "Label:nth-child(2147483648n)"):
            with self.subTest(query=query):
                self.assertEqual(bundle.project_selector_query(list(bundle.tokens(query))),bundle.QUERY_FALSE)
        for query in ("Body > Panel", "Window", "Strong", "Label > Em", "Label::before",
                      "TextInput::placeholder", "Dialog::backdrop", "Li::marker",
                      "Label:lang(en, 'fa')", "Label:dir(rtl)", "CheckBox:checked",
                      "Panel:is(Label, Button)", "Panel:has(> Label)", "Label:nth-child(2n of Label, Button)",
                      "Label[name='Unknown']", ".Unknown", "#Unknown"):
            with self.subTest(query=query):
                self.assertNotEqual(bundle.project_selector_query(list(bundle.tokens(query))),bundle.QUERY_FALSE)

    def test_media_conditioned_import_wraps_layer_and_preserves_resource_origin(self):
        (self.resources / "parts").mkdir()
        (self.resources / "parts/responsive.css").write_text(
            '#target{padding:9px} @font-face{font-family:Alias;src:url(face.ttf)}')
        (self.resources / "parts/face.ttf").write_bytes(b"\0\1\0\0test data")
        data=self.build('@import "parts/responsive.css" layer(high) (width >= 700px);'
                        '@layer low{#target{color:red}} @layer high{#target{color:blue}}')
        css=data["css"]["app://main.css"]
        self.assertIn('@media (width >= 700px){@layer high{',css)
        self.assertIn(data["assets"]["app://parts/face.ttf"],css)
        self.assertNotIn("app://main.css",data["scoped"])
        (self.resources / "plain.css").write_text("Label{color:red}")
        data=self.build('@import "plain.css" screen and (orientation:portrait);')
        self.assertIn('@media screen and (orientation:portrait){',data["css"]["app://main.css"])
        data=self.build('@import "plain.css" layer (width >= 700px);')
        self.assertIn('@media (width >= 700px){@layer {',data["css"]["app://main.css"])

    def test_feature_conditioned_imports_preserve_syntax_and_layer_order(self):
        (self.resources / "child.css").write_text("Label#probe{padding:9px}")
        data = self.build(r"""
            @import "child.css" layer(high) s\75 pports(color:red) (width >= 700px);
            @import "child.css" supports(background-image:url(missing.png));
            @import "child.css" supports((color:red) and (width:1px));
            @supports (background-image:url(unavailable.png)) {Label#probe{color:green}}
            @layer low{#probe{color:red}} @layer high{#probe{color:blue}}
        """)
        css=data["css"]["app://main.css"]
        self.assertIn("@supports (color:red){@media (width >= 700px){@layer high{",css)
        self.assertIn("@supports (background-image:url(missing.png)){",css)
        self.assertIn("@supports (color:red) and (width:1px){",css)
        self.assertIn("@supports (background-image:url(unavailable.png))",css)
        self.assertIn("@supports (color:red){@media",data["scoped"]["app://main.css"])
        for bad in (
            '@import "child.css" supports();', '@import "child.css" supports(/**/);',
            '@import "child.css" supports (color:red);', '@import "child.css" supports/**/(color:red);',
            '@import "child.css" supports(color:red) supports(color:blue);',
            '@import "child.css" supports(color:red) layer(high);',
            '@import "child.css" supports(color:red) screen and (x:url(evil));',
            '@import "child.css" screen and supports(color:red);',
            '@supports (color:red){Label{background-image:url(missing.png)}}',
        ):
            with self.subTest(css=bad), self.assertRaises(ValueError):
                self.build(bad)

    def test_layered_import_rejects_bad_grammar_and_external_resources(self):
        (self.resources / "child.css").write_text("Label {color:red}")
        for css in ('@import "child.css" layer();', '@import "child.css" layer(a,b);',
                    '@import "child.css" layer(a .b);', '@import "child.css" layer(inherit);',
                    '@import "child.css" layer(2);', '@import "child.css" layer supports();',
                    '@import "child.css" screen and (foo:url(evil));',
                    '@layer a{} @import "child.css" layer(a);', '@import "child.css"; @layer a; @import "child.css";',
                    '@import "https://example.org/a.css" layer(a);', '@import "main.css" layer(a);'):
            with self.subTest(css=css), self.assertRaises(ValueError):
                self.build(css)

    def test_invalid_styles(self):
        for css in ('@import "main.css";', '@import "no.css";', 'button {', 'X {color: blue]}',
                    'x{background: image-set("https://example.org")}', 'x {background:u\\72l(x)}',
                    'x{background:url(missing.png)}', '/*', '@namespace url(a);'):
            with self.subTest(css=css), self.assertRaises(ValueError):
                self.build(css)

    def test_unsafe_uris(self):
        for uri in ("data:x", "user://x", "cache://x", "app://a/../x", "../x", "/tmp/file",
                    "https://example.org", "foo?x", "foo#x", "%2e%2e/x", "a\\b", "C:/file"):
            with self.subTest(uri=uri), self.assertRaises(ValueError):
                bundle.resolve("app://main.css", uri)

    def test_background_and_order(self):
        (self.resources / "icons").mkdir()
        cli = Path(__file__).resolve().parents[3] / "tools/ladybyte"
        (self.resources / "icons/a.png").write_bytes(runpy.run_path(str(cli))["png"]((4, 5, 6)))
        css = '@import "more.css"; Panel{background:url(icons/a.png)}'
        (self.resources / "more.css").write_text("Panel { padding: 2px }")
        data = self.build(css)
        result = data["css"]["app://main.css"]
        self.assertIn(data["images"]["app://icons/a.png"], result)
        self.assertLess(result.index("padding"), result.index("background"))
        self.assertEqual(data, self.build(css))
        (self.resources / "icons/a.png").unlink()
        self.build("")
        self.assertFalse(list((self.root / "site/assets").iterdir()))

    def test_wrong_content(self):
        (self.resources / "invalid.png").write_text("unexpected content")
        with self.assertRaisesRegex(ValueError, "Invalid asset format"):
            self.build("")


if __name__ == "__main__":
    unittest.main()
