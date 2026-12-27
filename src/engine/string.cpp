#include "engine/string.h"

#include <algorithm>
#include <cerrno>
#include <charconv>
#include <cstdlib>
#include <cstring>
#include <new>
#ifdef __APPLE__
#include <xlocale.h>
#endif

#include "engine/hashing.h"
#include "engine/object.h"  // zaehlt die Verweise in Variant; ohne sie bindet der Mac nicht

namespace ddd {

namespace {

char32_t decode(const char*& p, const char* end) {
    const auto lead = static_cast<unsigned char>(*p++);
    if (lead < 0x80)
        return lead;
    const int extra = lead >= 0xF0 ? 3 : lead >= 0xE0 ? 2 : 1;
    char32_t code = lead & (0x3F >> extra);
    for (int i = 0; i < extra && p < end; ++i)
        code = code << 6 | (static_cast<unsigned char>(*p++) & 0x3F);
    return code;
}

bool is_space(char32_t c) {
    return c <= 32 || c == 0xA0;
}

// Grossschreibung fuer die Zeichen, die im Spiel vorkommen: ASCII und Latin-1.
char32_t upper(char32_t c) {
    if ((c >= 'a' && c <= 'z') || (c >= 0xE0 && c <= 0xFE && c != 0xF7))
        return c - 32;
    return c == 0xFF ? 0x178 : c;
}
char32_t lower(char32_t c) {
    if ((c >= 'A' && c <= 'Z') || (c >= 0xC0 && c <= 0xDE && c != 0xD7))
        return c + 32;
    return c;
}

} // namespace

String::Data* String::allocate(std::size_t length) {
    void* memory = std::malloc(sizeof(Data) + length * sizeof(char32_t));
    if (!memory)
        throw std::bad_alloc();
    return new (memory) Data{1, std::uint32_t(length), 0};
}

void String::release() {
    if (data_ && data_->refs.fetch_sub(1, std::memory_order_acq_rel) == 1)
        std::free(data_);
}

String::String(std::string_view utf8) {
    if (utf8.empty())
        return;
    std::size_t length = 0;
    for (char c : utf8)
        length += (static_cast<unsigned char>(c) & 0xC0) != 0x80;
    data_ = allocate(length);
    const char *p = utf8.data(), *end = p + utf8.size();
    for (std::size_t i = 0; i < length; ++i)
        data_->text()[i] = decode(p, end);
}

String::String(std::u32string_view text) {
    if (text.empty())
        return;
    data_ = allocate(text.size());
    std::copy(text.begin(), text.end(), data_->text());
}

std::string String::utf8() const {
    std::string out;
    out.reserve(std::size_t(length()));
    for (char32_t c : view()) {
        if (c < 0x80) {
            out += char(c);
        } else if (c < 0x800) {
            out += char(0xC0 | c >> 6);
            out += char(0x80 | (c & 0x3F));
        } else if (c < 0x10000) {
            out += char(0xE0 | c >> 12);
            out += char(0x80 | (c >> 6 & 0x3F));
            out += char(0x80 | (c & 0x3F));
        } else {
            out += char(0xF0 | c >> 18);
            out += char(0x80 | (c >> 12 & 0x3F));
            out += char(0x80 | (c >> 6 & 0x3F));
            out += char(0x80 | (c & 0x3F));
        }
    }
    return out;
}

std::uint64_t String::hash() const {
    if (!data_)
        return 5381;
    std::uint64_t value = data_->hash.load(std::memory_order_relaxed);
    if (value == 0) {
        value = 1469598103934665603ull;
        for (char32_t c : view())
            value = (value ^ c) * 1099511628211ull;
        value |= 1;
        data_->hash.store(value, std::memory_order_relaxed);
    }
    return value;
}

Int String::unicode_at(Int index) const {
    if (index < 0 || index >= length())
        script_error("Zeichen " + std::to_string(index) + " liegt ausserhalb des Textes");
    return Int(view()[std::size_t(index)]);
}

String String::operator[](Int index) const {
    return chr(unicode_at(index < 0 ? index + length() : index));
}

void String::set(Int index, const String& character) {
    std::u32string text(view());
    text.at(std::size_t(index < 0 ? index + length() : index)) = character.view().at(0);
    *this = String(std::u32string_view(text));
}

String String::chr(Int codepoint) {
    const char32_t c = char32_t(codepoint);
    return c ? String(std::u32string_view(&c, 1)) : String();
}

String operator+(const String& a, const String& b) {
    if (!a.data_)
        return b;
    if (!b.data_)
        return a;
    String result;
    result.data_ = String::allocate(std::size_t(a.data_->length) + b.data_->length);
    std::copy_n(a.data_->text(), a.data_->length, result.data_->text());
    std::copy_n(b.data_->text(), b.data_->length, result.data_->text() + a.data_->length);
    return result;
}

Int String::count(const String& text) const {
    if (text.is_empty())
        return 0;
    Int n = 0;
    for (std::size_t at = view().find(text.view()); at != std::u32string_view::npos; at = view().find(text.view(), at + std::size_t(text.length())))
        ++n;
    return n;
}

Int String::find(const String& text, Int from) const {
    if (from < 0 || text.is_empty())
        return -1;
    const std::size_t at = view().find(text.view(), std::size_t(from));
    return at == std::u32string_view::npos ? -1 : Int(at);
}

Int String::rfind(const String& text, Int from) const {
    if (text.is_empty())
        return -1;
    const std::size_t at = view().rfind(text.view(), from < 0 ? std::u32string_view::npos : std::size_t(from));
    return at == std::u32string_view::npos ? -1 : Int(at);
}

String String::substr(Int from, Int count) const {
    if (from < 0 || from >= length() || count == 0)
        return String();
    return String(view().substr(std::size_t(from), count < 0 ? std::u32string_view::npos : std::size_t(count)));
}

String String::left(Int count) const {
    return substr(0, maxi(0, count < 0 ? length() + count : count));
}

String String::right(Int count) const {
    count = count < 0 ? length() + count : count;
    return count <= 0 ? String() : substr(maxi(0, length() - count));
}

String String::replace(const String& what, const String& with) const {
    if (what.is_empty() || !contains(what))
        return *this;
    std::u32string out;
    std::size_t from = 0;
    for (std::size_t at = view().find(what.view()); at != std::u32string_view::npos; at = view().find(what.view(), from)) {
        out.append(view().substr(from, at - from));
        out.append(with.view());
        from = at + std::size_t(what.length());
    }
    out.append(view().substr(from));
    return String(std::u32string_view(out));
}

String String::repeat(Int count) const {
    std::u32string out;
    for (Int i = 0; i < count; ++i)
        out.append(view());
    return String(std::u32string_view(out));
}

String String::lpad(Int wanted, const String& character) const {
    return wanted > length() ? character.repeat(wanted - length()) + *this : *this;
}

String String::rpad(Int wanted, const String& character) const {
    return wanted > length() ? *this + character.repeat(wanted - length()) : *this;
}

String String::to_upper() const {
    std::u32string out(view());
    for (char32_t& c : out)
        c = upper(c);
    return String(std::u32string_view(out));
}

String String::to_lower() const {
    std::u32string out(view());
    for (char32_t& c : out)
        c = lower(c);
    return String(std::u32string_view(out));
}

String String::strip_edges(bool from_left, bool from_right) const {
    std::u32string_view text = view();
    while (from_left && !text.empty() && is_space(text.front()))
        text.remove_prefix(1);
    while (from_right && !text.empty() && is_space(text.back()))
        text.remove_suffix(1);
    return Int(text.size()) == length() ? *this : String(text);
}

String String::rstrip(const String& characters) const {
    std::u32string_view text = view();
    while (!text.empty() && characters.view().find(text.back()) != std::u32string_view::npos)
        text.remove_suffix(1);
    return String(text);
}

String String::lstrip(const String& characters) const {
    std::u32string_view text = view();
    while (!text.empty() && characters.view().find(text.front()) != std::u32string_view::npos)
        text.remove_prefix(1);
    return String(text);
}

String String::trim_prefix(const String& prefix) const {
    return begins_with(prefix) ? substr(prefix.length()) : *this;
}

String String::trim_suffix(const String& suffix) const {
    return ends_with(suffix) ? left(maxi(0, length() - suffix.length())) : *this;
}

String String::indent(const String& prefix) const {
    std::u32string out;
    bool fresh = true;
    for (char32_t c : view()) {
        if (fresh && c != '\n')
            out.append(prefix.view());
        fresh = c == '\n';
        out += c;
    }
    return String(std::u32string_view(out));
}

String String::get_slice(const String& separator, Int index) const {
    const PackedStringArray parts = split(separator);
    return index >= 0 && index < parts.size() ? parts[index] : String();
}

String String::join(const PackedStringArray& parts) const {
    std::u32string out;
    bool first = true;
    for (const String& part : parts.items()) {
        if (!first)
            out.append(view());
        first = false;
        out.append(part.view());
    }
    return String(std::u32string_view(out));
}

String String::join(const Array& parts) const {
    return join(PackedStringArray(parts));
}

PackedStringArray String::split(const String& separator, bool allow_empty, Int max_split) const {
    PackedStringArray parts;
    if (is_empty()) {
        if (allow_empty)
            parts.append(String());
        return parts;
    }
    const std::u32string_view text = view();
    std::size_t from = 0;
    while (true) {
        std::size_t to = separator.is_empty() ? from + 1 : text.find(separator.view(), from);
        const bool last = to == std::u32string_view::npos || (separator.is_empty() && to >= text.size()) || (max_split > 0 && parts.size() == max_split);
        if (last)
            to = text.size();
        if (allow_empty || to > from)
            parts.append(String(text.substr(from, to - from)));
        if (last)
            return parts;
        from = to + std::size_t(separator.length());
    }
}

bool String::is_valid_int() const {
    std::u32string_view text = view();
    if (!text.empty() && (text.front() == '-' || text.front() == '+'))
        text.remove_prefix(1);
    return !text.empty() && std::all_of(text.begin(), text.end(), [](char32_t c) { return c >= '0' && c <= '9'; });
}

namespace {

// Liest die Kommazahl am Anfang des Textes, unabhaengig von der Landessprache; liefert, wie viele Zeichen dazugehoeren (0: keine Zahl
// oder zu gross).
std::size_t parse_float(std::string_view text, double& value) {
    std::size_t end = 0, digits = 0;
    const auto skip_digits = [&] {
        for (; end < text.size() && text[end] >= '0' && text[end] <= '9'; ++end)
            ++digits;
    };
    end += !text.empty() && text[0] == '-';
    skip_digits();
    if (end < text.size() && text[end] == '.') {
        ++end;
        skip_digits();
    }
    if (digits == 0)
        return 0;
    if (const std::size_t before = end; end < text.size() && (text[end] == 'e' || text[end] == 'E')) {
        ++end;
        end += end < text.size() && (text[end] == '-' || text[end] == '+');
        digits = 0;
        skip_digits();
        if (digits == 0)
            end = before;
    }
#if defined(__APPLE__) || defined(DDD_STRTOD)
    // `std::from_chars` fuer Kommazahlen gibt es dort erst ab macOS 26
    const std::string number(text.substr(0, end));
    errno = 0;
#ifdef __APPLE__
    const double read = strtod_l(number.c_str(), nullptr, nullptr);
#else
    const double read = std::strtod(number.c_str(), nullptr);
#endif
    if (errno == ERANGE)
        return 0;
    value = read;
#else
    double read = 0;
    if (std::from_chars(text.data(), text.data() + end, read).ec != std::errc())
        return 0;
    value = read;
#endif
    return end;
}

} // namespace

bool String::is_valid_float() const {
    const std::string text = utf8();
    std::string_view rest = text;
    if (!rest.empty() && (rest.front() == '-' || rest.front() == '+'))
        rest.remove_prefix(1);
    if (rest.empty() || rest.front() == '-')
        return false;
    double value = 0;
    return parse_float(rest, value) == rest.size();
}

Int String::to_int() const {
    Int value = 0, sign = 1;
    for (char32_t c : view()) {
        if (c == '.')
            break;
        if (c >= '0' && c <= '9')
            value = value * 10 + Int(c - '0');
        else if (value == 0 && c == '-')
            sign = -sign;
    }
    return value * sign;
}

double String::to_float() const {
    const std::string text = strip_edges().utf8();
    double value = 0;
    parse_float(std::string_view(text).substr(!text.empty() && text[0] == '+'), value);
    return value;
}

Int String::hex_to_int() const {
    std::string text = to_lower().utf8();
    const bool negative = !text.empty() && text[0] == '-';
    if (negative)
        text.erase(0, 1);
    if (text.starts_with("0x"))
        text.erase(0, 2);
    Int value = 0;
    std::from_chars(text.data(), text.data() + text.size(), value, 16);
    return negative ? -value : value;
}

PackedByteArray String::hex_decode() const {
    PackedByteArray out;
    for (Int i = 0; i + 1 < length(); i += 2)
        out.append(substr(i, 2).hex_to_int());
    return out;
}

PackedByteArray String::to_utf8_buffer() const {
    const std::string text = utf8();
    PackedByteArray out;
    out.items().assign(text.begin(), text.end());
    return out;
}

String String::sha256_text() const {
    const std::string text = utf8();
    return sha256_hex(text.data(), text.size());
}

String String::get_file() const {
    const Int at = maxi(rfind("/"_s), rfind("\\"_s));
    return at < 0 ? *this : substr(at + 1);
}

String String::get_base_dir() const {
    // `res://x` hat das Verzeichnis `res://`
    const Int scheme = find("://"_s);
    const Int root = scheme >= 0 ? scheme + 3 : begins_with("/"_s) ? 1 : 0;
    const Int at = maxi(rfind("/"_s), rfind("\\"_s));
    return at < root ? left(root) : left(at);
}

String String::get_basename() const {
    const Int dot = rfind("."_s);
    return dot < 0 || dot < maxi(rfind("/"_s), rfind("\\"_s)) ? *this : left(maxi(dot, 0)).is_empty() && dot > 0 ? *this : substr(0, dot);
}

String String::get_extension() const {
    const Int dot = rfind("."_s);
    return dot < 0 || dot < maxi(rfind("/"_s), rfind("\\"_s)) ? String() : substr(dot + 1);
}

String String::path_join(const String& file) const {
    if (is_empty())
        return file;
    if (ends_with("/"_s) || file.begins_with("/"_s))
        return *this + file;
    return *this + "/"_s + file;
}

// Kommazahl wie Godots `String.num`: feste Stellenzahl, ohne ueberfluessige Nullen am Ende.
String String::num(double value, int decimals) {
    if (std::isnan(value))
        return "nan"_s;
    if (std::isinf(value))
        return value < 0 ? "-inf"_s : "inf"_s;
    if (decimals < 0) {
        decimals = 14;
        const double size = std::abs(value);
        if (size > 10)
            decimals -= int(std::floor(std::log10(size)));
    }
    char buffer[512];
    std::string text;
    if (std::abs(value) >= 1e15 && value == std::floor(value)) {
        // mehr als 17 gueltige Stellen gibt es nicht; der Rest sind Nullen
        std::snprintf(buffer, sizeof buffer, "%.16e", std::abs(value));
        const std::string digits = buffer;
        text = digits.substr(0, 1) + digits.substr(2, 16);
        text.resize(std::size_t(std::atoi(digits.c_str() + digits.find('e') + 1)) + 1, '0');
        return String((value < 0 ? "-" : "") + text);
    }
    std::snprintf(buffer, sizeof buffer, "%.*f", std::clamp(decimals, 0, 32), value);
    text = buffer;
    if (text.find('.') != std::string::npos) {
        while (text.back() == '0')
            text.pop_back();
        if (text.back() == '.')
            text.pop_back();
    }
    return String(text == "-0" ? "0" : text);
}

namespace {

struct FormatField {
    bool left = false, zeros = false, plus = false, space = false;
    int width = 0, precision = -1;
};

String pad(const FormatField& f, String text, bool number) {
    const Int missing = f.width - text.length();
    if (missing <= 0)
        return text;
    if (f.left)
        return text + " "_s.repeat(missing);
    if (f.zeros && number) {
        const bool sign = text.begins_with("-"_s) || text.begins_with("+"_s);
        return (sign ? text.left(1) : String()) + "0"_s.repeat(missing) + (sign ? text.substr(1) : text);
    }
    return " "_s.repeat(missing) + text;
}

String format_value(const FormatField& f, char32_t kind, const Variant& value) {
    if (kind == 's')
        return pad(f, value.stringify(), false);
    if (kind == 'c')
        return pad(f, value.peek<String>() ? *value.peek<String>() : String::chr(to_int(value)), false);
    if (kind == 'v')
        return pad(f, value.stringify(), false);
    if (!value.is_number() && value.type() != TYPE_BOOL)
        script_error("Formatierung: eine Zahl wird gebraucht");
    char buffer[400];
    std::string text;
    bool negative = false;
    if (kind == 'f') {
        const double x = to_float(value);
        negative = std::signbit(x);
        std::snprintf(buffer, sizeof buffer, "%.*f", f.precision < 0 ? 6 : f.precision, std::abs(x));
        text = buffer;
    } else {
        const Int x = to_int(value);
        negative = x < 0;
        const unsigned long long size = negative ? 0ull - static_cast<unsigned long long>(x) : static_cast<unsigned long long>(x);
        std::snprintf(buffer, sizeof buffer, kind == 'x' ? "%llx" : kind == 'X' ? "%llX" : kind == 'o' ? "%llo" : "%llu", size);
        text = buffer;
    }
    text = (negative ? "-" : f.plus ? "+" : f.space ? " " : "") + text;
    return pad(f, String(text), true);
}

} // namespace

String operator%(const String& format, const Variant& values) {
    const Array* list = values.peek<Array>();
    const Array arguments = list ? *list : array({values});
    Int next = 0;
    const auto take = [&]() -> Variant {
        if (next >= arguments.size())
            script_error("Formatierung: zu wenige Werte fuer \"" + format.utf8() + "\"");
        return arguments[next++];
    };
    std::u32string out;
    const std::u32string_view text = format.view();
    for (std::size_t i = 0; i < text.size(); ++i) {
        if (text[i] != '%') {
            out += text[i];
            continue;
        }
        FormatField f;
        bool after_dot = false;
        for (++i;; ++i) {
            if (i >= text.size())
                script_error("Formatierung: unvollstaendiges Feld in \"" + format.utf8() + "\"");
            const char32_t c = text[i];
            if (c == '%') {
                out += c;
                break;
            }
            if (c == '-')
                f.left = true;
            else if (c == '+')
                f.plus = true;
            else if (c == ' ')
                f.space = true;
            else if (c == '.') {
                after_dot = true;
                f.precision = 0;
            } else if (c == '*')
                (after_dot ? f.precision : f.width) = int(to_int(take()));
            else if (c >= '0' && c <= '9') {
                if (c == '0' && !after_dot && f.width == 0)
                    f.zeros = true;
                else {
                    int& number = after_dot ? f.precision : f.width;
                    number = number * 10 + int(c - '0');
                }
            } else if (std::u32string_view(U"sdfcxXov").find(c) != std::u32string_view::npos) {
                out.append(format_value(f, c, take()).view());
                break;
            } else
                script_error("Formatierung: unbekanntes Feld in \"" + format.utf8() + "\"");
        }
    }
    if (next < arguments.size())
        script_error("Formatierung: zu viele Werte fuer \"" + format.utf8() + "\"");
    return String(std::u32string_view(out));
}

} // namespace ddd
