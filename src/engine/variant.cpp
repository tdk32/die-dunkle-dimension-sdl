#include "engine/variant.h"

#include <algorithm>
#include <bit>
#include <cstdio>
#include <mutex>

#include "engine/object.h"

namespace ddd {

// -- Meldungen --------------------------------------------------------------------------------------------------------------------

namespace {
std::mutex output_mutex;
std::atomic<Int> error_count{0};
std::string last_error;

void write_line(std::FILE* stream, const std::string& text) {
    const std::lock_guard lock(output_mutex);
    std::fputs((text + "\n").c_str(), stream);
    std::fflush(stream);
}
} // namespace

void (*on_script_error)(const std::string& text) = nullptr;
void script_error(const std::string& text) {
    if (on_script_error)
        on_script_error(text);
    throw ScriptError(text);
}
void division_by_zero() {
    script_error("Teilung durch null");
}
void report_script_error(const char* text) {
    ++error_count;
    last_error = text;
    write_line(stderr, std::string("SKRIPTFEHLER: ") + text);
}
Int script_error_count() {
    return error_count;
}
const std::string& last_script_error() {
    return last_error;
}
void print_line(const String& text) {
    write_line(stdout, text.utf8());
}
void push_error_text(const String& text) {
    write_line(stderr, "FEHLER: " + text.utf8());
}
void push_warning_text(const String& text) {
    write_line(stderr, "WARNUNG: " + text.utf8());
}

// -- Array ------------------------------------------------------------------------------------------------------------------------

Array::Array() : data_(std::make_shared<ArrayData>()) {}
Array::Array(std::vector<Variant> values) : data_(std::make_shared<ArrayData>(std::move(values))) {}
Array::Array(const PackedStringArray& values) : Array() {
    data_->items.assign(values.items().begin(), values.items().end());
}
Array::Array(const PackedInt32Array& values) : Array() {
    data_->items.assign(values.items().begin(), values.items().end());
}
Array::Array(const Variant& values) : Array(iterable(values)) {}

std::vector<Variant>& Array::items() const& {
    return data_->items;
}
Int Array::size() const {
    return Int(data_->items.size());
}

const Variant& Array::operator[](Int index) const {
    const Int i = index < 0 ? index + size() : index;
    if (i < 0 || i >= size())
        script_error("Index " + std::to_string(index) + " liegt ausserhalb des Arrays (Groesse " + std::to_string(size()) + ")");
    return items()[std::size_t(i)];
}

void Array::set(Int index, const Variant& value) const {
    const Variant copy = value;
    const_cast<Variant&>((*this)[index]) = copy;
}
void Array::append(const Variant& value) const {
    items().push_back(Variant(value));
}
void Array::insert(Int index, const Variant& value) const {
    if (index < 0)
        index += size();
    if (index < 0 || index > size())
        script_error("Einfuegen ausserhalb des Arrays");
    items().insert(items().begin() + index, Variant(value));
}
void Array::append_array(const Array& other) const {
    const std::vector<Variant> copy = other.items();
    items().insert(items().end(), copy.begin(), copy.end());
}
void Array::assign(const Array& other) const {
    const std::vector<Variant> copy = other.items();
    items() = copy;
}
void Array::clear() const {
    items().clear();
}
void Array::resize(Int size) const {
    items().resize(std::size_t(size));
}
void Array::fill(const Variant& value) const {
    std::fill(items().begin(), items().end(), Variant(value));
}
void Array::remove_at(Int index) const {
    (void)(*this)[index];
    items().erase(items().begin() + (index < 0 ? index + size() : index));
}
void Array::erase(const Variant& value) const {
    if (const Int at = find(value); at >= 0)
        remove_at(at);
}
void Array::reverse() const {
    std::reverse(items().begin(), items().end());
}
void Array::sort() const {
    std::stable_sort(items().begin(), items().end(), [](const Variant& a, const Variant& b) { return a < b; });
}
void Array::sort_custom(const Callable& before) const {
    std::stable_sort(items().begin(), items().end(), [&](const Variant& a, const Variant& b) { return truthy(before.call(a, b)); });
}
Variant Array::front() const {
    return is_empty() ? Variant() : items().front();
}
Variant Array::back() const {
    return is_empty() ? Variant() : items().back();
}
Variant Array::pop_front() const {
    return is_empty() ? Variant() : pop_at(0);
}
Variant Array::pop_back() const {
    return is_empty() ? Variant() : pop_at(-1);
}
Variant Array::pop_at(Int index) const {
    const Variant value = (*this)[index];
    remove_at(index);
    return value;
}
Int Array::find(const Variant& value, Int from) const {
    for (Int i = from; i < size(); ++i)
        if (items()[std::size_t(i)] == value)
            return i;
    return -1;
}
Int Array::rfind(const Variant& value, Int from) const {
    for (Int i = from < 0 ? size() + from : mini(from, size() - 1); i >= 0; --i)
        if (items()[std::size_t(i)] == value)
            return i;
    return -1;
}
Int Array::count(const Variant& value) const {
    return Int(std::count(items().begin(), items().end(), value));
}
Array Array::duplicate(bool deep) const {
    Array result(items());
    if (deep)
        for (Variant& value : result.items())
            value = duplicate_value(value, true);
    return result;
}
Array Array::slice(Int begin, Int end, Int step, bool deep) const {
    Array result;
    const Int n = size();
    if (step == 0 || n == 0)
        return result;
    begin = clampi(begin < 0 ? begin + n : begin, step > 0 ? 0 : -1, step > 0 ? n : n - 1);
    end = clampi(end < 0 && end >= -n ? end + n : end, step > 0 ? 0 : -1, n);
    for (Int i = begin; step > 0 ? i < end : i > end; i += step)
        result.append(deep ? duplicate_value(items()[std::size_t(i)], true) : items()[std::size_t(i)]);
    return result;
}
Array Array::filter(const Callable& keep) const {
    Array result;
    for (const Variant& value : *this)
        if (truthy(keep.call(value)))
            result.append(value);
    return result;
}
Array Array::map(const Callable& convert) const {
    Array result;
    for (const Variant& value : *this)
        result.append(convert.call(value));
    return result;
}
Variant Array::reduce(const Callable& combine, const Variant& start) const {
    Variant result = start;
    for (const Variant& value : *this)
        result = combine.call(result, value);
    return result;
}
bool Array::any(const Callable& test) const {
    for (const Variant& value : *this)
        if (truthy(test.call(value)))
            return true;
    return false;
}
bool Array::all(const Callable& test) const {
    for (const Variant& value : *this)
        if (!truthy(test.call(value)))
            return false;
    return true;
}
Variant Array::min() const {
    return is_empty() ? Variant() : *std::min_element(items().begin(), items().end());
}
Variant Array::max() const {
    return is_empty() ? Variant() : *std::max_element(items().begin(), items().end());
}
bool operator==(const Array& a, const Array& b) {
    return a.data_ == b.data_ || a.items() == b.items();
}
Array operator+(const Array& a, const Array& b) {
    Array result = a.duplicate();
    result.append_array(b);
    return result;
}

// -- Dictionary -------------------------------------------------------------------------------------------------------------------

// Eintraege stehen in Einfuegereihenfolge; `slots` verweist ueber den Streuwert darauf. Geloeschte Eintraege bleiben als Luecke
// stehen, bis sich das Aufraeumen lohnt.
struct DictionaryData {
    std::vector<DictEntry> entries;
    std::vector<std::uint64_t> hashes;
    std::vector<std::int32_t> slots;
    static constexpr std::int32_t FREE = -1;

    std::size_t find(const Variant& key, std::uint64_t hash) const {
        if (slots.empty())
            return npos;
        const std::size_t mask = slots.size() - 1;
        for (std::size_t i = hash & mask;; i = (i + 1) & mask) {
            const std::int32_t at = slots[i];
            if (at == FREE)
                return npos;
            if (hashes[std::size_t(at)] == hash && entries[std::size_t(at)].key.same_key(key))
                return std::size_t(at);
        }
    }
    void rebuild(std::size_t wanted) {
        slots.assign(std::bit_ceil(std::max<std::size_t>(wanted * 2, 8)), FREE);
        const std::size_t mask = slots.size() - 1;
        for (std::size_t n = 0; n < entries.size(); ++n) {
            std::size_t i = hashes[n] & mask;
            while (slots[i] != FREE)
                i = (i + 1) & mask;
            slots[i] = std::int32_t(n);
        }
    }
    void add(const Variant& key, std::uint64_t hash, const Variant& value) {
        entries.push_back({key, value});
        hashes.push_back(hash);
        if (entries.size() * 2 > slots.size()) {
            rebuild(entries.size() * 2);
            return;
        }
        const std::size_t mask = slots.size() - 1;
        std::size_t i = hash & mask;
        while (slots[i] != FREE)
            i = (i + 1) & mask;
        slots[i] = std::int32_t(entries.size() - 1);
    }
    static constexpr std::size_t npos = std::size_t(-1);
};

Dictionary::Dictionary() : data_(std::make_shared<DictionaryData>()) {}

Int Dictionary::size() const {
    return Int(data_->entries.size());
}
const std::vector<DictEntry>& Dictionary::entries() const {
    return data_->entries;
}
const Variant* Dictionary::find(const Variant& key) const {
    const std::size_t at = data_->find(key, key.hash());
    return at == DictionaryData::npos ? nullptr : &data_->entries[at].value;
}
bool Dictionary::has_all(const Array& keys) const {
    return std::all_of(keys.items().begin(), keys.items().end(), [&](const Variant& key) { return has(key); });
}
const Variant& Dictionary::operator[](const Variant& key) const {
    const Variant* value = find(key);
    if (!value)
        script_error("Schluessel " + key.stringify().utf8() + " fehlt im Dictionary");
    return *value;
}
Variant Dictionary::get(const Variant& key, const Variant& otherwise) const {
    const Variant* value = find(key);
    return value ? *value : otherwise;
}
Variant Dictionary::get(const Variant& key) const {
    return get(key, Variant());
}
Variant Dictionary::get_or_add(const Variant& key, const Variant& otherwise) const {
    if (!has(key))
        set(key, otherwise);
    return get(key);
}
void Dictionary::set(const Variant& key, const Variant& value) const {
    const std::uint64_t hash = key.hash();
    const std::size_t at = data_->find(key, hash);
    if (at != DictionaryData::npos) {
        const Variant copy = value;
        data_->entries[at].value = copy;
    } else {
        data_->add(Variant(key), hash, Variant(value));
    }
}
bool Dictionary::erase(const Variant& key) const {
    const std::size_t at = data_->find(key, key.hash());
    if (at == DictionaryData::npos)
        return false;
    data_->entries.erase(data_->entries.begin() + std::ptrdiff_t(at));
    data_->hashes.erase(data_->hashes.begin() + std::ptrdiff_t(at));
    data_->rebuild(data_->entries.size() * 2);
    return true;
}
void Dictionary::clear() const {
    data_->entries.clear();
    data_->hashes.clear();
    data_->slots.clear();
}
void Dictionary::merge(const Dictionary& other, bool overwrite) const {
    const std::vector<DictEntry> copy = other.entries();
    for (const DictEntry& entry : copy)
        if (overwrite || !has(entry.key))
            set(entry.key, entry.value);
}
Dictionary Dictionary::merged(const Dictionary& other, bool overwrite) const {
    Dictionary result = duplicate();
    result.merge(other, overwrite);
    return result;
}
Array Dictionary::keys() const {
    std::vector<Variant> out;
    out.reserve(entries().size());
    for (const DictEntry& entry : entries())
        out.push_back(entry.key);
    return Array(std::move(out));
}
Array Dictionary::values() const {
    std::vector<Variant> out;
    out.reserve(entries().size());
    for (const DictEntry& entry : entries())
        out.push_back(entry.value);
    return Array(std::move(out));
}
Variant Dictionary::find_key(const Variant& value) const {
    for (const DictEntry& entry : entries())
        if (entry.value == value)
            return entry.key;
    return Variant();
}
Dictionary Dictionary::duplicate(bool deep) const {
    Dictionary result;
    for (const DictEntry& entry : entries())
        result.set(deep ? duplicate_value(entry.key, true) : entry.key, deep ? duplicate_value(entry.value, true) : entry.value);
    return result;
}
void Dictionary::sort() const {
    std::stable_sort(data_->entries.begin(), data_->entries.end(), [](const DictEntry& a, const DictEntry& b) { return a.key < b.key; });
    for (std::size_t i = 0; i < data_->entries.size(); ++i)
        data_->hashes[i] = data_->entries[i].key.hash();
    data_->rebuild(data_->entries.size() * 2);
}
bool operator==(const Dictionary& a, const Dictionary& b) {
    if (a.data_ == b.data_)
        return true;
    if (a.size() != b.size())
        return false;
    return std::all_of(a.entries().begin(), a.entries().end(), [&](const DictEntry& entry) {
        const Variant* other = b.find(entry.key);
        return other && *other == entry.value;
    });
}

Array array(std::initializer_list<Variant> values) {
    return Array(std::vector<Variant>(values));
}
Dictionary dict(std::initializer_list<DictEntry> entries) {
    Dictionary result;
    for (const DictEntry& entry : entries)
        result.set(entry.key, entry.value);
    return result;
}

// -- Gepackte Felder --------------------------------------------------------------------------------------------------------------

namespace {
template <class T, class S>
void fill_packed(std::vector<S>& out, const Array& values) {
    out.reserve(std::size_t(values.size()));
    for (const Variant& value : values.items())
        out.push_back(S(convert<T>(value)));
}
} // namespace

PackedByteArray::PackedByteArray(const Array& values) { fill_packed<Int>(*data_, values); }
PackedInt32Array::PackedInt32Array(const Array& values) { fill_packed<Int>(*data_, values); }
PackedFloat32Array::PackedFloat32Array(const Array& values) { fill_packed<double>(*data_, values); }
PackedStringArray::PackedStringArray(const Array& values) { fill_packed<String>(*data_, values); }
PackedStringArray::PackedStringArray(const Variant& values) { *this = values.to<PackedStringArray>(); }
PackedVector2Array::PackedVector2Array(const Array& values) { fill_packed<Vector2>(*data_, values); }
PackedColorArray::PackedColorArray(const Array& values) { fill_packed<Color>(*data_, values); }

Int PackedByteArray::decode_s16(Int offset) const {
    return Int(std::int16_t(std::uint16_t((*data_)[at(offset)] | (*data_)[at(offset + 1)] << 8)));
}
void PackedByteArray::encode_s16(Int offset, Int value) const {
    (*data_)[at(offset)] = std::uint8_t(value);
    (*data_)[at(offset + 1)] = std::uint8_t(value >> 8);
}
String PackedByteArray::hex_encode() const {
    std::string text;
    for (std::uint8_t byte : *data_) {
        text += "0123456789abcdef"[byte >> 4];
        text += "0123456789abcdef"[byte & 15];
    }
    return String(text);
}
String PackedByteArray::get_string_from_utf8() const {
    return String(std::string_view(reinterpret_cast<const char*>(data()), data_->size()));
}
PackedByteArray PackedFloat32Array::to_byte_array() const {
    PackedByteArray out;
    const auto* bytes = reinterpret_cast<const std::uint8_t*>(data());
    out.items().assign(bytes, bytes + data_->size() * sizeof(float));
    return out;
}

// -- Variant ----------------------------------------------------------------------------------------------------------------------

VariantType Variant::type() const {
    static constexpr VariantType TYPES[] = {TYPE_NIL, TYPE_BOOL, TYPE_INT, TYPE_FLOAT, TYPE_STRING, TYPE_VECTOR2, TYPE_VECTOR2I, TYPE_RECT2, TYPE_VECTOR3,
        TYPE_COLOR, TYPE_QUATERNION, TYPE_OBJECT, TYPE_ARRAY, TYPE_DICTIONARY, TYPE_PACKED_BYTE_ARRAY, TYPE_PACKED_INT32_ARRAY, TYPE_PACKED_FLOAT32_ARRAY,
        TYPE_PACKED_STRING_ARRAY, TYPE_PACKED_VECTOR2_ARRAY, TYPE_PACKED_COLOR_ARRAY, TYPE_CALLABLE, TYPE_SIGNAL, TYPE_RECT2I, TYPE_VECTOR3I};
    const VariantType t = TYPES[value_.index()];
    return t == TYPE_OBJECT && !object() ? TYPE_NIL : t;
}

Int typeof_(const Variant& value) {
    return value.type();
}

String type_string(Int type) {
    static const std::unordered_map<Int, const char*> NAMES = {{TYPE_NIL, "Nil"}, {TYPE_BOOL, "bool"}, {TYPE_INT, "int"}, {TYPE_FLOAT, "float"},
        {TYPE_STRING, "String"}, {TYPE_VECTOR2, "Vector2"}, {TYPE_VECTOR2I, "Vector2i"}, {TYPE_RECT2, "Rect2"}, {TYPE_RECT2I, "Rect2i"},
        {TYPE_VECTOR3, "Vector3"}, {TYPE_VECTOR3I, "Vector3i"}, {TYPE_COLOR, "Color"}, {TYPE_QUATERNION, "Quaternion"}, {TYPE_OBJECT, "Object"},
        {TYPE_CALLABLE, "Callable"}, {TYPE_SIGNAL, "Signal"}, {TYPE_DICTIONARY, "Dictionary"}, {TYPE_ARRAY, "Array"},
        {TYPE_PACKED_BYTE_ARRAY, "PackedByteArray"}, {TYPE_PACKED_INT32_ARRAY, "PackedInt32Array"}, {TYPE_PACKED_FLOAT32_ARRAY, "PackedFloat32Array"},
        {TYPE_PACKED_STRING_ARRAY, "PackedStringArray"}, {TYPE_PACKED_VECTOR2_ARRAY, "PackedVector2Array"}, {TYPE_PACKED_COLOR_ARRAY, "PackedColorArray"}};
    const auto it = NAMES.find(type);
    return String(it == NAMES.end() ? "?" : it->second);
}

Object* Variant::object() const {
    const auto* ref = peek<Ref<Object>>();
    return ref ? ref->raw() : nullptr;
}

void conversion_error(const Variant& value, const char* target) {
    script_error("Umwandlung von " + type_string(value.type()).utf8() + " (" + value.stringify().left(60).utf8() + ") in " + target + " nicht moeglich");
}

template <>
Int convert_builtin<Int>(const Variant& value) {
    if (const Int* i = value.peek<Int>())
        return *i;
    if (const double* d = value.peek<double>())
        return Int(*d);
    if (const bool* b = value.peek<bool>())
        return *b;
    conversion_error(value, "int");
}
template <>
double convert_builtin<double>(const Variant& value) {
    if (const double* d = value.peek<double>())
        return *d;
    if (const Int* i = value.peek<Int>())
        return double(*i);
    if (const bool* b = value.peek<bool>())
        return *b;
    conversion_error(value, "float");
}
template <>
bool convert_builtin<bool>(const Variant& value) {
    if (const bool* b = value.peek<bool>())
        return *b;
    if (const Int* i = value.peek<Int>())
        return *i != 0;
    if (const double* d = value.peek<double>())
        return *d != 0.0;
    conversion_error(value, "bool");
}
template <>
Vector2 convert_builtin<Vector2>(const Variant& value) {
    if (const Vector2* v = value.peek<Vector2>())
        return *v;
    if (const Vector2i* v = value.peek<Vector2i>())
        return Vector2(*v);
    conversion_error(value, "Vector2");
}
template <>
Vector2i convert_builtin<Vector2i>(const Variant& value) {
    if (const Vector2i* v = value.peek<Vector2i>())
        return *v;
    if (const Vector2* v = value.peek<Vector2>())
        return Vector2i(*v);
    conversion_error(value, "Vector2i");
}
template <>
Rect2i convert_builtin<Rect2i>(const Variant& value) {
    if (const auto* v = value.peek<std::shared_ptr<const Rect2i>>())
        return **v;
    if (const Rect2* v = value.peek<Rect2>())
        return Rect2i(*v);
    conversion_error(value, "Rect2i");
}
template <>
Rect2 convert_builtin<Rect2>(const Variant& value) {
    if (const Rect2* v = value.peek<Rect2>())
        return *v;
    if (value.type() == TYPE_RECT2I)
        return Rect2(convert_builtin<Rect2i>(value));
    conversion_error(value, "Rect2");
}
template <>
Vector3i convert_builtin<Vector3i>(const Variant& value) {
    if (const auto* v = value.peek<std::shared_ptr<const Vector3i>>())
        return **v;
    conversion_error(value, "Vector3i");
}
template <>
Color convert_builtin<Color>(const Variant& value) {
    if (const Color* v = value.peek<Color>())
        return *v;
    if (const String* s = value.peek<String>())
        return Color::html(*s);
    conversion_error(value, "Color");
}
template <>
Array convert_builtin<Array>(const Variant& value) {
    if (const Array* v = value.peek<Array>())
        return *v;
    if (value.type() >= TYPE_PACKED_BYTE_ARRAY)
        return iterable(value);
    conversion_error(value, "Array");
}
template <>
PackedStringArray convert_builtin<PackedStringArray>(const Variant& value) {
    if (const PackedStringArray* v = value.peek<PackedStringArray>())
        return *v;
    if (const Array* v = value.peek<Array>())
        return PackedStringArray(*v);
    conversion_error(value, "PackedStringArray");
}
template <>
PackedInt32Array convert_builtin<PackedInt32Array>(const Variant& value) {
    if (const PackedInt32Array* v = value.peek<PackedInt32Array>())
        return *v;
    if (const Array* v = value.peek<Array>())
        return PackedInt32Array(*v);
    conversion_error(value, "PackedInt32Array");
}
template <>
PackedVector2Array convert_builtin<PackedVector2Array>(const Variant& value) {
    if (const PackedVector2Array* v = value.peek<PackedVector2Array>())
        return *v;
    if (const Array* v = value.peek<Array>())
        return PackedVector2Array(*v);
    conversion_error(value, "PackedVector2Array");
}
#define DDD_PLAIN_CONVERSION(TYPE, EMPTY)                                                                                                                      \
    template <>                                                                                                                                                \
    TYPE convert_builtin<TYPE>(const Variant& value) {                                                                                                         \
        if (const TYPE* v = value.peek<TYPE>())                                                                                                                \
            return *v;                                                                                                                                         \
        if (EMPTY && value.is_nil())                                                                                                                           \
            return TYPE();                                                                                                                                     \
        conversion_error(value, #TYPE);                                                                                                                        \
    }
DDD_PLAIN_CONVERSION(String, false)
DDD_PLAIN_CONVERSION(Vector3, false)
DDD_PLAIN_CONVERSION(Quaternion, false)
DDD_PLAIN_CONVERSION(Dictionary, false)
DDD_PLAIN_CONVERSION(PackedByteArray, false)
DDD_PLAIN_CONVERSION(PackedFloat32Array, false)
DDD_PLAIN_CONVERSION(PackedColorArray, false)
DDD_PLAIN_CONVERSION(Callable, true)
DDD_PLAIN_CONVERSION(Signal, true)

bool truthy(const Variant& value) {
    switch (value.type()) {
        case TYPE_NIL:
            return false;
        case TYPE_BOOL:
        case TYPE_INT:
        case TYPE_FLOAT:
            return convert<bool>(value);
        case TYPE_STRING:
            return !value.peek<String>()->is_empty();
        case TYPE_ARRAY:
            return !value.peek<Array>()->is_empty();
        case TYPE_DICTIONARY:
            return !value.peek<Dictionary>()->is_empty();
        case TYPE_OBJECT:
            return !value.object()->is_freed();
        case TYPE_VECTOR2:
            return *value.peek<Vector2>() != Vector2::ZERO;
        case TYPE_VECTOR2I:
            return *value.peek<Vector2i>() != Vector2i::ZERO;
        case TYPE_CALLABLE:
            return !value.peek<Callable>()->is_null();
        default:
            return value.type() < TYPE_PACKED_BYTE_ARRAY || !iterable(value).is_empty();
    }
}

Int to_int(const Variant& value) {
    const String* text = value.peek<String>();
    return text ? text->to_int() : convert<Int>(value);
}
double to_float(const Variant& value) {
    const String* text = value.peek<String>();
    return text ? text->to_float() : convert<double>(value);
}
String to_string(const Variant& value) {
    return convert<String>(value);
}

namespace {

String real_text(double value) {
    return value == std::floor(value) && std::isfinite(value) ? String::num(value) + ".0"_s : String::num(value);
}
String float_text(float value) {
    // Vektoren und Farben: so viele Stellen, wie 32 Bit hergeben
    if (value == std::floor(value) && std::abs(value) < 1e9f)
        return real_text(value);
    int decimals = 6;
    if (std::abs(value) > 10)
        decimals -= int(std::floor(std::log10(std::abs(value))));
    return String::num(value, std::max(decimals, 0));
}
template <class... F>
String tuple_text(F... values) {
    String out;
    ((out += (out.is_empty() ? String() : ", "_s) + float_text(values)), ...);
    return "("_s + out + ")"_s;
}
String quoted(const Variant& value) {
    const String* text = value.peek<String>();
    if (!text)
        return value.stringify();
    std::u32string out = U"\"";
    for (const char32_t c : text->view()) {
        const std::u32string_view plain = U"\n\t\r\"\\", shown = U"ntr\"\\";
        const std::size_t at = plain.find(c);
        out += at == std::u32string_view::npos ? std::u32string(1, c) : std::u32string(U"\\") + shown[at];
    }
    return String(std::u32string_view(out + U"\""));
}
String list_text(const Array& values) {
    String out;
    for (const Variant& value : values.items())
        out += (out.is_empty() ? String() : ", "_s) + quoted(value);
    return "["_s + out + "]"_s;
}

} // namespace

String Variant::stringify() const {
    switch (type()) {
        case TYPE_NIL:
            return "<null>"_s;
        case TYPE_BOOL:
            return *peek<bool>() ? "true"_s : "false"_s;
        case TYPE_INT:
            return String(std::to_string(*peek<Int>()));
        case TYPE_FLOAT:
            return real_text(*peek<double>());
        case TYPE_STRING:
            return *peek<String>();
        case TYPE_VECTOR2:
            return tuple_text(peek<Vector2>()->x, peek<Vector2>()->y);
        case TYPE_VECTOR2I:
            return String("(" + std::to_string(peek<Vector2i>()->x) + ", " + std::to_string(peek<Vector2i>()->y) + ")");
        case TYPE_RECT2:
            return "[P: "_s + Variant(peek<Rect2>()->position).stringify() + ", S: "_s + Variant(peek<Rect2>()->size).stringify() + "]"_s;
        case TYPE_RECT2I: {
            const Rect2i r = convert<Rect2i>(*this);
            return "[P: "_s + Variant(r.position).stringify() + ", S: "_s + Variant(r.size).stringify() + "]"_s;
        }
        case TYPE_VECTOR3:
            return tuple_text(peek<Vector3>()->x, peek<Vector3>()->y, peek<Vector3>()->z);
        case TYPE_VECTOR3I: {
            const Vector3i v = convert<Vector3i>(*this);
            return String("(" + std::to_string(v.x) + ", " + std::to_string(v.y) + ", " + std::to_string(v.z) + ")");
        }
        case TYPE_COLOR: {
            const Color& c = *peek<Color>();
            const auto part = [](double value) { return value == std::floor(value) ? real_text(value) : String::num(value, 4); };
            return "("_s + part(c.r) + ", "_s + part(c.g) + ", "_s + part(c.b) + ", "_s + part(c.a) + ")"_s;
        }
        case TYPE_QUATERNION: {
            const Quaternion& q = *peek<Quaternion>();
            return tuple_text(q.x, q.y, q.z, q.w);
        }
        case TYPE_DICTIONARY: {
            String out;
            for (const DictEntry& entry : peek<Dictionary>()->entries())
                out += (out.is_empty() ? String() : ", "_s) + quoted(entry.key) + ": "_s + quoted(entry.value);
            return out.is_empty() ? "{  }"_s : "{ "_s + out + " }"_s;
        }
        case TYPE_OBJECT:
            return "<"_s + object()->get_class() + "#"_s + String(std::to_string(object()->get_instance_id())) + ">"_s;
        case TYPE_CALLABLE:
            return "Callable("_s + peek<Callable>()->get_method() + ")"_s;
        case TYPE_SIGNAL:
            return "Signal("_s + peek<Signal>()->get_name() + ")"_s;
        default:
            return list_text(iterable(*this));
    }
}

std::uint64_t Variant::hash() const {
    const auto mix = [](std::uint64_t h) {
        h ^= h >> 33;
        h *= 0xff51afd7ed558ccdull;
        h ^= h >> 33;
        h *= 0xc4ceb9fe1a85ec53ull;
        return h ^ h >> 33;
    };
    switch (type()) {
        case TYPE_NIL:
            return 0;
        case TYPE_BOOL:
            return *peek<bool>() ? 1231 : 1237;
        case TYPE_INT:
            return mix(std::uint64_t(*peek<Int>()));
        case TYPE_FLOAT:
            return mix(std::bit_cast<std::uint64_t>(*peek<double>()));
        case TYPE_STRING:
            return peek<String>()->hash();
        case TYPE_VECTOR2I:
            return mix(std::uint64_t(peek<Vector2i>()->x) * 0x9E3779B97F4A7C15ull + std::uint64_t(peek<Vector2i>()->y));
        case TYPE_OBJECT:
            return mix(std::uint64_t(reinterpret_cast<std::uintptr_t>(object())));
        case TYPE_ARRAY: {
            std::uint64_t h = 17;
            for (const Variant& value : peek<Array>()->items())
                h = mix(h * 31 + value.hash());
            return h;
        }
        default:
            return stringify().hash();
    }
}

bool Variant::same_key(const Variant& other) const {
    return type() == other.type() && *this == other;
}

bool operator==(const Variant& a, const Variant& b) {
    const VariantType s = a.type(), t = b.type();
    if (s != t) {
        const auto number = [](VariantType x) { return x == TYPE_INT || x == TYPE_FLOAT || x == TYPE_BOOL; };
        if (number(s) && number(t))
            return convert<double>(a) == convert<double>(b);
        if (s == TYPE_NIL || t == TYPE_NIL) {
            const Variant& other = s == TYPE_NIL ? b : a;
            return other.object() && other.object()->is_freed();
        }
        if (s >= TYPE_ARRAY && t >= TYPE_ARRAY)
            return iterable(a) == iterable(b);
        return false;
    }
    if (s == TYPE_NIL)
        return true;
    if (s == TYPE_OBJECT)
        return a.object() == b.object();
    if (s == TYPE_RECT2I)
        return convert<Rect2i>(a) == convert<Rect2i>(b);
    if (s == TYPE_VECTOR3I)
        return convert<Vector3i>(a) == convert<Vector3i>(b);
    return a.value_ == b.value_;
}

bool operator<(const Variant& a, const Variant& b) {
    if (a.type() == TYPE_INT && b.type() == TYPE_INT)
        return *a.peek<Int>() < *b.peek<Int>();
    if (a.is_number() && b.is_number())
        return convert<double>(a) < convert<double>(b);
    if (a.type() == b.type()) {
        switch (a.type()) {
            case TYPE_STRING:
                return *a.peek<String>() < *b.peek<String>();
            case TYPE_BOOL:
                return *a.peek<bool>() < *b.peek<bool>();
            case TYPE_VECTOR2:
                return *a.peek<Vector2>() < *b.peek<Vector2>();
            case TYPE_VECTOR2I:
                return *a.peek<Vector2i>() < *b.peek<Vector2i>();
            case TYPE_COLOR:
                return *a.peek<Color>() < *b.peek<Color>();
            case TYPE_ARRAY: {
                const auto &x = a.peek<Array>()->items(), &y = b.peek<Array>()->items();
                return std::lexicographical_compare(x.begin(), x.end(), y.begin(), y.end());
            }
            default:
                break;
        }
    }
    script_error("Vergleich von " + type_string(a.type()).utf8() + " mit " + type_string(b.type()).utf8());
}

namespace {

[[noreturn]] void bad_operands(const Variant& a, const char* sign, const Variant& b) {
    script_error("Rechnung " + type_string(a.type()).utf8() + " " + sign + " " + type_string(b.type()).utf8());
}
template <class F, class G>
Variant arithmetic(const Variant& a, const Variant& b, const char* sign, F whole, G real) {
    if (a.peek<Int>() && b.peek<Int>())
        return Variant(whole(*a.peek<Int>(), *b.peek<Int>()));
    if (a.is_number() && b.is_number())
        return Variant(real(convert<double>(a), convert<double>(b)));
    bad_operands(a, sign, b);
}

} // namespace

Variant operator+(const Variant& a, const Variant& b) {
    if (a.type() == TYPE_STRING && b.type() == TYPE_STRING)
        return *a.peek<String>() + *b.peek<String>();
    if (a.type() == TYPE_ARRAY && b.type() == TYPE_ARRAY)
        return *a.peek<Array>() + *b.peek<Array>();
    if (a.type() == TYPE_VECTOR2I && b.type() == TYPE_VECTOR2I)
        return *a.peek<Vector2i>() + *b.peek<Vector2i>();
    if (a.type() == TYPE_VECTOR2 && b.type() == TYPE_VECTOR2)
        return *a.peek<Vector2>() + *b.peek<Vector2>();
    return arithmetic(a, b, "+", [](Int x, Int y) { return x + y; }, [](double x, double y) { return x + y; });
}
Variant operator-(const Variant& a, const Variant& b) {
    if (a.type() == TYPE_VECTOR2I && b.type() == TYPE_VECTOR2I)
        return *a.peek<Vector2i>() - *b.peek<Vector2i>();
    if (a.type() == TYPE_VECTOR2 && b.type() == TYPE_VECTOR2)
        return *a.peek<Vector2>() - *b.peek<Vector2>();
    return arithmetic(a, b, "-", [](Int x, Int y) { return x - y; }, [](double x, double y) { return x - y; });
}
Variant operator*(const Variant& a, const Variant& b) {
    return arithmetic(a, b, "*", [](Int x, Int y) { return x * y; }, [](double x, double y) { return x * y; });
}
Variant operator/(const Variant& a, const Variant& b) {
    return arithmetic(a, b, "/", idiv, [](double x, double y) { return x / y; });
}
Variant operator%(const Variant& a, const Variant& b) {
    if (const String* text = a.peek<String>())
        return *text % b;
    return arithmetic(a, b, "%", imod, [](double x, double y) { return std::fmod(x, y); });
}
Variant operator&(const Variant& a, const Variant& b) {
    if (!a.peek<Int>() || !b.peek<Int>())
        bad_operands(a, "&", b);
    return *a.peek<Int>() & *b.peek<Int>();
}
Variant operator-(const Variant& a) {
    return Variant(0) - a;
}

Variant Variant::operator[](const Variant& key) const {
    switch (type()) {
        case TYPE_DICTIONARY:
            return (*peek<Dictionary>())[key];
        case TYPE_STRING:
            return (*peek<String>())[convert<Int>(key)];
        case TYPE_VECTOR2:
        case TYPE_VECTOR2I:
        case TYPE_OBJECT:
            return prop(*this, key);
        case TYPE_NIL:
            script_error("Zugriff auf null");
        default:
            return iterable(*this)[convert<Int>(key)];
    }
}

void Variant::set(const Variant& key, const Variant& value) {
    if (const Dictionary* d = peek<Dictionary>())
        d->set(key, value);
    else if (const Array* a = peek<Array>())
        a->set(convert<Int>(key), value);
    else if (const PackedInt32Array* p = peek<PackedInt32Array>())
        p->set(convert<Int>(key), convert<Int>(value));
    else if (const PackedByteArray* p2 = peek<PackedByteArray>())
        p2->set(convert<Int>(key), convert<Int>(value));
    else
        set_prop(*this, key, value);
}

Variant duplicate_value(const Variant& value, bool deep) {
    if (const Array* a = value.peek<Array>())
        return a->duplicate(deep);
    if (const Dictionary* d = value.peek<Dictionary>())
        return d->duplicate(deep);
    return value;
}

Array iterable(const Variant& value) {
    const auto collect = [](const auto& packed) {
        std::vector<Variant> out;
        for (const auto& item : packed)
            out.emplace_back(item);
        return Array(std::move(out));
    };
    switch (value.type()) {
        case TYPE_ARRAY:
            return *value.peek<Array>();
        case TYPE_DICTIONARY:
            return value.peek<Dictionary>()->keys();
        case TYPE_INT:
            return range(0, *value.peek<Int>());
        case TYPE_FLOAT:
            return range(0, Int(*value.peek<double>()));
        case TYPE_STRING: {
            Array out;
            for (char32_t c : value.peek<String>()->view())
                out.append(String(std::u32string_view(&c, 1)));
            return out;
        }
        case TYPE_PACKED_BYTE_ARRAY:
            return collect(*value.peek<PackedByteArray>());
        case TYPE_PACKED_INT32_ARRAY:
            return collect(*value.peek<PackedInt32Array>());
        case TYPE_PACKED_FLOAT32_ARRAY:
            return collect(*value.peek<PackedFloat32Array>());
        case TYPE_PACKED_STRING_ARRAY:
            return collect(*value.peek<PackedStringArray>());
        case TYPE_PACKED_VECTOR2_ARRAY:
            return collect(*value.peek<PackedVector2Array>());
        case TYPE_PACKED_COLOR_ARRAY:
            return collect(*value.peek<PackedColorArray>());
        default:
            conversion_error(value, "eine Liste");
    }
}

bool contains(const Variant& container, const Variant& value) {
    switch (container.type()) {
        case TYPE_DICTIONARY:
            return container.peek<Dictionary>()->has(value);
        case TYPE_STRING:
            return container.peek<String>()->contains(convert<String>(value));
        case TYPE_OBJECT: {
            const std::string name = convert<String>(value).utf8();
            const ClassInfo* info = container.object()->get_class_info();
            return info->find_property(name) != nullptr;
        }
        default:
            return iterable(container).has(value);
    }
}

Array range(Int begin, Int end, Int step) {
    std::vector<Variant> out;
    if (step == 0)
        script_error("range() mit Schrittweite 0");
    for (Int i = begin; step > 0 ? i < end : i > end; i += step)
        out.emplace_back(i);
    return Array(std::move(out));
}

} // namespace ddd
