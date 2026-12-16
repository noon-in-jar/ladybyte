#include <ladybyte/core/io/logging/log_id.h>
#include <ladybyte/core/types.h>
#include <ladybyte/ui.h>

#include <algorithm>
#include <utility>

namespace ladybyte::ui {
	namespace {
		Size shrink(Size s, Insets i) {
			return {std::max(0., s.width - i.left - i.right),
			        std::max(0., s.height - i.top - i.bottom)};
		}

		Rect inset(Rect r, Insets i) {
			auto s = shrink({r.width, r.height}, i);
			return {r.x + i.left, r.y + i.top, s.width, s.height};
		}

		core::f64 offset(Alignment a, core::f64 spare) {
			return a == Alignment::center ? spare / 2 : a == Alignment::end ? spare : 0;
		}

		core::f64 limit(core::f64 value, core::f64 low, core::f64 high) {
			return std::max({0., low, std::min(high, value)});
		}

		using Node = std::shared_ptr<Widget>;
	}  // namespace

	void Widget::bind(const std::shared_ptr<View>& v) {
		view = v;
		focus = hover = down = false;
		for (auto& child : items) {
			child->bind(v);
		}
	}

	bool Widget::add(const Ptr& child) {
		if (!child || !child->owner.expired() || !child->view.expired() ||
		    weak_from_this().expired()) {
			return false;
		}
		for (auto p = shared_from_this(); p; p = p->parent()) {
			if (p == child) {
				return false;
			}
		}
		items.push_back(child);
		child->owner = weak_from_this();
		child->bind(view.lock());
		invalidate(true);
		return true;
	}

	bool Widget::remove(Ptr child) {
		auto it = std::find(items.begin(), items.end(), child);
		if (it == items.end()) {
			return false;
		}
		if (auto v = view.lock()) {
			v->cancel(child.get());
		}
		items.erase(it);
		child->owner.reset();
		child->bind({});
		invalidate(true);
		return true;
	}

	void Widget::setBox(Box b) {
		box_ = b;
		invalidate(true);
	}

	void Widget::setVisible(bool v) {
		if (shown == v) {
			return;
		}
		shown = v;
		if (!shown) {
			if (auto p = view.lock()) {
				p->cancel(this);
			}
		}
		invalidate(true);
	}

	void Widget::setEnabled(bool v) {
		if (active == v) {
			return;
		}
		active = v;
		if (!active) {
			if (auto p = view.lock()) {
				p->cancel(this);
			}
		}
		invalidate();
	}

	bool Widget::enabled() const {
		auto p = parent();
		return active && (!p || p->enabled());
	}

	void Widget::invalidate(bool layout) {
		if (auto p = view.lock()) {
			p->invalidate(layout);
		}
	}

	Size Widget::measure(Size available) {
		if (!shown) {
			return desired = {};
		}
		auto [pad, m, min, max, h, v, clip] = box_;
		auto space = shrink(available, m);
		space.width = std::min(space.width, max.width);
		space.height = std::min(space.height, max.height);
		auto content = measureContent(shrink(space, pad));
		return desired = {limit(content.width + pad.left + pad.right, min.width, space.width) +
		                      m.left + m.right,
		                  limit(content.height + pad.top + pad.bottom, min.height, space.height) +
		                      m.top + m.bottom};
	}

	void Widget::arrange(Rect slot) {
		if (!shown) {
			bounds = {};
			return;
		}
		auto [pad, m, min, max, h, v, clip] = box_;
		auto r = inset(slot, m);
		auto natural = shrink(desired, m);
		core::f64 w = limit(h == Alignment::stretch ? r.width : std::min(natural.width, r.width),
		                    min.width,
		                    max.width);
		core::f64 height =
		    limit(v == Alignment::stretch ? r.height : std::min(natural.height, r.height),
			      min.height,
			      max.height);
		bounds = {r.x + offset(h, r.width - w), r.y + offset(v, r.height - height), w, height};
		arrangeContent(inset(bounds, pad));
	}

	Size Widget::measureContent(Size s) {
		Size result{};
		for (auto& child : children()) {
			if (child->parent().get() == this && child->visible()) {
				auto n = child->measure(s);
				result.width = std::max(n.width, result.width);
				result.height = std::max(n.height, result.height);
			}
		}
		return result;
	}

	void Widget::arrangeContent(Rect r) {
		for (auto& c : children()) {
			if (c->parent().get() == this) {
				c->arrange(r);
			}
		}
	}

	Widget::Ptr Widget::hitTest(Point p) {
		if (!shown || !active || (box_.clip && !bounds.contains(p))) {
			return {};
		}
		for (auto it = items.rbegin(); it != items.rend(); ++it) {
			if (auto hit = (*it)->hitTest(p)) {
				return hit;
			}
		}
		return bounds.contains(p) ? weak_from_this().lock() : nullptr;
	}

	void Widget::render(Painter& p, const Theme& t) {
		if (!shown || bounds.width <= 0 || bounds.height <= 0) {
			return;
		}
		p.save();
		if (box_.clip) {
			p.clip(bounds);
		}
		p.save();
		paint(p, t);
		p.restore();
		for (auto& c : children()) {
			if (c->parent().get() == this) {
				c->render(p, t);
			}
		}
		p.restore();
	}

	void Panel::paint(Painter& p, const Theme&) {
		auto path = Path{}.rectangle(geometry());
		p.fill(path, background);
		if (border) {
			p.stroke(path, *border);
		}
	}

	Size Stack::measureContent(Size s) {
		bool vertical = direction == Direction::vertical;
		core::f64 main = 0, cross = 0;
		bool first = true;
		for (auto& child : children()) {
			if (child->parent().get() == this && child->visible()) {
				auto n = child->measure(s);
				main += (first ? 0 : spacing) + (vertical ? n.height : n.width);
				first = false;
				cross = std::max(cross, vertical ? n.width : n.height);
			}
		}
		return vertical ? Size{cross, main} : Size{main, cross};
	}

	void Stack::arrangeContent(Rect r) {
		bool vertical = direction == Direction::vertical;
		auto list = children();
		core::f64 total = 0, flex = 0;
		int count = 0;
		for (auto& c : list) {
			if (c->visible()) {
				auto b = c->box();
				auto n = c->measured();
				auto m = b.margin;
				core::f64 extent = vertical ? n.height : n.width;
				core::f64 minimum = vertical ? b.minimum.height + m.top + m.bottom
				                             : b.minimum.width + m.left + m.right;
				total += extent;
				flex += std::max(0., extent - minimum);
				++count;
			}
		}
		core::f64 deficit =
		    total + std::max(0, count - 1) * spacing - (vertical ? r.height : r.width);
		core::f64 ratio = flex > 0 ? std::clamp(deficit / flex, 0., 1.) : 0;
		for (auto& c : list) {
			if (c->parent().get() == this && c->visible()) {
				auto n = c->measured();
				auto b = c->box();
				auto m = b.margin;
				auto slot = r;
				if (vertical) {
					slot.height =
					    n.height -
					    ratio * std::max(0., n.height - b.minimum.height - m.top - m.bottom);
					r.y += slot.height + spacing;
				} else {
					slot.width = n.width -
					             ratio * std::max(0., n.width - b.minimum.width - m.left - m.right);
					r.x += slot.width + spacing;
				}
				c->arrange(slot);
			}
		}
	}

	void Label::setText(std::string text) {
		if (value != text) {
			value = std::move(text);
			invalidate(true);
		}
	}

	Size Label::measureContent(Size s) {
		auto m = TextLayout(value, style, s.width).metrics();
		return {m.width, m.height};
	}

	void Label::paint(Painter& p, const Theme&) {
		auto r = inset(geometry(), box().padding);
		TextLayout l(value, style, r.width);
		p.text(l, {r.x, r.y + (r.height - l.metrics().height) / 2});
	}

	Button::Button(std::string text)
	    : Label(std::move(text)) {
		style.alignment = Alignment::center;
		setBox({.padding = {14, 9, 14, 9}});
	}

	void Button::activate() {
		if (enabled() && visible()) {
			if (auto fn = clicked) {
				fn();
			}
		}
	}

	void Button::paint(Painter& p, const Theme& t) {
		auto r = geometry();
		auto bg = !enabled() ? t.disabled : pressed() ? t.pressed : hovered() ? t.hover : t.accent;
		p.fill(Path{}.rectangle(r, 6), bg);
		if (focused()) {
			p.stroke(Path{}.rectangle(inset(r, {3, 3, 3, 3}), 4), {t.onAccent, 1});
		}
		auto s = style;
		s.color = t.onAccent;
		r = inset(r, box().padding);
		TextLayout layout(text(), s, r.width);
		p.text(layout, {r.x, r.y + (r.height - layout.metrics().height) / 2});
	}

	core::Result<void, image::ImageError> ImageView::setImage(image::ImageView pixels) {
		auto surface = Image::fromImage(pixels);
		if (!surface) {
			return std::unexpected(surface.error());
		}
		source = std::move(*surface);
		invalidate(true);
		return {};
	}

	Size ImageView::measureContent(Size s) {
		auto i = source.pixels();
		if (!i.valid()) {
			return {};
		}
		core::f64 factor = std::min({1., s.width / i.width, s.height / i.height});
		return {i.width * factor, i.height * factor};
	}

	void ImageView::paint(Painter& p, const Theme&) {
		if (!source) {
			return;
		}
		auto r = inset(geometry(), box().padding);
		p.clip(r);
		if (fit != Fit::stretch) {
			auto i = source.pixels();
			auto x = r.width / i.width, y = r.height / i.height;
			auto factor = fit == Fit::contain ? std::min(x, y) : std::max(x, y);
			core::f64 w = i.width * factor, h = i.height * factor;
			r = {r.x + offset(horizontal, r.width - w), r.y + offset(vertical, r.height - h), w, h};
		}
		p.image(source, r);
	}

	struct View::Impl {
		app::Application& app;
		app::WindowId id;
		Node root;
		std::weak_ptr<app::EventQueue> queue;
		core::events::Subscription subscription;
		std::shared_ptr<app::Application::Redraw> redraw;
		std::weak_ptr<Widget> focused, hovered, captured;
		enum class Input {
			mouse,
			touch,
			key
		};
		Input input{};
		app::DeviceId device{};
		core::u64 contact{};
		bool scheduled{}, layout = true, paint = true, dead{};
		core::Size count{};
		Surface frame;
		app::Presentation status = app::Presentation::unavailable;

		Impl(app::Application& a, app::WindowId id, Node root)
		    : app(a),
		      id(id),
		      root(std::move(root)),
		      queue(a.publisher()) {}
	};

	View::View(app::Application& a, app::WindowId id, Node root)
	    : state(std::make_unique<Impl>(a, id, std::move(root))) {}

	View::~View() {
		state->root->bind({});
	}

	std::shared_ptr<View> View::attach(app::Application& a, app::WindowId id, Node root) {
		if (!root || root->parent() || !root->view.expired()) {
			return {};
		}
		auto v = std::shared_ptr<View>(new View(a, id, root));
		auto weak = v->weak_from_this();
		auto& s = *v->state;
		s.redraw = std::make_shared<app::Application::Redraw>([weak] {
			if (auto v = weak.lock()) {
				v->invalidate();
			}
		});
		if (!a.onRedraw(id, s.redraw)) {
			return {};
		}
		root->bind(v);
		s.subscription = a.events().subscribe<app::Event>(
		    [weak](const app::Event& e, core::events::DispatchContext& ctx) {
			    if (auto v = weak.lock()) {
				    v->route(e, ctx);
			    }
		    },
		    {.stage = app::Stage::Ui});
		v->invalidate(true);
		return v;
	}

	core::Size View::frames() const {
		return state->count;
	}

	app::Presentation View::result() const {
		return state->status;
	}

	void View::invalidate(bool layout) {
		auto& s = *state;
		s.layout |= layout;
		s.paint = true;
		auto q = s.queue.lock();
		if (s.dead || s.scheduled || !q || q->closed()) {
			return;
		}
		s.scheduled = s.app.schedule({}, [weak = weak_from_this()] {
			if (auto v = weak.lock()) {
				v->draw();
			}
		});
	}

	void View::draw() {
		auto& s = *state;
		s.scheduled = false;
		auto w = s.app.window(s.id);
		if (s.dead || !w || !w->surface || w->minimized || !s.app.visible() ||
		    s.app.lifecycle() != app::Lifecycle::running || w->width <= 0 || w->height <= 0 ||
		    w->pixelWidth <= 0 || w->pixelHeight <= 0) {
			s.status = app::Presentation::unavailable;
			return;
		}
		auto size = *w;
		if (std::exchange(s.layout, false)) {
			s.root->measure({core::f64(size.width), core::f64(size.height)});
			s.root->arrange({0, 0, core::f64(size.width), core::f64(size.height)});
		}
		if (!std::exchange(s.paint, false) && s.frame) {
			s.status = s.app.present(s.id, s.frame.pixels());
			return;
		}
		auto old = s.frame.pixels();
		if (old.width != size.pixelWidth || old.height != size.pixelHeight) {
			s.frame = Surface(size.pixelWidth, size.pixelHeight);
		}
		if (!s.frame) {
			s.status = app::Presentation::invalid;
			return;
		}
		Painter p(s.frame);
		p.clear(theme.background);
		p.scale(core::f64(size.pixelWidth) / size.width, core::f64(size.pixelHeight) / size.height);
		s.root->render(p, theme);
		++s.count;
		s.status = p.valid() ? s.app.present(s.id, s.frame.pixels()) : app::Presentation::failed;
		if (s.status == app::Presentation::failed || s.status == app::Presentation::unsupported) {
			core::io::logging::logId(core::io::logging::LogLevel::Warning,
			                         "Software presentation failed for window ",
			                         s.id.value);
		}
	}

	void View::cancel(Widget* subtree) {
		auto& s = *state;
		auto clear = [&](auto& ref, bool Widget::* flag) {
			auto w = ref.lock();
			for (auto p = w; p; p = p->parent()) {
				if (!subtree || p.get() == subtree) {
					ref.reset();
					w.get()->*flag = false;
					invalidate();
					break;
				}
			}
		};
		clear(s.focused, &Widget::focus);
		clear(s.hovered, &Widget::hover);
		clear(s.captured, &Widget::down);
	}

	void View::route(const app::Event& e, core::events::DispatchContext& ctx) {
		using namespace app;
		using Input = Impl::Input;
		auto& s = *state;
		if (s.dead || (e.metadata.window && e.metadata.window != s.id)) {
			return;
		}
		if (e.get<WindowDestroyed>()) {
			cancel();
			s.dead = true;
			s.subscription.reset();
			s.frame = {};
			s.status = app::Presentation::unavailable;
			return;
		}
		if (const auto* window = s.app.window(s.id)) {
			const auto current = window->surfaceIdentity;
			if (const auto* lost = e.get<SurfaceDestroyed>();
			    current && lost && lost->surface < current) {
				return;
			}
			if (const auto* created = e.get<SurfaceCreated>();
			    created && created->surface != current) {
				return;
			}
			if (const auto* resized = e.get<SurfaceResized>();
			    resized && resized->surface != current) {
				return;
			}
			if (e.is<FramebufferResized>() && e.metadata.surface && e.metadata.surface != current) {
				return;
			}
		}
		if (e.get<ApplicationSuspended>() || e.get<ApplicationDeactivated>() ||
		    e.get<ApplicationEnteredBackground>() || e.get<WindowUnfocused>() ||
		    e.get<SurfaceDestroyed>() || e.get<WindowMinimized>()) {
			cancel();
			if (e.get<SurfaceDestroyed>()) {
				s.frame = {};
				s.status = app::Presentation::unavailable;
			}
			return;
		}
		if (e.get<WindowCreated>() || e.get<SurfaceCreated>() || e.get<WindowResized>() ||
		    e.get<WindowScaleChanged>() || e.get<SurfaceResized>() || e.get<FramebufferResized>() ||
		    e.get<WindowRestored>() || e.get<WindowMaximized>() || e.get<ApplicationResumed>() ||
		    e.get<ApplicationEnteredForeground>()) {
			invalidate(true);
			return;
		}
		if (e.metadata.window != s.id) {
			return;
		}
		auto set = [&](auto& ref, Node next, bool Widget::* flag) {
			auto prev = ref.lock();
			if (prev == next) {
				return;
			}
			if (prev) {
				prev.get()->*flag = false;
			}
			ref = next;
			if (next) {
				next.get()->*flag = true;
			}
			invalidate();
		};
		auto release = [&] {
			set(s.captured, {}, &Widget::down);
		};
		auto focus = [&](Node w) {
			if (s.focused.lock() != w) {
				release();
			}
			set(s.focused, w, &Widget::focus);
		};
		auto bubble = [&](Node w) {
			while (w && w->view.lock().get() == this && w->enabled() && w->shown) {
				auto parent = w->parent();
				if (w->event(e)) {
					ctx.markHandled();
					return true;
				}
				if (w->parent() != parent) {
					break;
				}
				w = parent;
			}
			return false;
		};
		if (e.get<MouseLeft>() || e.get<MouseCaptureLost>()) {
			set(s.hovered, {}, &Widget::hover);
		}
		if (e.get<MouseCaptureLost>() && s.input == Input::mouse) {
			release();
		}
		if (auto c = e.get<TouchCancelled>(); c && s.input == Input::touch &&
		                                      s.contact == c->contact.value &&
		                                      s.device == e.metadata.device) {
			release();
		}
		auto win = s.app.window(s.id);
		if (!win || !win->surface || win->minimized || !s.app.visible() ||
		    s.app.lifecycle() != app::Lifecycle::running) {
			return;
		}
		auto begin = [&](Node w, Input input, core::u64 code) {
			if (!w || !s.captured.expired() || ctx.handled() || e.metadata.synthetic ||
			    w->view.lock().get() != this || !w->enabled()) {
				return;
			}
			for (auto p = w; p; p = p->parent()) {
				if (!p->shown) {
					return;
				}
			}
			focus(w);
			s.input = input;
			s.device = e.metadata.device;
			s.contact = code;
			set(s.captured, w, &Widget::down);
			ctx.markHandled();
		};
		auto end = [&](Node hit, Input input, core::u64 code) {
			auto w = s.captured.lock();
			if (!w || s.input != input || s.device != e.metadata.device || s.contact != code) {
				return;
			}
			release();
			bool activate = !ctx.handled() && !e.metadata.synthetic && w == hit && w->enabled() &&
			                w->view.lock().get() == this;
			ctx.markHandled();
			if (activate) {
				w->activate();
			}
		};
		if (auto k = e.get<KeyPressed>()) {
			if (ctx.handled() || e.metadata.synthetic || bubble(s.focused.lock())) {
				return;
			}
			if (k->physical == 43 || k->logical == 9) {
				std::vector<Node> order;
				auto visit = [&](auto&& self, Node w) -> void {
					if (!w->visible() || !w->enabled()) {
						return;
					}
					if (w->focusable()) {
						order.push_back(w);
					}
					for (auto c : w->children()) {
						self(self, c);
					}
				};
				visit(visit, s.root);
				if (order.empty()) {
					return;
				}
				if (k->modifiers & 1) {
					std::reverse(order.begin(), order.end());
				}
				auto it = std::find(order.begin(), order.end(), s.focused.lock());
				focus(it == order.end() || ++it == order.end() ? order.front() : *it);
				ctx.markHandled();
			} else if (k->physical == 40 || k->physical == 44 || k->logical == 13 ||
			           k->logical == 32) {
				begin(s.focused.lock(), Input::key, k->physical ? k->physical : k->logical);
			}
			return;
		}
		if (auto k = e.get<KeyReleased>()) {
			if (!ctx.handled()) {
				bubble(s.focused.lock());
			}
			end(s.focused.lock(), Input::key, k->physical ? k->physical : k->logical);
			return;
		}
		if (e.get<KeyRepeated>() || e.get<TextInput>()) {
			if (!ctx.handled()) {
				bubble(s.focused.lock());
			}
			return;
		}
		Point pos{};
		Input input = Input::mouse;
		core::u64 code{};
		bool press = false, up = false;
		if (auto p = e.get<MouseButtonPressed>()) {
			pos = p->position;
			press = p->button == app::Button::Left;
		} else if (auto p = e.get<MouseButtonReleased>()) {
			pos = p->position;
			up = p->button == app::Button::Left;
		} else if (auto p = e.get<MouseMoved>()) {
			if (p->relative) {
				return;
			}
			pos = p->position;
		} else if (auto p = e.get<TouchStarted>()) {
			pos = p->position;
			input = Input::touch;
			code = p->contact.value;
			press = true;
		} else if (auto p = e.get<TouchMoved>()) {
			pos = p->position;
			input = Input::touch;
			code = p->contact.value;
		} else if (auto p = e.get<TouchEnded>()) {
			pos = p->position;
			input = Input::touch;
			code = p->contact.value;
			up = true;
		} else {
			return;
		}
		auto hit = s.root->hitTest(pos);
		auto target = hit;
		while (target && !target->focusable()) {
			target = target->parent();
		}
		if (input == Input::mouse) {
			set(s.hovered, target, &Widget::hover);
		}
		auto captured = s.captured.lock();
		bool match =
		    captured && input == s.input && code == s.contact && s.device == e.metadata.device;
		if (!ctx.handled() && !e.metadata.synthetic) {
			bubble(match ? captured : hit);
		}
		if (up) {
			end(target, input, code);
		} else if (press && !ctx.handled() && s.captured.expired()) {
			if (target) {
				begin(target, input, code);
			} else {
				focus({});
			}
		} else if (match && s.captured.lock() == captured &&
		           captured->down != (target == captured)) {
			captured->down = target == captured;
			invalidate();
		}
	}
}  // namespace ladybyte::ui
