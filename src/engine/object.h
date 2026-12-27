// Objekte, Zugriff ueber Namen, Aufrufe, Signale und nebenlaeufige Funktionen.
#pragma once

#include <coroutine>
#include <mutex>
#include <optional>
#include <unordered_map>

#include "engine/variant.h"

namespace ddd {

// Beschreibung einer Klasse fuer Szenendateien und Zugriffe ueber Namen.
struct ClassInfo {
    struct Property {
        std::function<Variant(Object*)> get;
        std::function<void(Object*, const Variant&)> set;
    };
    struct Method {
        Int parameters = 0;
        std::function<Variant(Object*, const Variant*, Int)> call;
        std::function<Array()> defaults;
    };

    std::string name;
    std::string path;
    ClassInfo* base = nullptr;
    std::function<Ref<Object>()> create;
    std::unordered_map<std::string, Property> properties;
    std::unordered_map<std::string, Method> methods;
    std::unordered_map<std::string, std::function<Variant()>> constants;
    std::vector<std::pair<std::string, std::function<void(Object*)>>> tests;

    const Property* find_property(const std::string& key) const;
    const Method* find_method(const std::string& key) const;
    const std::function<Variant()>* find_constant(const std::string& key) const;
    bool inherits(const ClassInfo* other) const;

    template <class C, class T>
    void field(const char* key, T C::*member) {
        properties[key] = {[member](Object* o) { return Variant(static_cast<C*>(o)->*member); },
            [member](Object* o, const Variant& v) {
                static_cast<void>(member);  // Signale lassen sich nicht zuweisen
                if constexpr (!std::is_same_v<T, Signal>)
                    static_cast<C*>(o)->*member = convert<T>(v);
            }};
    }
    void property(const char* key, std::function<Variant(Object*)> get, std::function<void(Object*, const Variant&)> set) {
        properties[key] = {std::move(get), std::move(set)};
    }
    template <class C, class R, class... A>
    void method(const char* key, R (C::*function)(A...), std::function<Array()> defaults = {});
    template <class R, class... A>
    void method(const char* key, R (*function)(A...), std::function<Array()> defaults = {});
    void constant(const char* key, std::function<Variant()> value) { constants[key] = std::move(value); }
    template <class C, class R>
    void test(const char* key, R (C::*function)()) {
        tests.emplace_back(key, [function](Object* o) { (static_cast<C*>(o)->*function)(); });
    }
};

template <class T>
ClassInfo& info_of() {
    static ClassInfo info;
    return info;
}
void register_class(ClassInfo* info);
ClassInfo* find_class(const std::string& name);
ClassInfo* find_class_by_path(const std::string& path);
// Klassen, deren Pfad so beginnt, nach Pfad sortiert.
std::vector<ClassInfo*> classes_below(const std::string& prefix);

#define DDD_CLASS(NAME, BASE)                                                                                                                                  \
public:                                                                                                                                                        \
    using Super = BASE;                                                                                                                                        \
    ::ddd::ClassInfo* get_class_info() const override {                                                                                                       \
        return &::ddd::info_of<NAME>();                                                                                                                        \
    }                                                                                                                                                          \
                                                                                                                                                               \
private:

class Object {
public:
    enum : Int { CONNECT_DEFERRED = 1, CONNECT_PERSIST = 2, CONNECT_ONE_SHOT = 4 };

    Object() = default;
    Object(const Object&) = delete;
    Object& operator=(const Object&) = delete;
    virtual ~Object();

    virtual ClassInfo* get_class_info() const { return &info_of<Object>(); }
    // Laeuft nach dem Anlegen der Felder; eigene Klassen ueberdecken sie mit ihren Parametern.
    void _init() {}

    virtual void free();
    bool is_freed() const { return freed_; }
    virtual bool is_queued_for_deletion() const { return false; }
    Int get_instance_id() const { return Int(reinterpret_cast<std::intptr_t>(this)); }
    String get_class() const;
    bool is_class(const String& name) const;
    Ref<Script> get_script() const;
    TypedArray<Dictionary> get_property_list() const;

    Variant get(const String& name);
    void set(const String& name, const Variant& value);
    bool has_method(const String& name) const;
    // Fassungen mit Werten als Parametern fuer Aufrufe ueber Namen.
    Variant get_by_value(String name) { return get(name); }
    void set_by_value(String name, Variant value) { set(name, value); }
    bool has_method_by_value(String name) { return has_method(name); }
    bool has_signal(const String& name) const;
    Variant callv(const String& name, const Array& arguments);
    template <class... A>
    Variant call(const String& name, const A&... arguments) {
        return callv(name, array({Variant(arguments)...}));
    }
    template <class... A>
    void call_deferred(const String& name, const A&... arguments) {
        Callable(Ref<Object>(this), name).call_deferred(arguments...);
    }
    void set_meta(const String& name, const Variant& value) { meta_.set(name, value); }
    Variant get_meta(const String& name, const Variant& otherwise = Variant()) const { return meta_.get(name, otherwise); }
    bool has_meta(const String& name) const { return meta_.has(name); }

    void ref_retain() { refs_.fetch_add(1, std::memory_order_relaxed); }
    void ref_release() {
        if (refs_.fetch_sub(1, std::memory_order_acq_rel) == 1)
            delete this;
    }

protected:
    bool freed_ = false;

private:
    std::atomic<int> refs_{1};
    Dictionary meta_;
};

template <class T>
void Ref<T>::retain(Object* object) {
    if (object)
        object->ref_retain();
}
template <class T>
void Ref<T>::release(Object* object) {
    if (object)
        object->ref_release();
}
template <class T>
void Ref<T>::check(Object* object) {
    if (!object)
        script_error("Zugriff auf null");
    if (object->is_freed())
        script_error("Zugriff auf ein freigegebenes Objekt");
}
template <class T>
bool Ref<T>::alive(Object* object) {
    return object && !object->is_freed();
}

class RefCounted : public Object {
    DDD_CLASS(RefCounted, Object)
};

template <class T, class... A>
Ref<T> make(A&&... arguments) {
    T* object = new T();
    Ref<T> result = Ref<T>::adopt(object);
    object->_init(std::forward<A>(arguments)...);
    return result;
}

template <class T, class U>
Ref<T> cast(const Ref<U>& object) {
    if (!object)
        return nullptr;
    return Ref<T>(dynamic_cast<T*>(object.raw()));
}
template <class T>
Ref<T> cast(const Variant& value) {
    Object* o = value.object();
    return o && !o->is_freed() ? Ref<T>(dynamic_cast<T*>(o)) : Ref<T>();
}
template <class T>
Ref<T> cast(std::nullptr_t) {
    return nullptr;
}

template <class T, class U>
bool is(const Ref<U>& object) {
    return object && dynamic_cast<T*>(object.raw()) != nullptr;
}
template <class T>
bool is(const Variant& value) {
    if constexpr (std::is_base_of_v<Object, T>) {
        Object* o = value.object();
        return o && !o->is_freed() && dynamic_cast<T*>(o) != nullptr;
    } else if constexpr (std::is_same_v<T, Rect2i>)
        return value.type() == TYPE_RECT2I;
    else if constexpr (std::is_same_v<T, Vector3i>)
        return value.type() == TYPE_VECTOR3I;
    else
        return value.peek<T>() != nullptr;
}

inline bool is_instance_valid(const Variant& value) {
    Object* o = value.object();
    return o && !o->is_freed();
}

// Zugriffe auf Werte, deren Klasse beim Uebersetzen nicht feststeht.
Variant prop(const Variant& value, const Variant& name);
void set_prop(const Variant& value, const Variant& name, const Variant& content);
void set_prop(Variant& value, const Variant& name, const Variant& content);
Variant invoke_method(const Variant& value, const String& name, const Array& arguments);
template <class... A>
Variant invoke(const Variant& value, const String& name, const A&... arguments) {
    return invoke_method(value, name, array({Variant(arguments)...}));
}

// -- Nebenlaeufige Funktionen ---------------------------------------------------------------------------------------------------

// Zustand einer Funktion mit `co_await`. Sie laeuft sofort los; wer sie aufruft, muss nicht auf sie warten.
class TaskState : public RefCounted {
    DDD_CLASS(TaskState, RefCounted)
public:
    bool done = false;
    Variant result;
    Ref<Object> owner;                  // haelt `this`; ist es freigegeben, laeuft die Funktion nicht weiter
    std::shared_ptr<void> closure;      // haelt ein Lambda, solange es wartet
    std::vector<std::function<void()>> waiting;

    void finish();
};

// Setzt eine wartende Funktion fort, falls ihr Objekt noch lebt.
void resume_task(std::coroutine_handle<> handle, const Ref<TaskState>& state);

struct TaskPromiseBase {
    Ref<TaskState> state = make<TaskState>();

    std::suspend_never initial_suspend() noexcept { return {}; }
    struct Final {
        bool await_ready() noexcept { return false; }
        template <class P>
        void await_suspend(std::coroutine_handle<P> handle) noexcept {
            Ref<TaskState> state = handle.promise().state;
            handle.destroy();
            state->finish();
        }
        void await_resume() noexcept {}
    };
    Final final_suspend() noexcept { return {}; }
    void unhandled_exception() {
        try {
            throw;
        } catch (const ScriptError& error) {
            report_script_error(error.what());
        }
    }
    template <class First>
    void adopt_owner(First& first) {
        if constexpr (std::is_base_of_v<Object, First>)
            state->owner = Ref<Object>(&first);
    }
};

template <class T>
class [[maybe_unused]] Task {
public:
    struct promise_type : TaskPromiseBase {
        promise_type() = default;
        template <class First, class... Rest>
        explicit promise_type(First& first, Rest&...) {
            adopt_owner(first);
        }
        Task get_return_object() { return Task(state); }
        void return_value(T value) { state->result = Variant(value); }
    };
    explicit Task(Ref<TaskState> state) : state_(std::move(state)) {}
    const Ref<TaskState>& state() const { return state_; }

private:
    Ref<TaskState> state_;
};
template <>
class [[maybe_unused]] Task<void> {
public:
    struct promise_type : TaskPromiseBase {
        promise_type() = default;
        template <class First, class... Rest>
        explicit promise_type(First& first, Rest&...) {
            adopt_owner(first);
        }
        Task get_return_object() { return Task(state); }
        void return_void() {}
    };
    explicit Task(Ref<TaskState> state) : state_(std::move(state)) {}
    const Ref<TaskState>& state() const { return state_; }

private:
    Ref<TaskState> state_;
};

template <class T>
Variant::Variant(const Task<T>& task) : Variant(task.state()->done ? task.state()->result : Variant(task.state())) {}

struct TaskAwaiter {
    Ref<TaskState> awaited;
    bool await_ready() const { return awaited->done; }
    template <class P>
    void await_suspend(std::coroutine_handle<P> handle) {
        awaited->waiting.push_back([handle, state = handle.promise().state] { resume_task(handle, state); });
    }
    Variant await_resume() const { return awaited->result; }
};
template <class T>
auto operator co_await(const Task<T>& task) {
    struct Awaiter : TaskAwaiter {
        T await_resume() const {
            if constexpr (!std::is_void_v<T>)
                return awaited->result.is_nil() ? T() : convert<T>(awaited->result);
        }
    };
    return Awaiter{{task.state()}};
}
// Wartet auf ein Signal, eine laufende Funktion oder gibt einen gewoehnlichen Wert sofort zurueck.
struct VariantAwaiter {
    Variant value;
    Ref<TaskState> awaited;
    Variant received;

    explicit VariantAwaiter(Variant v) : value(std::move(v)), awaited(cast<TaskState>(value)) {}
    bool await_ready() const { return awaited ? awaited->done : value.peek<Signal>() == nullptr; }
    template <class P>
    void await_suspend(std::coroutine_handle<P> handle) {
        Ref<TaskState> state = handle.promise().state;
        if (awaited) {
            awaited->waiting.push_back([handle, state] { resume_task(handle, state); });
            return;
        }
        value.peek<Signal>()->connect(Callable(nullptr, String(), -1,
                                          [this, handle, state](const Variant* arguments, Int count) {
                                              if (count == 1)
                                                  received = arguments[0];
                                              resume_task(handle, state);
                                              return Variant();
                                          }),
            Object::CONNECT_ONE_SHOT);
    }
    Variant await_resume() const { return awaited ? awaited->result : value.peek<Signal>() ? received : value; }
};
inline VariantAwaiter operator co_await(const Signal& signal) { return VariantAwaiter(Variant(signal)); }
inline VariantAwaiter operator co_await(const Variant& value) { return VariantAwaiter(value); }

// -- Aufrufe ---------------------------------------------------------------------------------------------------------------------

template <class F, class R, class... A, std::size_t... I>
Variant call_with(F&& function, const Variant* arguments, std::index_sequence<I...>, R (*)(A...)) {
    if constexpr (std::is_void_v<R>) {
        function(convert<std::decay_t<A>>(arguments[I])...);
        return Variant();
    } else {
        return Variant(function(convert<std::decay_t<A>>(arguments[I])...));
    }
}

template <class R, class... A>
Callable::Callable(R (*function)(A...))
    : Callable(nullptr, String(), Int(sizeof...(A)), [function](const Variant* arguments, Int) {
          return call_with(function, arguments, std::index_sequence_for<A...>(), static_cast<R (*)(A...)>(nullptr));
      }) {}

template <class... A>
Variant Callable::call(const A&... arguments) const {
    const Variant values[] = {Variant(arguments)..., Variant()};
    return invoke(values, Int(sizeof...(A)));
}
template <class... A>
void Callable::call_deferred(const A&... arguments) const {
    defer({Variant(arguments)...});
}
template <class... A>
Callable Callable::bind(const A&... arguments) const {
    return bindv(array({Variant(arguments)...}));
}
template <class... A>
void Signal::emit(const A&... arguments) const {
    const Variant values[] = {Variant(arguments)..., Variant()};
    emitv(values, Int(sizeof...(A)));
}

template <class O, class C, class R, class... A>
Callable method_of(O* object, R (C::*function)(A...), const String& name) {
    C* target = object;
    return Callable(object, name, Int(sizeof...(A)), [target, function](const Variant* arguments, Int) {
        return call_with([&](A... values) -> R { return (target->*function)(values...); }, arguments, std::index_sequence_for<A...>(),
            static_cast<R (*)(A...)>(nullptr));
    });
}
template <class O, class F>
Callable method(O* object, F function, const String& name) {
    return method_of(object, function, name);
}
template <class O, class F>
Callable method(const Ref<O>& object, F function, const String& name) {
    return method_of(object.get(), function, name);
}

template <class F, class C, class R, class... A>
Callable wrap_lambda(Object* owner, F function, R (C::*)(A...)) {
    auto shared = std::make_shared<F>(std::move(function));
    return Callable(owner, String(), Int(sizeof...(A)), [shared, owner](const Variant* arguments, Int) {
        static_cast<void>(owner);
        if constexpr (requires(R r) { r.state(); }) {
            R task = [&]<std::size_t... I>(std::index_sequence<I...>) {
                return (*shared)(convert<std::decay_t<A>>(arguments[I])...);
            }(std::index_sequence_for<A...>());
            if (!task.state()->done) {
                task.state()->closure = shared;
                task.state()->owner = Ref<Object>(owner);
            }
            return Variant(task);
        } else {
            return call_with(*shared, arguments, std::index_sequence_for<A...>(), static_cast<R (*)(A...)>(nullptr));
        }
    });
}
template <class F>
Callable lambda(Object* owner, F function) {
    return wrap_lambda(owner, std::move(function), &F::operator());
}
template <class F>
Callable lambda(F function) {
    return wrap_lambda(nullptr, std::move(function), &F::operator());
}

template <class C, class R, class... A>
void ClassInfo::method(const char* key, R (C::*function)(A...), std::function<Array()> defaults) {
    methods[key] = {Int(sizeof...(A)),
        [function](Object* o, const Variant* arguments, Int) {
            return call_with([&](A... values) -> R { return (static_cast<C*>(o)->*function)(values...); }, arguments, std::index_sequence_for<A...>(),
                static_cast<R (*)(A...)>(nullptr));
        },
        std::move(defaults)};
}
template <class R, class... A>
void ClassInfo::method(const char* key, R (*function)(A...), std::function<Array()> defaults) {
    methods[key] = {Int(sizeof...(A)),
        [function](Object*, const Variant* arguments, Int) {
            return call_with(function, arguments, std::index_sequence_for<A...>(), static_cast<R (*)(A...)>(nullptr));
        },
        std::move(defaults)};
}

// Traegt eine Klasse beim Programmstart ein.
template <class T>
struct ClassBinder {
    ClassBinder(const char* name, const char* path, void (*fill)(ClassInfo&)) {
        ClassInfo& info = info_of<T>();
        info.name = name;
        info.path = path;
        info.base = &info_of<typename T::Super>();
        if constexpr (std::is_default_constructible_v<T> && requires(T& t) { t._init(); })
            info.create = [] { return Ref<Object>(make<T>()); };
        fill(info);
        register_class(&info);
    }
};

// Haengt Arbeit an das Ende des laufenden Bildes.
void defer_call(std::function<void()> work);
void flush_deferred_calls();

} // namespace ddd
