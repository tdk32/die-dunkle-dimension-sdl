#include "engine/object.h"

#include <algorithm>
#include <deque>

#include "engine/resources.h"

namespace ddd {

// -- Klassenverzeichnis -----------------------------------------------------------------------------------------------------------

namespace {
std::unordered_map<std::string, ClassInfo*>& classes_by_name() {
    static std::unordered_map<std::string, ClassInfo*> value;
    return value;
}
std::unordered_map<std::string, ClassInfo*>& classes_by_path() {
    static std::unordered_map<std::string, ClassInfo*> value;
    return value;
}
} // namespace

const ClassInfo::Property* ClassInfo::find_property(const std::string& key) const {
    for (const ClassInfo* info = this; info; info = info->base)
        if (const auto it = info->properties.find(key); it != info->properties.end())
            return &it->second;
    return nullptr;
}
const ClassInfo::Method* ClassInfo::find_method(const std::string& key) const {
    for (const ClassInfo* info = this; info; info = info->base)
        if (const auto it = info->methods.find(key); it != info->methods.end())
            return &it->second;
    return nullptr;
}
const std::function<Variant()>* ClassInfo::find_constant(const std::string& key) const {
    for (const ClassInfo* info = this; info; info = info->base)
        if (const auto it = info->constants.find(key); it != info->constants.end())
            return &it->second;
    return nullptr;
}
bool ClassInfo::inherits(const ClassInfo* other) const {
    for (const ClassInfo* info = this; info; info = info->base)
        if (info == other)
            return true;
    return false;
}

void register_class(ClassInfo* info) {
    classes_by_name()[info->name] = info;
    if (!info->path.empty())
        classes_by_path()[info->path] = info;
}
ClassInfo* find_class(const std::string& name) {
    const auto it = classes_by_name().find(name);
    return it == classes_by_name().end() ? nullptr : it->second;
}
ClassInfo* find_class_by_path(const std::string& path) {
    const auto it = classes_by_path().find(path);
    return it == classes_by_path().end() ? nullptr : it->second;
}
std::vector<ClassInfo*> classes_below(const std::string& prefix) {
    std::vector<ClassInfo*> out;
    for (const auto& [path, info] : classes_by_path())
        if (path.starts_with(prefix))
            out.push_back(info);
    std::sort(out.begin(), out.end(), [](const ClassInfo* a, const ClassInfo* b) { return a->path < b->path; });
    return out;
}

// -- Object -----------------------------------------------------------------------------------------------------------------------

Object::~Object() = default;

void Object::free() {
    freed_ = true;
}
String Object::get_class() const {
    // wie in Godot der Name der eingebauten Klasse, nicht der eigenen
    for (const ClassInfo* info = get_class_info(); info; info = info->base)
        if (info->path.empty() && !info->name.empty())
            return String(info->name);
    return "Object"_s;
}
bool Object::is_class(const String& name) const {
    const ClassInfo* other = find_class(name.utf8());
    return other && get_class_info()->inherits(other);
}
Ref<Script> Object::get_script() const {
    for (ClassInfo* info = get_class_info(); info; info = info->base)
        if (!info->path.empty())
            return Script::of(info);
    return nullptr;
}

Variant Object::get(const String& name) {
    const std::string key = name.utf8();
    const ClassInfo* info = get_class_info();
    if (const auto* property = info->find_property(key))
        return property->get(this);
    if (const auto* constant = info->find_constant(key))
        return (*constant)();
    if (info->find_method(key))
        return Callable(Ref<Object>(this), name);
    return Variant();
}
void Object::set(const String& name, const Variant& value) {
    if (const auto* property = get_class_info()->find_property(name.utf8()))
        property->set(this, value);
}
TypedArray<Dictionary> Object::get_property_list() const {
    TypedArray<Dictionary> out;
    for (const ClassInfo* at = get_class_info(); at; at = at->base)
        for (const auto& [name, property] : at->properties)
            out.append(dict({{"name"_s, String(name)}}));
    return out;
}
bool Object::has_method(const String& name) const {
    return get_class_info()->find_method(name.utf8()) != nullptr;
}
bool Object::has_signal(const String& name) const {
    const auto* property = get_class_info()->find_property(name.utf8());
    return property && property->get(const_cast<Object*>(this)).type() == TYPE_SIGNAL;
}
Variant Object::callv(const String& name, const Array& arguments) {
    const ClassInfo::Method* found = get_class_info()->find_method(name.utf8());
    if (!found) {
        // eine Eigenschaft mit aufrufbarem Wert
        script_error("Methode " + name.utf8() + " fehlt in " + get_class_info()->name);
    }
    std::vector<Variant> values = arguments.items();
    if (Int(values.size()) < found->parameters && found->defaults) {
        const Array defaults = found->defaults();
        const Int missing = found->parameters - Int(values.size());
        if (missing <= defaults.size())
            for (Int i = defaults.size() - missing; i < defaults.size(); ++i)
                values.push_back(defaults[i]);
    }
    if (Int(values.size()) != found->parameters)
        script_error("Methode " + name.utf8() + " erwartet " + std::to_string(found->parameters) + " Werte, nicht " + std::to_string(values.size()));
    values.emplace_back();
    return found->call(this, values.data(), found->parameters);
}

// -- Zugriffe ueber Namen --------------------------------------------------------------------------------------------------------

Variant prop(const Variant& value, const Variant& name) {
    const String key = name.type() == TYPE_STRING ? *name.peek<String>() : String();
    switch (value.type()) {
        case TYPE_OBJECT: {
            Object* o = value.object();
            if (o->is_freed())
                script_error("Zugriff auf ein freigegebenes Objekt");
            const std::string text = key.utf8();
            const ClassInfo* info = o->get_class_info();
            if (!info->find_property(text) && !info->find_constant(text) && !info->find_method(text)) {
                if (const Script* script = dynamic_cast<const Script*>(o))
                    if (const auto* constant = script->info->find_constant(text))
                        return (*constant)();
                script_error("Eigenschaft " + text + " fehlt in " + info->name);
            }
            return o->get(key);
        }
        case TYPE_DICTIONARY:
            return (*value.peek<Dictionary>())[name];
        case TYPE_VECTOR2:
            return key == "x"_s || (key.is_empty() && convert<Int>(name) == 0) ? value.peek<Vector2>()->x : value.peek<Vector2>()->y;
        case TYPE_VECTOR2I:
            return key == "x"_s || (key.is_empty() && convert<Int>(name) == 0) ? value.peek<Vector2i>()->x : value.peek<Vector2i>()->y;
        case TYPE_COLOR: {
            const Color& c = *value.peek<Color>();
            return key == "r"_s ? c.r : key == "g"_s ? c.g : key == "b"_s ? c.b : c.a;
        }
        case TYPE_NIL:
            script_error("Zugriff auf " + key.utf8() + " bei null");
        default:
            script_error("Eigenschaft " + key.utf8() + " fehlt in " + type_string(value.type()).utf8());
    }
}

void set_prop(const Variant& value, const Variant& name, const Variant& content) {
    if (Object* o = value.object()) {
        if (o->is_freed())
            script_error("Zugriff auf ein freigegebenes Objekt");
        const String key = convert<String>(name);
        if (!o->get_class_info()->find_property(key.utf8()))
            script_error("Eigenschaft " + key.utf8() + " fehlt in " + o->get_class_info()->name);
        o->set(key, content);
    } else if (const Dictionary* d = value.peek<Dictionary>()) {
        d->set(name, content);
    } else {
        script_error("Eigenschaft " + name.stringify().utf8() + " nicht beschreibbar");
    }
}
void set_prop(Variant& value, const Variant& name, const Variant& content) {
    if (const Vector2i* v = value.peek<Vector2i>()) {
        const Int part = convert<Int>(content);
        value = convert<String>(name) == "x"_s ? Vector2i(part, v->y) : Vector2i(v->x, part);
    } else if (const Vector2* w = value.peek<Vector2>()) {
        const double part = convert<double>(content);
        value = convert<String>(name) == "x"_s ? Vector2(part, w->y) : Vector2(w->x, part);
    } else {
        set_prop(static_cast<const Variant&>(value), name, content);
    }
}

namespace {

// Methoden eingebauter Typen, die auf Werte unbekannten Typs angewendet werden.
Variant builtin_call(const Variant& value, const std::string& name, const Array& a) {
    const auto wants = [&](Int least, Int most) {
        if (a.size() < least || a.size() > most)
            script_error("Methode " + name + ": falsche Zahl von Werten");
    };
    if (const Dictionary* d = value.peek<Dictionary>()) {
        if (name == "get") {
            wants(1, 2);
            return d->get(a[0], a.size() > 1 ? a[1] : Variant());
        }
        if (name == "has")
            return d->has(a[0]);
        if (name == "size")
            return d->size();
        if (name == "is_empty")
            return d->is_empty();
        if (name == "keys")
            return d->keys();
        if (name == "values")
            return d->values();
        if (name == "duplicate")
            return d->duplicate(a.size() > 0 && truthy(a[0]));
        if (name == "erase")
            return d->erase(a[0]);
        if (name == "clear")
            return d->clear(), Variant();
    }
    if (const Array* list = value.peek<Array>()) {
        if (name == "append" || name == "push_back")
            return list->append(a[0]), Variant();
        if (name == "append_array")
            return list->append_array(convert<Array>(a[0])), Variant();
        if (name == "has")
            return list->has(a[0]);
        if (name == "find")
            return list->find(a[0]);
        if (name == "size")
            return list->size();
        if (name == "is_empty")
            return list->is_empty();
        if (name == "duplicate")
            return list->duplicate(a.size() > 0 && truthy(a[0]));
        if (name == "clear")
            return list->clear(), Variant();
        if (name == "back")
            return list->back();
        if (name == "front")
            return list->front();
        if (name == "assign")
            return list->assign(iterable(a[0])), Variant();
        if (name == "map")
            return list->map(convert<Callable>(a[0]));
        if (name == "filter")
            return list->filter(convert<Callable>(a[0]));
        if (name == "any")
            return list->any(convert<Callable>(a[0]));
        if (name == "all")
            return list->all(convert<Callable>(a[0]));
        if (name == "count")
            return list->count(a[0]);
        if (name == "erase")
            return list->erase(a[0]), Variant();
        if (name == "pop_front")
            return list->pop_front();
        if (name == "pop_back")
            return list->pop_back();
        if (name == "slice")
            return list->slice(convert<Int>(a[0]), a.size() > 1 ? convert<Int>(a[1]) : INT32_MAX);
    }
    if (const String* text = value.peek<String>()) {
        if (name == "is_empty")
            return text->is_empty();
        if (name == "length")
            return text->length();
        if (name == "begins_with")
            return text->begins_with(convert<String>(a[0]));
        if (name == "ends_with")
            return text->ends_with(convert<String>(a[0]));
        if (name == "contains")
            return text->contains(convert<String>(a[0]));
        if (name == "find")
            return text->find(convert<String>(a[0]));
        if (name == "substr")
            return text->substr(convert<Int>(a[0]), a.size() > 1 ? convert<Int>(a[1]) : -1);
        if (name == "to_upper")
            return text->to_upper();
        if (name == "to_lower")
            return text->to_lower();
        if (name == "strip_edges")
            return text->strip_edges();
        if (name == "replace")
            return text->replace(convert<String>(a[0]), convert<String>(a[1]));
        if (name == "split")
            return text->split(convert<String>(a[0]));
        if (name == "to_int")
            return text->to_int();
        if (name == "to_float")
            return text->to_float();
        if (name == "is_valid_int")
            return text->is_valid_int();
    }
    if (const Callable* function = value.peek<Callable>()) {
        if (name == "call")
            return function->callv(a);
        if (name == "is_valid")
            return function->is_valid();
    }
    if (const Signal* signal = value.peek<Signal>()) {
        if (name == "connect")
            return signal->connect(convert<Callable>(a[0]), a.size() > 1 ? convert<Int>(a[1]) : 0);
        if (name == "disconnect")
            return signal->disconnect(convert<Callable>(a[0])), Variant();
        if (name == "is_connected")
            return signal->is_connected(convert<Callable>(a[0]));
        if (name == "emit")
            return signal->emitv(a.items().data(), a.size()), Variant();
    }
    if (value.type() >= TYPE_PACKED_BYTE_ARRAY) {
        if (name == "size")
            return iterable(value).size();
        if (name == "is_empty")
            return iterable(value).is_empty();
        if (name == "has")
            return iterable(value).has(a[0]);
        if (name == "find")
            return iterable(value).find(a[0]);
    }
    script_error("Methode " + name + " fehlt in " + type_string(value.type()).utf8());
}

} // namespace

Variant invoke_method(const Variant& value, const String& name, const Array& arguments) {
    if (value.is_nil() || value.type() == TYPE_NIL)
        script_error("Aufruf von " + name.utf8() + " bei null");
    if (Object* o = value.object()) {
        if (o->is_freed())
            script_error("Zugriff auf ein freigegebenes Objekt");
        return o->callv(name, arguments);
    }
    return builtin_call(value, name.utf8(), arguments);
}

// -- Callable ---------------------------------------------------------------------------------------------------------------------

struct CallableData {
    Ref<Object> owner;
    bool has_owner = false;
    String method;
    Int argument_count = -1;
    Callable::Function function;
    Array bound;
    Int unbound = 0;
};

Callable::Callable(const Ref<Object>& owner, const String& method)
    : Callable(owner.raw(), method, -1, [object = owner.raw(), method](const Variant* arguments, Int count) {
          return object->callv(method, Array(std::vector<Variant>(arguments, arguments + count)));
      }) {}

Callable::Callable(Object* owner, String name, Int argument_count, Function function) {
    auto data = std::make_shared<CallableData>();
    data->owner = Ref<Object>(owner);
    data->has_owner = owner != nullptr;
    data->method = std::move(name);
    data->argument_count = argument_count;
    data->function = std::move(function);
    data_ = std::move(data);
}

bool Callable::is_valid() const {
    return data_ && (!data_->has_owner || data_->owner != nullptr);
}
Object* Callable::get_object() const {
    return data_ ? data_->owner.raw() : nullptr;
}
String Callable::get_method() const {
    return data_ ? data_->method : String();
}
Variant Callable::invoke(const Variant* arguments, Int count) const {
    if (!data_)
        script_error("Aufruf eines leeren Callable");
    if (!is_valid())
        script_error("Aufruf an einem freigegebenen Objekt");
    const std::shared_ptr<const CallableData> keep = data_;
    std::vector<Variant> all(arguments, arguments + maxi(0, count - keep->unbound));
    all.insert(all.end(), keep->bound.items().begin(), keep->bound.items().end());
    const Int total = Int(all.size());
    if (keep->argument_count >= 0 && total != keep->argument_count)
        script_error("Aufruf von " + keep->method.utf8() + " mit " + std::to_string(total) + " statt " + std::to_string(keep->argument_count) + " Werten");
    all.emplace_back();
    return keep->function(all.data(), total);
}
Variant Callable::callv(const Array& arguments) const {
    const std::vector<Variant> values = arguments.items();
    return invoke(values.data(), Int(values.size()));
}
Callable Callable::bindv(const Array& arguments) const {
    auto data = std::make_shared<CallableData>(*data_);
    data->bound = arguments + data_->bound;
    Callable result;
    result.data_ = std::move(data);
    return result;
}
Callable Callable::unbind(Int count) const {
    auto data = std::make_shared<CallableData>(*data_);
    data->unbound += count;
    Callable result;
    result.data_ = std::move(data);
    return result;
}
void Callable::defer(std::vector<Variant> arguments) const {
    defer_call([self = *this, arguments = std::move(arguments)] {
        if (self.is_valid())
            self.invoke(arguments.data(), Int(arguments.size()));
    });
}
bool operator==(const Callable& a, const Callable& b) {
    if (a.data_ == b.data_)
        return true;
    if (!a.data_ || !b.data_ || a.data_->method.is_empty())
        return false;
    return a.data_->owner.raw() == b.data_->owner.raw() && a.data_->method == b.data_->method && a.data_->bound == b.data_->bound;
}

// -- Signal -----------------------------------------------------------------------------------------------------------------------

struct SignalData {
    struct Connection {
        Callable target;
        Int flags = 0;
    };
    Object* owner = nullptr;
    String name;
    std::vector<Connection> connections;
};

Signal::Signal(Object* owner, String name) : data_(std::make_shared<SignalData>()) {
    data_->owner = owner;
    data_->name = std::move(name);
}
Object* Signal::get_object() const {
    return data_ ? data_->owner : nullptr;
}
String Signal::get_name() const {
    return data_ ? data_->name : String();
}
Int Signal::connect(const Callable& target, Int flags) const {
    if (!data_)
        script_error("Verbindung mit einem leeren Signal");
    if (is_connected(target)) {
        push_error("Signal "_s, data_->name, " ist schon verbunden"_s);
        return 31;
    }
    data_->connections.push_back({target, flags});
    return 0;
}
void Signal::disconnect(const Callable& target) const {
    std::erase_if(data_->connections, [&](const SignalData::Connection& c) { return c.target == target; });
}
bool Signal::is_connected(const Callable& target) const {
    return data_ && std::any_of(data_->connections.begin(), data_->connections.end(), [&](const SignalData::Connection& c) { return c.target == target; });
}
bool Signal::has_connections() const {
    return data_ && !data_->connections.empty();
}
Array Signal::get_connections() const {
    Array out;
    for (const SignalData::Connection& c : data_->connections)
        out.append(dict({{"signal"_s, *this}, {"callable"_s, c.target}, {"flags"_s, c.flags}}));
    return out;
}
void Signal::disconnect_all() const {
    if (data_)
        data_->connections.clear();
}
void Signal::emitv(const Variant* arguments, Int count) const {
    if (!data_ || data_->connections.empty())
        return;
    const std::shared_ptr<SignalData> keep = data_;
    const std::vector<SignalData::Connection> connections = keep->connections;
    std::erase_if(keep->connections, [](const SignalData::Connection& c) { return (c.flags & Object::CONNECT_ONE_SHOT) != 0; });
    for (const SignalData::Connection& c : connections) {
        if (!c.target.is_valid())
            continue;
        if (c.flags & Object::CONNECT_DEFERRED) {
            defer_call([target = c.target, values = std::vector<Variant>(arguments, arguments + count)] { target.invoke(values.data(), Int(values.size())); });
            continue;
        }
        try {
            c.target.invoke(arguments, count);
        } catch (const ScriptError& error) {
            report_script_error(error.what());
        }
    }
}

// -- Nebenlaeufige Funktionen ----------------------------------------------------------------------------------------------------

void TaskState::finish() {
    done = true;
    owner = nullptr;
    closure = nullptr;
    const auto handlers = std::exchange(waiting, {});
    for (const auto& handler : handlers)
        handler();
}

void resume_task(std::coroutine_handle<> handle, const Ref<TaskState>& state) {
    if (state->owner.raw() && state->owner.raw()->is_freed()) {
        handle.destroy();
        return;
    }
    handle.resume();
}

// -- Aufgeschobene Aufrufe --------------------------------------------------------------------------------------------------------

namespace {
std::mutex deferred_mutex;
std::deque<std::function<void()>> deferred;
} // namespace

void defer_call(std::function<void()> work) {
    const std::lock_guard lock(deferred_mutex);
    deferred.push_back(std::move(work));
}
void flush_deferred_calls() {
    while (true) {
        std::function<void()> work;
        {
            const std::lock_guard lock(deferred_mutex);
            if (deferred.empty())
                return;
            work = std::move(deferred.front());
            deferred.pop_front();
        }
        try {
            work();
        } catch (const ScriptError& error) {
            report_script_error(error.what());
        }
    }
}

} // namespace ddd
