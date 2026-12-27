// Wert mit zur Laufzeit bekanntem Typ sowie die Behaelter Array, Dictionary und die gepackten Felder.
//
// Behaelter sind wie in GDScript *Griffe*: Eine Kopie zeigt auf denselben Inhalt. Aendernde Methoden sind deshalb `const` --
// sie aendern den Inhalt, nicht den Griff.
#pragma once

#include <algorithm>
#include <memory>
#include <optional>
#include <variant>

#include "engine/math.h"
#include "engine/string.h"

namespace ddd {

enum VariantType : Int {
    TYPE_NIL = 0,
    TYPE_BOOL = 1,
    TYPE_INT = 2,
    TYPE_FLOAT = 3,
    TYPE_STRING = 4,
    TYPE_VECTOR2 = 5,
    TYPE_VECTOR2I = 6,
    TYPE_RECT2 = 7,
    TYPE_RECT2I = 8,
    TYPE_VECTOR3 = 9,
    TYPE_VECTOR3I = 10,
    TYPE_QUATERNION = 15,
    TYPE_COLOR = 20,
    TYPE_OBJECT = 24,
    TYPE_CALLABLE = 25,
    TYPE_SIGNAL = 26,
    TYPE_DICTIONARY = 27,
    TYPE_ARRAY = 28,
    TYPE_PACKED_BYTE_ARRAY = 29,
    TYPE_PACKED_INT32_ARRAY = 30,
    TYPE_PACKED_FLOAT32_ARRAY = 32,
    TYPE_PACKED_STRING_ARRAY = 34,
    TYPE_PACKED_VECTOR2_ARRAY = 35,
    TYPE_PACKED_COLOR_ARRAY = 37,
};

// Durchlaeuft einen Behaelter lebendig: Eintraege, die waehrenddessen dazukommen, werden mitgenommen.
template <class C, class T>
class LiveIterator {
public:
    LiveIterator(C container, Int index) : container_(std::move(container)), index_(index) {}
    T operator*() const { return container_[index_]; }
    LiveIterator& operator++() {
        ++index_;
        return *this;
    }
    bool operator!=(std::nullptr_t) const { return index_ < container_.size(); }

private:
    C container_;
    Int index_;
};

struct ArrayData;
struct DictionaryData;
struct CallableData;
struct SignalData;

class Array {
public:
    Array();
    explicit Array(std::vector<Variant> values);
    Array(const Array&) = default;
    Array& operator=(const Array&) = default;
    explicit Array(const PackedStringArray& values);
    explicit Array(const class PackedInt32Array& values);
    explicit Array(const Variant& values);

    std::vector<Variant>& items() const&;
    std::vector<Variant>& items() && = delete;
    Int size() const;
    bool is_empty() const { return size() == 0; }
    const Variant& operator[](Int index) const;
    void set(Int index, const Variant& value) const;
    void append(const Variant& value) const;
    void push_back(const Variant& value) const { append(value); }
    void push_front(const Variant& value) const { insert(0, value); }
    void insert(Int index, const Variant& value) const;
    void append_array(const Array& other) const;
    void assign(const Array& other) const;
    void clear() const;
    void resize(Int size) const;
    void fill(const Variant& value) const;
    void remove_at(Int index) const;
    void erase(const Variant& value) const;
    void reverse() const;
    void sort() const;
    void sort_custom(const Callable& before) const;
    void shuffle() const;
    Variant front() const;
    Variant back() const;
    Variant pop_front() const;
    Variant pop_back() const;
    Variant pop_at(Int index) const;
    bool has(const Variant& value) const { return find(value) >= 0; }
    Int find(const Variant& value, Int from = 0) const;
    Int rfind(const Variant& value, Int from = -1) const;
    Int count(const Variant& value) const;
    Array duplicate(bool deep = false) const;
    Array slice(Int begin, Int end = INT32_MAX, Int step = 1, bool deep = false) const;
    Array filter(const Callable& keep) const;
    Array map(const Callable& convert) const;
    Variant reduce(const Callable& combine, const Variant& start) const;
    bool any(const Callable& test) const;
    bool all(const Callable& test) const;
    Variant min() const;
    Variant max() const;

    LiveIterator<Array, Variant> begin() const { return {*this, 0}; }
    std::nullptr_t end() const { return nullptr; }
    bool same_as(const Array& other) const { return data_ == other.data_; }

    friend bool operator==(const Array& a, const Array& b);
    friend Array operator+(const Array& a, const Array& b);

protected:
    std::shared_ptr<ArrayData> data_;
};

// Array mit festem Elementtyp; teilt sich den Inhalt mit dem Array, aus dem es entsteht.
template <class T>
class TypedArray : public Array {
public:
    TypedArray() = default;
    explicit TypedArray(const Array& values) : Array(values) {}
    explicit TypedArray(const PackedStringArray& values) : Array(values) {}
    explicit TypedArray(const PackedInt32Array& values) : Array(values) {}

    T operator[](Int index) const;
    void resize(Int size) const;
    T front() const;
    T back() const;
    T pop_front() const;
    T pop_back() const;
    T pop_at(Int index) const;
    T min() const;
    T max() const;
    TypedArray duplicate(bool deep = false) const { return TypedArray(Array::duplicate(deep)); }
    TypedArray slice(Int begin, Int end = INT32_MAX, Int step = 1, bool deep = false) const {
        return TypedArray(Array::slice(begin, end, step, deep));
    }
    TypedArray filter(const Callable& keep) const { return TypedArray(Array::filter(keep)); }

    LiveIterator<TypedArray, T> begin() const { return {*this, 0}; }
    std::nullptr_t end() const { return nullptr; }

    friend TypedArray operator+(const TypedArray& a, const TypedArray& b) {
        return TypedArray(static_cast<const Array&>(a) + static_cast<const Array&>(b));
    }
};

struct DictEntry;

// Zuordnung, die die Reihenfolge des Einfuegens behaelt.
class Dictionary {
public:
    Dictionary();

    Int size() const;
    bool is_empty() const { return size() == 0; }
    bool has(const Variant& key) const { return find(key) != nullptr; }
    bool has_all(const Array& keys) const;
    // Liest einen vorhandenen Eintrag; ein fehlender Schluessel ist ein Skriptfehler.
    const Variant& operator[](const Variant& key) const;
    const Variant* find(const Variant& key) const;
    Variant get(const Variant& key, const Variant& otherwise) const;
    Variant get(const Variant& key) const;
    Variant get_or_add(const Variant& key, const Variant& otherwise) const;
    void set(const Variant& key, const Variant& value) const;
    bool erase(const Variant& key) const;
    void clear() const;
    void merge(const Dictionary& other, bool overwrite = false) const;
    Dictionary merged(const Dictionary& other, bool overwrite = false) const;
    Array keys() const;
    Array values() const;
    Variant find_key(const Variant& value) const;
    Dictionary duplicate(bool deep = false) const;
    void sort() const;
    const std::vector<DictEntry>& entries() const;
    bool same_as(const Dictionary& other) const { return data_ == other.data_; }

    friend bool operator==(const Dictionary& a, const Dictionary& b);

private:
    std::shared_ptr<DictionaryData> data_;
};

// Gepacktes Feld mit einfachen Werten. S: gespeicherter, T: sichtbarer Typ.
template <class S, class T, class Self>
class PackedArray {
public:
    PackedArray() : data_(std::make_shared<std::vector<S>>()) {}

    static Self of(std::initializer_list<T> values) {
        Self result;
        for (const T& value : values)
            result.data_->push_back(S(value));
        return result;
    }

    std::vector<S>& items() const& { return *data_; }
    std::vector<S>& items() && = delete;  // der Inhalt eines Zwischenwerts waere sofort verloren
    S* data() const { return data_->data(); }
    Int size() const { return Int(data_->size()); }
    bool is_empty() const { return data_->empty(); }
    T operator[](Int index) const { return T((*data_)[at(index)]); }
    void set(Int index, const T& value) const { (*data_)[at(index)] = S(value); }
    void append(const T& value) const { data_->push_back(S(value)); }
    void push_back(const T& value) const { append(value); }
    void append_array(const Self& other) const {
        const std::vector<S> copy = *other.data_;
        data_->insert(data_->end(), copy.begin(), copy.end());
    }
    void insert(Int index, const T& value) const { data_->insert(data_->begin() + index, S(value)); }
    void remove_at(Int index) const { data_->erase(data_->begin() + Int(at(index))); }
    void resize(Int size) const { data_->resize(std::size_t(size)); }
    void clear() const { data_->clear(); }
    void fill(const T& value) const { std::fill(data_->begin(), data_->end(), S(value)); }
    void reverse() const { std::reverse(data_->begin(), data_->end()); }
    void sort() const { std::sort(data_->begin(), data_->end()); }
    bool has(const T& value) const { return find(value) >= 0; }
    Int find(const T& value, Int from = 0) const {
        for (Int i = from; i < size(); ++i)
            if ((*data_)[std::size_t(i)] == S(value))
                return i;
        return -1;
    }
    Int count(const T& value) const { return Int(std::count(data_->begin(), data_->end(), S(value))); }
    Self duplicate() const {
        Self result;
        *result.data_ = *data_;
        return result;
    }
    Self slice(Int begin, Int end = INT32_MAX) const {
        Self result;
        begin = clampi(begin < 0 ? begin + size() : begin, 0, size());
        end = clampi(end < 0 ? end + size() : end, 0, size());
        if (begin < end)
            result.data_->assign(data_->begin() + begin, data_->begin() + end);
        return result;
    }

    LiveIterator<Self, T> begin() const { return {static_cast<const Self&>(*this), 0}; }
    std::nullptr_t end() const { return nullptr; }

    friend bool operator==(const Self& a, const Self& b) { return *a.data_ == *b.data_; }

protected:
    std::size_t at(Int index) const {
        const Int i = index < 0 ? index + size() : index;
        if (i < 0 || i >= size())
            script_error("Index " + std::to_string(index) + " liegt ausserhalb des Feldes (Groesse " + std::to_string(size()) + ")");
        return std::size_t(i);
    }
    std::shared_ptr<std::vector<S>> data_;
};

class PackedByteArray : public PackedArray<std::uint8_t, Int, PackedByteArray> {
public:
    PackedByteArray() = default;
    explicit PackedByteArray(const Array& values);
    Int decode_s16(Int offset) const;
    void encode_s16(Int offset, Int value) const;
    String hex_encode() const;
    String get_string_from_utf8() const;
};

class PackedInt32Array : public PackedArray<std::int32_t, Int, PackedInt32Array> {
public:
    PackedInt32Array() = default;
    explicit PackedInt32Array(const Array& values);
};

class PackedFloat32Array : public PackedArray<float, double, PackedFloat32Array> {
public:
    PackedFloat32Array() = default;
    explicit PackedFloat32Array(const Array& values);
    PackedByteArray to_byte_array() const;
};

class PackedStringArray : public PackedArray<String, String, PackedStringArray> {
public:
    PackedStringArray() = default;
    explicit PackedStringArray(const Array& values);
    explicit PackedStringArray(const Variant& values);
};

class PackedVector2Array : public PackedArray<Vector2, Vector2, PackedVector2Array> {
public:
    PackedVector2Array() = default;
    explicit PackedVector2Array(const Array& values);
};

class PackedColorArray : public PackedArray<Color, Color, PackedColorArray> {
public:
    PackedColorArray() = default;
    explicit PackedColorArray(const Array& values);
};

// Aufrufbarer Wert: Methode eines Objekts, freie Funktion oder Lambda.
class Callable {
public:
    using Function = std::function<Variant(const Variant* arguments, Int count)>;

    Callable() = default;
    // Methode ueber ihren Namen.
    Callable(const Ref<Object>& owner, const String& method);
    Callable(Object* owner, String name, Int argument_count, Function function);
    template <class R, class... A>
    explicit Callable(R (*function)(A...));

    bool is_null() const { return data_ == nullptr; }
    bool is_valid() const;
    Object* get_object() const;
    String get_method() const;

    Variant callv(const Array& arguments) const;
    Variant invoke(const Variant* arguments, Int count) const;
    template <class... A>
    Variant call(const A&... arguments) const;
    template <class... A>
    void call_deferred(const A&... arguments) const;
    template <class... A>
    Callable bind(const A&... arguments) const;
    Callable bindv(const Array& arguments) const;
    Callable unbind(Int count) const;

    friend bool operator==(const Callable& a, const Callable& b);

private:
    void defer(std::vector<Variant> arguments) const;
    std::shared_ptr<const CallableData> data_;
};

// Signal eines Objekts. `co_await signal` wartet auf die naechste Ausloesung.
class Signal {
public:
    Signal() = default;
    Signal(Object* owner, String name);

    Int connect(const Callable& target, Int flags = 0) const;
    void disconnect(const Callable& target) const;
    bool is_connected(const Callable& target) const;
    bool has_connections() const;
    Array get_connections() const;
    void disconnect_all() const;
    void emitv(const Variant* arguments, Int count) const;
    template <class... A>
    void emit(const A&... arguments) const;
    Object* get_object() const;
    String get_name() const;

    friend bool operator==(const Signal& a, const Signal& b) { return a.data_ == b.data_; }

private:
    std::shared_ptr<SignalData> data_;
};

template <class T>
class Task;

class Variant {
public:
    Variant() = default;
    Variant(std::nullptr_t) {}
    Variant(bool value) : value_(value) {}
    Variant(int value) : value_(Int(value)) {}
    Variant(unsigned value) : value_(Int(value)) {}
    Variant(Int value) : value_(value) {}
    Variant(double value) : value_(value) {}
    Variant(float value) : value_(double(value)) {}
    Variant(const String& value) : value_(value) {}
    Variant(Vector2 value) : value_(value) {}
    Variant(Vector2i value) : value_(value) {}
    Variant(const Rect2& value) : value_(value) {}
    Variant(const Rect2i& value) : value_(std::make_shared<const Rect2i>(value)) {}
    Variant(Vector3 value) : value_(value) {}
    Variant(Vector3i value) : value_(std::make_shared<const Vector3i>(value)) {}
    Variant(const Color& value) : value_(value) {}
    Variant(const Quaternion& value) : value_(value) {}
    Variant(const Array& value) : value_(value) {}
    Variant(const Dictionary& value) : value_(value) {}
    Variant(const PackedByteArray& value) : value_(value) {}
    Variant(const PackedInt32Array& value) : value_(value) {}
    Variant(const PackedFloat32Array& value) : value_(value) {}
    Variant(const PackedStringArray& value) : value_(value) {}
    Variant(const PackedVector2Array& value) : value_(value) {}
    Variant(const PackedColorArray& value) : value_(value) {}
    Variant(const Callable& value) : value_(value) {}
    Variant(const Signal& value) : value_(value) {}
    template <class T>
    Variant(const Ref<T>& object) : value_(Ref<Object>::trusted(object.raw())) {}
    template <class T>
    Variant(const Task<T>& task);
    Variant(const char*) = delete;

    VariantType type() const;
    bool is_nil() const { return value_.index() == 0; }
    bool is_number() const { return std::holds_alternative<Int>(value_) || std::holds_alternative<double>(value_); }

    // Umwandlung wie bei einer Zuweisung in GDScript; passt der Typ nicht, ist das ein Skriptfehler.
    template <class T>
    auto to() const;
    template <class T>
    const T* peek() const {
        return std::get_if<T>(&value_);
    }
    Object* object() const;

    // Zugriff auf Behaelter und Vektoren.
    Variant operator[](const Variant& key) const;
    void set(const Variant& key, const Variant& value);
    // Zwischenwert mit Behaelter darin (`feld[i][j] = x`): der Behaelter ist ein Griff, geaendert wird sein Inhalt.
    void set(const Variant& key, const Variant& value) const { Variant(*this).set(key, value); }

    String stringify() const;
    std::uint64_t hash() const;
    // Gleichheit fuer Schluessel: 1 und 1.0 sind verschieden.
    bool same_key(const Variant& other) const;

    friend bool operator==(const Variant& a, const Variant& b);

private:
    using Storage = std::variant<std::monostate, bool, Int, double, String, Vector2, Vector2i, Rect2, Vector3, Color, Quaternion, Ref<Object>, Array,
        Dictionary, PackedByteArray, PackedInt32Array, PackedFloat32Array, PackedStringArray, PackedVector2Array, PackedColorArray, Callable, Signal,
        std::shared_ptr<const Rect2i>, std::shared_ptr<const Vector3i>>;
    Storage value_;
};

bool operator<(const Variant& a, const Variant& b);
inline bool operator>(const Variant& a, const Variant& b) { return b < a; }
inline bool operator<=(const Variant& a, const Variant& b) { return !(b < a); }
inline bool operator>=(const Variant& a, const Variant& b) { return !(a < b); }
Variant operator+(const Variant& a, const Variant& b);
Variant operator-(const Variant& a, const Variant& b);
Variant operator*(const Variant& a, const Variant& b);
Variant operator/(const Variant& a, const Variant& b);
Variant operator%(const Variant& a, const Variant& b);
Variant operator&(const Variant& a, const Variant& b);
Variant operator-(const Variant& a);

bool truthy(const Variant& value);
Int to_int(const Variant& value);
double to_float(const Variant& value);
String to_string(const Variant& value);
Int typeof_(const Variant& value);
String type_string(Int type);
Variant duplicate_value(const Variant& value, bool deep);

struct DictEntry {
    Variant key, value;
};

struct ArrayData {
    std::vector<Variant> items;
};

// Literale: `array({1, 2})`, `array_of<Int>({1, 2})`, `dict({{"a"_s, 1}})`.
Array array(std::initializer_list<Variant> values);
template <class T>
TypedArray<T> array_of(std::initializer_list<T> values) {
    std::vector<Variant> items;
    items.reserve(values.size());
    for (const T& value : values)
        items.emplace_back(value);
    return TypedArray<T>(Array(std::move(items)));
}
Dictionary dict(std::initializer_list<DictEntry> entries);

template <class... A>
String str(const A&... values) {
    String result;
    ((result += Variant(values).stringify()), ...);
    return result;
}

void print_line(const String& text);
void push_error_text(const String& text);
void push_warning_text(const String& text);
template <class... A>
void print(const A&... values) {
    print_line(str(values...));
}
template <class... A>
void push_error(const A&... values) {
    push_error_text(str(values...));
}
template <class... A>
void push_warning(const A&... values) {
    push_warning_text(str(values...));
}
inline void check(bool condition, const String& text = String()) {
    if (!condition)
        script_error("Pruefung fehlgeschlagen: " + text.utf8());
}

inline String chr(Int codepoint) { return String::chr(codepoint); }
inline Int ord(const String& text) { return text.unicode_at(0); }

template <class T>
bool one_of(const T& value, std::initializer_list<T> choices) {
    for (const T& choice : choices)
        if (value == choice)
            return true;
    return false;
}
inline bool one_of(Int value, std::initializer_list<Int> choices) { return one_of<Int>(value, choices); }
bool contains(const Variant& container, const Variant& value);

Array range(Int begin, Int end, Int step = 1);

template <class T>
struct IsRef : std::false_type {};
template <class T>
struct IsRef<Ref<T>> : std::true_type {};
template <class T>
struct IsTypedArray : std::false_type {};
template <class T>
struct IsTypedArray<TypedArray<T>> : std::true_type {};

[[noreturn]] void conversion_error(const Variant& value, const char* target);
template <class T>
T convert_builtin(const Variant& value);

// Umwandlung in den C++-Typ, wie er in Feldern und Parametern steht (Objekte als `Ref<T>`).
template <class T>
T convert(const Variant& value) {
    if constexpr (std::is_same_v<T, Variant>)
        return value;
    else if constexpr (IsRef<T>::value) {
        if (!value.is_nil() && !value.peek<Ref<Object>>())
            conversion_error(value, "Objekt");
        return T::trusted(value.object());
    } else if constexpr (IsTypedArray<T>::value)
        return T(convert_builtin<Array>(value));
    else
        return convert_builtin<T>(value);
}

template <class T>
auto Variant::to() const {
    if constexpr (std::is_class_v<T> && std::is_base_of_v<Object, T>) {
        Object* o = object();
        if (!is_nil() && !peek<Ref<Object>>())
            conversion_error(*this, "Objekt");
        if (o && !dynamic_cast<T*>(o))
            conversion_error(*this, "Objekt einer anderen Klasse");
        return Ref<T>::trusted(o);
    } else {
        return convert<T>(*this);
    }
}

template <class T>
T TypedArray<T>::operator[](Int index) const {
    return convert<T>(Array::operator[](index));
}
// Ein leeres Feld liefert Nil; daraus wird der Grundwert des Elementtyps.
template <class T>
T convert_or_default(const Variant& value) {
    return value.is_nil() ? T() : convert<T>(value);
}
template <class T>
void TypedArray<T>::resize(Int size) const {
    const Int before = this->size();
    Array::resize(size);
    for (Int i = before; i < size; ++i)
        Array::set(i, Variant(T()));
}
template <class T>
T TypedArray<T>::front() const {
    return convert_or_default<T>(Array::front());
}
template <class T>
T TypedArray<T>::back() const {
    return convert_or_default<T>(Array::back());
}
template <class T>
T TypedArray<T>::pop_front() const {
    return convert_or_default<T>(Array::pop_front());
}
template <class T>
T TypedArray<T>::pop_back() const {
    return convert_or_default<T>(Array::pop_back());
}
template <class T>
T TypedArray<T>::pop_at(Int index) const {
    return convert_or_default<T>(Array::pop_at(index));
}
template <class T>
T TypedArray<T>::min() const {
    return convert<T>(Array::min());
}
template <class T>
T TypedArray<T>::max() const {
    return convert<T>(Array::max());
}

// Durchlaeuft einen Behaelter und wandelt jedes Element in T um. Klassen werden ohne `Ref` angegeben.
template <class T>
struct Element {
    using type = T;
};
template <class T>
    requires std::is_base_of_v<Object, T>
struct Element<T> {
    using type = Ref<T>;
};
template <class T, class C>
class Each {
public:
    explicit Each(C container) : container_(std::move(container)) {}
    class Iterator {
    public:
        Iterator(const C* container, Int index) : container_(container), index_(index) {}
        auto operator*() const { return Variant((*container_)[index_]).template to<T>(); }
        Iterator& operator++() {
            ++index_;
            return *this;
        }
        bool operator!=(std::nullptr_t) const { return index_ < container_->size(); }

    private:
        const C* container_;
        Int index_;
    };
    Iterator begin() const { return {&container_, 0}; }
    std::nullptr_t end() const { return nullptr; }

private:
    C container_;
};
Array iterable(const Variant& value);
template <class T, class C>
auto each(const C& container) {
    if constexpr (std::is_same_v<C, Variant>)
        return Each<T, Array>(iterable(container));
    else if constexpr (std::is_same_v<C, Dictionary>)
        return Each<T, Array>(container.keys());
    else
        return Each<T, C>(container);
}

// Zeichenweiser Durchlauf durch eine Zeichenkette.
inline LiveIterator<String, String> begin(const String& text) {
    return {text, 0};
}
inline std::nullptr_t end(const String&) {
    return nullptr;
}

} // namespace ddd
