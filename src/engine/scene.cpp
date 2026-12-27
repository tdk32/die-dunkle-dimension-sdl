#include "engine/scene.h"

#include <algorithm>

namespace ddd {

// -- Eingabe ----------------------------------------------------------------------------------------------------------------------

namespace {
std::vector<Int> pressed_keys;

const std::map<String, std::vector<Int>>& actions() {
    static const std::map<String, std::vector<Int>> value = {{"ui_up"_s, {KEY_UP}}, {"ui_down"_s, {KEY_DOWN}}, {"ui_left"_s, {KEY_LEFT}},
        {"ui_right"_s, {KEY_RIGHT}}, {"ui_accept"_s, {KEY_ENTER, KEY_KP_ENTER, KEY_SPACE}}, {"ui_cancel"_s, {KEY_ESCAPE}}};
    return value;
}
} // namespace

bool Input::is_key_pressed(Int keycode) {
    return std::find(pressed_keys.begin(), pressed_keys.end(), keycode) != pressed_keys.end();
}
void Input::set_key_pressed(Int keycode, bool pressed) {
    std::erase(pressed_keys, keycode);
    if (pressed)
        pressed_keys.push_back(keycode);
}
void Input::release_all() {
    pressed_keys.clear();
}
void Input::parse_input_event(const Ref<InputEvent>& event) {
    if (const Ref<InputEventKey> key = cast<InputEventKey>(event))
        set_key_pressed(key->keycode, key->pressed);
    main_tree()->root->push_input(event);
}

bool InputEvent::is_action(const String&, bool) const {
    return false;
}
bool InputEvent::is_action_pressed(const String& action, bool allow_echo, bool exact) const {
    return is_pressed() && (allow_echo || !is_echo()) && is_action(action, exact);
}
bool InputEventKey::is_action(const String& action, bool) const {
    const auto it = actions().find(action);
    return it != actions().end() && std::find(it->second.begin(), it->second.end(), keycode) != it->second.end();
}
Ref<Resource> InputEventKey::duplicate(bool) const {
    Ref<InputEventKey> copy = make<InputEventKey>();
    copy->alt_pressed = alt_pressed;
    copy->shift_pressed = shift_pressed;
    copy->ctrl_pressed = ctrl_pressed;
    copy->meta_pressed = meta_pressed;
    copy->pressed = pressed;
    copy->echo = echo;
    copy->keycode = keycode;
    copy->physical_keycode = physical_keycode;
    copy->unicode = unicode;
    return copy;
}

// -- Knoten -----------------------------------------------------------------------------------------------------------------------

namespace {
template <class F>
void guarded(F&& work) {
    try {
        work();
    } catch (const ScriptError& error) {
        report_script_error(error.what());
    }
}
} // namespace

Node::~Node() {
    for (const Ref<Node>& child : children_)
        if (child.raw())
            static_cast<Node*>(child.raw())->parent_ = nullptr;
}

void Node::free() {
    if (freed_)
        return;
    const Ref<Node> keep(this);
    if (parent_)
        parent_->remove_child(keep);
    else if (tree_)
        leave();
    const std::vector<Ref<Node>> children = std::exchange(children_, {});
    for (const Ref<Node>& child : children) {
        Node* node = static_cast<Node*>(child.raw());
        node->parent_ = nullptr;
        node->free();
    }
    ready.disconnect_all();
    freed_ = true;
}

void Node::queue_free() {
    if (queued_ || freed_)
        return;
    queued_ = true;
    main_tree()->queue_delete(Ref<Node>(this));
}

void Node::add_child(const Ref<Node>& child, bool, Int) {
    Node* node = child.get();
    if (node->parent_)
        script_error("add_child: " + node->name.utf8() + " hat schon einen Elternknoten");
    const bool taken = std::any_of(children_.begin(), children_.end(), [&](const Ref<Node>& other) { return other->name == node->name; });
    if (node->name.is_empty() || taken) {
        static Int number = 1;
        const String base = node->name.is_empty() ? node->get_class() : node->name;
        node->name = "@"_s + base + "@"_s + str(++number);
    }
    children_.push_back(child);
    node->parent_ = this;
    if (tree_) {
        node->enter(tree_);
        if (node->tree_)
            node->make_ready();
    }
}

void Node::remove_child(const Ref<Node>& child) {
    const Ref<Node> keep = child;
    const auto it = std::find_if(children_.begin(), children_.end(), [&](const Ref<Node>& other) { return other.raw() == keep.raw(); });
    if (it == children_.end())
        return;
    Node* node = static_cast<Node*>(keep.raw());
    if (node->tree_)
        node->leave();
    std::erase_if(children_, [&](const Ref<Node>& other) { return other.raw() == keep.raw(); });
    node->parent_ = nullptr;
}

void Node::move_child(const Ref<Node>& child, Int index) {
    const Ref<Node> keep = child;
    std::erase_if(children_, [&](const Ref<Node>& other) { return other.raw() == keep.raw(); });
    const Int size = Int(children_.size());
    children_.insert(children_.begin() + clampi(index < 0 ? index + size + 1 : index, 0, size), keep);
}
void Node::add_sibling(const Ref<Node>& sibling) {
    const Int at = get_index();
    parent_->add_child(sibling);
    parent_->move_child(sibling, at + 1);
}

void Node::set_script(const Ref<Script>& script) {
    const Ref<Node> keep(this), other = cast<Node>(script->info->create());
    for (const ClassInfo* at = get_class_info(); at; at = at->base)
        for (const auto& [key, property] : at->properties)
            if (const auto* target = other->get_class_info()->find_property(key))
                target->set(&*other, property.get(this));
    other->name = name;
    while (!children_.empty()) {
        const Ref<Node> child = children_.front();
        remove_child(child);
        other->add_child(child);
    }
    if (const Ref<Node> parent = get_parent()) {
        const Int at = get_index();
        parent->remove_child(keep);
        parent->add_child(other);
        parent->move_child(other, at);
    }
}

void Node::enter(SceneTree* tree) {
    tree_ = tree;
    entered_();
    guarded([&] { _enter_tree(); });
    tree_entered.emit();
    const std::vector<Ref<Node>> children = children_;
    for (const Ref<Node>& child : children)
        if (tree_ && child && !child->tree_)
            child->enter(tree);
}
void Node::make_ready() {
    const std::vector<Ref<Node>> children = children_;
    for (const Ref<Node>& child : children)
        if (child)
            child->make_ready();
    if (is_ready_)
        return;
    is_ready_ = true;
    guarded([&] {
        _onready();
        _ready();
    });
    ready.emit();
}
void Node::leave() {
    const std::vector<Ref<Node>> children = children_;
    for (auto it = children.rbegin(); it != children.rend(); ++it)
        if (*it && (*it)->tree_)
            (*it)->leave();
    guarded([&] { _exit_tree(); });
    tree_exiting.emit();
    tree_ = nullptr;
    tree_exited.emit();
}

void Node::notification(Int what) {
    if (what == NOTIFICATION_READY) {
        _onready();
        _ready();
    } else if (what == NOTIFICATION_ENTER_TREE) {
        _enter_tree();
    } else if (what == NOTIFICATION_EXIT_TREE) {
        _exit_tree();
    }
}
void Node::propagate_notification(Int what) {
    guarded([&] { notification(what); });
    const std::vector<Ref<Node>> children = children_;
    for (const Ref<Node>& child : children)
        if (child)
            child->propagate_notification(what);
}

Ref<Node> Node::get_child(Int index) const {
    const Int size = Int(children_.size());
    const Int i = index < 0 ? index + size : index;
    if (i < 0 || i >= size)
        script_error("get_child: Index " + std::to_string(index) + " liegt ausserhalb");
    return children_[std::size_t(i)];
}
TypedArray<Ref<Node>> Node::get_children() const {
    TypedArray<Ref<Node>> out;
    for (const Ref<Node>& child : children_)
        out.append(child);
    return out;
}
Int Node::get_index() const {
    if (!parent_)
        return -1;
    const auto it = std::find_if(parent_->children_.begin(), parent_->children_.end(), [&](const Ref<Node>& other) { return other.raw() == this; });
    return Int(it - parent_->children_.begin());
}
Ref<Node> Node::get_node_or_null(const String& path) const {
    const Node* at = this;
    if (path.begins_with("/"_s)) {
        if (!tree_)
            return nullptr;
        while (at->parent_)
            at = at->parent_;
    }
    const PackedStringArray parts = path.split("/"_s, false);
    for (const String& part : parts.items()) {
        if (part == "."_s)
            continue;
        if (part == ".."_s) {
            at = at->parent_;
        } else if (path.begins_with("/"_s) && !at->parent_ && part == at->name) {
            continue;
        } else {
            const auto it = std::find_if(at->children_.begin(), at->children_.end(), [&](const Ref<Node>& child) { return child->name == part; });
            at = it == at->children_.end() ? nullptr : it->get();
        }
        if (!at)
            return nullptr;
    }
    return Ref<Node>(const_cast<Node*>(at));
}
Ref<Node> Node::get_node(const String& path) const {
    Ref<Node> node = get_node_or_null(path);
    if (!node)
        push_error("Knoten nicht gefunden: "_s, path);
    return node;
}
namespace {
bool matches(const String& pattern, const String& name) {
    if (pattern == "*"_s)
        return true;
    const Int star = pattern.find("*"_s);
    if (star < 0)
        return pattern == name;
    return name.length() >= pattern.length() - 1 && name.begins_with(pattern.left(star)) && name.ends_with(pattern.substr(star + 1));
}
} // namespace
Ref<Node> Node::find_child(const String& pattern, bool recursive, bool owned) const {
    for (const Ref<Node>& child : children_) {
        if (matches(pattern, child->name))
            return child;
        if (recursive)
            if (Ref<Node> found = child->find_child(pattern, true, owned))
                return found;
    }
    return nullptr;
}
TypedArray<Ref<Node>> Node::find_children(const String& pattern, const String& type, bool recursive, bool owned) const {
    TypedArray<Ref<Node>> out;
    for (const Ref<Node>& child : children_) {
        if (matches(pattern, child->name) && (type.is_empty() || child->is_class(type)))
            out.append(child);
        if (recursive)
            out.append_array(child->find_children(pattern, type, true, owned));
    }
    return out;
}
String Node::get_path() const {
    return parent_ ? parent_->get_path().path_join(name) : "/"_s + name;
}
Ref<Viewport> Node::get_viewport() const {
    for (const Node* at = this; at; at = at->parent_)
        if (const auto* viewport = dynamic_cast<const Viewport*>(at))
            return tree_ ? Ref<Viewport>(const_cast<Viewport*>(viewport)) : nullptr;
    return nullptr;
}
Ref<Tween> Node::create_tween() {
    Ref<Tween> tween = main_tree()->create_tween();
    tween->bound = Ref<Node>(this);
    return tween;
}

// -- Anzeigeelemente --------------------------------------------------------------------------------------------------------------

bool CanvasItem::is_visible_in_tree() const {
    if (!is_inside_tree())
        return false;
    for (const Node* at = this; at; at = at->parent()) {
        if (const auto* item = dynamic_cast<const CanvasItem*>(at)) {
            if (!item->visible)
                return false;
        } else if (const auto* layer = dynamic_cast<const CanvasLayer*>(at)) {
            return layer->visible;
        } else {
            return true;
        }
    }
    return true;
}
Vector2 CanvasItem::global_origin() const {
    // Lage aller Vorfahren bis zum ersten Knoten ohne Lage
    Vector2 origin = local_position_();
    for (const auto* item = dynamic_cast<const CanvasItem*>(parent()); item; item = dynamic_cast<const CanvasItem*>(item->parent()))
        origin = item->local_position_() + origin * item->local_scale_();
    return origin;
}
const std::vector<DrawCommand>& CanvasItem::drawn_commands() {
    if (redraw_) {
        redraw_ = false;
        commands_.clear();
        guarded([&] { _draw(); });
    }
    return commands_;
}
void CanvasItem::draw_rect(const Rect2& rect, const Color& color, bool filled, double width) {
    if (filled) {
        commands_.push_back({DrawCommand::RECT, rect, {}, nullptr, color, {}});
        return;
    }
    const double w = width < 0.0 ? 1.0 : width;
    const Vector2 p = rect.position, s = rect.size;
    for (const Rect2& side : {Rect2(p.x, p.y, s.x, w), Rect2(p.x, p.y + s.y - w, s.x, w), Rect2(p.x, p.y, w, s.y), Rect2(p.x + s.x - w, p.y, w, s.y)})
        draw_rect(side, color);
}
void CanvasItem::draw_texture(const Ref<Texture2D>& texture, Vector2 position, const Color& tint) {
    draw_texture_rect(texture, Rect2(position, texture->get_size()), false, tint);
}
void CanvasItem::draw_texture_rect(const Ref<Texture2D>& texture, const Rect2& rect, bool, const Color& tint) {
    draw_texture_rect_region(texture, rect, Rect2(Vector2(), texture->get_size()), tint);
}
void CanvasItem::draw_texture_rect_region(const Ref<Texture2D>& texture, const Rect2& rect, const Rect2& region, const Color& tint) {
    if (texture)
        commands_.push_back({DrawCommand::TEXTURE, rect, region, texture, tint, {}});
}

Vector2 Control::get_size() const {
    const Vector2 least = get_minimum_size();
    return {maxf(size_.x, maxf(least.x, custom_minimum_size.x)), maxf(size_.y, maxf(least.y, custom_minimum_size.y))};
}
Vector2 Control::parent_size() const {
    if (const auto* control = dynamic_cast<const Control*>(parent()))
        return control->get_size();
    const Ref<Viewport> viewport = get_viewport();
    return viewport ? Vector2(viewport->get_size()) : Vector2();
}
double Control::edge(Int side) const {
    if (anchored())
        return offsets_[side];
    return side == 0 ? position.x : side == 1 ? position.y : side == 2 ? position.x + size_.x : position.y + size_.y;
}
void Control::set_edge(Int side, double value) {
    offsets_[side] = value;
    if (anchored()) {
        layout();
        return;
    }
    const float v = float(value);
    if (side == 0) {
        size_.x += position.x - v;
        position.x = v;
    } else if (side == 1) {
        size_.y += position.y - v;
        position.y = v;
    } else {
        (side == 2 ? size_.x : size_.y) = v - (side == 2 ? position.x : position.y);
    }
}
void Control::set_anchor(Int side, double value) {
    if (!anchored())
        for (Int i = 0; i < 4; ++i)
            offsets_[i] = edge(i);
    anchors_[side] = value;
    layout();
}
void Control::set_anchors_and_offsets_preset(Int preset) {
    if (preset != PRESET_FULL_RECT)
        script_error("Nur die Anordnung ueber die ganze Flaeche wird gebraucht");
    for (Int i = 0; i < 4; ++i)
        offsets_[i] = 0.0;
    anchors_[0] = anchors_[1] = 0.0;
    anchors_[2] = anchors_[3] = 1.0;
    layout();
}
void Control::layout() {
    if (!anchored())
        return;
    const Vector2 whole = parent_size();
    position = Vector2(anchors_[0] * whole.x + offsets_[0], anchors_[1] * whole.y + offsets_[1]);
    size_ = Vector2(anchors_[2] * whole.x + offsets_[2] - position.x, anchors_[3] * whole.y + offsets_[3] - position.y);
}

void ColorRect::build_(std::vector<DrawCommand>& out) {
    out.push_back({DrawCommand::RECT, Rect2(Vector2(), get_size()), {}, nullptr, color, {}});
}

namespace {
// Fuellt `target` mit Wiederholungen von `region`, angeschnitten am Rand.
void tile_texture(std::vector<DrawCommand>& out, const Ref<Texture2D>& texture, const Rect2& target, const Rect2& region) {
    if (region.size.x <= 0 || region.size.y <= 0)
        return;
    for (float y = 0; y < target.size.y; y += region.size.y)
        for (float x = 0; x < target.size.x; x += region.size.x) {
            const Vector2 part(minf(region.size.x, target.size.x - x), minf(region.size.y, target.size.y - y));
            out.push_back({DrawCommand::TEXTURE, {target.position + Vector2(x, y), part}, {region.position, part}, texture, Color::WHITE, {}});
        }
}
void stretch_texture(std::vector<DrawCommand>& out, const Ref<Texture2D>& texture, const Rect2& target, const Rect2& region) {
    if (target.size.x > 0 && target.size.y > 0 && region.size.x > 0 && region.size.y > 0)
        out.push_back({DrawCommand::TEXTURE, target, region, texture, Color::WHITE, {}});
}
} // namespace

void TextureRect::build_(std::vector<DrawCommand>& out) {
    if (!texture)
        return;
    const Vector2 whole = texture->get_size(), size = get_size();
    const Rect2 region(Vector2(), whole);
    if (stretch_mode == STRETCH_TILE)
        tile_texture(out, texture, {Vector2(), size}, region);
    else if (stretch_mode == STRETCH_KEEP)
        stretch_texture(out, texture, region, region);
    else if (stretch_mode == STRETCH_KEEP_CENTERED)
        stretch_texture(out, texture, {((size - whole) / 2.0).floor(), whole}, region);
    else
        stretch_texture(out, texture, {Vector2(), size}, region);
}

void NinePatchRect::build_(std::vector<DrawCommand>& out) {
    if (!texture)
        return;
    const Rect2 from = region_rect.size == Vector2() ? Rect2(Vector2(), texture->get_size()) : region_rect;
    const Vector2 size = get_size();
    const double l = double(patch_margin_left), t = double(patch_margin_top), r = double(patch_margin_right), b = double(patch_margin_bottom);
    const double source_x[] = {0, l, from.size.x - r, from.size.x}, source_y[] = {0, t, from.size.y - b, from.size.y};
    const double target_x[] = {0, l, size.x - r, size.x}, target_y[] = {0, t, size.y - b, size.y};
    for (int row = 0; row < 3; ++row)
        for (int column = 0; column < 3; ++column) {
            const Rect2 target(target_x[column], target_y[row], target_x[column + 1] - target_x[column], target_y[row + 1] - target_y[row]);
            const Rect2 region(from.position.x + source_x[column], from.position.y + source_y[row], source_x[column + 1] - source_x[column],
                source_y[row + 1] - source_y[row]);
            const bool tiled = (column == 1 && axis_stretch_horizontal == AXIS_STRETCH_MODE_TILE) || (row == 1 && axis_stretch_vertical == AXIS_STRETCH_MODE_TILE);
            tiled ? tile_texture(out, texture, target, region) : stretch_texture(out, texture, target, region);
        }
}

void Sprite2D::build_(std::vector<DrawCommand>& out) {
    if (!texture)
        return;
    const Vector2 cell(double(texture->get_width() / hframes), double(texture->get_height() / vframes));
    const Vector2 corner = offset - (centered ? cell / 2.0 : Vector2());
    stretch_texture(out, texture, {corner, cell}, {Vector2(double(frame % hframes), double(frame / hframes)) * cell, cell});
}
void Polygon2D::build_(std::vector<DrawCommand>& out) {
    out.push_back({DrawCommand::POLYGON, {}, {}, nullptr, color, polygon.items()});
}

void TileMapLayer::set_cell(Vector2i at, Int source, Vector2i atlas, Int alternative) {
    if (source < 0 || atlas == Vector2i(-1, -1))
        cells_.erase(at);
    else
        cells_[at] = {source, atlas, alternative};
}
TileMapLayer::Cell TileMapLayer::cell(Vector2i at) const {
    const auto it = cells_.find(at);
    return it == cells_.end() ? Cell() : it->second;
}
TypedArray<Vector2i> TileMapLayer::get_used_cells() const {
    TypedArray<Vector2i> out;
    for (const auto& [at, cell] : cells_)
        out.append(at);
    return out;
}
void TileMapLayer::build_(std::vector<DrawCommand>& out) {
    if (!tile_set)
        return;
    // Genau auf der Grenze gilt noch das alte Teilbild (Rundung der aufsummierten Zeit, wie in Godot)
    const double now = main_tree()->seconds - 1e-6;
    for (const auto& [at, cell] : cells_) {
        const Ref<TileSetAtlasSource> source = cast<TileSetAtlasSource>(tile_set->get_source(cell.source));
        if (!source || !source->has_tile(cell.coords))
            continue;
        const Rect2 region = source->region_at(cell.coords, now);
        const Vector2 middle = Vector2(at * tile_set->tile_size) + Vector2(tile_set->tile_size) / 2.0;
        out.push_back({DrawCommand::TEXTURE, {middle - region.size / 2.0, region.size}, region, source->texture, source->find_tile(cell.coords)->data->modulate, {}});
    }
}

// -- Zeitgeber und Raumknoten -----------------------------------------------------------------------------------------------------

void Timer::entered_() {
    if (autostart) {
        start();
        autostart = false;
    }
}
void Timer::start(double seconds) {
    if (seconds > 0.0)
        wait_time = seconds;
    left_ = wait_time;
}
void Timer::advance_(double delta) {
    if (left_ <= 0.0)
        return;
    left_ -= delta;
    if (left_ >= 0.0)
        return;
    left_ = one_shot ? -1.0 : left_ + wait_time;
    timeout.emit();
}

Transform3D Node3D::get_global_transform() const {
    Transform3D out{Basis(quaternion), position};
    for (const auto* at = dynamic_cast<const Node3D*>(parent()); at; at = dynamic_cast<const Node3D*>(at->parent())) {
        const Basis outer(at->quaternion);
        const auto turn = [&](Vector3 v) { return outer.x * v.x + outer.y * v.y + outer.z * v.z; };
        out.basis = Basis(turn(out.basis.x), turn(out.basis.y), turn(out.basis.z));
        out.origin = turn(out.origin) + at->position;
    }
    return out;
}
void Node3D::set_rotation_degrees(Vector3 degrees) {
    // Reihenfolge Y, X, Z wie in Godot
    const auto turn = [](Vector3 axis, double angle) {
        const double half = deg_to_rad(angle) / 2.0, s = std::sin(half);
        return Quaternion(axis.x * s, axis.y * s, axis.z * s, std::cos(half));
    };
    const auto times = [](Quaternion a, Quaternion b) {
        return Quaternion(a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y + a.y * b.w + a.z * b.x - a.x * b.z,
            a.w * b.z + a.z * b.w + a.x * b.y - a.y * b.x, a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z);
    };
    quaternion = times(times(turn({0, 1, 0}, degrees.y), turn({1, 0, 0}, degrees.x)), turn({0, 0, 1}, degrees.z));
}
Vector3 Node3D::get_rotation_degrees() const {
    const Basis b(quaternion);
    const double x = std::asin(clampf(-b.z.y, -1.0, 1.0));
    return {rad_to_deg(x), rad_to_deg(std::atan2(b.z.x, b.z.z)), rad_to_deg(std::atan2(b.x.y, b.y.y))};
}

// -- Uebergaenge ------------------------------------------------------------------------------------------------------------------

namespace {
Variant blend(const Variant& a, const Variant& b, double t) {
    switch (b.type()) {
        case TYPE_VECTOR2:
            return a.peek<Vector2>()->lerp(*b.peek<Vector2>(), t);
        case TYPE_VECTOR3:
            return a.peek<Vector3>()->lerp(*b.peek<Vector3>(), t);
        case TYPE_QUATERNION:
            return a.peek<Quaternion>()->slerp(*b.peek<Quaternion>(), t);
        case TYPE_COLOR:
            return a.peek<Color>()->lerp(*b.peek<Color>(), t);
        default:
            return lerpf(convert<double>(a), convert<double>(b), t);
    }
}
} // namespace

void PropertyTweener::begin() {
    from = target->get(property);
}
bool PropertyTweener::step(double delta, double& rest) {
    elapsed += delta;
    if (elapsed < delay)
        return true;
    if (!target) {
        rest = delta;
        return false;
    }
    const double time = elapsed - delay;
    target->set(property, time >= duration ? to : blend(from, to, time / duration));
    rest = maxf(0.0, time - duration);
    return time < duration;
}
Ref<PropertyTweener> PropertyTweener::set_delay(double seconds) {
    delay = seconds;
    return this;
}
bool CallbackTweener::step(double delta, double& rest) {
    elapsed += delta;
    if (elapsed < delay)
        return true;
    rest = elapsed - delay;
    if (callback.is_valid())
        callback.call();
    return false;
}
Ref<CallbackTweener> CallbackTweener::set_delay(double seconds) {
    delay = seconds;
    return this;
}

void Tween::append(const Ref<Tweener>& tweener) {
    if (!parallel_ || steps_.empty())
        steps_.emplace_back();
    steps_.back().push_back(tweener);
}
Ref<PropertyTweener> Tween::tween_property(const Ref<Object>& target, const String& property, const Variant& to, double duration) {
    Ref<PropertyTweener> tweener = make<PropertyTweener>();
    tweener->target = target;
    tweener->property = property;
    tweener->to = to;
    tweener->duration = duration;
    append(tweener);
    return tweener;
}
Ref<CallbackTweener> Tween::tween_callback(const Callable& callback) {
    Ref<CallbackTweener> tweener = make<CallbackTweener>();
    tweener->callback = callback;
    append(tweener);
    return tweener;
}
Ref<Tween> Tween::set_parallel(bool on) {
    parallel_ = on;
    return this;
}
Ref<Tween> Tween::set_loops(Int loops) {
    loops_ = loops;
    return this;
}
bool Tween::advance(double delta) {
    if (!valid_ || steps_.empty())
        return valid_;
    if (bound.raw() && !bound)
        return valid_ = false;
    if (bound.raw() && !bound->is_inside_tree())
        return true;
    double rest = delta;
    while (valid_ && rest > 0.0) {
        std::vector<Ref<Tweener>>& step = steps_[step_];
        if (!started_) {
            started_ = true;
            for (const Ref<Tweener>& tweener : step) {
                tweener->elapsed = 0.0;
                tweener->begin();
            }
        }
        bool running = false;
        double least = rest;
        for (const Ref<Tweener>& tweener : std::vector<Ref<Tweener>>(step)) {
            double left = 0.0;
            running |= tweener->step(rest, left);
            least = minf(least, left);
        }
        if (running)
            return valid_;
        rest = least;
        started_ = false;
        if (++step_ < steps_.size())
            continue;
        step_ = 0;
        if (loops_ != 0 && ++loops_done_ >= loops_) {
            valid_ = false;
            finished.emit();
        }
    }
    return valid_;
}

// -- Ablauf -----------------------------------------------------------------------------------------------------------------------

void Viewport::push_input(const Ref<InputEvent>& event) {
    handled_ = false;
    // Hinten im Baum liegende Knoten zuerst, wie in Godot
    std::vector<Ref<Node>> order;
    const std::function<void(const Ref<Node>&)> collect = [&](const Ref<Node>& node) {
        order.push_back(node);
        for (const Ref<Node>& child : node->children())
            collect(child);
    };
    collect(Ref<Node>(this));
    std::reverse(order.begin(), order.end());
    const auto deliver = [&](bool Node::*wanted, void (Node::*handler)(Ref<InputEvent>)) {
        for (const Ref<Node>& node : order) {
            if (handled_)
                return;
            if (node && node->is_inside_tree() && (*node).*wanted)
                guarded([&] { ((*node).*handler)(event); });
        }
    };
    deliver(&Node::wants_input_, &Node::_input);
    if (cast<InputEventKey>(event))
        deliver(&Node::wants_unhandled_key_input_, &Node::_unhandled_key_input);
    deliver(&Node::wants_unhandled_input_, &Node::_unhandled_input);
}

Ref<SceneTree> main_tree() {
    static const Ref<SceneTree> tree = make<SceneTree>();
    return tree;
}
Ref<SceneTree> Engine::get_main_loop() {
    return main_tree();
}

SceneTree::SceneTree() {
    root = make<Window>();
    root->name = "root"_s;
    root->tree_ = this;
    root->is_ready_ = true;
}
Ref<SceneTreeTimer> SceneTree::create_timer(double wait, bool, bool, bool) {
    Ref<SceneTreeTimer> timer = make<SceneTreeTimer>();
    timer->time_left = wait;
    timers_.push_back(timer);
    return timer;
}
Ref<Tween> SceneTree::create_tween() {
    Ref<Tween> tween = make<Tween>();
    tweens_.push_back(tween);
    return tween;
}
Int SceneTree::change_scene_to_file(const String& path) {
    const Ref<PackedScene> scene = cast<PackedScene>(ResourceLoader::load(path));
    return scene ? change_scene_to_packed(scene) : ERR_FILE_CANT_OPEN;
}
Int SceneTree::change_scene_to_packed(const Ref<PackedScene>& scene) {
    const Ref<Node> node = scene->instantiate();
    if (next_scene_)
        next_scene_->queue_free();
    if (current_scene) {
        previous_scene_ = current_scene;
        if (current_scene->get_parent())
            current_scene->get_parent()->remove_child(current_scene);
    }
    current_scene = nullptr;
    next_scene_ = node;
    return OK;
}
void SceneTree::quit(Int code) {
    quitting = true;
    exit_code = code;
}
void SceneTree::process(const Ref<Node>& node, double delta) {
    if (!node || !node->is_inside_tree())
        return;
    guarded([&] { node->advance_(delta); });
    if (node && node->processing_)
        guarded([&] { node->_process(delta); });
    if (!node)
        return;
    const std::vector<Ref<Node>> children = node->children_;
    for (const Ref<Node>& child : children)
        process(child, delta);
}
void SceneTree::advance(double delta) {
    delta *= Engine::time_scale;
    process_frame.emit();
    flush_deferred_calls();
    process(root, delta);
    flush_deferred_calls();
    // Reihenfolge wie in Godot: Loeschungen und Szenenwechsel VOR den Zeitgebern. Was ein Zeitgeber ausloest,
    // wird deshalb erst im naechsten Bild vollzogen.
    flush_deletions();
    flush_scene_change();
    advance_timers(delta);
    advance_tweens(delta);
    flush_deferred_calls();
    update_drawings(root);
    seconds += delta;
}

// `_draw` laeuft am Ende des Bildes, in dem ein Neuzeichnen angefordert wurde -- auch wenn niemand das Bild abholt.
void SceneTree::update_drawings(const Ref<Node>& node) {
    if (const Ref<CanvasItem> item = cast<CanvasItem>(node)) {
        if (!item->visible)
            return;
        item->drawn_commands();
    }
    for (const Ref<Node>& child : node->children())
        update_drawings(child);
}

void SceneTree::flush_deletions() {
    for (const Ref<Node>& node : std::exchange(doomed_, {}))
        if (node)
            node->free();
}
void SceneTree::flush_scene_change() {
    if (!next_scene_)
        return;
    if (previous_scene_)
        previous_scene_->free();
    previous_scene_ = nullptr;
    current_scene = std::exchange(next_scene_, nullptr);
    root->add_child(current_scene);
    scene_changed.emit();
}
void SceneTree::advance_timers(double delta) {
    const std::vector<Ref<SceneTreeTimer>> timers = timers_;
    for (const Ref<SceneTreeTimer>& timer : timers) {
        timer->time_left -= delta;
        if (timer->time_left > 0.0)
            continue;
        std::erase_if(timers_, [&](const Ref<SceneTreeTimer>& other) { return other.raw() == timer.raw(); });
        timer->timeout.emit();
    }
}
void SceneTree::advance_tweens(double delta) {
    const std::vector<Ref<Tween>> tweens = tweens_;
    for (const Ref<Tween>& tween : tweens) {
        bool alive = false;
        guarded([&] { alive = tween->advance(delta); });
        if (!alive)
            std::erase_if(tweens_, [&](const Ref<Tween>& other) { return other.raw() == tween.raw(); });
    }
}

} // namespace ddd
