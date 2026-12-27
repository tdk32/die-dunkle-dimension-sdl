// Setzt das Bild aus den Zeichenbefehlen aller sichtbaren Elemente zusammen -- ohne Grafikkarte, Bildpunkt fuer Bildpunkt.
#include <algorithm>
#include <map>

#include "engine/scene.h"

namespace ddd {

namespace {

struct Placement {
    Vector2 origin, scale = Vector2::ONE;
    Rect2i clip;
    Color tint = Color::WHITE;
    Int z = 0;
};
struct Item {
    Ref<CanvasItem> node;       // leer: fertiges Bild einer eingebetteten Flaeche
    Ref<Image> picture;
    Placement at;
};
using Layers = std::map<Int, std::vector<Item>>;

struct Span {
    Int from, to;
};
// Bildpunkte, deren Mitte zwischen a und b liegt.
Span cover(double a, double b, Int low, Int high) {
    return {maxi(low, Int(std::ceil(a - 0.5))), mini(high, Int(std::ceil(b - 0.5)))};
}

void blend_pixel(std::uint8_t* p, float r, float g, float b, float a) {
    if (a <= 0.0f)
        return;
    const auto mix = [a](std::uint8_t old, float value) {
        return std::uint8_t(clampf(value * a * 255.0f + float(old) * (1.0f - a) + 0.5f, 0.0, 255.0));
    };
    p[0] = mix(p[0], r);
    p[1] = mix(p[1], g);
    p[2] = mix(p[2], b);
    p[3] = 255;
}

class Painter {
public:
    explicit Painter(Ref<Image> target) : target_(std::move(target)) {}

    void paint(const Item& item) {
        if (item.picture) {
            draw_image(item.picture, Rect2(item.at.origin, Vector2(item.picture->get_size()) * item.at.scale),
                Rect2(Vector2(), Vector2(item.picture->get_size())), item.at, item.at.tint);
            return;
        }
        std::vector<DrawCommand> commands;
        item.node->build_(commands);
        const Ref<ShaderMaterial> material = cast<ShaderMaterial>(item.node->material);
        const String shader = material && material->shader ? material->shader->resource_path.get_file() : String();
        if (shader == "paper_flash.gdshader"_s) {
            paper_flash(commands, *material, item.at);
            return;
        }
        for (const DrawCommand& command : commands)
            draw(command, item.at, shader == "original_intro_dissolve.gdshader"_s ? material : nullptr);
        for (const DrawCommand& command : item.node->drawn_commands())
            draw(command, item.at, nullptr);
    }

private:
    std::uint8_t* pixel(Int x, Int y) { return target_->pixels() + (y * target_->get_width() + x) * 4; }

    void draw(const DrawCommand& command, const Placement& at, const Ref<ShaderMaterial>& dissolve) {
        const Rect2 target(at.origin + command.target.position * at.scale, command.target.size * at.scale);
        const Color tint = command.color * at.tint;
        if (dissolve) {
            draw_dissolve(command, target, at, tint, *dissolve);
        } else if (command.kind == DrawCommand::RECT) {
            const Span xs = cover(target.position.x, target.position.x + target.size.x, at.clip.position.x, at.clip.get_end().x);
            const Span ys = cover(target.position.y, target.position.y + target.size.y, at.clip.position.y, at.clip.get_end().y);
            for (Int y = ys.from; y < ys.to; ++y)
                for (Int x = xs.from; x < xs.to; ++x)
                    blend_pixel(pixel(x, y), tint.r, tint.g, tint.b, tint.a);
        } else if (command.kind == DrawCommand::TEXTURE) {
            Rect2 region = command.region;
            if (const Ref<Image> image = command.texture->source(region))
                draw_image(image, target, region, at, tint);
        } else {
            draw_polygon(command, at, tint);
        }
    }

    // Quellpunkt zu einem Zielpunkt; -1 ausserhalb des Bildes.
    static Int sample(Int target, double origin, double size, double from, double count, Int limit) {
        const Int i = Int(std::floor(from + (double(target) + 0.5 - origin) / size * count));
        return clampi(i, 0, limit - 1);
    }

    void draw_image(const Ref<Image>& image, const Rect2& target, const Rect2& region, const Placement& at, const Color& tint) {
        if (image->is_empty())
            return;
        const Span xs = cover(target.position.x, target.position.x + target.size.x, at.clip.position.x, at.clip.get_end().x);
        const Span ys = cover(target.position.y, target.position.y + target.size.y, at.clip.position.y, at.clip.get_end().y);
        const Int step = image->bytes_per_pixel(), width = image->get_width();
        const bool alpha = image->get_format() == Image::FORMAT_RGBA8, plain = tint == Color::WHITE;
        columns_.clear();
        for (Int x = xs.from; x < xs.to; ++x)
            columns_.push_back(sample(x, target.position.x, target.size.x, region.position.x, region.size.x, width) * step);
        for (Int y = ys.from; y < ys.to; ++y) {
            const std::uint8_t* row
                = image->pixels() + sample(y, target.position.y, target.size.y, region.position.y, region.size.y, image->get_height()) * width * step;
            std::uint8_t* out = xs.from < xs.to ? pixel(xs.from, y) : nullptr;
            for (const Int column : columns_) {
                const std::uint8_t* p = row + column;
                const std::uint8_t opacity = alpha ? p[3] : 255;
                if (plain && opacity == 255) {
                    out[0] = p[0];
                    out[1] = p[1];
                    out[2] = p[2];
                    out[3] = 255;
                } else if (opacity > 0) {
                    blend_pixel(out, p[0] / 255.0f * tint.r, p[1] / 255.0f * tint.g, p[2] / 255.0f * tint.b, opacity / 255.0f * tint.a);
                }
                out += 4;
            }
        }
    }

    // Ein- und Ausblenden in der Reihenfolge, die `step_order` je Bildpunkt vorgibt (Nachbau des Shaders im Godot-Projekt).
    void draw_dissolve(const DrawCommand& command, const Rect2& target, const Placement& at, const Color& tint, const ShaderMaterial& material) {
        const Ref<Texture2D> order = cast<Texture2D>(material.get_shader_parameter("step_order"_s));
        const auto parameter = [&](const String& name, const Variant& otherwise) {
            const Variant value = material.get_shader_parameter(name);
            return value.is_nil() ? otherwise : value;
        };
        const float progress = float(to_float(parameter("progress"_s, 0.0)));
        const bool leaving = truthy(parameter("leaving"_s, false)), dark = truthy(parameter("dark"_s, false));
        const Color empty = convert<Color>(parameter("empty_color"_s, Color::BLACK));
        const Ref<Image> steps = order ? order->image : nullptr;
        Rect2 region = command.region;
        const Ref<Image> image = command.texture ? command.texture->source(region) : nullptr;
        const Span xs = cover(target.position.x, target.position.x + target.size.x, at.clip.position.x, at.clip.get_end().x);
        const Span ys = cover(target.position.y, target.position.y + target.size.y, at.clip.position.y, at.clip.get_end().y);
        for (Int y = ys.from; y < ys.to; ++y)
            for (Int x = xs.from; x < xs.to; ++x) {
                Color color = tint;
                if (image)
                    color = image->get_pixel(sample(x, target.position.x, target.size.x, region.position.x, region.size.x, image->get_width()),
                                sample(y, target.position.y, target.size.y, region.position.y, region.size.y, image->get_height()))
                        * tint;
                float at_step = 1.0f;
                if (steps)
                    at_step = steps->get_pixel(sample(x, target.position.x, target.size.x, 0, double(steps->get_width()), steps->get_width()),
                                       sample(y, target.position.y, target.size.y, 0, double(steps->get_height()), steps->get_height()))
                                  .r;
                if (dark)
                    color = Color::BLACK;
                else if ((at_step < progress) == leaving)
                    color = empty;
                blend_pixel(pixel(x, y), color.r, color.g, color.b, color.a);
            }
    }

    // Faerbt alles Schwarze im schon Gezeichneten um.
    void paper_flash(const std::vector<DrawCommand>& commands, const ShaderMaterial& material, const Placement& at) {
        const Variant value = material.get_shader_parameter("paper"_s);
        const Color paper = value.is_nil() ? Color::BLACK : convert<Color>(value);
        for (const DrawCommand& command : commands) {
            const Rect2 target(at.origin + command.target.position * at.scale, command.target.size * at.scale);
            const Span xs = cover(target.position.x, target.position.x + target.size.x, at.clip.position.x, at.clip.get_end().x);
            const Span ys = cover(target.position.y, target.position.y + target.size.y, at.clip.position.y, at.clip.get_end().y);
            for (Int y = ys.from; y < ys.to; ++y)
                for (Int x = xs.from; x < xs.to; ++x) {
                    std::uint8_t* p = pixel(x, y);
                    if (std::max({p[0], p[1], p[2]}) < 3)
                        blend_pixel(p, paper.r, paper.g, paper.b, 1.0f);
                }
        }
    }

    void draw_polygon(const DrawCommand& command, const Placement& at, const Color& tint) {
        std::vector<Vector2> points;
        for (const Vector2& point : command.points)
            points.push_back(at.origin + point * at.scale);
        for (Int y = at.clip.position.y; y < at.clip.get_end().y; ++y) {
            std::vector<double> crossings;
            const double line = double(y) + 0.5;
            for (std::size_t i = 0; i < points.size(); ++i) {
                const Vector2 a = points[i], b = points[(i + 1) % points.size()];
                if ((a.y <= line) != (b.y <= line))
                    crossings.push_back(a.x + (line - a.y) / (b.y - a.y) * (b.x - a.x));
            }
            std::sort(crossings.begin(), crossings.end());
            for (std::size_t i = 0; i + 1 < crossings.size(); i += 2) {
                const Span xs = cover(crossings[i], crossings[i + 1], at.clip.position.x, at.clip.get_end().x);
                for (Int x = xs.from; x < xs.to; ++x)
                    blend_pixel(pixel(x, y), tint.r, tint.g, tint.b, tint.a);
            }
        }
    }

    Ref<Image> target_;
    std::vector<Int> columns_;
};

Rect2i intersect(const Rect2i& a, const Rect2i& b) {
    const Vector2i from(maxi(a.position.x, b.position.x), maxi(a.position.y, b.position.y));
    const Vector2i to(mini(a.get_end().x, b.get_end().x), mini(a.get_end().y, b.get_end().y));
    return {from, {maxi(0, to.x - from.x), maxi(0, to.y - from.y)}};
}

// Sammelt alle sichtbaren Elemente nach Ebenen, innerhalb einer Ebene in Baumreihenfolge.
void collect(const Ref<Node>& node, Placement at, const Placement& surface, Layers& out) {
    if (const Ref<CanvasItem> item = cast<CanvasItem>(node)) {
        if (!item->visible)
            return;
        at.origin = at.origin + item->local_position_() * at.scale;
        at.scale = at.scale * item->local_scale_();
        at.tint = at.tint * item->modulate;
        at.z = item->z_as_relative ? at.z + item->z_index : item->z_index;
        Placement own = at;
        own.tint = own.tint * item->self_modulate;
        out[at.z].push_back({item, nullptr, own});
        if (const Ref<Control> control = cast<Control>(node); control && control->clip_contents) {
            const Vector2 end = at.origin + control->get_size() * at.scale;
            at.clip = intersect(at.clip, Rect2i(roundi(at.origin.x), roundi(at.origin.y), roundi(end.x) - roundi(at.origin.x), roundi(end.y) - roundi(at.origin.y)));
        }
    } else if (const Ref<SubViewport> inner = cast<SubViewport>(node)) {
        out[at.z].push_back({nullptr, inner->render(), at});
        return;
    } else if (const Ref<CanvasLayer> layer = cast<CanvasLayer>(node)) {
        if (!layer->visible)
            return;
        at = surface;
        at.z = layer->layer * 100000;
    } else {
        // Knoten ohne Lage: was darunter haengt, beginnt wieder am Ursprung der Flaeche.
        at = surface;
    }
    for (const Ref<Node>& child : node->children())
        collect(child, at, surface, out);
}

} // namespace

Ref<Image> Viewport::render() {
    if (!picture_ || picture_->get_size() != size_)
        picture_ = Image::create(size_.x, size_.y, false, Image::FORMAT_RGBA8);
    std::uint8_t* p = picture_->pixels();
    for (Int i = 0; i < size_.x * size_.y; ++i, p += 4) {
        p[0] = p[1] = p[2] = 0;
        p[3] = 255;
    }
    Layers layers;
    Placement surface;
    surface.clip = Rect2i(Vector2i(), size_);
    for (const Ref<Node>& child : children())
        collect(child, surface, surface, layers);
    Painter painter(picture_);
    for (const auto& [z, items] : layers)
        for (const Item& item : items)
            painter.paint(item);
    return picture_;
}

} // namespace ddd
