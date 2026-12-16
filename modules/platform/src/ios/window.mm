#import <QuartzCore/QuartzCore.h>
#import <UIKit/UIKit.h>
#include <detail/surface.h>

using namespace ladybyte::platform;
@interface LBFrame : NSObject {
  @public
	std::function<bool()> frame;
}
@end
@implementation LBFrame
- (void)tick:(CADisplayLink *)link {
	auto callback = frame;
	if (!callback())
		[link invalidate];
}
@end

@interface LBView : UIView <UIKeyInput>
@property(nonatomic, assign) ladybyte::platform::detail::Surface *target;
@end
@implementation LBView
- (void)didMoveToWindow {
	[super didMoveToWindow];
	if (!_target)
		return;
	if (self.window) {
		_target->emit(SurfaceCreated{});
		[self setNeedsLayout];
	} else {
		_target->emit(SurfaceDestroyed{});
	}
}
- (BOOL)canBecomeFirstResponder {
	return YES;
}
- (BOOL)hasText {
	return YES;
}
- (void)insertText:(NSString *)text {
	if (_target)
		_target->emit(TextInput{std::string(
			text.UTF8String,
			[text lengthOfBytesUsingEncoding:NSUTF8StringEncoding])});
}
- (void)deleteBackward {
	if (_target) {
		_target->emit(KeyPressed{42, 8});
		_target->emit(KeyReleased{42, 8});
	}
}
- (void)safeAreaInsetsDidChange {
	[super safeAreaInsetsDidChange];
	if (_target) {
		auto insets = self.safeAreaInsets;
		std::vector<ladybyte::core::u64> screens;
		for (UIScreen *screen in UIScreen.screens)
			screens.push_back(
				reinterpret_cast<uintptr_t>((__bridge void *) screen));
		_target->emit(WindowPropertiesChanged{
			.displayId = _target->syncDisplays(
				screens, reinterpret_cast<uintptr_t>(
							 (__bridge void *) self.window.screen)),
			.safeArea =
				Insets{insets.left, insets.top, insets.right, insets.bottom},
		});
	}
}
- (void)layoutSubviews {
	[super layoutSubviews];
	if (!_target || !self.window)
		return;
	auto   size	 = self.bounds.size;
	double scale = self.window.screen.scale;
	_target->emit(WindowScaleChanged{scale});
	_target->emit(WindowResized{int(size.width), int(size.height)});
	_target->emit(
		SurfaceResized{int(size.width * scale), int(size.height * scale)});
}
- (void)contacts:(NSSet<UITouch *> *)touches {
	if (!_target)
		return;
	for (UITouch *touch in touches) {
		auto contact = reinterpret_cast<intptr_t>((__bridge void *) touch);
		auto p		 = [touch locationInView:self];
		switch (touch.phase) {
			case UITouchPhaseBegan:
				_target->emitTouch<TouchStarted>(contact, {p.x, p.y});
				break;
			case UITouchPhaseMoved:
				_target->emitTouch<TouchMoved>(contact, {p.x, p.y});
				break;
			case UITouchPhaseEnded:
				_target->emitTouch<TouchEnded>(contact, {p.x, p.y});
				break;
			case UITouchPhaseCancelled:
				_target->emitTouch<TouchCancelled>(contact, {p.x, p.y});
				break;
			default:
				break;
		}
	}
}
- (void)touchesBegan:(NSSet<UITouch *> *)set withEvent:(UIEvent *)event {
	[self contacts:set];
}
- (void)touchesMoved:(NSSet<UITouch *> *)set withEvent:(UIEvent *)event {
	[self contacts:set];
}
- (void)touchesEnded:(NSSet<UITouch *> *)set withEvent:(UIEvent *)event {
	[self contacts:set];
}
- (void)touchesCancelled:(NSSet<UITouch *> *)set withEvent:(UIEvent *)event {
	[self contacts:set];
}
- (void)pressesBegan:(NSSet<UIPress *> *)set withEvent:(UIPressesEvent *)event {
	if (@available(iOS 13.4, *))
		for (UIPress *press in set)
			if (_target && press.key)
				_target->emit(KeyPressed{unsigned(press.key.keyCode),
										 unsigned(press.key.keyCode)});
	[super pressesBegan:set withEvent:event];
}
- (void)pressesEnded:(NSSet<UIPress *> *)set withEvent:(UIPressesEvent *)event {
	if (@available(iOS 13.4, *))
		for (UIPress *press in set)
			if (_target && press.key)
				_target->emit(KeyReleased{unsigned(press.key.keyCode),
										  unsigned(press.key.keyCode)});
	[super pressesEnded:set withEvent:event];
}
- (void)notify:(NSNotification *)note API_AVAILABLE(ios(13.0)) {
	if (!_target)
		return;
	if ([note.name isEqual:UISceneDidActivateNotification]) {
		_target->emit(ApplicationActivated{});
		_target->emit(WindowFocused{});
	}
	if ([note.name isEqual:UISceneWillDeactivateNotification]) {
		_target->emit(WindowUnfocused{});
		_target->emit(ApplicationDeactivated{});
	}
	if ([note.name isEqual:UIApplicationDidEnterBackgroundNotification]) {
		_target->emit(ApplicationEnteredBackground{});
		_target->emit(ApplicationSuspended{});
	}
	if ([note.name isEqual:UIApplicationWillEnterForegroundNotification]) {
		_target->emit(ApplicationEnteredForeground{});
		_target->emit(ApplicationResumed{});
	}
	if ([note.name isEqual:UIApplicationDidReceiveMemoryWarningNotification])
		_target->emit(ApplicationLowMemory{});
	if ([note.name isEqual:UIScreenDidConnectNotification] ||
		[note.name isEqual:UIScreenDidDisconnectNotification] ||
		[note.name isEqual:UIScreenModeDidChangeNotification]) {
		[self safeAreaInsetsDidChange];
	}
}
@end

namespace ladybyte::platform::detail {
	core::u64 hostedPrimaryDisplay() { return reinterpret_cast<uintptr_t>((__bridge void *)UIScreen.mainScreen); }

	std::vector<core::u64> hostedDisplays() {
		std::vector<core::u64> displays;
		for (UIScreen *screen in UIScreen.screens)
			displays.push_back(
				reinterpret_cast<uintptr_t>((__bridge void *)screen));
		return displays;
	}

	std::shared_ptr<void>
	installHostedDisplayNotifications(std::function<void()> onChange,
									  bool &observerAvailable) {
		observerAvailable = false;
		struct State {
			std::atomic_bool active{true};
			std::function<void()> callback;
			std::vector<id> tokens;
			~State() {
				active.store(false, std::memory_order_release);
				for (id token : tokens)
					[NSNotificationCenter.defaultCenter removeObserver:token];
			}
		};
		try {
			auto state = std::make_shared<State>();
			state->callback = std::move(onChange);
			const std::weak_ptr<State> weak = state;
			for (NSNotificationName name in @[
					 UIScreenDidConnectNotification,
					 UIScreenDidDisconnectNotification,
					 UIScreenModeDidChangeNotification]) {
				id token = [NSNotificationCenter.defaultCenter
					addObserverForName:name
							object:nil
							 queue:nil
						usingBlock:^(NSNotification *) {
						auto invoke = ^{
							auto locked = weak.lock();
							if (locked && locked->active.load(
											  std::memory_order_acquire))
								locked->callback();
						};
						if (NSThread.isMainThread)
							invoke();
						else
							dispatch_async(dispatch_get_main_queue(), invoke);
					}];
				if (!token)
					return {};
				try {
					state->tokens.push_back(token);
				} catch (...) {
					[NSNotificationCenter.defaultCenter removeObserver:token];
					throw;
				}
			}
			observerAvailable = true;
			return state;
		} catch (...) {
			return {};
		}
	}
}

namespace ladybyte::platform::detail {
	struct Frames final : FrameDriver {
		CADisplayLink *link = nil;
		~Frames() {
			[link invalidate];
		}
	};
	std::unique_ptr<FrameDriver> schedule(std::function<bool()> callback) {
		if (!NSThread.isMainThread)
			return {};
		LBFrame *frame = [LBFrame new];
		frame->frame   = std::move(callback);
		auto driver	   = std::make_unique<Frames>();
		driver->link   = [CADisplayLink displayLinkWithTarget:frame
													 selector:@selector(tick:)];
		[driver->link addToRunLoop:NSRunLoop.mainRunLoop
						   forMode:NSRunLoopCommonModes];
		return driver;
	}
	struct Mobile final : Surface {
		Mobile() : Surface(WindowBackend::UIKit) {
		}
		UIWindow *window = nil;
		LBView	 *view	 = nil;
		~Mobile() override {
			if (view)
				[NSNotificationCenter.defaultCenter removeObserver:view];
			view.target	  = nullptr;
			window.hidden = YES;
		}
		bool keyboardVisible(bool show) override {
			return show ? [view becomeFirstResponder]
						: [view resignFirstResponder];
		}
		CALayer		*frameLayer = nil;
		Presentation present(PixelBuffer p) override {
			if (!available())
				return Presentation::unavailable;
			@autoreleasepool {
				auto data = CFDataCreate(
					nullptr, reinterpret_cast<const UInt8 *>(p.bytes.data()),
					p.bytes.size());
				if (!data)
					return Presentation::failed;
				auto provider = CGDataProviderCreateWithCFData(data);
				CFRelease(data);
				if (!provider)
					return Presentation::failed;
				auto space = CGColorSpaceCreateDeviceRGB();
				auto image = CGImageCreate(
					p.width, p.height, 8, 32, p.stride, space,
					kCGBitmapByteOrder32Host |
						(uint32_t) kCGImageAlphaPremultipliedFirst,
					provider, nullptr, false, kCGRenderingIntentDefault);
				CGColorSpaceRelease(space);
				CGDataProviderRelease(provider);
				if (!image)
					return Presentation::failed;
				UIView *host = window.rootViewController.view;
				[CATransaction begin];
				[CATransaction setDisableActions:YES];
				if (!frameLayer) {
					frameLayer = [CALayer layer];
					[host.layer addSublayer:frameLayer];
				}
				frameLayer.frame	= host.bounds;
				frameLayer.contents = (__bridge ::id) image;
				[CATransaction commit];
				CGImageRelease(image);
				return host ? Presentation::presented
							: Presentation::unavailable;
			}
		}
		bool available() const override {
			return view.window != nil;
		}
		bool maintain() override {
			if (@available(iOS 13.0, *))
				return window.windowScene != nil;
			return false;
		}
		bool perform(WindowAction action) override {
			if (action != WindowAction::show && action != WindowAction::hide)
				return false;
			window.hidden = action == WindowAction::hide;
			emit(WindowPropertiesChanged{.visible = !window.hidden});
			return true;
		}
		void attached() override {
			if (@available(iOS 13.0, *)) {
				view		= [[LBView alloc] initWithFrame:window.bounds];
				view.target = this;
				view.multipleTouchEnabled	   = YES;
				window.rootViewController.view = view;
				[view setNeedsLayout];
				[view safeAreaInsetsDidChange];
				emit(WindowPropertiesChanged{
					.visible = !window.hidden,
					.active = window.windowScene.activationState == UISceneActivationStateForegroundActive,
				});
				for (NSString *name in @[
						 UISceneDidActivateNotification,
						 UISceneWillDeactivateNotification
					 ])
					[NSNotificationCenter.defaultCenter
						addObserver:view
						   selector:@selector(notify:)
							   name:name
							 object:window.windowScene];
				for (NSString *name in @[
						 UIApplicationDidEnterBackgroundNotification,
						 UIApplicationWillEnterForegroundNotification,
						 UIApplicationDidReceiveMemoryWarningNotification,
						 UIScreenDidConnectNotification,
						 UIScreenDidDisconnectNotification,
						 UIScreenModeDidChangeNotification
					 ])
					[NSNotificationCenter.defaultCenter
						addObserver:view
						   selector:@selector(notify:)
							   name:name
							 object:nil];
			}
		}
	};
	Owned createNative(const WindowConfig &config) {
		if (!NSThread.isMainThread || !config.host ||
			(config.backend != WindowBackend::Automatic &&
			 config.backend != WindowBackend::UIKit))
			return {};
		if (@available(iOS 13.0, *)) {
			auto scene		= (__bridge UIWindowScene *) config.host;
			auto surface	= std::make_unique<Mobile>();
			surface->window = [[UIWindow alloc] initWithWindowScene:scene];
			if (!surface->window)
				return {};
			surface->window.rootViewController = [UIViewController new];
			surface->window.backgroundColor	   = UIColor.blackColor;
			[surface->window makeKeyAndVisible];
			return surface;
		}
		return {};
	}

} // namespace ladybyte::platform::detail
