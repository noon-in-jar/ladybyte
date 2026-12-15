#include <detail/surface.h>
#include <emscripten.h>
#include <emscripten/html5.h>
#include <ladybyte/core/types.h>

namespace ladybyte::platform::detail {

	EM_JS(bool, configureCanvas,
		  (const char *selector, const char *title, int width, int height), {
			  try {
				  const canvas = document.querySelector(UTF8ToString(selector));
				  if (!(canvas instanceof HTMLCanvasElement))
					  return false;
				  canvas.width	= width;
				  canvas.height = height;

				  document.title = UTF8ToString(title);
				  return true;
			  } catch (error) {
				  return false;
			  }
	});

	struct Animation final : FrameDriver {
		using Callback = std::function<bool()>;
		std::shared_ptr<Callback> callback;
		long					  ticket{};
		~Animation() {
			if (ticket)
				emscripten_cancel_animation_frame(ticket);
		}
		static EM_BOOL tick(core::f64, void *data) {
			auto &self	= *static_cast<Animation *>(data);
			self.ticket = 0;
			auto fn		= self.callback;
			if ((*fn)() && fn.use_count() > 1)
				self.ticket = emscripten_request_animation_frame(tick, data);
			return EM_FALSE;
		}
	};
	std::unique_ptr<FrameDriver> schedule(std::function<bool()> callback) {
		auto result = std::make_unique<Animation>();
		result->callback =
			std::make_shared<Animation::Callback>(std::move(callback));
		result->ticket =
			emscripten_request_animation_frame(Animation::tick, result.get());
		return result;
	}
	extern "C" EMSCRIPTEN_KEEPALIVE void lbBrowserEvent(Surface *s, int kind,
														core::f64 x, core::f64 y,
														int code, int mods,
														const char *text) {
		Point p{x, y};
		switch (kind) {
			case 0:
				s->emit(WindowFocused{});
				break;
			case 1:
				s->emit(WindowUnfocused{});
				break;
			case 2:
				s->emit(
					KeyPressed{unsigned(code), unsigned(x), unsigned(mods)});
				break;
			case 3:
				s->emit(
					KeyReleased{unsigned(code), unsigned(x), unsigned(mods)});
				break;
			case 4:
				s->emit(
					KeyRepeated{unsigned(code), unsigned(x), unsigned(mods)});
				break;
			case 5:
				s->emit(MouseButtonPressed{Button(code), p});
				break;
			case 6:
				s->emit(MouseButtonReleased{Button(code), p});
				break;
			case 7:
				s->motion(p);
				break;
			case 8:
				s->emit(MouseScrolled{p, code ? ScrollUnit::Lines
											  : ScrollUnit::Pixels});
				break;
			case 9:
				s->emitTouch<TouchStarted>(code, p);
				break;
			case 10:
				s->emitTouch<TouchMoved>(code, p);
				break;
			case 11:
				s->emitTouch<TouchEnded>(code, p);
				break;
			case 12:
				s->emitTouch<TouchCancelled>(code, p);
				break;
			case 13:
				s->emit(TextInput{text ? text : ""});
				break;
			case 14:
				s->emit(TextCompositionStarted{});
				break;
			case 15:
				s->emit(TextCompositionUpdated{text ? text : ""});
				break;
			case 16:
				if (text && *text)
					s->emit(TextCompositionEnded{});
				else
					s->emit(TextCompositionCancelled{});
				break;
			case 17:
				s->emit(WindowResized{int(x), int(y)});
				s->emit(FramebufferResized{code, mods});
				break;
			case 18:
				s->emit(WindowScaleChanged{x});
				break;
			case 19:
				s->emit(ApplicationEnteredBackground{});
				s->emit(ApplicationSuspended{});
				break;
			case 20:
				s->emit(ApplicationEnteredForeground{});
				s->emit(ApplicationResumed{});
				break;
			case 21:
				s->emit(MouseCaptureLost{});
				break;
			case 27:
				s->emit(DisplayConfigurationChanged{});
				break;
			case 22:
				s->emit(WindowPropertiesChanged{.fullscreen = x != 0});
				s->emit(DisplayConfigurationChanged{});
				break;
			case 23:
				s->emit(MouseMoved{{}, {x, y}, true});
				break;
			case 24:
				s->emit(MouseEntered{});
				break;
			case 25:
				s->emit(MouseLeft{});
				break;
		}
	}
	// clang-format off
EM_JS_DEPS(lbEventStrings, "$lengthBytesUTF8,$stringToUTF8,$UTF8ToString");
EM_JS(void, observe,(const char* selector,void* target,bool fullscreen,bool lock),{
const name=UTF8ToString(selector);
const c=document.querySelector(name);
let active=true;
const abort=new AbortController();
const input=document.createElement('textarea');
input.style.cssText='position:fixed;left:0;top:0;width:1px;height:1px;opacity:0;pointer-events:none';
document.body.appendChild(input);
const listen=(node,type,fn)=>node.addEventListener(type,fn,{signal:abort.signal});
function send(kind,x=0,y=0,code=0,mods=0,text=''){
if(!active || document.querySelector(name)!==c)return;
let str=0;
if(text){
    const size=lengthBytesUTF8(text)+1;
    str=_lbBrowserTextBuffer(target,size);
    if(!str)return;
    stringToUTF8(text,str,size);
}
_lbBrowserEvent(target,kind,x,y,code,mods,str);
}
const old=c.getAttribute('tabindex');
if(c.tabIndex<0)c.tabIndex=0;
const hash=t=>{let v=0;for(let i=0;i<t.length;i++)v=(Math.imul(v,31)+t.charCodeAt(i))|0;return v;};
function physical(code){
if(/^Key[A-Z]$/.test(code))return 4+code.charCodeAt(3)-65;
if(/^Digit[0-9]$/.test(code))return 30+(Number(code[5])+9)%10;
const keys={Enter:40,Escape:41,Backspace:42,Tab:43,Space:44,ArrowRight:79,ArrowLeft:80,ArrowDown:81,ArrowUp:82};
return keys[code]||(hash(code)|65536);
}
for(const el of [c,input]){
listen(el,'focus',()=>send(0));
listen(el,'blur',()=>send(1));
for(const type of ['keydown','keyup'])listen(el,type,e=>send(type==='keyup'?3:e.repeat?4:2,e.key.length===1?e.key.charCodeAt(0):hash(e.key)>>>0,0,physical(e.code),e.shiftKey|e.ctrlKey<<1|e.altKey<<2|e.metaKey<<3));
}
listen(input,'compositionstart',()=>send(14));
listen(input,'compositionupdate',e=>send(15,0,0,0,0,e.data));
listen(input,'compositionend',e=>{send(16,0,0,0,0,e.data);if(e.data)send(13,0,0,0,0,e.data);input.value='';});
listen(input,'input',e=>{if(!e.isComposing&&e.inputType!=='insertCompositionText'&&e.inputType!=='insertFromComposition'){if(e.data)send(13,0,0,0,0,e.data);input.value='';}});
listen(c,'pointerenter',()=>send(24));
listen(c,'pointerleave',()=>send(25));
for(const [i,type] of ['pointerdown','pointermove','pointerup','pointercancel'].entries()){
listen(c,type,e=>{
const r=c.getBoundingClientRect();
if(i===0){
if(fullscreen&&c.requestFullscreen&&!document.fullscreenElement)c.requestFullscreen().catch(()=>{});
if(lock&&c.requestPointerLock&&document.pointerLockElement!==c)c.requestPointerLock();
if(document.activeElement!==input)c.focus();c.setPointerCapture(e.pointerId);}
if(document.pointerLockElement===c&&i===1){send(23,e.movementX,e.movementY);return;}
if(e.pointerType==='touch')send(9+i,e.clientX-r.left,e.clientY-r.top,e.pointerId);
else send([5,7,6,21][i],e.clientX-r.left,e.clientY-r.top,e.button);
});}
listen(c,'wheel',e=>send(8,e.deltaX,e.deltaY,e.deltaMode));
listen(document,'visibilitychange',()=>send(document.hidden?19:20));
listen(document,'fullscreenchange',()=>send(22,document.fullscreenElement===c?1:0));
send(22,document.fullscreenElement===c?1:0);
listen(document,'pointerlockchange',()=>send(document.pointerLockElement===c?27:21));
let ratio=0,width=-1,height=-1;
function resize(){
const d=window.devicePixelRatio||1;
if(width===c.clientWidth&&height===c.clientHeight&&ratio===d)return;
width=c.clientWidth;height=c.clientHeight;ratio=d;
c.width=Math.round(width*d);c.height=Math.round(height*d);
send(18,d);send(17,width,height,c.width,c.height);
}
const observer=new ResizeObserver(resize);
if(!c.style.width&&c.clientWidth===c.width)c.style.width=c.width+'px';
if(!c.style.height&&c.clientHeight===c.height)c.style.height=c.height+'px';
observer.observe(c);listen(window,'resize',resize);resize();
if(!Module['lbHosts'])Module['lbHosts']=new Map();
Module['lbHosts'].set(target,{input,c,resize,dispose(){
active=false;abort.abort();observer.disconnect();input.remove();
if(old===null)c.removeAttribute('tabindex');else c.setAttribute('tabindex',old);
}});
});
EM_JS(void, detach,(void* target),{
const hosts=Module['lbHosts'];
if(hosts&&hosts.has(target)){hosts.get(target).dispose();hosts.delete(target);}
});
EM_JS(bool, sameCanvas, (const char* selector, void* target), {
const host=Module['lbHosts']?.get(target);
return !!host && document.querySelector(UTF8ToString(selector))===host.c;
});
EM_JS(bool, focusInput,(void* target,bool show),{
const h=Module['lbHosts'].get(target);
const node=show?h.input:h.c;node.focus();return document.activeElement===node;
});
// clang-format on
EM_JS(bool, toggleFullscreen, (const char *selector), {
	const canvas = document.querySelector(UTF8ToString(selector));
	if (!canvas) return false;
	const exit = document.fullscreenElement === canvas;
	if (exit ? !document.exitFullscreen
	         : !canvas.requestFullscreen || !navigator.userActivation?.isActive)
		return false;
	const request = exit ? document.exitFullscreen() : canvas.requestFullscreen();
	request.catch(() => {});
	return true;
});
EM_JS(int, drawPixels, (const char *name, const void *ptr, int w, int h), {
	try {
		const ctx = document.querySelector(UTF8ToString(name)).getContext("2d");
		if (!ctx)
			return 0;
		const frame = ctx.createImageData(w, h);
		const d		= frame.data;
		for (let i = 0; i < d.length; i += 4) {
			const j = ptr + i, a = HEAPU8[j + 3];
			d[i + 3] = a;
			if (a) {
				d[i]	 = HEAPU8[j + 2] * 255 / a;
				d[i + 1] = HEAPU8[j + 1] * 255 / a;
				d[i + 2] = HEAPU8[j] * 255 / a;
			}
		}
		ctx.putImageData(frame, 0, 0);
		return 1;
	} catch (e) {
		return 0;
	}
});
struct Browser final : Surface {
	explicit Browser(const WindowConfig &config) :
		Surface(WindowBackend::Web), selector(config.canvas),
		fullscreen(config.fullscreenOnPress), lock(config.lockPointerOnPress) {
	}
	void attached() override {
		observing = true;
		observe(selector.c_str(), this, fullscreen, lock);
	}
	~Browser() override {
		if (observing)
			detach(this);
	}
	bool observing{};
	bool perform(WindowAction action) override {
		return action == WindowAction::fullscreen && maintain() &&
			   toggleFullscreen(selector.c_str());
	}
	bool keyboardVisible(bool show) override {
		return maintain() && focusInput(this, show);
	}
	Presentation present(PixelBuffer p) override {

		return maintain() && drawPixels(selector.c_str(), p.bytes.data(),
										p.width, p.height)
				   ? Presentation::presented
				   : Presentation::unavailable;
	}
	bool maintain() override {
		return sameCanvas(selector.c_str(), this);
	}
	std::string selector;
	std::string textBuffer;
	bool		fullscreen, lock;
};

// The event copies the text synchronously. Keep the staging bytes on the
// window so JavaScript never needs to import the native heap allocator.
extern "C" EMSCRIPTEN_KEEPALIVE char *lbBrowserTextBuffer(Browser *window,
														  size_t   size) {
	if (!size)
		return nullptr;
	try {
		window->textBuffer.resize(size);
		return window->textBuffer.data();
	} catch (...) {
		return nullptr;
	}
}

Owned createNative(const WindowConfig &config) {
	if (config.backend != WindowBackend::Automatic &&
		config.backend != WindowBackend::Web)
		return {};
	if (config.canvas.find('\0') != std::string::npos ||
		!configureCanvas(config.canvas.c_str(), config.title.c_str(),
						 config.width, config.height))
		return {};
	return std::make_unique<Browser>(config);
}

} // namespace ladybyte::platform::detail
