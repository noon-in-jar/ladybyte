#include <ladybyte/assets.h>
#include <ladybyte/css.h>
#include <ladybyte/graphics/png.h>
#include <ladybyte/ui/context.h>

#include <ft2build.h>
#include <iostream>
#include <ranges>
#include FT_FREETYPE_H
#include FT_TRUETYPE_TABLES_H
#include <hb-ot.h>

namespace ladybyte::assets {
  using namespace resources;

  struct Font::Face {
      ResourceHandle<Bytes> data;
      FT_Library library{};
      FT_Face face{};
      hb_font_t* font{};

      ~Face() {
        if (font) {
          hb_font_destroy(font);
        }
        if (face) {
          FT_Done_Face(face);
        }
        if (library) {
          FT_Done_FreeType(library);
        }
      }
  };

  Font::Font(ResourceHandle<Bytes> data)
    : face_(std::make_shared<Face>()) {
    auto& f = *face_;
    f.data = data;
    if (!data || data->empty() || data->size() > INT_MAX || FT_Init_FreeType(&f.library)
      || FT_New_Memory_Face(f.library,
        reinterpret_cast<const FT_Byte*>(data->data()),
        data->size(),
        0,
        &f.face)
      || !FT_IS_SFNT(f.face)) {
      throw ResourceError("Invalid OpenType font");
    }
    family = f.face->family_name ? f.face->family_name : "";
    style = f.face->style_name ? f.face->style_name : "";
    auto os = static_cast<TT_OS2*>(FT_Get_Sfnt_Table(f.face, ft_sfnt_os2));
    weight = os ? os->usWeightClass : (f.face->style_flags & FT_STYLE_FLAG_BOLD ? 700 : 400);
    italic = f.face->style_flags & FT_STYLE_FLAG_ITALIC;
    auto blob = hb_blob_create(reinterpret_cast<const char*>(data->data()),
      data->size(),
      HB_MEMORY_MODE_READONLY,
      nullptr,
      nullptr);
    auto face = hb_face_create(blob, 0);
    f.font = hb_font_create(face);
    hb_ot_font_set_funcs(f.font);
    hb_font_make_immutable(f.font);
    hb_face_destroy(face);
    hb_blob_destroy(blob);
  }

  uint32_t Font::glyph(char32_t scalar) const {
    hb_codepoint_t glyph = 0;
    hb_font_get_nominal_glyph(face_->font, scalar, &glyph);
    return glyph;
  }

  namespace {
    std::string unquote(std::string s) {
      auto start = s.find_first_not_of(" \t\r\n");
      if (start == s.npos) {
        throw ResourceError("Empty CSS reference");
      }
      s = s.substr(start, s.find_last_not_of(" \t\r\n") - start + 1);
      if (s.size() >= 2 && (s.front() == '"' || s.front() == 39) && s.front() == s.back()) {
        return s.substr(1, s.size() - 2);
      }
      return s;
    }

    std::string location(const std::string& uri, css::SourceLocation pos) {
      return uri + ":" + std::to_string(pos.line) + ":" + std::to_string(pos.column);
    }

    std::string reference(const css::Node& node, std::string_view value) {
      auto url = css::parseUrl(node, value);
      if (!url) {
        throw ResourceError(url.error().message);
      }
      if (!url->contains("://") && !node.sourceUri.contains("://")) {
        throw ResourceError("Missing stylesheet base URI");
      }
      return resolve(node.sourceUri, *url);
    }

    void automatic(ResourceManager& manager, const std::string& uri) {
      if (manager.policy(uri).load == "manual") {
        throw ResourceError("Manual loading required: " + uri);
      }
    }

    ResourceHandle<Stylesheet> stylesheet(const ResourceLoadContext& ctx) {
      auto data = ctx.stream->read();
      auto parsed = css::parse({reinterpret_cast<const char*>(data.data()), data.size()});
      if (!parsed) {
        throw ResourceError(
          location(ctx.uri, parsed.error().range.begin) + " " + parsed.error().message);
      }
      auto sheet = std::make_shared<Stylesheet>();
      sheet->uri = ctx.uri;
      sheet->styles.range = parsed->range;
      for (auto& node : parsed->rules) {
        node.sourceUri = ctx.uri;
        auto at = &node;
        std::string path;
        try {
          if (node.kind == css::NodeKind::AtRule && node.name == "import") {
            auto spec=css::parseImport(node);
            if(!spec)throw ResourceError(spec.error().message);
            path=resolve(node.sourceUri,spec->uri);
            automatic(ctx.manager, path);
            auto child = ctx.load<Stylesheet>(path);
            // Bound expansion even for acyclic, repeatedly imported graphs.
            if (sheet->fonts.size() + child->fonts.size() > 100000
              || sheet->images.size() + child->images.size() > 100000) {
              throw ResourceError("Stylesheet import expansion limit exceeded");
            }
            sheet->imports.push_back(child);
            if(spec->layer&&!child->fonts.empty())
              throw ResourceError("Layered @font-face registration is not supported yet");
            css::appendImportedRules(sheet->styles,node,*spec,child->styles);
            sheet->fonts.insert(sheet->fonts.end(),child->fonts.begin(),child->fonts.end());
            sheet->images.insert(sheet->images.end(),child->images.begin(),child->images.end());
          } else if (node.kind == css::NodeKind::AtRule && node.name == "font-face") {
            Stylesheet::Face face;
            for (auto& d : node.children) {
              at = &d;
              d.sourceUri = ctx.uri;
              if (d.name == "font-family") {
                face.family = unquote(d.value);
              } else if (d.name == "src") {
                auto value = d.value;
                auto hint = value.rfind("format(");
                if (hint != value.npos && value.ends_with(')')) {
                  auto format = unquote(value.substr(hint + 7, value.size() - hint - 8));
                  if (format != "truetype" && format != "opentype") {
                    throw ResourceError("Unsupported font format");
                  }
                  value.resize(hint);
                }
                face.uri = reference(d, value);
                face.source = d;
              } else if (d.name == "font-weight"
                && (d.value == "400" || d.value == "700" || d.value == "normal"
                  || d.value == "bold")) {
                face.bold = d.value == "700" || d.value == "bold";
              } else if (d.name == "font-style" && (d.value == "normal" || d.value == "italic")) {
                face.italic = d.value == "italic";
              } else {
                throw ResourceError("Unsupported font descriptor");
              }
            }
            if (face.family.empty() || face.uri.empty()) {
              throw ResourceError("Expected font family and src");
            }
            sheet->fonts.push_back(std::move(face));
          } else {
            // Preserve declaration provenance through nested layer blocks.
            // Unknown group/name-defining rules remain for the renderer to
            // accept or reject; no layer is flattened into unlayered CSS.
            auto prepare=[&](auto&& self,css::Node& d)->void {
              at=&d;d.sourceUri=ctx.uri;
              if(d.kind!=css::NodeKind::Declaration) {
                for(auto& child:d.children)self(self,child);
                return;
              }
              if (d.name == "background-image" && !css::hasVar(d.value)) {
                auto word=d.value;
                for(auto& c:word)if(c>='A'&&c<='Z')c+='a'-'A';
                if (word!="none" && word!="inherit" && word!="initial" &&
                    word!="unset" && word!="revert" && !css::layerRollbackKeyword(d.value))
                  sheet->images.push_back(reference(d, d.value));
              } else if (d.name == "font-family" && !css::hasVar(d.value)) {
                d.value = unquote(d.value.substr(0, d.value.find(',')));
              }
            };
            prepare(prepare,node);
            sheet->styles.rules.push_back(std::move(node));
          }
        } catch (const std::exception& e) {
          throw ResourceError(location(ctx.uri, at->range.begin) + " " + at->name + " " + at->value
            + " " + path + " -> " + e.what());
        }
      }
      return sheet;
    }
  }  // namespace

  void registerLoaders(ResourceManager& manager) {
    manager.registerLoader<Font>([](auto& ctx) {
      return std::make_shared<Font>(ctx.template load<Bytes>(ctx.uri));
    });
    manager.registerLoader<graphics::ImageData>(
      [](const ResourceLoadContext& ctx) {
        auto view = ctx.stream->mapped();
        Bytes copy;
        if (view.empty()) {
          copy = ctx.stream->read();
          view = copy;
        }
        auto image = graphics::decodePng(view);
        if (!image) {
          throw ResourceError(image.error());
        }
        return *image;
      },
      [](auto& image) {
        return image.pixels().size_bytes();
      });
    manager.registerLoader<Stylesheet>(stylesheet);
  }

  void bindStyles(ui::Context& context, ResourceManager& manager) {
    context.setImageLoader([&manager](const std::string& uri) -> graphics::ImageResource {
      automatic(manager, uri);
      return manager.load<graphics::ImageData>(uri);
    });
    context.setStyleLoader(
      [&manager, &context](const std::string& uri) {
        automatic(manager, uri);
        auto sheet = manager.load<Stylesheet>(uri);
        ui::Context::StyleSource source;
        source.sheet = {sheet, &sheet->styles};
        source.font =
          [&manager, &context, sheet, fonts = std::map<std::string, ResourceHandle<Font>>{}](
            const std::string& family,
            bool bold,
            bool italic) mutable {
            for (auto& face : sheet->fonts | std::views::reverse) {
              if (face.family != family || face.bold != bold || face.italic != italic) {
                continue;
              }
              auto& path = face.uri;
              if (!fonts.contains(path)) {
                try {
                  automatic(manager, path);
                  auto policy = manager.policy(path);
                  if (!policy.unpack.starts_with("extract_on_")) {
                    throw ResourceError("Pango font files require an extraction policy");
                  }
                  auto font = manager.load<Font>(path);
                  context.registerFont(manager.materialize(path));
                  fonts[path] = font;
                } catch (const std::exception& e) {
                  std::cerr << location(face.source.sourceUri, face.source.range.begin) << " src "
                            << face.source.value << " font-family " << family << " " << path << ": "
                            << e.what() << '\n';
                  fonts[path] = {};
                }
              }
              if (auto font = fonts.at(path)) {
                return font->family;
              }
              break;
            }
            return family;
          };
        return source;
      },
      [&manager](const css::Node& node, const std::string& value) -> graphics::ImageResource {
        std::string path;
        try {
          path = reference(node, value);
          automatic(manager, path);
          return manager.load<graphics::ImageData>(path);
        } catch (const std::exception& e) {
          std::cerr << location(node.sourceUri, node.range.begin) << " " << node.name << " "
                    << value << " " << path << ": " << e.what() << '\n';
          return {};
        }
      },
      normalize);
  }

  bool pollStyles(ResourceManager& manager, std::span<ui::Context*> contexts) {
    if (manager.pollChanges().empty()) {
      return false;
    }
    for (auto* context : contexts) {
      context->reloadStyleSheets();
    }
    return true;
  }

  void applyStyleSheet(ui::Context& context, ResourceManager& manager, std::string uri) {
    bindStyles(context, manager);
    context.replaceStyleSheets({normalize(uri)});
    context.reloadStyleSheets();
  }
}  // namespace ladybyte::assets
