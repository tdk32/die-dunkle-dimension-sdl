// Szenenbaum: Knoten, Anzeigeelemente, Zeitgeber, Uebergaenge und Eingabeereignisse.
#pragma once

#include "engine/resources.h"

namespace ddd {

class SceneTree;
class Tween;
class Viewport;
class Window;

// -- Eingabe ----------------------------------------------------------------------------------------------------------------------

class InputEvent : public Resource {
    DDD_CLASS(InputEvent, Resource)
public:
    virtual bool is_action(const String& action, bool exact = false) const;
    bool is_action_pressed(const String& action, bool allow_echo = false, bool exact = false) const;
    virtual bool is_pressed() const { return false; }
    virtual bool is_echo() const { return false; }
};
class InputEventWithModifiers : public InputEvent {
    DDD_CLASS(InputEventWithModifiers, InputEvent)
public:
    bool alt_pressed = false, shift_pressed = false, ctrl_pressed = false, meta_pressed = false;
};
class InputEventKey : public InputEventWithModifiers {
    DDD_CLASS(InputEventKey, InputEventWithModifiers)
public:
    bool pressed = false, echo = false;
    Int keycode = KEY_NONE, physical_keycode = KEY_NONE, unicode = 0;

    bool is_action(const String& action, bool exact = false) const override;
    bool is_pressed() const override { return pressed; }
    bool is_echo() const override { return echo; }
    Ref<Resource> duplicate(bool deep = false) const override;
};
class InputEventMouseMotion : public InputEventWithModifiers {
    DDD_CLASS(InputEventMouseMotion, InputEventWithModifiers)
};

// -- Knoten -----------------------------------------------------------------------------------------------------------------------

class Node : public Object {
    DDD_CLASS(Node, Object)
public:
    enum : Int { NOTIFICATION_ENTER_TREE = 10, NOTIFICATION_EXIT_TREE = 11, NOTIFICATION_READY = 13 };

    Signal ready{this, "ready"_s}, tree_entered{this, "tree_entered"_s}, tree_exiting{this, "tree_exiting"_s}, tree_exited{this, "tree_exited"_s};

    String name;
    String scene_file_path;

    // Von eigenen Klassen ausgefuellt.
    virtual void _enter_tree() {}
    virtual void _exit_tree() {}
    virtual void _onready() {}
    virtual void _ready() {}
    virtual void _process(double) { processing_ = false; }
    virtual void _input(Ref<InputEvent>) { wants_input_ = false; }
    virtual void _unhandled_input(Ref<InputEvent>) { wants_unhandled_input_ = false; }
    virtual void _unhandled_key_input(Ref<InputEvent>) { wants_unhandled_key_input_ = false; }

    ~Node() override;
    void free() override;
    void queue_free();
    bool is_queued_for_deletion() const override { return queued_; }

    void add_child(const Ref<Node>& child, bool readable_name = false, Int internal = 0);
    void remove_child(const Ref<Node>& child);
    void move_child(const Ref<Node>& child, Int index);
    void add_sibling(const Ref<Node>& sibling);
    Ref<Node> get_child(Int index) const;
    Int get_child_count() const { return Int(children_.size()); }
    TypedArray<Ref<Node>> get_children() const;
    Int get_index() const;
    Ref<Node> get_parent() const { return parent_; }
    Ref<Node> get_node(const String& path) const;
    Ref<Node> get_node_or_null(const String& path) const;
    bool has_node(const String& path) const { return get_node_or_null(path) != nullptr; }
    Ref<Node> find_child(const String& pattern, bool recursive = true, bool owned = true) const;
    TypedArray<Ref<Node>> find_children(const String& pattern, const String& type = String(), bool recursive = true, bool owned = true) const;
    String get_path() const;
    // Tauscht diesen Knoten samt Kindern und Eigenschaften gegen einen Knoten der Klasse des Skripts aus.
    void set_script(const Ref<Script>& script);
    // Fassungen mit Werten als Parametern fuer Aufrufe ueber Namen.
    Ref<Node> get_node_or_null_by_value(String path) { return get_node_or_null(path); }
    Ref<Node> get_parent_node() { return get_parent(); }

    Ref<SceneTree> get_tree() const { return tree_; }
    Ref<Viewport> get_viewport() const;
    bool is_inside_tree() const { return tree_ != nullptr; }
    bool is_node_ready() const { return is_ready_; }
    Ref<Tween> create_tween();

    void set_process(bool on) { processing_ = on; }
    void set_process_input(bool on) { wants_input_ = on; }
    void set_process_unhandled_input(bool on) { wants_unhandled_input_ = on; }
    void set_process_unhandled_key_input(bool on) { wants_unhandled_key_input_ = on; }
    bool is_processing() const { return processing_; }
    void notification(Int what);
    void propagate_notification(Int what);

    const std::vector<Ref<Node>>& children() const { return children_; }
    Node* parent() const { return parent_; }

protected:
    friend class SceneTree;
    friend class Viewport;
    // Unterstrich am Ende: diese Haken gehoeren der Laufzeitschicht, kein Name aus dem Spiel darf sie treffen
    virtual void entered_() {}
    virtual void advance_(double) {}

private:
    void enter(SceneTree* tree);
    void make_ready();
    void leave();

    Node* parent_ = nullptr;
    SceneTree* tree_ = nullptr;
    std::vector<Ref<Node>> children_;
    bool queued_ = false, is_ready_ = false, processing_ = true;
    bool wants_input_ = true, wants_unhandled_input_ = true, wants_unhandled_key_input_ = true;
};

// Ein Zeichenbefehl eines Anzeigeelements, in dessen eigenen Koordinaten.
struct DrawCommand {
    enum Kind { RECT, TEXTURE, POLYGON } kind = RECT;
    Rect2 target, region;
    Ref<Texture2D> texture;
    Color color = Color::WHITE;
    std::vector<Vector2> points;
};

class CanvasItem : public Node {
    DDD_CLASS(CanvasItem, Node)
public:
    enum : Int { TEXTURE_FILTER_PARENT_NODE = 0, TEXTURE_FILTER_NEAREST = 1 };

    bool visible = true;
    Color modulate = Color::WHITE, self_modulate = Color::WHITE;
    Int z_index = 0;
    bool z_as_relative = true;
    Int texture_filter = TEXTURE_FILTER_PARENT_NODE;
    Ref<Material> material;

    virtual void _draw() {}
    void queue_redraw() { redraw_ = true; }
    bool is_visible_in_tree() const;
    void show() { visible = true; }
    void hide() { visible = false; }

    void draw_rect(const Rect2& rect, const Color& color, bool filled = true, double width = -1.0);
    void draw_texture(const Ref<Texture2D>& texture, Vector2 position, const Color& modulate = Color::WHITE);
    void draw_texture_rect(const Ref<Texture2D>& texture, const Rect2& rect, bool tile, const Color& modulate = Color::WHITE);
    void draw_texture_rect_region(const Ref<Texture2D>& texture, const Rect2& rect, const Rect2& region, const Color& modulate = Color::WHITE);

    // Lage im uebergeordneten Element.
    virtual Vector2 local_position_() const { return {}; }
    virtual Vector2 local_scale_() const { return Vector2::ONE; }
    Vector2 global_origin() const;
    // Befehle des Elements selbst, danach die aus `_draw`.
    virtual void build_(std::vector<DrawCommand>&) {}
    const std::vector<DrawCommand>& drawn_commands();

private:
    bool redraw_ = true;
    std::vector<DrawCommand> commands_;
};

class Node2D : public CanvasItem {
    DDD_CLASS(Node2D, CanvasItem)
public:
    Vector2 position, scale = Vector2::ONE;
    Vector2 get_global_position() const { return global_origin(); }
    void set_global_position(Vector2 to) { position += to - global_origin(); }
    Vector2 local_position_() const override { return position; }
    Vector2 local_scale_() const override { return scale; }
};

class Control : public CanvasItem {
    DDD_CLASS(Control, CanvasItem)
public:
    enum : Int { MOUSE_FILTER_STOP = 0, MOUSE_FILTER_PASS = 1, MOUSE_FILTER_IGNORE = 2, PRESET_FULL_RECT = 15 };

    Vector2 position, scale = Vector2::ONE;
    Vector2 custom_minimum_size;
    bool clip_contents = false;
    Int mouse_filter = MOUSE_FILTER_STOP;

    Vector2 get_size() const;
    void set_size(Vector2 size) { size_ = size; }
    Vector2 get_global_position() const { return global_origin(); }
    void set_global_position(Vector2 to) { position += to - global_origin(); }
    void set_anchors_and_offsets_preset(Int preset);
    double get_offset_left() const { return edge(0); }
    double get_offset_top() const { return edge(1); }
    double get_offset_right() const { return edge(2); }
    double get_offset_bottom() const { return edge(3); }
    void set_offset_left(double value) { set_edge(0, value); }
    void set_offset_top(double value) { set_edge(1, value); }
    void set_offset_right(double value) { set_edge(2, value); }
    void set_offset_bottom(double value) { set_edge(3, value); }
    void set_anchor(Int side, double value);
    double get_anchor(Int side) const { return anchors_[side]; }

    Rect2 get_rect_by_value() { return Rect2(position, get_size()); }

    virtual Vector2 get_minimum_size() const { return {}; }
    Vector2 local_position_() const override { return position; }
    Vector2 local_scale_() const override { return scale; }

protected:
    void entered_() override { layout(); }

private:
    double edge(Int side) const;
    void set_edge(Int side, double value);
    bool anchored() const { return anchors_[0] != 0.0 || anchors_[1] != 0.0 || anchors_[2] != 0.0 || anchors_[3] != 0.0; }
    // Rechnet Lage und Groesse aus Ankern und Abstaenden neu aus.
    void layout();
    Vector2 parent_size() const;

    Vector2 size_;
    double anchors_[4] = {}, offsets_[4] = {};
};

class ColorRect : public Control {
    DDD_CLASS(ColorRect, Control)
public:
    Color color = Color::WHITE;
    void build_(std::vector<DrawCommand>& out) override;
};
class TextureRect : public Control {
    DDD_CLASS(TextureRect, Control)
public:
    enum : Int { STRETCH_SCALE = 0, STRETCH_TILE = 1, STRETCH_KEEP = 2, STRETCH_KEEP_CENTERED = 3 };
    Ref<Texture2D> texture;
    Int stretch_mode = STRETCH_SCALE, expand_mode = 0;
    Vector2 get_minimum_size() const override { return texture && expand_mode == 0 ? texture->get_size() : Vector2(); }
    void build_(std::vector<DrawCommand>& out) override;
};
class NinePatchRect : public Control {
    DDD_CLASS(NinePatchRect, Control)
public:
    enum : Int { AXIS_STRETCH_MODE_STRETCH = 0, AXIS_STRETCH_MODE_TILE = 1 };
    Ref<Texture2D> texture;
    Rect2 region_rect;
    Int patch_margin_left = 0, patch_margin_top = 0, patch_margin_right = 0, patch_margin_bottom = 0;
    Int axis_stretch_horizontal = 0, axis_stretch_vertical = 0;
    void build_(std::vector<DrawCommand>& out) override;
};
// Nur Hilfsanzeigen fuer die Entwicklung benutzen gewoehnliche Beschriftungen; sie tragen Text, werden aber nicht gezeichnet.
class Label : public Control {
    DDD_CLASS(Label, Control)
public:
    String text;
};
class Sprite2D : public Node2D {
    DDD_CLASS(Sprite2D, Node2D)
public:
    Ref<Texture2D> texture;
    bool centered = true;
    Vector2 offset;
    Int hframes = 1, vframes = 1, frame = 0;
    void build_(std::vector<DrawCommand>& out) override;
};
class Polygon2D : public Node2D {
    DDD_CLASS(Polygon2D, Node2D)
public:
    Color color = Color::WHITE;
    PackedVector2Array polygon;
    void build_(std::vector<DrawCommand>& out) override;
};
class Camera2D : public Node2D {
    DDD_CLASS(Camera2D, Node2D)
public:
    Vector2 zoom = Vector2::ONE;
    Int limit_left = -10000000, limit_top = -10000000, limit_right = 10000000, limit_bottom = 10000000;
    void make_current() {}
};
class CanvasLayer : public Node {
    DDD_CLASS(CanvasLayer, Node)
public:
    Int layer = 1;
    bool visible = true;
};

class TileMapLayer : public Node2D {
    DDD_CLASS(TileMapLayer, Node2D)
public:
    struct Cell {
        Int source = -1;
        Vector2i coords{-1, -1};
        Int alternative = 0;
    };
    Ref<TileSet> tile_set;

    void set_cell(Vector2i at, Int source = -1, Vector2i atlas = Vector2i(-1, -1), Int alternative = 0);
    void erase_cell(Vector2i at) { cells_.erase(at); }
    void clear() { cells_.clear(); }
    Int get_cell_source_id(Vector2i at) const { return cell(at).source; }
    Vector2i get_cell_atlas_coords(Vector2i at) const { return cell(at).coords; }
    Int get_cell_alternative_tile(Vector2i at) const { return cells_.contains(at) ? cell(at).alternative : -1; }
    TypedArray<Vector2i> get_used_cells() const;
    void build_(std::vector<DrawCommand>& out) override;

private:
    Cell cell(Vector2i at) const;
    std::map<Vector2i, Cell> cells_;
};

class Timer : public Node {
    DDD_CLASS(Timer, Node)
public:
    Signal timeout{this, "timeout"_s};
    double wait_time = 1.0;
    bool one_shot = false, autostart = false;

    void start(double seconds = -1.0);
    void stop() { left_ = -1.0; }
    bool is_stopped() const { return left_ <= 0.0; }
    double get_time_left() const { return left_ > 0.0 ? left_ : 0.0; }

protected:
    void entered_() override;
    void advance_(double delta) override;

private:
    double left_ = -1.0;
};

class AudioStreamPlayer : public Node {
    DDD_CLASS(AudioStreamPlayer, Node)
public:
    Signal finished{this, "finished"_s};
    Ref<AudioStream> stream;
    double volume_db = 0.0;

    ~AudioStreamPlayer() override;
    void play(double from = 0.0);
    void stop();
    bool get_playing() const;

private:
    Int voice_ = 0;
};
// Mischt alle laufenden Stimmen; vom Ausgabegeraet aufgerufen (Stereo, 32-Bit-Kommazahlen).
void mix_audio(float* frames, std::size_t count, double rate);

// -- Unsichtbare Raumknoten der Kerkeransicht ------------------------------------------------------------------------------------

class Node3D : public Node {
    DDD_CLASS(Node3D, Node)
public:
    Vector3 position, scale = Vector3::ONE;
    Quaternion quaternion;
    bool visible = true;
    Vector3 get_rotation_degrees() const;
    void set_rotation_degrees(Vector3 degrees);
    Transform3D get_global_transform() const;
};
class Camera3D : public Node3D {
    DDD_CLASS(Camera3D, Node3D)
public:
    double fov = 75.0;
    bool current = false;
};
class MeshInstance3D : public Node3D {
    DDD_CLASS(MeshInstance3D, Node3D)
public:
    Ref<Mesh> mesh;
};
class WorldEnvironment : public Node {
    DDD_CLASS(WorldEnvironment, Node)
public:
    Ref<Environment> environment;
};

// -- Anzeigeflaechen --------------------------------------------------------------------------------------------------------------

class Viewport : public Node {
    DDD_CLASS(Viewport, Node)
public:
    void set_input_as_handled() { handled_ = true; }
    bool is_input_handled() const { return handled_; }
    void push_input(const Ref<InputEvent>& event);
    Vector2i get_size() const { return size_; }
    void set_size(Vector2i size) { size_ = size; }
    Rect2 get_visible_rect() const { return {Vector2(), Vector2(size_)}; }
    // Zeichnet den Inhalt in ein Bild dieser Groesse.
    Ref<Image> render();

private:
    Vector2i size_{320, 200};
    bool handled_ = false;
    Ref<Image> picture_;
};
class Window : public Viewport {
    DDD_CLASS(Window, Viewport)
};
class SubViewport : public Viewport {
    DDD_CLASS(SubViewport, Viewport)
};
class SubViewportContainer : public Control {
    DDD_CLASS(SubViewportContainer, Control)
};

// -- Ablauf -----------------------------------------------------------------------------------------------------------------------

class SceneTreeTimer : public RefCounted {
    DDD_CLASS(SceneTreeTimer, RefCounted)
public:
    Signal timeout{this, "timeout"_s};
    double time_left = 0.0;
};

class Tweener : public RefCounted {
    DDD_CLASS(Tweener, RefCounted)
public:
    double delay = 0.0, elapsed = 0.0;
    virtual void begin() {}
    // Liefert true, solange der Schritt noch laeuft; `rest` ist die uebrige Zeit.
    virtual bool step(double delta, double& rest) = 0;
};
class PropertyTweener : public Tweener {
    DDD_CLASS(PropertyTweener, Tweener)
public:
    Ref<Object> target;
    String property;
    Variant from, to;
    double duration = 0.0;
    void begin() override;
    bool step(double delta, double& rest) override;
    Ref<PropertyTweener> set_delay(double seconds);
};
class CallbackTweener : public Tweener {
    DDD_CLASS(CallbackTweener, Tweener)
public:
    Callable callback;
    bool step(double delta, double& rest) override;
    Ref<CallbackTweener> set_delay(double seconds);
};
class Tween : public RefCounted {
    DDD_CLASS(Tween, RefCounted)
public:
    Signal finished{this, "finished"_s};

    Ref<PropertyTweener> tween_property(const Ref<Object>& target, const String& property, const Variant& to, double duration);
    Ref<CallbackTweener> tween_callback(const Callable& callback);
    Ref<Tween> set_parallel(bool on = true);
    Ref<Tween> set_loops(Int loops = 0);
    void kill() { valid_ = false; }
    bool is_valid() const { return valid_; }
    bool advance(double delta);
    Ref<Node> bound;

private:
    void append(const Ref<Tweener>& tweener);
    std::vector<std::vector<Ref<Tweener>>> steps_;
    std::size_t step_ = 0;
    Int loops_ = 1, loops_done_ = 0;
    bool parallel_ = false, valid_ = true, started_ = false;
};

class SceneTree : public Object {
    DDD_CLASS(SceneTree, Object)
public:
    Signal process_frame{this, "process_frame"_s}, scene_changed{this, "scene_changed"_s};
    Ref<Window> root;
    Ref<Node> current_scene;
    // Laufzeit des Spiels in Sekunden, massgeblich fuer Kachelanimationen.
    double seconds = 0.0;
    bool quitting = false;
    Int exit_code = 0;

    SceneTree();
    Ref<SceneTreeTimer> create_timer(double seconds, bool process_always = true, bool in_physics = false, bool ignore_time_scale = false);
    Ref<Tween> create_tween();
    Int change_scene_to_file(const String& path);
    Int change_scene_to_packed(const Ref<PackedScene>& scene);
    void quit(Int code = 0);
    // Ein Bild weiter; `delta` in Sekunden, vor `Engine::time_scale`.
    void advance(double delta);
    void queue_delete(const Ref<Node>& node) { doomed_.push_back(node); }

    // Vollzieht einen angeforderten Szenenwechsel; geschieht sonst am Ende jedes Bildes.
    void flush_scene_change();

private:
    void process(const Ref<Node>& node, double delta);
    void flush_deletions();
    void update_drawings(const Ref<Node>& node);
    void advance_timers(double delta);
    void advance_tweens(double delta);
    std::vector<Ref<SceneTreeTimer>> timers_;
    std::vector<Ref<Tween>> tweens_;
    std::vector<Ref<Node>> doomed_;
    Ref<Node> previous_scene_, next_scene_;
    friend class Node;
};
// Der eine Szenenbaum des Programms.
Ref<SceneTree> main_tree();

} // namespace ddd
