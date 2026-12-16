#include <ladybyte/core/types.h>

#include <cstring>

#include <android/choreographer.h>
#include <android/configuration.h>
#include <android/input.h>
#include <android/looper.h>
#include <android/native_activity.h>
#include <android/native_window.h>
#include <detail/keys.h>
#include <detail/surface.h>

namespace ladybyte::platform::detail {
// A posted choreographer callback cannot be withdrawn. Only a weak reference
// crosses the callback boundary.
#if __ANDROID_API__ >= 24
	struct Frames final : FrameDriver {
		using Callback = std::function<bool()>;
		std::shared_ptr<Callback> callback;

		static void tick(long, void* data) {
			std::unique_ptr<std::weak_ptr<Callback>> ref(
			    static_cast<std::weak_ptr<Callback>*>(data));
			if (auto fn = ref->lock(); fn && (*fn)()) {
				AChoreographer_postFrameCallback(AChoreographer_getInstance(), tick, ref.release());
			}
		}
	};
#endif
	std::unique_ptr<FrameDriver> schedule(std::function<bool()> fn) {
#if __ANDROID_API__ >= 24
		auto choreographer = AChoreographer_getInstance();
		if (!choreographer) {
			return {};
		}
		auto frames = std::make_unique<Frames>();
		frames->callback = std::make_shared<Frames::Callback>(std::move(fn));
		AChoreographer_postFrameCallback(
		    choreographer, Frames::tick, new std::weak_ptr<Frames::Callback>(frames->callback));
		return frames;
#else
		return {};
#endif
	}

	struct AndroidSurface final : Surface {
		ANativeWindow* window{};
		ANativeActivity* activity{};
		ANativeActivityCallbacks saved{};
		AInputQueue* input{};

		explicit AndroidSurface(ANativeWindow* host, ANativeActivity* a)
		    : Surface(WindowBackend::Android),
		      window(host),
		      activity(a) {
			if (window) {
				ANativeWindow_acquire(window);
			}
		}

		~AndroidSurface() override {
			if (input) {
				AInputQueue_detachLooper(input);
			}
			if (activity && activity->instance == this) {
				*activity->callbacks = saved;
				activity->instance = nullptr;
			}
			if (window) {
				ANativeWindow_release(window);
			}
		}

		PlatformCapabilities features() const override {
			auto caps = Surface::features();
			caps.keyboard = caps.touch = caps.scale = activity != nullptr;
			return caps;
		}

		bool available() const override {
			return window != nullptr;
		}

		Presentation present(PixelBuffer p) override {
			if (!window) {
				return Presentation::unavailable;
			}
			if (ANativeWindow_getFormat(window) != WINDOW_FORMAT_RGBA_8888 &&
			    ANativeWindow_setBuffersGeometry(window, 0, 0, WINDOW_FORMAT_RGBA_8888)) {
				return Presentation::unsupported;
			}
			ANativeWindow_Buffer dst{};
			if (ANativeWindow_lock(window, &dst, nullptr)) {
				return Presentation::failed;
			}
			bool ok = dst.bits && dst.width == p.width && dst.height == p.height &&
			          dst.stride >= p.width && dst.stride <= INT32_MAX / 4 / p.height &&
			          dst.format == WINDOW_FORMAT_RGBA_8888;
			if (ok) {
				for (int y = 0; y < p.height; y++) {
					for (int x = 0; x < p.width; x++) {
						uint32_t v;
						std::memcpy(&v, p.bytes.data() + y * p.stride + x * 4, 4);
						static_cast<uint32_t*>(dst.bits)[y * dst.stride + x] =
						    (v & 0xff00ff00) | ((v & 255) << 16) | ((v >> 16) & 255);
					}
				}
			}
			return ANativeWindow_unlockAndPost(window) || !ok ? Presentation::failed
			                                                  : Presentation::presented;
		}

		bool maintain() override {
			return activity || (window && ANativeWindow_getWidth(window) > 0 &&
			                    ANativeWindow_getHeight(window) > 0);
		}

		bool keyboardVisible(bool show) override {
			if (!activity) {
				return false;
			}
			if (show) {
				ANativeActivity_showSoftInput(activity, 0);
			} else {
				ANativeActivity_hideSoftInput(activity, 0);
			}
			return true;
		}

		core::f64 scale = 1;

		void resize() {
			if (activity) {
				auto config = AConfiguration_new();
				if (config) {
					AConfiguration_fromAssetManager(config, activity->assetManager);
					int density = AConfiguration_getDensity(config);
					AConfiguration_delete(config);
					if (density > 0 && density < 0xfffe) {
						scale = density / 160.;
					}
					emit(WindowScaleChanged{scale});
				}
			}
			if (!window) {
				return;
			}
			auto w = ANativeWindow_getWidth(window), h = ANativeWindow_getHeight(window);
			emit(WindowResized{int(w / scale), int(h / scale)});
			emit(SurfaceResized{w, h});
		}

		bool translate(AInputEvent* e) {
			const auto source =
			    (core::u64{static_cast<core::u32>(AInputEvent_getDeviceId(e))} << 32) |
			    static_cast<core::u32>(AInputEvent_getSource(e));
			if (AInputEvent_getType(e) == AINPUT_EVENT_TYPE_KEY) {
				unsigned key = AKeyEvent_getKeyCode(e), scan = AKeyEvent_getScanCode(e);
				auto physical = scan ? scanPosition(scan) : 0x20000u + key;
				unsigned meta = AKeyEvent_getMetaState(e);
				unsigned mods = !!(meta & AMETA_SHIFT_ON) | (!!(meta & AMETA_CTRL_ON) << 1) |
				                (!!(meta & AMETA_ALT_ON) << 2) | (!!(meta & AMETA_META_ON) << 3);
				if (AKeyEvent_getAction(e) == AKEY_EVENT_ACTION_UP) {
					emit(KeyReleased{physical, key, mods});
				} else if (AKeyEvent_getRepeatCount(e)) {
					emit(KeyRepeated{physical, key, mods});
				} else {
					emit(KeyPressed{physical, key, mods});
				}
				return false;
			}
			if (AInputEvent_getType(e) != AINPUT_EVENT_TYPE_MOTION) {
				return false;
			}
			auto action = AMotionEvent_getAction(e);
			auto kind = action & AMOTION_EVENT_ACTION_MASK;
			for (size_t i = 0; i < AMotionEvent_getPointerCount(e); ++i) {
				if (kind != AMOTION_EVENT_ACTION_MOVE && kind != AMOTION_EVENT_ACTION_CANCEL &&
				    i != ((action & AMOTION_EVENT_ACTION_POINTER_INDEX_MASK) >>
				          AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT)) {
					continue;
				}
				auto id = AMotionEvent_getPointerId(e, i);
				Point p{AMotionEvent_getX(e, i) / scale, AMotionEvent_getY(e, i) / scale};
				switch (kind) {
					case AMOTION_EVENT_ACTION_DOWN:
					case AMOTION_EVENT_ACTION_POINTER_DOWN:
						emitTouch<TouchStarted>(id, p, {}, source);
						break;
					case AMOTION_EVENT_ACTION_UP:
					case AMOTION_EVENT_ACTION_POINTER_UP:
						emitTouch<TouchEnded>(id, p, {}, source);
						break;
					case AMOTION_EVENT_ACTION_MOVE:
						emitTouch<TouchMoved>(id, p, {}, source);
						break;
					case AMOTION_EVENT_ACTION_CANCEL:
						emitTouch<TouchCancelled>(id, p, {}, source);
						break;
					default:
						return false;
				}
			}
			return true;
		}

		static AndroidSurface& from(ANativeActivity* a) {
			return *static_cast<AndroidSurface*>(a->instance);
		}

		void attached() override {
			emit(WindowPropertiesChanged{.visible = available()});
			resize();
			if (!activity) {
				return;
			}
			activity->instance = this;
			auto& c = *activity->callbacks;
			saved = c;
			c.onNativeWindowCreated = [](ANativeActivity* a, ANativeWindow* w) {
				auto& s = from(a);
				if (s.window == w) {
					return;
				}
				if (s.window) {
					s.emit(SurfaceDestroyed{});
					ANativeWindow_release(s.window);
				}
				s.window = w;
				ANativeWindow_acquire(w);
				s.emit(SurfaceCreated{});
				s.emit(WindowPropertiesChanged{.visible = true});
				s.resize();
			};
			c.onNativeWindowDestroyed = [](ANativeActivity* a, ANativeWindow* w) {
				auto& s = from(a);
				if (s.window != w) {
					return;
				}
				s.window = nullptr;
				s.emit(SurfaceDestroyed{});
				s.emit(WindowPropertiesChanged{.visible = false});
				ANativeWindow_release(w);
			};
			c.onNativeWindowRedrawNeeded = [](ANativeActivity* a, ANativeWindow* w) {
				auto& s = from(a);
				if (s.window == w) {
					s.notifyRedraw();
				}
			};
			c.onNativeWindowResized = [](ANativeActivity* a, ANativeWindow* w) {
				auto& s = from(a);
				if (s.window == w) {
					s.resize();
				}
			};
			c.onWindowFocusChanged = [](ANativeActivity* a, int focused) {
				if (focused) {
					from(a).emit(WindowFocused{});
				} else {
					from(a).emit(WindowUnfocused{});
				}
			};
			c.onLowMemory = [](ANativeActivity* a) {
				from(a).emit(ApplicationLowMemory{});
			};
			c.onConfigurationChanged = [](ANativeActivity* a) {
				from(a).emit(DisplayConfigurationChanged{});
				from(a).resize();
			};
			c.onStart = [](ANativeActivity* a) {
				from(a).emit(ApplicationEnteredForeground{});
			};
			c.onStop = [](ANativeActivity* a) {
				from(a).emit(ApplicationEnteredBackground{});
			};
			c.onPause = [](ANativeActivity* a) {
				from(a).emit(ApplicationSuspended{});
			};
			c.onResume = [](ANativeActivity* a) {
				from(a).emit(ApplicationResumed{});
			};
			c.onDestroy = [](ANativeActivity* a) {
				auto& s = from(a);
				s.emit(ApplicationQuitRequested{});
				if (s.input) {
					AInputQueue_detachLooper(s.input);
					s.input = nullptr;
					s.cancelContacts();
				}
				s.activity = nullptr;
				a->instance = nullptr;
				*a->callbacks = s.saved;
			};
			c.onInputQueueCreated = [](ANativeActivity* a, AInputQueue* q) {
				auto& s = from(a);
				if (s.input == q) {
					return;
				}
				if (s.input) {
					AInputQueue_detachLooper(s.input);
					s.cancelContacts();
				}
				s.input = q;
				AInputQueue_attachLooper(
				    q,
				    ALooper_forThread(),
				    ALOOPER_POLL_CALLBACK,
				    [](int, int, void* data) {
					    auto& s = *static_cast<AndroidSurface*>(data);
					    AInputEvent* e;
					    while (AInputQueue_getEvent(s.input, &e) >= 0) {
						    if (AInputQueue_preDispatchEvent(s.input, e)) {
							    continue;
						    }
						    bool handled = s.translate(e);
						    AInputQueue_finishEvent(s.input, e, handled);
					    }
					    return 1;
				    },
				    &s);
			};
			c.onInputQueueDestroyed = [](ANativeActivity* a, AInputQueue* q) {
				AInputQueue_detachLooper(q);
				auto& s = from(a);
				if (s.input == q) {
					s.input = nullptr;
					s.cancelContacts();
				}
			};
		}
	};

	Owned createNative(const WindowConfig& config) {
		if (config.backend != WindowBackend::Automatic &&
		    config.backend != WindowBackend::Android) {
			return {};
		}
		auto a = static_cast<ANativeActivity*>(config.activity);
		if (a && (config.host || a->instance || !ALooper_forThread())) {
			return {};
		}
		if (!a && !config.host) {
			return {};
		}
		auto surface =
		    std::make_unique<AndroidSurface>(static_cast<ANativeWindow*>(config.host), a);
		if (!surface->maintain()) {
			return {};
		}
		return surface;
	}
}  // namespace ladybyte::platform::detail
