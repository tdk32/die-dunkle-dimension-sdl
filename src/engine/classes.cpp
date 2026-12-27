// Eigenschaften und Methoden der eingebauten Klassen, die Szenendateien und Zugriffe ueber Namen brauchen.
#include "engine/scene.h"

namespace ddd {

namespace {

#define DDD_ACCESSOR(CLASS, NAME, TYPE)                                                                                                                        \
    c.property(                                                                                                                                                \
        #NAME, [](Object* o) { return Variant(static_cast<CLASS*>(o)->get_##NAME()); },                                                                        \
        [](Object* o, const Variant& v) { static_cast<CLASS*>(o)->set_##NAME(convert<TYPE>(v)); })

const struct RegisterObject {
    RegisterObject() {
        ClassInfo& c = info_of<Object>();
        c.name = "Object";
        c.method("get", &Object::get_by_value);
        c.method("set", &Object::set_by_value);
        c.method("has_method", &Object::has_method_by_value);
        register_class(&info_of<Object>());
    }
} register_object;

template <class T>
void bind_plain(const char* name) {
    static const ClassBinder<T> binder(name, "", [](ClassInfo&) {});
}

const ClassBinder<Node> bind_node("Node", "", [](ClassInfo& c) {
    c.field("name", &Node::name);
    c.field("ready", &Node::ready);
    c.method("get_node", &Node::get_node_or_null_by_value);
    c.method("get_node_or_null", &Node::get_node_or_null_by_value);
    c.method("queue_free", &Node::queue_free);
    c.method("free", &Node::free);
    c.method("get_parent", &Node::get_parent_node);
    c.method("_ready", &Node::_ready);
    c.method("_process", &Node::_process);
    c.method("_input", &Node::_input);
    c.method("_unhandled_input", &Node::_unhandled_input);
    c.method("_unhandled_key_input", &Node::_unhandled_key_input);
});
const ClassBinder<CanvasItem> bind_canvas_item("CanvasItem", "", [](ClassInfo& c) {
    c.field("visible", &CanvasItem::visible);
    c.field("modulate", &CanvasItem::modulate);
    c.field("self_modulate", &CanvasItem::self_modulate);
    c.field("z_index", &CanvasItem::z_index);
    c.field("z_as_relative", &CanvasItem::z_as_relative);
    c.field("texture_filter", &CanvasItem::texture_filter);
    c.field("material", &CanvasItem::material);
    c.method("queue_redraw", &CanvasItem::queue_redraw);
});
const ClassBinder<Node2D> bind_node_2d("Node2D", "", [](ClassInfo& c) {
    c.field("position", &Node2D::position);
    c.field("scale", &Node2D::scale);
    DDD_ACCESSOR(Node2D, global_position, Vector2);
});
const ClassBinder<Control> bind_control("Control", "", [](ClassInfo& c) {
    c.field("position", &Control::position);
    c.field("scale", &Control::scale);
    c.field("custom_minimum_size", &Control::custom_minimum_size);
    c.field("clip_contents", &Control::clip_contents);
    c.field("mouse_filter", &Control::mouse_filter);
    DDD_ACCESSOR(Control, size, Vector2);
    DDD_ACCESSOR(Control, global_position, Vector2);
    c.method("get_rect", &Control::get_rect_by_value);
    DDD_ACCESSOR(Control, offset_left, double);
    DDD_ACCESSOR(Control, offset_top, double);
    DDD_ACCESSOR(Control, offset_right, double);
    DDD_ACCESSOR(Control, offset_bottom, double);
    c.property("anchor_left", [](Object* o) { return Variant(static_cast<Control*>(o)->get_anchor(0)); },
        [](Object* o, const Variant& v) { static_cast<Control*>(o)->set_anchor(0, convert<double>(v)); });
    c.property("anchor_top", [](Object* o) { return Variant(static_cast<Control*>(o)->get_anchor(1)); },
        [](Object* o, const Variant& v) { static_cast<Control*>(o)->set_anchor(1, convert<double>(v)); });
    c.property("anchor_right", [](Object* o) { return Variant(static_cast<Control*>(o)->get_anchor(2)); },
        [](Object* o, const Variant& v) { static_cast<Control*>(o)->set_anchor(2, convert<double>(v)); });
    c.property("anchor_bottom", [](Object* o) { return Variant(static_cast<Control*>(o)->get_anchor(3)); },
        [](Object* o, const Variant& v) { static_cast<Control*>(o)->set_anchor(3, convert<double>(v)); });
});
const ClassBinder<ColorRect> bind_color_rect("ColorRect", "", [](ClassInfo& c) { c.field("color", &ColorRect::color); });
const ClassBinder<TextureRect> bind_texture_rect("TextureRect", "", [](ClassInfo& c) {
    c.field("texture", &TextureRect::texture);
    c.field("stretch_mode", &TextureRect::stretch_mode);
    c.field("expand_mode", &TextureRect::expand_mode);
});
const ClassBinder<NinePatchRect> bind_nine_patch("NinePatchRect", "", [](ClassInfo& c) { c.field("texture", &NinePatchRect::texture); });
const ClassBinder<Label> bind_label("Label", "", [](ClassInfo& c) { c.field("text", &Label::text); });
const ClassBinder<Sprite2D> bind_sprite("Sprite2D", "", [](ClassInfo& c) {
    c.field("texture", &Sprite2D::texture);
    c.field("centered", &Sprite2D::centered);
    c.field("hframes", &Sprite2D::hframes);
    c.field("frame", &Sprite2D::frame);
});
const ClassBinder<Polygon2D> bind_polygon("Polygon2D", "", [](ClassInfo& c) {
    c.field("color", &Polygon2D::color);
    c.field("polygon", &Polygon2D::polygon);
});
const ClassBinder<Timer> bind_timer("Timer", "", [](ClassInfo& c) {
    c.field("wait_time", &Timer::wait_time);
    c.field("one_shot", &Timer::one_shot);
    c.field("autostart", &Timer::autostart);
    c.field("timeout", &Timer::timeout);
    c.method("stop", &Timer::stop);
});
const ClassBinder<Viewport> bind_viewport("Viewport", "", [](ClassInfo& c) { DDD_ACCESSOR(Viewport, size, Vector2i); });
const ClassBinder<Node3D> bind_node_3d("Node3D", "", [](ClassInfo& c) {
    c.field("position", &Node3D::position);
    c.field("quaternion", &Node3D::quaternion);
    c.field("visible", &Node3D::visible);
});
const ClassBinder<Camera3D> bind_camera_3d("Camera3D", "", [](ClassInfo& c) {
    c.field("fov", &Camera3D::fov);
    c.field("current", &Camera3D::current);
});
const ClassBinder<WorldEnvironment> bind_world("WorldEnvironment", "", [](ClassInfo& c) { c.field("environment", &WorldEnvironment::environment); });
const ClassBinder<Environment> bind_environment("Environment", "", [](ClassInfo& c) { c.field("background_color", &Environment::background_color); });
const ClassBinder<Resource> bind_resource("Resource", "", [](ClassInfo& c) { c.field("resource_path", &Resource::resource_path); });
const ClassBinder<TileData> bind_tile_data("TileData", "", [](ClassInfo& c) { c.field("modulate", &TileData::modulate); });
const ClassBinder<RandomNumberGenerator> bind_random("RandomNumberGenerator", "", [](ClassInfo& c) {
    DDD_ACCESSOR(RandomNumberGenerator, seed, Int);
    c.method("randi", &RandomNumberGenerator::randi);
    c.method("randf", &RandomNumberGenerator::randf);
    c.method("randi_range", &RandomNumberGenerator::randi_range);
});
const ClassBinder<Mesh> bind_mesh("Mesh", "", [](ClassInfo& c) { c.method("surface_get_array_len", &Mesh::surface_get_array_len_by_value); });
const ClassBinder<AtlasTexture> bind_atlas("AtlasTexture", "", [](ClassInfo& c) {
    c.field("atlas", &AtlasTexture::atlas);
    c.field("region", &AtlasTexture::region);
});
const ClassBinder<ShaderMaterial> bind_shader_material("ShaderMaterial", "", [](ClassInfo& c) { c.field("shader", &ShaderMaterial::shader); });

const struct RegisterPlain {
    RegisterPlain() {
        bind_plain<RefCounted>("RefCounted");
        bind_plain<Script>("GDScript");
        bind_plain<Image>("Image");
        bind_plain<Texture2D>("Texture2D");
        bind_plain<ImageTexture>("ImageTexture");
        bind_plain<Material>("Material");
        bind_plain<TileMapLayer>("TileMapLayer");
        bind_plain<Camera2D>("Camera2D");
        bind_plain<CanvasLayer>("CanvasLayer");
        bind_plain<AudioStreamPlayer>("AudioStreamPlayer");
        bind_plain<MeshInstance3D>("MeshInstance3D");
        bind_plain<Window>("Window");
        bind_plain<SubViewport>("SubViewport");
        bind_plain<SubViewportContainer>("SubViewportContainer");
        bind_plain<InputEvent>("InputEvent");
        bind_plain<InputEventWithModifiers>("InputEventWithModifiers");
        bind_plain<InputEventKey>("InputEventKey");
        bind_plain<AudioStream>("AudioStream");
        bind_plain<AudioStreamWAV>("AudioStreamWAV");
        bind_plain<AudioStreamOggVorbis>("AudioStreamOggVorbis");
        bind_plain<ArrayMesh>("ArrayMesh");
        bind_plain<TileSet>("TileSet");
        bind_plain<TileSetSource>("TileSetSource");
        bind_plain<TileSetAtlasSource>("TileSetAtlasSource");
        bind_plain<TaskState>("GDScriptFunctionState");
    }
} register_plain;

} // namespace

} // namespace ddd
