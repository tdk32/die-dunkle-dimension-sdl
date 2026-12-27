// Unveraenderliche Zeichenkette aus Unicode-Zeichen; kopieren kostet nur einen Zaehler.
#pragma once

#include "engine/core.h"

namespace ddd {

class PackedByteArray;
class PackedStringArray;

class String {
public:
    String() noexcept {}
    explicit String(std::string_view utf8);
    explicit String(std::u32string_view text);
    String(const String& other) : data_(other.data_) { retain(); }
    String(String&& other) noexcept : data_(std::exchange(other.data_, nullptr)) {}
    String& operator=(String other) noexcept {
        std::swap(data_, other.data_);
        return *this;
    }
    ~String() { release(); }

    std::u32string_view view() const { return data_ ? std::u32string_view(data_->text(), data_->length) : std::u32string_view(); }
    std::string utf8() const;
    std::uint64_t hash() const;

    Int length() const { return data_ ? Int(data_->length) : 0; }
    Int size() const { return length(); }
    bool is_empty() const { return length() == 0; }
    String operator[](Int index) const;
    // Ersetzt ein einzelnes Zeichen (`text[i] = "X"`).
    void set(Int index, const String& character);
    Int unicode_at(Int index) const;

    bool begins_with(const String& text) const { return view().starts_with(text.view()); }
    bool ends_with(const String& text) const { return view().ends_with(text.view()); }
    bool contains(const String& text) const { return view().find(text.view()) != std::u32string_view::npos; }
    Int count(const String& text) const;
    Int find(const String& text, Int from = 0) const;
    Int rfind(const String& text, Int from = -1) const;

    String substr(Int from, Int count = -1) const;
    String left(Int count) const;
    String right(Int count) const;
    String replace(const String& what, const String& with) const;
    String repeat(Int count) const;
    String lpad(Int length, const String& character = String(" ")) const;
    String rpad(Int length, const String& character = String(" ")) const;
    String to_lower() const;
    String to_upper() const;
    String strip_edges(bool left = true, bool right = true) const;
    String rstrip(const String& characters) const;
    String lstrip(const String& characters) const;
    String trim_prefix(const String& prefix) const;
    String trim_suffix(const String& suffix) const;
    String indent(const String& prefix) const;
    String get_slice(const String& separator, Int index) const;
    String join(const Array& parts) const;
    String join(const PackedStringArray& parts) const;
    PackedStringArray split(const String& separator = String(), bool allow_empty = true, Int max_split = 0) const;

    bool is_valid_int() const;
    bool is_valid_float() const;
    Int to_int() const;
    double to_float() const;
    Int hex_to_int() const;
    PackedByteArray hex_decode() const;
    PackedByteArray to_utf8_buffer() const;
    String sha256_text() const;

    String get_base_dir() const;
    String get_file() const;
    String get_basename() const;
    String get_extension() const;
    String path_join(const String& file) const;

    static String chr(Int codepoint);
    static String num(double value, int decimals = -1);

    friend bool operator==(const String& a, const String& b) { return a.data_ == b.data_ || a.view() == b.view(); }
    friend auto operator<=>(const String& a, const String& b) { return a.view().compare(b.view()) <=> 0; }
    friend String operator+(const String& a, const String& b);
    String& operator+=(const String& other) { return *this = *this + other; }

private:
    struct Data {
        std::atomic<int> refs;
        std::uint32_t length;
        std::atomic<std::uint64_t> hash;
        char32_t* text() { return reinterpret_cast<char32_t*>(this + 1); }
    };
    static Data* allocate(std::size_t length);
    void retain() const {
        if (data_)
            data_->refs.fetch_add(1, std::memory_order_relaxed);
    }
    void release();

    Data* data_ = nullptr;
};

inline String operator""_s(const char* text, std::size_t length) {
    return String(std::string_view(text, length));
}

// `"Text %d %s" % werte` wie in GDScript; ein Array liefert mehrere Werte.
String operator%(const String& format, const Variant& values);

} // namespace ddd
