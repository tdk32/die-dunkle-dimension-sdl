// Grundlagen: Ganzzahltyp, Skriptfehler, Objekte mit Referenzzaehlung.
#pragma once

#include <atomic>
#include <cmath>
#include <cstdint>
#include <functional>
#include <initializer_list>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace ddd {

using Int = std::int64_t;

inline constexpr double PI = 3.1415926535897932384626433833;
inline constexpr double TAU = 6.2831853071795864769252867666;
inline constexpr double INF = HUGE_VAL;

class Array;
class Callable;
class Dictionary;
class Object;
class Script;
class Signal;
class String;
class Variant;
struct ClassInfo;

// Fehler, der in Godot die laufende Funktion abbricht: Zugriff auf `null`, fehlender Schluessel, Index ausserhalb.
// Wird an den Eintrittspunkten (Knotenaufrufe, Signale, Tests) gefangen und gemeldet.
struct ScriptError : std::runtime_error {
    using std::runtime_error::runtime_error;
};

[[noreturn]] void script_error(const std::string& text);
// Wird vor jedem Skriptfehler gerufen (Aufrufpfad im Testlauf).
extern void (*on_script_error)(const std::string& text);
void report_script_error(const char* text);
// Zahl der gemeldeten Skriptfehler und Text des letzten; der Testlauf wertet beides aus.
Int script_error_count();
const std::string& last_script_error();

// Zeiger auf ein Objekt mit Referenzzaehlung. Knoten koennen zusaetzlich ausdruecklich freigegeben werden (`free`);
// ein Zugriff danach ist ein Skriptfehler, kein Absturz.
template <class T>
class Ref {
public:
    Ref() = default;
    Ref(std::nullptr_t) {}
    Ref(T* object) : object_(object) { retain(object_); }
    Ref(const Ref& other) : object_(other.object_) { retain(object_); }
    Ref(Ref&& other) noexcept : object_(std::exchange(other.object_, nullptr)) {}
    template <class U>
        requires(!std::is_same_v<T, U> && std::is_convertible_v<U*, T*>)
    Ref(const Ref<U>& other) : object_(other.raw()) {
        retain(object_);
    }
    ~Ref() { release(object_); }

    Ref& operator=(Ref other) noexcept {
        std::swap(object_, other.object_);
        return *this;
    }

    // Uebernimmt einen schon gezaehlten Zeiger.
    static Ref adopt(Object* object) {
        Ref result;
        result.object_ = object;
        return result;
    }
    // Haelt ein Objekt, dessen Klasse feststeht, hier aber nicht vollstaendig bekannt sein muss.
    static Ref trusted(Object* object) {
        retain(object);
        return adopt(object);
    }

    T* operator->() const { return get(); }
    T& operator*() const { return *get(); }
    T* get() const {
        check(object_);
        return static_cast<T*>(object_);
    }
    Object* raw() const { return object_; }

    explicit operator bool() const { return alive(object_); }
    friend bool operator==(const Ref& a, std::nullptr_t) { return !alive(a.object_); }

private:
    static void retain(Object* object);
    static void release(Object* object);
    static void check(Object* object);
    static bool alive(Object* object);

    Object* object_ = nullptr;
};

template <class A, class B>
bool operator==(const Ref<A>& a, const Ref<B>& b) {
    return a.raw() == b.raw();
}

} // namespace ddd
