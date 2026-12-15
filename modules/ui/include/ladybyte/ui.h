/// @file
/// @brief CPU rendering and retained widgets for the application thread.
#pragma once

#include <ladybyte/graphics/geometry.h>
#include <ladybyte/core/types.h>
#include <filesystem>
#include <ladybyte/app/application.h>
#include <ladybyte/canvas.h>
#include <ladybyte/text.h>
#include <vector>
/// @brief CPU drawing, text layout and retained widgets for the application
/// thread.
namespace ladybyte::ui {

	// Preserve source compatibility for applications using the UI header.
	using ::ladybyte::text::Alignment;
	using graphics::Color;
	using ::ladybyte::text::Font;
	using ::ladybyte::text::FontDescription;
	using ::ladybyte::text::FontManager;
	using ::ladybyte::text::FontMetrics;
	using ::ladybyte::text::TextLayout;
	using ::ladybyte::text::TextMetrics;
	using ::ladybyte::text::TextStyle;

	/// @brief A position or displacement in logical coordinates.
	using graphics::Point;
	using graphics::Size;
	using graphics::Rect;
	/// @brief Distances from the four edges of a rectangle.
	struct Insets {
		/// @brief Distance from the left edge.
		core::f64 left{};
		/// @brief Distance from the top edge.
		core::f64 top{};
		/// @brief Distance from the right edge.
		core::f64 right{};
		/// @brief Distance from the bottom edge.
		core::f64 bottom{};
	};
	using graphics::Transform;
	using canvas::Brush;
	using canvas::Filter;
	using canvas::Gradient;
	using canvas::Painter;
	using canvas::Path;
	using canvas::Pen;
	/// @brief Borrowed view of image storage, including row padding.
	using ImageData = app::PixelBuffer;
	/// @brief Channel order and alpha encoding of a raw image.
	using ImageFormat = app::PixelFormat;
	/// @brief Canvas surface with the UI's legacy window pixel adapter.
	class Image : public canvas::Surface {
	  public:
		using canvas::Surface::Surface;
		Image() = default;
		/// @brief Share the Canvas surface without copying pixels.
		Image(canvas::Surface surface) : canvas::Surface(std::move(surface)) {
		}
		/// @brief Borrow native premultiplied pixels for window presentation.
		ImageData pixels() const;
		/// @brief Copy source pixels into an independent drawing surface.
		static core::Result<Image, image::ImageError> fromImage(image::ImageView);
		/// @brief Create a resampled copy.
		Image scaled(int width, int height, Filter filter = Filter::bilinear) const {
			return canvas::Surface::scaled(width, height, filter);
		}
		/// @brief Copy an in-bounds pixel rectangle.
		Image cropped(int x, int y, int width, int height) const {
			return canvas::Surface::cropped(x, y, width, height);
		}
	};
	using Surface = Image;
	/// @brief Decode images from borrowed bytes or a file using a selectable
	/// decoder.
	class ImageLoader {
	  public:
		/// @brief Read encoded bytes during the call and return an owned image
		/// or an empty result.
		using Decoder = std::function<Image(core::ByteView)>;
		/// @brief Copy validated rows and premultiply straight RGBA input.
		static Image raw(ImageData);
		/// @brief Decode a PNG of at most 64 MiB. Return an empty image on
		/// invalid input.
		static Image png(core::ByteView);
		/// @brief Decode a supported container and preserve codec errors.
		static core::Result<Image, image::ImageError> decodeImage(core::ByteView);
		/// @brief Load a supported container and preserve codec and I/O errors.
		static core::Result<Image, image::ImageError>
		loadImage(const std::filesystem::path &);
		/// @brief Use automatic format detection.
		ImageLoader();
		/// @brief Select a custom decoder for file().
		explicit ImageLoader(Decoder decoder) :
			decode(std::move(decoder)) {
		}
		/// @brief Read up to 64 MiB and decode the file. Read failures return
		/// an empty image.
		Image file(const std::filesystem::path &) const;
		/// @brief Decoder invoked by file(). Replace it to support another
		/// encoding.
		Decoder decode;
	};
	/// @brief Path-keyed image cache with a byte budget and at most 256 entries.
	class ImageCache {
		std::map<std::filesystem::path, Image> entries;
		core::Size								   used{}, budget;

	  public:
		/// @brief Limit retained pixel storage to the specified number of
		/// bytes.
		explicit ImageCache(core::Size bytes = 16 << 20) : budget(bytes) {
		}
		/// @brief Share a cached image or decode the path. Oversized images
		/// bypass the cache.
		Image load(const std::filesystem::path &);
		/// @brief Drop cached references. Other image owners keep their pixels.
		void clear() {
			entries.clear();
			used = 0;
		}
	};
	/// @brief Default application and control colors supplied to widget paint
	/// callbacks.
	struct Theme {
		/// @brief Window clear color.
		Color background{.97, .97, .99};
		/// @brief General foreground for custom widgets.
		Color foreground{.09, .1, .18};
		/// @brief Idle button fill.
		Color accent{.2, .25, .68};
		/// @brief Hovered button fill.
		Color hover{.29, .34, .8};
		/// @brief Pressed button fill.
		Color pressed{.1, .14, .5};
		/// @brief Disabled button fill.
		Color disabled{.52, .52, .57};
		/// @brief Button text and focus ring.
		Color onAccent{1, 1, 1};
	};
	/// @brief Layout constraints in logical units. Size limits include padding
	/// and exclude margins.
	struct Box {
		/// @brief Space inside the bounds.
		Insets padding{};
		/// @brief Space outside the bounds.
		Insets margin{};
		/// @brief Smallest permitted bounds.
		Size minimum{};
		/// @brief Largest permitted bounds.
		Size maximum{1e9, 1e9};
		/// @brief Horizontal placement within the slot.
		Alignment horizontal = Alignment::stretch;
		/// @brief Vertical placement within the slot.
		Alignment vertical = Alignment::stretch;
		/// @brief Clip painting and hit testing of descendants to the widget
		/// bounds.
		bool clip = true;
	};
	class View;
	/// @brief Retained node with shared children and a weak parent link.
	/// Create nodes with std::make_shared before adding them to a tree.
	class Widget : public std::enable_shared_from_this<Widget> {
		friend class View;
		using Ptr = std::shared_ptr<Widget>;
		std::weak_ptr<Widget> owner;
		std::vector<Ptr>	  items;
		std::weak_ptr<View>	  view;
		Box					  box_;
		Size				  desired{};
		Rect				  bounds{};
		bool shown = true, active = true, focus{}, hover{}, down{};
		void bind(const std::shared_ptr<View> &);
		void render(Painter &, const Theme &);

	  public:
		/// @brief Construct a visible, enabled and unattached node.
		Widget() = default;
		/// @brief Tree identity cannot be copied.
		Widget(const Widget &) = delete;
		/// @brief Assignment would invalidate parent and view relationships.
		Widget &operator=(const Widget &) = delete;
		/// @brief Release ownership of child nodes.
		virtual ~Widget() = default;
		/// @brief Append an unattached child. Reject null nodes, cycles and
		/// existing ownership.
		bool add(const Ptr &);
		/// @brief Detach a direct child and cancel interactions in its subtree.
		/// @return False if the node was not a direct child.
		bool remove(Ptr);
		/// @brief Return a snapshot in paint order, keeping the listed nodes
		/// alive.
		std::vector<Ptr> children() const {
			return items;
		}
		/// @brief Lock the parent reference, returning null for a root or
		/// detached node.
		Ptr parent() const {
			return owner.lock();
		}
		/// @brief Return the last arranged rectangle in window coordinates.
		Rect geometry() const {
			return bounds;
		}
		/// @brief Return the last requested size including margins.
		Size measured() const {
			return desired;
		}
		/// @brief Copy the current layout constraints.
		Box box() const {
			return box_;
		}
		/// @brief Replace constraints and request a new layout.
		void setBox(Box);
		/// @brief Show or hide the subtree. Hiding cancels focus and capture.
		void setVisible(bool);
		/// @brief Enable or disable input for the subtree and request
		/// repainting.
		void setEnabled(bool);
		/// @brief Read this node's visibility flag independently of its
		/// ancestors.
		bool visible() const {
			return shown;
		}
		/// @brief Check that this node and all its ancestors are enabled.
		bool enabled() const;
		/// @brief Report whether this node holds keyboard focus.
		bool focused() const {
			return focus;
		}
		/// @brief Report whether this node is the current mouse hover target.
		bool hovered() const {
			return hover;
		}
		/// @brief Report whether a captured interaction is displaying its
		/// pressed state.
		bool pressed() const {
			return down;
		}
		/// @brief Request repainting. Pass true when content changes may affect
		/// layout.
		void invalidate(bool layout = false);
		/// @brief Measure within the available size and cache the result
		/// including margins.
		Size measure(Size);
		/// @brief Resolve margins, alignment and size limits within a
		/// window-space slot.
		void arrange(Rect);
		/// @brief Return the topmost visible, enabled hit in the subtree or
		/// null.
		Ptr hitTest(Point);
		/// @brief Override to participate in focus traversal and default
		/// activation.
		virtual bool focusable() const {
			return false;
		}
		/// @brief Handle a routed event. Return true to mark it handled and
		/// stop widget bubbling.
		virtual bool event(const app::Event &) {
			return false;
		}
		/// @brief Perform the default action after a valid release.
		virtual void activate() {
		}

	  protected:
		/// @brief Measure content inside the padding. By default take the
		/// largest child extents.
		virtual Size measureContent(Size);
		/// @brief Arrange children inside the padding. The default gives each
		/// child the same slot.
		virtual void arrangeContent(Rect);
		/// @brief Draw this node in window coordinates before its children are
		/// painted.
		virtual void paint(Painter &, const Theme &) {
		}
	};
	/// @brief Container with an optional background and outline.
	class Panel : public Widget {
	  public:
		/// @brief Fill color, initially transparent.
		Color background{0, 0, 0, 0};
		/// @brief Optional stroke around the panel bounds.
		std::optional<Pen> border;
		/// @brief Draw the fill followed by the outline.
		void paint(Painter &, const Theme &) override;
	};
	/// @brief Stack children from top to bottom or left to right.
	enum class Direction {
		/// @brief Arrange children from top to bottom.
		vertical,
		/// @brief Arrange children from left to right.
		horizontal
	};
	/// @brief Lay out visible children sequentially and shrink them toward
	/// their minimum sizes.
	class Stack : public Panel {
	  public:
		/// @brief Main axis of the stack.
		Direction direction{};
		/// @brief Gap in logical units between adjacent visible children.
		core::f64 spacing{};
		/// @brief Sum main-axis extents and gaps and take the largest
		/// cross-axis extent.
		Size measureContent(Size) override;
		/// @brief Assign each visible child its share of the content rectangle.
		void arrangeContent(Rect) override;
	};
	/// @brief Text widget whose preferred size follows its shaped text.
	class Label : public Widget {
		std::string value;

	  public:
		/// @brief Text appearance. Call invalidate(true) after changing size or
		/// wrapping.
		TextStyle style{};
		/// @brief Store the initial UTF-8 text.
		explicit Label(std::string text = {}) : value(std::move(text)) {
		}
		/// @brief Borrow the current text while this label remains alive.
		const std::string &text() const {
			return value;
		}
		/// @brief Replace the text and request layout when the value changes.
		void setText(std::string);
		/// @brief Measure the text using the available line width.
		Size measureContent(Size) override;
		/// @brief Draw vertically centered text inside the padding.
		void paint(Painter &, const Theme &) override;
	};
	/// @brief Focusable text control activated by a pointer, touch or keyboard
	/// release.
	class Button : public Label {
	  public:
		/// @brief Create a centered button with default padding and the
		/// supplied caption.
		explicit Button(std::string);
		/// @brief Optional synchronous action. Use weak captures to avoid
		/// ownership cycles.
		std::function<void()> clicked;
		/// @brief Include the button in keyboard traversal.
		bool focusable() const override {
			return true;
		}
		/// @brief Invoke a copy of the action if the button is visible and
		/// enabled.
		void activate() override;
		/// @brief Draw state-dependent colors, focus ring and caption.
		void paint(Painter &, const Theme &) override;
	};
	/// @brief Preserve aspect ratio inside the box, crop to fill it, or stretch
	/// independently.
	enum class Fit {
		/// @brief Keep the entire image visible with its aspect ratio intact.
		contain,
		/// @brief Fill the area while cropping excess image content.
		cover,
		/// @brief Resize each axis independently to fill the area.
		stretch
	};
	/// @brief Display a shared image inside the padded content area.
	class ImageView : public Widget {
	  public:
		/// @brief Image to display. Call invalidate(true) after replacing it.
		Image source;
		/// @brief Scaling policy, initially Fit::contain.
		Fit fit{};
		/// @brief Horizontal image placement.
		Alignment horizontal = Alignment::center;
		/// @brief Vertical image placement.
		Alignment vertical = Alignment::center;
		/// @brief Share the initial image, which may be empty.
		explicit ImageView(Image image = {}) : source(std::move(image)) {
		}
		/// @brief Measure the image at natural size or smaller to fit the
		/// available space.
		Size measureContent(Size) override;
		/// @brief Copy shared Image pixels and remeasure on success.
		core::Result<void, image::ImageError> setImage(image::ImageView);
		/// @brief Scale and align the image, clipping excess pixels to the
		/// content area.
		void paint(Painter &, const Theme &) override;
	};
	/// @brief Own a root widget, event subscription and framebuffer for one
	/// window.
	class View : public std::enable_shared_from_this<View> {
		friend class Widget;
		struct Impl;
		std::unique_ptr<Impl> state;
		View(app::Application &, app::WindowId, std::shared_ptr<Widget>);
		void route(const app::Event &, core::events::DispatchContext &);
		void draw();
		void cancel(Widget *subtree = nullptr);

	  public:
		/// @brief Bind a detached root to an open window and schedule the first
		/// layout.
		/// @return A connection to retain, or null for invalid or occupied
		/// targets.
		static std::shared_ptr<View> attach(app::Application &, app::WindowId,
											std::shared_ptr<Widget>);
		/// @brief Disconnect event routing and detach the widget tree.
		~View();
		/// @brief Colors used on the next paint. Call invalidate() after
		/// editing them.
		Theme theme;
		/// @brief Coalesce a repaint with pending work. Pass true to repeat
		/// measure and arrange.
		void invalidate(bool layout = false);
		/// @brief Count rasterized frames, including unsuccessful presentation
		/// attempts.
		core::Size frames() const;
		/// @brief Return the latest presentation status, initially unavailable.
		app::Presentation result() const;
	};
} // namespace ladybyte::ui
